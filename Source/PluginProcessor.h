#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include "Engine.h"

// Écrit un flux stéréo dans un WAV 24 bits sur un thread d'arrière-plan.
class StemWriter
{
public:
    explicit StemWriter (juce::TimeSliceThread& t) : thread (t) {}
    ~StemWriter() { stop(); }

    bool start (const juce::File& file, double sampleRate)
    {
        stop();
        file.deleteFile();
        std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
        if (stream == nullptr) return false;

        juce::WavAudioFormat wav;
        if (auto* w = wav.createWriterFor (stream.get(), sampleRate, 2, 24, {}, 0))
        {
            stream.release();
            auto tw = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w, thread, 65536);
            const juce::ScopedLock sl (lock);
            writer = std::move (tw);
            return true;
        }
        return false;
    }

    void stop()
    {
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> old;
        { const juce::ScopedLock sl (lock); old = std::move (writer); }
        old.reset(); // vide le tampon et finalise l'en-tête WAV
    }

    void write (const float* const* data, int numSamples)
    {
        const juce::ScopedTryLock sl (lock);
        if (sl.isLocked() && writer != nullptr)
            writer->write (data, numSamples);
    }

private:
    juce::TimeSliceThread& thread;
    juce::CriticalSection lock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
};

class OmniChordProcessor : public juce::AudioProcessor
{
public:
    OmniChordProcessor();
    ~OmniChordProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OmniChord FL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Enregistrement des stems (extraction audio) ---
    bool isRecording() const { return recording.load(); }
    void startRecording();
    void stopRecording();
    juce::File getOutputFolder() const;
    juce::StringArray getLastTake() const { return lastTake; }
    double getRecordedSeconds() const { return (double) recordedSamples.load() / juce::jmax (1.0, sampleRate); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState uiKeys; // notes envoyées par l'interface

    // État lu par l'interface (réagit aussi aux notes MIDI venant de FL)
    std::atomic<int>      uiChordCell { -1 };  // 0..35 = ligne * 12 + colonne, -1 = aucun accord
    // Forme d'onde (crêtes) du dernier enregistrement, pour l'affichage
    static constexpr int kWaveBins = 256;
    int getWavePeaks (float* dest, int maxBins) const
    {
        const int n = juce::jmin (waveCount.load(), maxBins, kWaveBins);
        for (int i = 0; i < n; ++i) dest[i] = wavePeaks[i].load (std::memory_order_relaxed);
        return n;
    }

    std::atomic<uint32_t> uiStrumMask { 0 };   // bit k = touche k de la strumplate jouée depuis la dernière lecture

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void handleMidi (const juce::MidiMessage&);
    void startChord (int quality, int root, float vel);
    void releaseChord();
    void strum (int key, float vel);
    void arpNote (int midiNote, float vel);
    void arpClockStep();
    std::vector<int> arpSequence() const;

    omni::ChordVoice* findChordVoice();
    omni::ArpVoice* findArpVoice();

    double sampleRate = 44100.0;
    std::array<omni::ChordVoice, 24> chordVoices;
    std::array<omni::ArpVoice, 24> arpVoices;
    uint32_t voiceCounter = 0;

    // état de l'accord courant
    int chordNote = -1, curRoot = 0, curQuality = 0;
    bool chordKeyDown = false, chordSounding = false;
    int arpStep = 0;
    double arpPhase = 0.0;
    juce::Random rng;

    // paramètres lus au début de chaque bloc
    float pDetune = 8.0f;
    int   pArpOctave = 0, pArpRange = 2, pPattern = 0;
    bool  pAuto = false, pHold = false;

    std::atomic<float>*pChordLevel, *pAttack, *pRelease, *pCutoff, *pDetuneP, *pArpLevel, *pDecay,
                      *pTone, *pOctave, *pRange, *pRate, *pPatternP, *pAutoP, *pHoldP,
                      *pReverb, *pRhyStyle, *pRhyTempo, *pRhyLevel;

    juce::AudioBuffer<float> chordBuf, arpBuf, mixBuf, rhyBuf;

    omni::Drums drums;
    double rhyPos = 0.0;
    int lastStep = -1, lastStyle = 0;
    juce::Reverb reverbC, reverbA;

    juce::TimeSliceThread writerThread { "OmniChord stem writer" };
    StemWriter mixWriter { writerThread }, chordWriter { writerThread }, arpWriter { writerThread }, rhythmWriter { writerThread };
    std::atomic<bool> recording { false };
    std::atomic<juce::int64> recordedSamples { 0 };
    juce::StringArray lastTake;

    void pushWave (const juce::AudioBuffer<float>& b, int numSamples);
    std::atomic<float> wavePeaks[kWaveBins];
    std::atomic<int> waveCount { 0 };
    int waveBinSamples = 2048, waveAccN = 0;
    float waveAccPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OmniChordProcessor)
};
