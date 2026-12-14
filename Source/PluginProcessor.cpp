#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static constexpr double kRateBeats[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

AudioProcessorValueTreeState::ParameterLayout OmniChordProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def)); };

    F ("chordLevel",  "Chord Level",   { 0.0f, 1.0f, 0.001f }, 0.6f);
    F ("chordAttack", "Chord Attack",  { 0.002f, 3.0f, 0.0f, 0.4f }, 0.15f);
    F ("chordRelease","Chord Release", { 0.02f, 6.0f, 0.0f, 0.4f }, 0.7f);
    F ("chordCutoff", "Chord Cutoff",  { 150.0f, 14000.0f, 0.0f, 0.35f }, 2500.0f);
    F ("chordDetune", "Chord Detune",  { 0.0f, 40.0f, 0.01f }, 8.0f);
    F ("arpLevel",    "Arp Level",     { 0.0f, 1.0f, 0.001f }, 0.7f);
    F ("arpDecay",    "Arp Decay",     { 0.08f, 4.0f, 0.0f, 0.4f }, 1.0f);
    F ("arpTone",     "Arp Tone",      { 0.0f, 1.0f, 0.001f }, 0.5f);
    F ("reverb",      "Reverb",        { 0.0f, 1.0f, 0.001f }, 0.15f);
    F ("rhythmTempo", "Rhythm Tempo",  { 40.0f, 220.0f, 1.0f }, 110.0f);
    F ("rhythmLevel", "Rhythm Level",  { 0.0f, 1.0f, 0.001f }, 0.6f);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "rhythmStyle", 1 }, "Rhythm Style", 0, 6, 0));

    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "arpOctave", 1 }, "Arp Octave", -2, 2, 0));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "arpRange", 1 }, "Arp Range", 1, 3, 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "arpRate", 1 }, "Arp Rate",
                 StringArray { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "arpPattern", 1 }, "Arp Pattern",
                 StringArray { "Up", "Down", "Up/Down", "Random" }, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "autoArp", 1 }, "Auto Arp", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "hold", 1 }, "Chord Hold", false));
    return { p.begin(), p.end() };
}

OmniChordProcessor::OmniChordProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Mix",    AudioChannelSet::stereo(), true)
                        .withOutput ("Chords", AudioChannelSet::stereo(), false)
                        .withOutput ("Arp",    AudioChannelSet::stereo(), false)
                        .withOutput ("Rhythm", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "OMNICHORD", createLayout())
{
    pChordLevel = apvts.getRawParameterValue ("chordLevel");
    pAttack     = apvts.getRawParameterValue ("chordAttack");
    pRelease    = apvts.getRawParameterValue ("chordRelease");
    pCutoff     = apvts.getRawParameterValue ("chordCutoff");
    pDetuneP    = apvts.getRawParameterValue ("chordDetune");
    pArpLevel   = apvts.getRawParameterValue ("arpLevel");
    pDecay      = apvts.getRawParameterValue ("arpDecay");
    pTone       = apvts.getRawParameterValue ("arpTone");
    pOctave     = apvts.getRawParameterValue ("arpOctave");
    pRange      = apvts.getRawParameterValue ("arpRange");
    pRate       = apvts.getRawParameterValue ("arpRate");
    pPatternP   = apvts.getRawParameterValue ("arpPattern");
    pAutoP      = apvts.getRawParameterValue ("autoArp");
    pHoldP      = apvts.getRawParameterValue ("hold");
    pReverb     = apvts.getRawParameterValue ("reverb");
    pRhyStyle   = apvts.getRawParameterValue ("rhythmStyle");
    pRhyTempo   = apvts.getRawParameterValue ("rhythmTempo");
    pRhyLevel   = apvts.getRawParameterValue ("rhythmLevel");
    writerThread.startThread();
}

OmniChordProcessor::~OmniChordProcessor()
{
    stopRecording();
    writerThread.stopThread (2000);
}

bool OmniChordProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    for (auto& o : l.outputBuses)
        if (o != AudioChannelSet::stereo() && o != AudioChannelSet::disabled()) return false;
    return true;
}

void OmniChordProcessor::prepareToPlay (double sr, int blockSize)
{
    sampleRate = sr;
    for (auto* b : { &chordBuf, &arpBuf, &mixBuf, &rhyBuf })
        b->setSize (2, jmax (1, blockSize), false, true, false);
    drums.prepare (sr);
    reverbC.setSampleRate (sr); reverbA.setSampleRate (sr); reverbC.reset(); reverbA.reset();
    rhyPos = 0.0; lastStep = -1; lastStyle = 0;
    for (auto& v : chordVoices) v.active = false;
    for (auto& v : arpVoices) v.active = false;
    chordNote = -1; chordKeyDown = chordSounding = false; arpPhase = 0.0; arpStep = 0;
}

// ------------------------------------------------------------------ voix

omni::ChordVoice* OmniChordProcessor::findChordVoice()
{
    omni::ChordVoice* oldest = &chordVoices[0];
    for (auto& v : chordVoices)
    {
        if (! v.active) return &v;
        if (v.age < oldest->age) oldest = &v;
    }
    return oldest;
}

omni::ArpVoice* OmniChordProcessor::findArpVoice()
{
    omni::ArpVoice* oldest = &arpVoices[0];
    for (auto& v : arpVoices)
    {
        if (! v.active) return &v;
        if (v.age < oldest->age) oldest = &v;
    }
    return oldest;
}

void OmniChordProcessor::startChord (int quality, int root, float vel)
{
    for (auto& v : chordVoices) v.release();
    curQuality = quality; curRoot = root; chordSounding = true; arpStep = 0;
    {
        int col = 0;
        for (int c = 0; c < 12; ++c) if (omni::kColumnRoots[c] == root % 12) col = c;
        uiChordCell.store (jlimit (0, 2, quality) * 12 + col);
    }

    const auto iv = omni::intervalsFor (quality);
    const int base = 48 + root;
    static const float pans[6] = { -0.5f, 0.5f, -0.2f, 0.2f, 0.0f, 0.0f };
    int i = 0;
    for (int n : iv)
        if (auto* v = findChordVoice()) v->start (base + n, vel, sampleRate, pDetune, pans[i++ % 6], ++voiceCounter);
    if (auto* v = findChordVoice()) v->start (base - 12, vel * 0.7f, sampleRate, pDetune, 0.0f, ++voiceCounter);
}

void OmniChordProcessor::releaseChord()
{
    for (auto& v : chordVoices) v.release();
    chordSounding = false;
    uiChordCell.store (-1);
}

void OmniChordProcessor::arpNote (int midiNote, float vel)
{
    if (auto* v = findArpVoice()) v->start (jlimit (0, 127, midiNote), vel, sampleRate, ++voiceCounter);
}

void OmniChordProcessor::strum (int key, float vel)
{
    uiStrumMask.fetch_or (1u << (unsigned) jlimit (0, 31, key));
    const auto iv = omni::intervalsFor (curQuality);
    const int n = (int) iv.size();
    const int base = 48 + curRoot + 12 * pArpOctave;
    arpNote (base + 12 * (key / n) + iv[(size_t) (key % n)], vel);
}

std::vector<int> OmniChordProcessor::arpSequence() const
{
    std::vector<int> seq;
    const auto iv = omni::intervalsFor (curQuality);
    const int base = 48 + curRoot + 12 * pArpOctave;
    for (int o = 0; o < pArpRange; ++o)
        for (int n : iv) seq.push_back (base + 12 * o + n);
    return seq;
}

void OmniChordProcessor::arpClockStep()
{
    if (! pAuto || ! chordSounding) return;
    const auto seq = arpSequence();
    const int N = (int) seq.size();
    int idx = 0;
    switch (pPattern)
    {
        case 0:  idx = arpStep % N; break;
        case 1:  idx = N - 1 - (arpStep % N); break;
        case 2:  { const int len = jmax (1, 2 * N - 2); const int p = arpStep % len; idx = p < N ? p : len - p; break; }
        default: idx = rng.nextInt (N); break;
    }
    arpNote (seq[(size_t) idx], 0.85f);
    ++arpStep;
}

void OmniChordProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        const float vel = jlimit (0.2f, 1.0f, m.getFloatVelocity());
        if (n >= omni::kChordFoldLow && n <= omni::kChordHigh)
        {
            const int quality = n < omni::kChordLow ? 0 : (n - omni::kChordLow) / 12;
            chordNote = n; chordKeyDown = true;
            startChord (quality, n % 12, vel);
        }
        else if (n >= omni::kStrumLow && n <= omni::kStrumHigh)
            strum ((n - omni::kStrumLow) % omni::kNumStrumKeys, vel);
    }
    else if (m.isNoteOff())
    {
        if (m.getNoteNumber() == chordNote)
        {
            chordKeyDown = false; chordNote = -1;
            if (! pHold) releaseChord();
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        releaseChord(); chordKeyDown = false; chordNote = -1;
    }
}

// ------------------------------------------------------------------ audio

void OmniChordProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    uiKeys.processNextMidiBuffer (midi, 0, n, true);

    for (auto* b : { &chordBuf, &arpBuf, &mixBuf, &rhyBuf })
    {
        b->setSize (2, n, false, false, true);
        b->clear();
    }

    // paramètres
    pDetune = pDetuneP->load();
    pArpOctave = (int) pOctave->load();
    pArpRange = (int) pRange->load();
    pPattern = (int) pPatternP->load();
    pAuto = pAutoP->load() > 0.5f;
    pHold = pHoldP->load() > 0.5f;
    if (! pHold && chordSounding && ! chordKeyDown) releaseChord();

    const float sr = (float) sampleRate;
    const float atkInc = 1.0f / (jmax (0.002f, pAttack->load()) * sr);
    const float relCoef = std::pow (0.001f, 1.0f / (jmax (0.02f, pRelease->load()) * sr));
    const float g = 1.0f - std::exp (-(float) omni::kTwoPi * jmin (pCutoff->load(), sr * 0.45f) / sr);
    const float decCoef = std::pow (0.001f, 1.0f / (jmax (0.05f, pDecay->load()) * sr));
    const float arpAtk = 1.0f / (0.0015f * sr);
    const float tone = pTone->load();
    const float chordGain = pChordLevel->load() * 0.16f;
    const float arpGain = pArpLevel->load() * 0.45f;

    // horloge de l'arpège automatique
    const double stepBeats = kRateBeats[jlimit (0, 5, (int) pRate->load())];
    double bpm = 120.0, ppq = 0.0;
    bool hostPlaying = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }
    const double beatsPerSample = bpm / (60.0 * sampleRate);
    bool triggerAtStart = false;
    if (hostPlaying && havePpq)
    {
        double hp = std::fmod (ppq, stepBeats);
        if (hp < 0.0) hp += stepBeats;
        double diff = hp - arpPhase;
        if (diff > stepBeats * 0.5) diff -= stepBeats;
        if (diff < -stepBeats * 0.5) diff += stepBeats;
        if (std::abs (diff) > 0.02)
        {
            arpPhase = hp;
            triggerAtStart = hp < beatsPerSample;
        }
    }

    // boîte à rythmes
    const int style = jlimit (0, 6, (int) pRhyStyle->load());
    if (style != lastStyle) { lastStyle = style; rhyPos = 0.0; lastStep = -1; }
    const omni::RhythmPattern* pat = style > 0 ? &omni::rhythmPattern (style) : nullptr;
    const double rhyBpm = (hostPlaying && havePpq) ? bpm : (double) pRhyTempo->load();
    double stepInc = 0.0;
    if (pat != nullptr)
    {
        stepInc = pat->stepsPerBeat * rhyBpm / (60.0 * sampleRate);
        if (hostPlaying && havePpq)
        {
            double target = std::fmod (ppq * pat->stepsPerBeat, (double) pat->steps);
            if (target < 0.0) target += pat->steps;
            double d = target - rhyPos;
            if (d > pat->steps * 0.5)  d -= pat->steps;
            if (d < -pat->steps * 0.5) d += pat->steps;
            if (std::abs (d) > 0.5)
            {
                rhyPos = target;
                lastStep = (target - std::floor (target) < stepInc * 2.0) ? -1 : (int) target;
            }
        }
    }
    const float rhyGain = pRhyLevel->load() * 0.5f;

    float* cl = chordBuf.getWritePointer (0);
    float* cr = chordBuf.getWritePointer (1);
    float* al = arpBuf.getWritePointer (0);
    float* ar = arpBuf.getWritePointer (1);
    float* rl = rhyBuf.getWritePointer (0);
    float* rr = rhyBuf.getWritePointer (1);

    auto it = midi.begin();
    const auto end = midi.end();

    for (int s = 0; s < n; ++s)
    {
        while (it != end && (*it).samplePosition <= s)
        {
            handleMidi ((*it).getMessage());
            ++it;
        }

        if (s == 0 && triggerAtStart) arpClockStep();
        arpPhase += beatsPerSample;
        if (arpPhase >= stepBeats) { arpPhase -= stepBeats; arpClockStep(); }

        if (pat != nullptr)
        {
            rhyPos += stepInc;
            if (rhyPos >= pat->steps) rhyPos -= pat->steps;
            const int st = jlimit (0, pat->steps - 1, (int) rhyPos);
            if (st != lastStep)
            {
                lastStep = st;
                for (int i = 0; i < 5; ++i)
                    if (pat->row[i][st] == 'x') drums.trigger (i, i == 0 ? 1.0f : (i == 2 || i == 3) ? 0.75f : 0.85f);
            }
        }
        const float rhy = drums.render() * rhyGain;
        rl[s] = rhy; rr[s] = rhy;

        float cL = 0.0f, cR = 0.0f, aL = 0.0f, aR = 0.0f;
        for (auto& v : chordVoices) v.render (atkInc, relCoef, g, cL, cR);
        for (auto& v : arpVoices)   v.render (decCoef, arpAtk, tone, aL, aR);

        cl[s] = cL * chordGain; cr[s] = cR * chordGain;
        al[s] = aL * arpGain;   ar[s] = aR * arpGain;
    }
    midi.clear();

    // réverbération (accords et harpe séparément pour garder des stems propres)
    {
        const float rev = pReverb->load();
        Reverb::Parameters rp;
        rp.roomSize = 0.6f; rp.damping = 0.45f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        rp.wetLevel = rev * 0.5f; rp.dryLevel = 1.0f - rev * 0.25f;
        reverbC.setParameters (rp); reverbA.setParameters (rp);
        reverbC.processStereo (cl, cr, n);
        reverbA.processStereo (al, ar, n);
    }

    // mix = accords + arpège + rythme
    for (int ch = 0; ch < 2; ++ch)
    {
        mixBuf.copyFrom (ch, 0, chordBuf, ch, 0, n);
        mixBuf.addFrom  (ch, 0, arpBuf,  ch, 0, n);
        mixBuf.addFrom  (ch, 0, rhyBuf,  ch, 0, n);
    }

    // sorties : 0 = Mix, 1 = Chords, 2 = Arp
    for (int b = 0; b < getBusCount (false); ++b)
    {
        auto* bus = getBus (false, b);
        if (bus == nullptr || ! bus->isEnabled()) continue;
        auto out = getBusBuffer (buffer, false, b);
        const auto& src = (b == 0 ? mixBuf : b == 1 ? chordBuf : b == 2 ? arpBuf : rhyBuf);
        for (int ch = 0; ch < jmin (2, out.getNumChannels()); ++ch)
            out.copyFrom (ch, 0, src, ch, 0, n);
    }

    // enregistrement des stems
    if (recording.load())
    {
        mixWriter.write   (mixBuf.getArrayOfReadPointers(), n);
        chordWriter.write (chordBuf.getArrayOfReadPointers(), n);
        arpWriter.write   (arpBuf.getArrayOfReadPointers(), n);
        rhythmWriter.write (rhyBuf.getArrayOfReadPointers(), n);
        pushWave (mixBuf, n);
        recordedSamples += n;
    }
}

void OmniChordProcessor::pushWave (const AudioBuffer<float>& b, int numSamples)
{
    const int chs = jmin (2, b.getNumChannels());
    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < chs; ++ch) waveAccPeak = jmax (waveAccPeak, std::abs (b.getSample (ch, i)));
        if (++waveAccN < waveBinSamples) continue;

        int c = waveCount.load();
        if (c >= kWaveBins) // plein : on fusionne les barres deux par deux
        {
            for (int k = 0; k < kWaveBins / 2; ++k)
                wavePeaks[k].store (jmax (wavePeaks[2 * k].load(), wavePeaks[2 * k + 1].load()));
            c = kWaveBins / 2;
            waveBinSamples *= 2;
        }
        wavePeaks[c].store (waveAccPeak);
        waveCount.store (c + 1);
        waveAccN = 0; waveAccPeak = 0.0f;
    }
}

// ------------------------------------------------------------------ export

File OmniChordProcessor::getOutputFolder() const
{
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("OmniChordFL");
}

void OmniChordProcessor::startRecording()
{
    if (recording.load()) return;
    auto folder = getOutputFolder();
    folder.createDirectory();
    const auto stamp = Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S");
    const auto fMix = folder.getChildFile (stamp + "_mix.wav");
    const auto fChords = folder.getChildFile (stamp + "_chords.wav");
    const auto fArp = folder.getChildFile (stamp + "_arp.wav");
    const auto fRhy = folder.getChildFile (stamp + "_rhythm.wav");

    const bool ok = mixWriter.start (fMix, sampleRate)
                 && chordWriter.start (fChords, sampleRate)
                 && arpWriter.start (fArp, sampleRate)
                 && rhythmWriter.start (fRhy, sampleRate);
    if (! ok) { mixWriter.stop(); chordWriter.stop(); arpWriter.stop(); rhythmWriter.stop(); return; }

    lastTake = { fMix.getFullPathName(), fChords.getFullPathName(), fArp.getFullPathName(), fRhy.getFullPathName() };
    recordedSamples = 0;
    waveCount = 0; waveBinSamples = 2048; waveAccN = 0; waveAccPeak = 0.0f;
    for (auto& w : wavePeaks) w.store (0.0f);
    recording = true;
}

void OmniChordProcessor::stopRecording()
{
    recording = false;
    mixWriter.stop(); chordWriter.stop(); arpWriter.stop(); rhythmWriter.stop();
}

// ------------------------------------------------------------------ état

void OmniChordProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void OmniChordProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* OmniChordProcessor::createEditor() { return new OmniChordEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OmniChordProcessor(); }
