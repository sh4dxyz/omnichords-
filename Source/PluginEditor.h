#pragma once
#include "PluginProcessor.h"

// Look "plastique" des potentiomètres.
class OmniLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OmniLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Bouton en plastique (pads, boutons + / -). L'état "toggle" = bouton enfoncé / allumé.
class PadButton : public juce::Button
{
public:
    PadButton (const juce::String& name, juce::Colour c, float corner = 3.0f);
    void setGlyph (const juce::String& g) { if (g != glyph) { glyph = g; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    juce::Colour colour;
    juce::String glyph;
    float cornerSize;
};

// Petit afficheur LCD.
class Readout : public juce::Component
{
public:
    std::function<juce::String()> get;
    void refresh();
    void paint (juce::Graphics&) override;

private:
    juce::String shown;
};

// Matrice d'accords 3 x 12 (Majeur / Mineur / 7e), inclinée comme sur l'Omnichord.
class ChordGrid : public juce::Component
{
public:
    explicit ChordGrid (juce::MidiKeyboardState& s) : state (s) {}
    juce::String hints[36];

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { press (cellAt (e.getPosition())); }
    void mouseDrag (const juce::MouseEvent& e) override { press (cellAt (e.getPosition())); }
    void mouseUp (const juce::MouseEvent&) override { releaseCell(); }
    void keyDown (int idx);
    void keyUp (int idx);
    void setSounding (int idx) { if (idx != sounding) { sounding = idx; repaint(); } }

    static constexpr float kRefW = 500.0f, kRefH = 176.0f;

private:
    int cellAt (juce::Point<int>) const;
    int noteFor (int idx) const;
    void press (int idx);
    void releaseCell();

    juce::MidiKeyboardState& state;
    int pressed = -1, sounding = -1;
    bool kb[36] {};
};

// Strumplate verticale : glisser pour jouer l'arpège (bas = grave, haut = aigu).
class StrumPlate : public juce::Component, private juce::Timer
{
public:
    explicit StrumPlate (juce::MidiKeyboardState& s) : state (s) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { slide (e.y); }
    void mouseDrag (const juce::MouseEvent& e) override { slide (e.y); }
    void mouseUp (const juce::MouseEvent&) override { lastIdx = -1; if (mouseHeld >= 0) setHeld (mouseHeld, false); mouseHeld = -1; repaint(); }
    void trigger (int k);
    void setHeld (int k, bool h) { if (k >= 0 && k < omni::kNumStrumKeys) held[k] = h; }
    void flashMask (uint32_t m)
    {
        for (int k = 0; k < omni::kNumStrumKeys; ++k) if (m & (1u << (unsigned) k)) flash[k] = 1.0f;
        if (m != 0) repaint();
    }
    juce::String hints[omni::kNumStrumKeys];

    static constexpr float kRefW = 139.0f, kRefH = 325.0f;

private:
    void timerCallback() override;
    int keyAt (int y) const;
    void slide (int y);

    juce::MidiKeyboardState& state;
    float flash[omni::kNumStrumKeys] {};
    bool held[omni::kNumStrumKeys] {};
    float handleY = 150.0f;
    int lastIdx = -1, mouseHeld = -1;
};

// Poignée pour glisser les derniers fichiers enregistrés vers FL Studio.
class DragHandle : public juce::Component
{
public:
    std::function<juce::StringArray()> getFiles;
    OmniChordProcessor* proc = nullptr;
    int lastCount = -1;
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent& e) override;
};

// Petite signature cliquable (lien SoundCloud).
class CreditLink : public juce::Component
{
public:
    CreditLink() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }

private:
    bool over = false;
};

class OmniChordEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OmniChordEditor (OmniChordProcessor&);
    ~OmniChordEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void releaseAllKeys();
    bool pollKeys();
    bool isMappedKeyDown() const;
    void grabFocusIfNeeded (bool force);
    void updateRecordUi();
    void togglePar (const char* id);
    void setParam (const char* id, float plainValue);
    void nudgeParam (const char* id, float delta);
    float getParam (const char* id) const;
    void paintBody (juce::Graphics&);

    int tick = 0;
    bool wasRec = false;
    bool kbChord[36] {};
    bool kbNum[16] {};
    bool kbTop[12] {};
    float scale = 1.0f;
    juce::Image bodyImg;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        void init (juce::Component& parent, juce::AudioProcessorValueTreeState& apvts, const juce::String& id,
                   juce::LookAndFeel& laf, const juce::String& suffix = {});
    };

    OmniLookAndFeel laf; // doit survivre aux composants ci-dessous
    OmniChordProcessor& proc;

    ChordGrid grid;
    StrumPlate plate;
    DragHandle dragHandle;
    CreditLink credit;

    Knob kAttack, kRelease, kCutoff, kDetune, kReverb, kDecay, kTone, kOctave, kRange;

    PadButton memoryBtn { "memory", juce::Colour (0xfff2e24a) };
    PadButton harpMinus { "-", juce::Colour (0xffd9d6cf) }, harpPlus { "+", juce::Colour (0xffd9d6cf) };
    PadButton chordMinus { "-", juce::Colour (0xffd9d6cf) }, chordPlus { "+", juce::Colour (0xffd9d6cf) };
    PadButton tempoMinus { "-", juce::Colour (0xffd9d6cf) }, tempoPlus { "+", juce::Colour (0xffd9d6cf) };
    PadButton rhyMinus { "-", juce::Colour (0xffd9d6cf) }, rhyPlus { "+", juce::Colour (0xffd9d6cf) };
    PadButton rhythmBtn[6] { PadButton ("rock", juce::Colour (0xfff3b9bd)), PadButton ("waltz", juce::Colour (0xfff3b9bd)),
                             PadButton ("slow", juce::Colour (0xfff3b9bd)), PadButton ("latin", juce::Colour (0xfff3b9bd)),
                             PadButton ("fox", juce::Colour (0xfff3b9bd)),  PadButton ("swing", juce::Colour (0xfff3b9bd)) };
    PadButton autoBtn { "AUTO ARP", juce::Colour (0xffe3dfd3) };
    PadButton recBtn { "REC STEMS", juce::Colour (0xffd9a3a8) };
    PadButton folderBtn { "FOLDER", juce::Colour (0xffe3dfd3) };
    PadButton holdBtn { "HOLD", juce::Colour (0xfff2e24a) };

    Readout harpReadout, chordReadout, tempoReadout, rhyReadout;

    juce::ComboBox rateBox, patternBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, patternAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAtt, holdAtt, holdBtnAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OmniChordEditor)
};
