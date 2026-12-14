#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour kNavy (0xff3f4a8c);

// ----------------------------------------------------------------------------
// Clavier de l'ordinateur
// Rangée 1 = accords majeurs, rangée 2 = mineurs, rangée 3 = septièmes (AZERTY).
// ----------------------------------------------------------------------------
const juce_wchar kChordKeys[3][12] = {
    { 'A', 'Z', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '^', '$' },
    { 'Q', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', 'M', 0x00F9, 0x00B5 },
    { 'W', 'X', 'C', 'V', 'B', 'N', ',', ';', ':', '=', 0, 0 }
};

const juce_wchar kTopChars[12] = { '&', 0x00E9, '"', '\'', '(', 0x00A7, 0x00E8, '!', 0x00E7, 0x00E0, ')', '-' };

// Pavé numérique : 12 touches de la strumplate + 0 (Auto Arp) et / (Hold)
const int kNumStrum[12] = {
    KeyPress::numberPad1, KeyPress::numberPad2, KeyPress::numberPad3,
    KeyPress::numberPad4, KeyPress::numberPad5, KeyPress::numberPad6,
    KeyPress::numberPad7, KeyPress::numberPad8, KeyPress::numberPad9,
    KeyPress::numberPadAdd, KeyPress::numberPadSubtract, KeyPress::numberPadMultiply
};

#if JUCE_WINDOWS
// Position physique des touches (scancodes) : indépendant de la disposition du clavier,
// une touche = exactement une note (plus de doublons '8' / '$').
const int kChordSC[3][12] = {
    { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B },
    { 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2B },
    { 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0, 0 }
};
const int kTopSC[12] = { 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D };

struct Win32Keys
{
    using GetAsyncKeyStateFn = short (__stdcall*) (int);
    using MapVirtualKeyFn    = unsigned int (__stdcall*) (unsigned int, unsigned int);
    using GetForegroundFn    = void* (__stdcall*) ();
    using GetAncestorFn      = void* (__stdcall*) (void*, unsigned int);

    Win32Keys()
    {
        lib.open ("user32.dll");
        asyncState = (GetAsyncKeyStateFn) lib.getFunction ("GetAsyncKeyState");
        mapVK      = (MapVirtualKeyFn)    lib.getFunction ("MapVirtualKeyW");
        foreground = (GetForegroundFn)    lib.getFunction ("GetForegroundWindow");
        ancestor   = (GetAncestorFn)      lib.getFunction ("GetAncestor");
    }

    bool scanDown (int sc) const
    {
        if (sc == 0 || asyncState == nullptr || mapVK == nullptr) return false;
        const unsigned int vk = mapVK ((unsigned int) sc, 3 /* MAPVK_VSC_TO_VK_EX */);
        return vk != 0 && (asyncState ((int) vk) & (short) 0x8000) != 0;
    }

    // vrai seulement si la fenêtre (racine) qui contient le plugin est la fenêtre active de Windows
    bool windowIsForeground (Component& c) const
    {
        auto* peer = c.getPeer();
        if (peer == nullptr || foreground == nullptr || ancestor == nullptr) return true;
        void* h = peer->getNativeHandle();
        void* root = ancestor (h, 2 /* GA_ROOT */);
        void* fg = foreground();
        return fg != nullptr && (fg == h || fg == root);
    }

    DynamicLibrary lib;
    GetAsyncKeyStateFn asyncState = nullptr;
    MapVirtualKeyFn mapVK = nullptr;
    GetForegroundFn foreground = nullptr;
    GetAncestorFn ancestor = nullptr;
};

Win32Keys& win32Keys() { static Win32Keys k; return k; }
#endif

bool chordKeyIsDown (int r, int c)
{
#if JUCE_WINDOWS
    return win32Keys().scanDown (kChordSC[r][c]);
#else
    const auto ch = kChordKeys[r][c];
    return ch != 0 && KeyPress::isKeyCurrentlyDown ((int) ch);
#endif
}

bool topKeyIsDown (int k)
{
#if JUCE_WINDOWS
    return win32Keys().scanDown (kTopSC[k]);
#else
    return KeyPress::isKeyCurrentlyDown ((int) kTopChars[k]);
#endif
}

// ----------------------------------------------------------------------------
// Géométrie de référence (la fenêtre fait 1200 x 600 unités, mises à l'échelle)
// ----------------------------------------------------------------------------
Path makeBodyPath()
{
    Path p;
    p.startNewSubPath (380.0f, 46.0f);
    p.lineTo (912.0f, 68.0f);
    p.cubicTo (1060.0f, 86.0f, 1150.0f, 115.0f, 1172.0f, 165.0f);
    p.cubicTo (1186.0f, 195.0f, 1192.0f, 240.0f, 1186.0f, 285.0f);
    p.lineTo (950.0f, 480.0f);
    p.cubicTo (900.0f, 494.0f, 800.0f, 506.0f, 697.0f, 512.0f);
    p.cubicTo (640.0f, 532.0f, 570.0f, 552.0f, 507.0f, 555.0f);
    p.cubicTo (440.0f, 558.0f, 380.0f, 562.0f, 317.0f, 559.0f);
    p.cubicTo (270.0f, 557.0f, 240.0f, 552.0f, 209.0f, 545.0f);
    p.cubicTo (170.0f, 540.0f, 110.0f, 538.0f, 70.0f, 520.0f);
    p.cubicTo (36.0f, 498.0f, 14.0f, 455.0f, 12.0f, 400.0f);
    p.cubicTo (11.0f, 350.0f, 11.0f, 280.0f, 14.0f, 210.0f);
    p.cubicTo (17.0f, 150.0f, 40.0f, 100.0f, 78.0f, 76.0f);
    p.cubicTo (110.0f, 60.0f, 250.0f, 50.0f, 380.0f, 46.0f);
    p.closeSubPath();
    return p;
}

Path makeSpeakerPath()
{
    Path sp;
    sp.startNewSubPath (936.0f, 96.0f);
    sp.lineTo (1105.0f, 142.0f);
    sp.quadraticTo (1176.0f, 162.0f, 1177.0f, 232.0f);
    sp.quadraticTo (1174.0f, 282.0f, 1140.0f, 300.0f);
    sp.lineTo (936.0f, 406.0f);
    sp.closeSubPath();
    return sp;
}

const Rectangle<float> kPanelLeftTop (40.0f, 85.0f, 211.0f, 137.0f);
const Rectangle<float> kPanelRhythm  (22.0f, 226.0f, 229.0f, 140.0f);
const Rectangle<float> kPanelSound   (40.0f, 370.0f, 211.0f, 137.0f);
const Rectangle<float> kPanelStrum   (772.0f, 84.0f, 157.0f, 345.0f);

const float kKnobX[5]   = { 68.0f, 107.0f, 146.0f, 185.0f, 224.0f };
const float kKnobCY[2]  = { 400.0f, 455.0f };
}

// ============================================================ OmniLookAndFeel

OmniLookAndFeel::OmniLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xfff1ecdf));
    setColour (PopupMenu::textColourId, kNavy);
    setColour (PopupMenu::highlightedBackgroundColourId, kNavy);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::backgroundColourId, Colour (0xffe9e4d6));
    setColour (ComboBox::textColourId, kNavy);
    setColour (ComboBox::outlineColourId, Colour (0xff8b90b5));
    setColour (ComboBox::arrowColourId, kNavy);
}

void OmniLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider&)
{
    const float d = jmax (8.0f, (float) jmin (w, h) - 10.0f);
    const auto c = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    Rectangle<float> r (d, d);
    r.setCentre (c);
    const float ang = startAngle + pos * (endAngle - startAngle);

    // repères autour du bouton
    g.setColour (kNavy.withAlpha (0.45f));
    for (int i = 0; i <= 8; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 8.0f;
        const float r1 = d * 0.5f + 1.5f, r2 = r1 + 2.2f;
        g.drawLine (c.x + std::sin (a) * r1, c.y - std::cos (a) * r1,
                    c.x + std::sin (a) * r2, c.y - std::cos (a) * r2, 0.8f);
    }

    // ombre + jupe
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (r.translated (0.0f, 1.8f).expanded (0.6f));
    g.setGradientFill (ColourGradient (Colour (0xfff4efe3), r.getX(), r.getY(), Colour (0xffb7b09d), r.getRight(), r.getBottom(), false));
    g.fillEllipse (r);

    // capuchon
    auto cap = r.reduced (d * 0.13f);
    g.setGradientFill (ColourGradient (Colour (0xfffbf8ee), cap.getX(), cap.getY(), Colour (0xffc9c2b0), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (kNavy.withAlpha (0.35f));
    g.drawEllipse (r, 0.8f);

    // repère
    Path ind;
    ind.addRoundedRectangle (-1.1f, -d * 0.5f + 1.5f, 2.2f, d * 0.30f, 1.0f);
    g.setColour (kNavy);
    g.fillPath (ind, AffineTransform::rotation (ang).translated (c.x, c.y));
}

// ============================================================ PadButton

PadButton::PadButton (const String& name, Colour c, float corner)
    : Button (name), colour (c), cornerSize (corner)
{
}

void PadButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    const bool pushed = down || on;

    if (! pushed)
    {
        g.setColour (Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), cornerSize);
    }

    auto face = pushed ? r.translated (0.0f, 1.2f) : r;
    Colour c = colour;
    if (on) c = c.darker (0.10f).withMultipliedSaturation (1.3f);
    if (over && ! pushed) c = c.brighter (0.06f);

    g.setGradientFill (ColourGradient (c.brighter (0.35f), face.getX(), face.getY(),
                                       c.darker (pushed ? 0.25f : 0.12f), face.getX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, cornerSize);
    g.setColour (Colours::white.withAlpha (pushed ? 0.15f : 0.55f));
    g.drawRoundedRectangle (face.reduced (0.8f), cornerSize, 1.0f);
    g.setColour (kNavy.withAlpha (0.55f));
    g.drawRoundedRectangle (face, cornerSize, 0.9f);

    if (glyph.isNotEmpty())
    {
        g.setColour (kNavy);
        g.setFont (Font (jlimit (7.5f, 12.5f, face.getHeight() * 0.52f), Font::bold));
        g.drawText (glyph, face.toNearestInt(), Justification::centred);
    }
}

// ============================================================ Readout

void Readout::refresh()
{
    const auto s = get ? get() : String();
    if (s != shown) { shown = s; repaint(); }
}

void Readout::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff111812));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (Colour (0xff9be08a));
    g.setFont (Font (Font::getDefaultMonospacedFontName(), jmax (8.0f, r.getHeight() * 0.62f), Font::bold));
    g.drawText (shown, r.toNearestInt(), Justification::centred);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.45f), 3.0f);
}

// ============================================================ ChordGrid

namespace
{
constexpr float kShear = 0.12f;
constexpr float kColX0 = 74.0f, kCw = 33.0f, kRowY0 = 34.0f, kRh = 46.0f;
}

int ChordGrid::cellAt (Point<int> p) const
{
    const float sc = (float) getWidth() / kRefW;
    const float x = (float) p.x / sc, y = (float) p.y / sc;
    const float ux = x - kShear * y;
    if (ux < kColX0 || ux >= kColX0 + 12.0f * kCw || y < kRowY0 || y >= kRowY0 + 3.0f * kRh) return -1;
    return (int) ((y - kRowY0) / kRh) * 12 + (int) ((ux - kColX0) / kCw);
}

int ChordGrid::noteFor (int idx) const
{
    return omni::kChordLow + 12 * (idx / 12) + omni::kColumnRoots[idx % 12];
}

void ChordGrid::press (int idx)
{
    if (idx == pressed) return;
    releaseCell();
    if (idx >= 0) { pressed = idx; state.noteOn (1, noteFor (idx), 0.8f); }
    repaint();
}

void ChordGrid::keyDown (int idx)
{
    if (idx < 0 || idx > 35 || kb[idx]) return;
    kb[idx] = true;
    state.noteOn (1, noteFor (idx), 0.8f);
    repaint();
}

void ChordGrid::keyUp (int idx)
{
    if (idx < 0 || idx > 35 || ! kb[idx]) return;
    kb[idx] = false;
    state.noteOff (1, noteFor (idx), 0.0f);
    repaint();
}

void ChordGrid::releaseCell()
{
    if (pressed >= 0) { state.noteOff (1, noteFor (pressed), 0.0f); pressed = -1; repaint(); }
}

void ChordGrid::paint (Graphics& g)
{
    const float sc = (float) getWidth() / kRefW;
    g.addTransform (AffineTransform::scale (sc));
    const auto shear = AffineTransform::shear (kShear, 0.0f);

    // plaque
    Path plate;
    plate.addRoundedRectangle (34.0f, 3.0f, kColX0 + 12.0f * kCw - 34.0f + 6.0f, 170.0f, 10.0f);
    plate.applyTransform (shear);
    g.setColour (Colour (0xffeee9db));
    g.fillPath (plate);
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.10f), 0.0f, 0.0f, Colours::transparentBlack, 0.0f, 30.0f, false));
    g.fillPath (plate);
    g.setColour (kNavy.withAlpha (0.85f));
    g.strokePath (plate, PathStrokeType (1.3f));

    // séparateurs de colonnes inclinés
    g.setColour (kNavy.withAlpha (0.5f));
    for (int c = 0; c <= 12; ++c)
    {
        const float x = kColX0 + (float) c * kCw;
        g.drawLine (x + kShear * 3.0f, 3.0f, x + kShear * 173.0f, 173.0f, 0.9f);
    }

    // noms des colonnes
    g.setColour (kNavy);
    g.setFont (Font (11.0f, Font::bold));
    for (int c = 0; c < 12; ++c)
    {
        const float cx = kColX0 + ((float) c + 0.5f) * kCw + kShear * 15.0f;
        g.drawText (omni::kRootNames[omni::kColumnRoots[c]], Rectangle<float> (cx - 16.0f, 6.0f, 32.0f, 18.0f), Justification::centred, false);
    }

    // noms des lignes
    static const char* rowNames[3] = { "MAJOR", "MINOR", "7TH" };
    g.setFont (Font (9.0f, Font::bold));
    for (int r = 0; r < 3; ++r)
    {
        const float cy = kRowY0 + ((float) r + 0.5f) * kRh;
        g.drawText (rowNames[r], Rectangle<float> (36.0f + kShear * cy, cy - 9.0f, kColX0 - 38.0f, 18.0f), Justification::centred, false);
    }

    // boutons (grandes touches, surlignées tant qu'elles sont enfoncées ou qu'elles sonnent)
    const float bw = 29.5f, bh = 38.0f;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 12; ++col)
        {
            const int idx = row * 12 + col;
            const bool on = (idx == pressed) || kb[idx] || (idx == sounding);
            Rectangle<float> cell (kColX0 + (float) col * kCw + (kCw - bw) * 0.5f, kRowY0 + (float) row * kRh + (kRh - bh) * 0.5f, bw, bh);
            Path bp;
            bp.addRoundedRectangle (cell, 4.5f);
            bp.applyTransform (shear);
            const auto b = bp.getBounds();
            const auto dy = on ? AffineTransform::translation (0.0f, 1.4f) : AffineTransform();

            if (on)
            {
                g.setColour (Colour (0xffffb43a).withAlpha (0.35f));
                g.strokePath (bp, PathStrokeType (5.0f));
            }
            else
            {
                g.setColour (Colours::black.withAlpha (0.28f));
                g.fillPath (bp, AffineTransform::translation (0.0f, 2.0f));
            }
            const auto top = on ? Colour (0xffffd36b) : Colour (0xfffcf9f0);
            const auto bot = on ? Colour (0xfff29a1f) : Colour (0xffd8d2c0);
            g.setGradientFill (ColourGradient (top, b.getX(), b.getY(), bot, b.getX(), b.getBottom(), false));
            g.fillPath (bp, dy);
            g.setColour (on ? Colour (0xff8a4b00) : kNavy.withAlpha (0.75f));
            g.strokePath (bp, PathStrokeType (on ? 1.5f : 1.1f), dy);

            if (hints[idx].isNotEmpty())
            {
                g.setColour (on ? Colour (0xff5a2f00) : kNavy.withAlpha (0.4f));
                g.setFont (Font (9.5f, Font::bold));
                g.drawText (hints[idx], b.translated (0.0f, on ? 1.4f : 0.0f), Justification::centred, false);
            }
        }
}

// ============================================================ StrumPlate

int StrumPlate::keyAt (int y) const
{
    const float sc = (float) getWidth() / kRefW;
    const float barH = (kRefH - 18.0f) / (float) omni::kNumStrumKeys;
    const int i = jlimit (0, omni::kNumStrumKeys - 1, (int) std::floor (((float) y / sc - 9.0f) / barH));
    return omni::kNumStrumKeys - 1 - i;
}

void StrumPlate::trigger (int k)
{
    if (k < 0 || k >= omni::kNumStrumKeys) return;
    state.noteOn (1, omni::kStrumLow + k, 0.85f);
    state.noteOff (1, omni::kStrumLow + k, 0.0f);
    flash[k] = 1.0f;
    const float barH = (kRefH - 18.0f) / (float) omni::kNumStrumKeys;
    handleY = 9.0f + ((float) (omni::kNumStrumKeys - 1 - k) + 0.5f) * barH;
    repaint();
}

void StrumPlate::slide (int y)
{
    const int idx = keyAt (y);
    if (mouseHeld != idx) { if (mouseHeld >= 0) setHeld (mouseHeld, false); mouseHeld = idx; setHeld (idx, true); }
    if (lastIdx < 0) trigger (idx);
    else if (idx != lastIdx)
    {
        const int step = idx > lastIdx ? 1 : -1;
        for (int k = lastIdx + step; k != idx + step; k += step) trigger (k);
    }
    lastIdx = idx;
    const float sc = (float) getWidth() / kRefW;
    handleY = jlimit (9.0f, kRefH - 9.0f, (float) y / sc);
}

void StrumPlate::timerCallback()
{
    bool any = false;
    for (int i = 0; i < omni::kNumStrumKeys; ++i)
        if (held[i]) { if (flash[i] < 1.0f) { flash[i] = 1.0f; any = true; } }
        else if (flash[i] > 0.0f) { flash[i] = jmax (0.0f, flash[i] - 0.06f); any = true; }
    if (any) repaint();
}

void StrumPlate::paint (Graphics& g)
{
    const float sc = (float) getWidth() / kRefW;
    g.addTransform (AffineTransform::scale (sc));

    Rectangle<float> strip (0.0f, 0.0f, kRefW, kRefH);
    g.setGradientFill (ColourGradient (Colour (0xffdcbb8e), 0.0f, 0.0f, Colour (0xffc7a070), 0.0f, kRefH, false));
    g.fillRoundedRectangle (strip, 4.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawRoundedRectangle (strip.reduced (0.6f), 4.0f, 1.2f);

    const float barH = (kRefH - 18.0f) / (float) omni::kNumStrumKeys;
    for (int i = 0; i < omni::kNumStrumKeys; ++i)
    {
        const int key = omni::kNumStrumKeys - 1 - i;
        Rectangle<float> bar (9.0f, 9.0f + (float) i * barH, 74.0f, barH);
        const auto col = Colour (0xfffbe3a6).interpolatedWith (Colour (0xffff8a1f), flash[key]);
        g.setGradientFill (ColourGradient (col.brighter (0.15f), bar.getX(), bar.getY(), col.darker (0.12f), bar.getX(), bar.getBottom(), false));
        g.fillRect (bar);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawRect (bar, 0.9f);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawLine (bar.getX() + 1.0f, bar.getY() + 1.2f, bar.getRight() - 1.0f, bar.getY() + 1.2f, 0.8f);
        if (flash[key] > 0.3f)
        {
            g.setColour (Colour (0xffffb43a).withAlpha (0.45f * flash[key]));
            g.drawRect (bar.expanded (1.5f), 2.5f);
        }
        if (hints[key].isNotEmpty())
        {
            g.setColour (kNavy.withAlpha (0.55f));
            g.setFont (Font (11.0f, Font::bold));
            g.drawText (hints[key], bar.reduced (4.0f, 0.0f), Justification::centredRight, false);
        }
    }

    // poignée
    Rectangle<float> h (100.0f, jlimit (0.0f, kRefH - 28.0f, handleY - 14.0f), 28.0f, 28.0f);
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (h.translated (0.0f, 2.0f), 3.0f);
    g.setGradientFill (ColourGradient (Colour (0xfffde9b4), h.getX(), h.getY(), Colour (0xffe6c887), h.getX(), h.getBottom(), false));
    g.fillRoundedRectangle (h, 3.0f);
    g.setColour (kNavy.withAlpha (0.6f));
    g.drawRoundedRectangle (h, 3.0f, 1.0f);
}

// ============================================================ DragHandle

void DragHandle::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xffe1dccc));
    g.fillRoundedRectangle (r, 5.0f);

    float peaks[OmniChordProcessor::kWaveBins];
    const int n = proc != nullptr ? proc->getWavePeaks (peaks, OmniChordProcessor::kWaveBins) : 0;
    lastCount = n;

    if (n > 0)
    {
        float mx = 0.08f;
        for (int i = 0; i < n; ++i) mx = jmax (mx, peaks[i]);
        const auto wr = r.reduced (6.0f, 3.0f);
        const float cy = wr.getCentreY(), half = wr.getHeight() * 0.5f;
        const bool rec = proc->isRecording();
        // la forme d'onde grandit de gauche à droite pendant l'enregistrement
        const float barW = wr.getWidth() / (float) OmniChordProcessor::kWaveBins;
        const float step = rec ? barW : wr.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float h = jmax (0.8f, (peaks[i] / mx) * half);
            g.setColour (kNavy.withAlpha (0.8f));
            g.fillRect (Rectangle<float> (wr.getX() + (float) i * step, cy - h, jmax (1.0f, step * 0.8f), h * 2.0f));
        }
        if (rec)
        {
            g.setColour (Colour (0xffd23a3a));
            g.fillEllipse (r.getRight() - 11.0f, r.getY() + 4.0f, 6.0f, 6.0f);
        }
        g.setColour (kNavy.withAlpha (0.55f));
        g.setFont (Font (7.0f, Font::bold));
        g.drawText ("DRAG > FL STUDIO", r.reduced (6.0f, 1.0f).toNearestInt(), Justification::topLeft, false);
    }
    else
    {
        g.setColour (kNavy);
        g.setFont (Font (jmax (7.5f, r.getHeight() * 0.40f), Font::bold));
        g.drawText ("DRAG LAST TAKE > FL STUDIO", getLocalBounds(), Justification::centred);
    }

    g.setColour (Colours::black.withAlpha (0.12f));
    g.drawRoundedRectangle (r.translated (0.0f, 1.0f), 5.0f, 1.0f);
    g.setColour (kNavy.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

// ============================================================ CreditLink

void CreditLink::paint (Graphics& g)
{
    g.setColour (kNavy.withAlpha (over ? 0.85f : 0.42f));
    g.setFont (Font (9.0f, over ? Font::underlined : Font::plain));
    g.drawText (String (CharPointer_UTF8 ("\xc2\xa9 Cr\xc3\xa9\xc3\xa9 par Ytus")), getLocalBounds(), Justification::centred, false);
}

void CreditLink::mouseUp (const MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()))
        URL ("https://soundcloud.com/ytusprod").launchInDefaultBrowser();
}

void DragHandle::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 8 || ! getFiles) return;
    auto files = getFiles();
    StringArray existing;
    for (auto& f : files) if (File (f).existsAsFile()) existing.add (f);
    if (! existing.isEmpty())
        DragAndDropContainer::performExternalDragDropOfFiles (existing, false, this);
}

// ============================================================ Knob

void OmniChordEditor::Knob::init (Component& parent, AudioProcessorValueTreeState& apvts, const String& id,
                                  LookAndFeel& laf, const String& suffix)
{
    slider.setLookAndFeel (&laf);
    slider.setTextValueSuffix (suffix);
    slider.setPopupDisplayEnabled (true, true, &parent);
    parent.addAndMakeVisible (slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
}

// ============================================================ Editor

OmniChordEditor::OmniChordEditor (OmniChordProcessor& p)
    : AudioProcessorEditor (&p), proc (p), grid (p.uiKeys), plate (p.uiKeys)
{
    setLookAndFeel (&laf);
    auto& a = proc.apvts;

    kAttack.init  (*this, a, "chordAttack",  laf, " s");
    kRelease.init (*this, a, "chordRelease", laf, " s");
    kCutoff.init  (*this, a, "chordCutoff",  laf, " Hz");
    kDetune.init  (*this, a, "chordDetune",  laf, " ct");
    kReverb.init  (*this, a, "reverb",       laf);
    kDecay.init   (*this, a, "arpDecay",     laf, " s");
    kTone.init    (*this, a, "arpTone",      laf);
    kOctave.init  (*this, a, "arpOctave",    laf);
    kRange.init   (*this, a, "arpRange",     laf, " oct");
    for (auto* k : { &kAttack, &kRelease, &kDecay }) k->slider.setNumDecimalPlacesToDisplay (2);
    kCutoff.slider.setNumDecimalPlacesToDisplay (0);
    kDetune.slider.setNumDecimalPlacesToDisplay (1);

    // indications clavier sur les boutons d'accords
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 12; ++c)
            if (kChordKeys[r][c] != 0) grid.hints[r * 12 + c] = String::charToString (kChordKeys[r][c]);
    for (int k = 0; k < 12; ++k) plate.hints[k] = String::charToString (kTopChars[k]);

    // boutons à bascule liés aux paramètres
    memoryBtn.setClickingTogglesState (true);
    autoBtn.setClickingTogglesState (true);
    holdAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, "hold", memoryBtn);
    autoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, "autoArp", autoBtn);
    holdBtn.setClickingTogglesState (true);
    holdBtnAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, "hold", holdBtn);
    holdBtn.setGlyph ("HOLD");
    autoBtn.setGlyph ("AUTO ARP");
    recBtn.setGlyph ("REC STEMS");
    folderBtn.setGlyph ("FOLDER");

    // boutons + / -
    PadButton* minus[] = { &harpMinus, &chordMinus, &tempoMinus, &rhyMinus };
    PadButton* plus[]  = { &harpPlus,  &chordPlus,  &tempoPlus,  &rhyPlus };
    for (auto* b : minus) { b->setGlyph ("-"); b->setRepeatSpeed (400, 90); }
    for (auto* b : plus)  { b->setGlyph ("+"); b->setRepeatSpeed (400, 90); }
    harpMinus.onClick  = [this] { nudgeParam ("arpLevel", -0.05f); };
    harpPlus.onClick   = [this] { nudgeParam ("arpLevel",  0.05f); };
    chordMinus.onClick = [this] { nudgeParam ("chordLevel", -0.05f); };
    chordPlus.onClick  = [this] { nudgeParam ("chordLevel",  0.05f); };
    tempoMinus.onClick = [this] { nudgeParam ("rhythmTempo", -2.0f); };
    tempoPlus.onClick  = [this] { nudgeParam ("rhythmTempo",  2.0f); };
    rhyMinus.onClick   = [this] { nudgeParam ("rhythmLevel", -0.05f); };
    rhyPlus.onClick    = [this] { nudgeParam ("rhythmLevel",  0.05f); };

    harpReadout.get  = [this] { return String (roundToInt (getParam ("arpLevel") * 100.0f)) + "%"; };
    chordReadout.get = [this] { return String (roundToInt (getParam ("chordLevel") * 100.0f)) + "%"; };
    tempoReadout.get = [this] { return String (roundToInt (getParam ("rhythmTempo"))); };
    rhyReadout.get   = [this] { return String (roundToInt (getParam ("rhythmLevel") * 100.0f)) + "%"; };

    // rythmes : un appui sélectionne, un second appui arrête
    for (int i = 0; i < 6; ++i)
    {
        rhythmBtn[i].onClick = [this, i]
        {
            const int cur = (int) getParam ("rhythmStyle");
            setParam ("rhythmStyle", cur == i + 1 ? 0.0f : (float) (i + 1));
        };
        addAndMakeVisible (rhythmBtn[i]);
    }

    // arpège : cadence et motif
    if (auto* pc = dynamic_cast<AudioParameterChoice*> (a.getParameter ("arpRate")))    rateBox.addItemList (pc->choices, 1);
    if (auto* pc = dynamic_cast<AudioParameterChoice*> (a.getParameter ("arpPattern"))) patternBox.addItemList (pc->choices, 1);
    rateBox.setJustificationType (Justification::centred);
    patternBox.setJustificationType (Justification::centred);
    rateAtt    = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (a, "arpRate", rateBox);
    patternAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (a, "arpPattern", patternBox);

    recBtn.onClick = [this]
    {
        if (proc.isRecording()) proc.stopRecording(); else proc.startRecording();
        updateRecordUi();
    };
    folderBtn.onClick = [this]
    {
        auto f = proc.getOutputFolder();
        f.createDirectory();
        f.startAsProcess();
    };
    dragHandle.getFiles = [this] { return proc.getLastTake(); };
    dragHandle.proc = &proc;

    for (auto* c : std::initializer_list<Component*> { &grid, &plate, &dragHandle, &credit, &memoryBtn,
                                                       &harpMinus, &harpPlus, &chordMinus, &chordPlus,
                                                       &tempoMinus, &tempoPlus, &rhyMinus, &rhyPlus,
                                                       &harpReadout, &chordReadout, &tempoReadout, &rhyReadout,
                                                       &autoBtn, &recBtn, &folderBtn, &holdBtn, &rateBox, &patternBox })
        addAndMakeVisible (*c);

    // les enfants ne volent jamais le focus clavier : l'éditeur le garde pour jouer au clavier
    for (auto* c : getChildren()) { c->setWantsKeyboardFocus (false); c->setMouseClickGrabsKeyboardFocus (false); }
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);

    setResizeLimits (600, 300, 2400, 1200);
    getConstrainer()->setFixedAspectRatio (2.0);
    setSize (1200, 600);
    startTimerHz (60);
    MessageManager::callAsync ([safe = Component::SafePointer<OmniChordEditor> (this)]
                               { if (safe != nullptr) safe->grabFocusIfNeeded (false); });
}

OmniChordEditor::~OmniChordEditor()
{
    stopTimer();
    releaseAllKeys();
    setLookAndFeel (nullptr);
}

// ------------------------------------------------------------ paramètres

float OmniChordEditor::getParam (const char* id) const
{
    if (auto* v = proc.apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void OmniChordEditor::setParam (const char* id, float plainValue)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        const auto range = p->getNormalisableRange().getRange();
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (jlimit (range.getStart(), range.getEnd(), plainValue)));
        p->endChangeGesture();
    }
}

void OmniChordEditor::nudgeParam (const char* id, float delta) { setParam (id, getParam (id) + delta); }

void OmniChordEditor::togglePar (const char* id)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

// ------------------------------------------------------------ focus & clavier

void OmniChordEditor::grabFocusIfNeeded (bool force)
{
    if (! isShowing() || hasKeyboardFocus (true)) return;
    if (force || Process::isForegroundProcess()) grabKeyboardFocus();
}

void OmniChordEditor::mouseEnter (const MouseEvent&) { grabFocusIfNeeded (false); }
void OmniChordEditor::mouseDown (const MouseEvent&)  { grabFocusIfNeeded (true); }
void OmniChordEditor::focusLost (FocusChangeType)    { releaseAllKeys(); }

bool OmniChordEditor::isMappedKeyDown() const
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 12; ++c)
            if (chordKeyIsDown (r, c)) return true;
    for (int k = 0; k < 12; ++k)
        if (topKeyIsDown (k) || KeyPress::isKeyCurrentlyDown (kNumStrum[k])) return true;
    return KeyPress::isKeyCurrentlyDown (KeyPress::numberPad0) || KeyPress::isKeyCurrentlyDown (KeyPress::numberPadDivide);
}

bool OmniChordEditor::keyPressed (const KeyPress&) { return isMappedKeyDown(); }
bool OmniChordEditor::keyStateChanged (bool)       { return pollKeys(); }

bool OmniChordEditor::pollKeys()
{
#if JUCE_WINDOWS
    if (! win32Keys().windowIsForeground (*this)) { releaseAllKeys(); return false; }
#endif
    // ne détourne pas les raccourcis de l'hôte (Ctrl / Alt / Cmd)
    const auto mods = ModifierKeys::getCurrentModifiersRealtime();
    if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown()) { releaseAllKeys(); return false; }

    bool handled = false;

    for (int r = 0; r < 3; ++r)
        for (int col = 0; col < 12; ++col)
        {
            if (kChordKeys[r][col] == 0) continue;
            const int idx = r * 12 + col;
            const bool down = chordKeyIsDown (r, col);
            if (down != kbChord[idx])
            {
                kbChord[idx] = down;
                if (down) grid.keyDown (idx); else grid.keyUp (idx);
                handled = true;
            }
        }

    for (int k = 0; k < 12; ++k)
    {
        const bool down = KeyPress::isKeyCurrentlyDown (kNumStrum[k]);
        if (down != kbNum[k]) { kbNum[k] = down; if (down) plate.trigger (k); handled = true; }

        const bool top = topKeyIsDown (k);
        if (top != kbTop[k]) { kbTop[k] = top; if (top) plate.trigger (k); handled = true; }
        plate.setHeld (k, kbTop[k] || kbNum[k]);
    }

    const bool d0 = KeyPress::isKeyCurrentlyDown (KeyPress::numberPad0);
    if (d0 != kbNum[12]) { kbNum[12] = d0; if (d0) togglePar ("autoArp"); handled = true; }
    const bool dd = KeyPress::isKeyCurrentlyDown (KeyPress::numberPadDivide);
    if (dd != kbNum[13]) { kbNum[13] = dd; if (dd) togglePar ("hold"); handled = true; }
    return handled;
}

void OmniChordEditor::releaseAllKeys()
{
    for (int i = 0; i < 36; ++i) if (kbChord[i]) { kbChord[i] = false; grid.keyUp (i); }
    for (auto& b : kbNum) b = false;
    for (auto& b : kbTop) b = false;
    for (int k = 0; k < omni::kNumStrumKeys; ++k) plate.setHeld (k, false);
}

// ------------------------------------------------------------ minuterie

void OmniChordEditor::timerCallback()
{
    // Le clavier n'est lu que si le plugin a réellement le focus et que l'application est au premier plan.
    bool active = isShowing() && hasKeyboardFocus (true) && Process::isForegroundProcess();
#if JUCE_WINDOWS
    active = active && win32Keys().windowIsForeground (*this);
#endif
    if (active) pollKeys(); else releaseAllKeys();

    grid.setSounding (proc.uiChordCell.load());
    plate.flashMask (proc.uiStrumMask.exchange (0));

    harpReadout.refresh(); chordReadout.refresh(); tempoReadout.refresh(); rhyReadout.refresh();

    const int style = (int) getParam ("rhythmStyle");
    for (int i = 0; i < 6; ++i)
    {
        const bool on = (style == i + 1);
        if (rhythmBtn[i].getToggleState() != on) rhythmBtn[i].setToggleState (on, dontSendNotification);
    }

    if (++tick % 6 == 0) updateRecordUi();
    {
        const bool rec = proc.isRecording();
        if (rec || wasRec) if (tick % 3 == 0 || ! rec) dragHandle.repaint();
        wasRec = rec;
    }
}

void OmniChordEditor::updateRecordUi()
{
    const bool rec = proc.isRecording();
    recBtn.setGlyph (rec ? "STOP " + String (proc.getRecordedSeconds(), 1) + " s" : String ("REC STEMS"));
    if (recBtn.getToggleState() != rec) recBtn.setToggleState (rec, dontSendNotification);
}

// ------------------------------------------------------------ dessin

void OmniChordEditor::paint (Graphics& g)
{
    if (bodyImg.isValid()) g.drawImageAt (bodyImg, 0, 0);
    else g.fillAll (Colour (0xff1c1a17));
}

void OmniChordEditor::resized()
{
    if (getWidth() <= 0 || getHeight() <= 0) return;
    scale = (float) getWidth() / 1200.0f;

    auto place = [this] (Component& c, float x, float y, float w, float h)
    {
        c.setBounds ((Rectangle<float> (x, y, w, h) * scale).toNearestInt());
    };

    place (grid, 258.0f, 166.0f, ChordGrid::kRefW, ChordGrid::kRefH);
    place (plate, 781.0f, 90.0f, StrumPlate::kRefW, StrumPlate::kRefH);
    place (dragHandle, 520.0f, 404.0f, 220.0f, 24.0f);
    place (credit, 360.0f, 512.0f, 160.0f, 14.0f);

    place (memoryBtn, 212.0f, 100.0f, 26.0f, 32.0f);
    place (harpMinus, 54.0f, 156.0f, 20.0f, 22.0f);   place (harpReadout, 76.0f, 158.0f, 30.0f, 18.0f);   place (harpPlus, 108.0f, 156.0f, 20.0f, 22.0f);
    place (chordMinus, 136.0f, 156.0f, 20.0f, 22.0f); place (chordReadout, 158.0f, 158.0f, 30.0f, 18.0f); place (chordPlus, 190.0f, 156.0f, 20.0f, 22.0f);

    for (int i = 0; i < 6; ++i) place (rhythmBtn[i], 34.0f + (float) i * 34.5f, 240.0f, 26.0f, 26.0f);
    place (tempoMinus, 38.0f, 304.0f, 20.0f, 22.0f);  place (tempoReadout, 60.0f, 306.0f, 30.0f, 18.0f); place (tempoPlus, 92.0f, 304.0f, 20.0f, 22.0f);
    place (rhyMinus, 146.0f, 304.0f, 20.0f, 22.0f);   place (rhyReadout, 168.0f, 306.0f, 30.0f, 18.0f);  place (rhyPlus, 200.0f, 304.0f, 20.0f, 22.0f);

    Knob* row0[] = { &kAttack, &kRelease, &kCutoff, &kDetune, &kReverb };
    Knob* row1[] = { &kDecay, &kTone, &kOctave, &kRange };
    for (int i = 0; i < 5; ++i) place (row0[i]->slider, kKnobX[i] - 19.0f, kKnobCY[0] - 19.0f, 38.0f, 38.0f);
    for (int i = 0; i < 4; ++i) place (row1[i]->slider, kKnobX[i] - 19.0f, kKnobCY[1] - 19.0f, 38.0f, 38.0f);

    place (autoBtn, 262.0f, 352.0f, 72.0f, 22.0f);
    place (rateBox, 340.0f, 352.0f, 58.0f, 22.0f);
    place (patternBox, 404.0f, 352.0f, 84.0f, 22.0f);
    place (recBtn, 500.0f, 352.0f, 100.0f, 22.0f);
    place (folderBtn, 606.0f, 352.0f, 60.0f, 22.0f);
    place (holdBtn, 672.0f, 352.0f, 64.0f, 22.0f);

    bodyImg = Image (Image::ARGB, getWidth(), getHeight(), true);
    Graphics g (bodyImg);
    g.addTransform (AffineTransform::scale (scale));
    paintBody (g);
}

void OmniChordEditor::paintBody (Graphics& g)
{
    const auto body = makeBodyPath();

    // ---- fond : plan de travail sombre
    g.setGradientFill (ColourGradient (Colour (0xff2c2925), 0.0f, 0.0f, Colour (0xff12100e), 1200.0f, 600.0f, false));
    g.fillRect (0.0f, 0.0f, 1200.0f, 600.0f);
    {
        Random rnd (5);
        for (int i = 0; i < 110; ++i)
        {
            g.setColour (Colours::white.withAlpha (0.012f + rnd.nextFloat() * 0.02f));
            const float y = rnd.nextFloat() * 600.0f;
            g.drawLine (0.0f, y, 1200.0f, y + (rnd.nextFloat() - 0.5f) * 10.0f, 0.5f + rnd.nextFloat());
        }
    }

    // ---- ombre portée + flanc (épaisseur du boîtier)
    DropShadow (Colours::black.withAlpha (0.65f), 24, { 0, 14 }).drawForPath (g, body);
    Path side (body);
    side.applyTransform (AffineTransform::translation (0.0f, 11.0f));
    g.setColour (Colour (0xffb7b09d));
    g.fillPath (side);
    g.setColour (Colour (0xff8f8977));
    g.strokePath (side, PathStrokeType (1.2f));

    // ---- dessus : plastique crème mat
    g.setGradientFill (ColourGradient (Colour (0xfffaf6ea), 200.0f, 60.0f, Colour (0xffe0dac8), 1000.0f, 560.0f, false));
    g.fillPath (body);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), 420.0f, 130.0f, Colours::transparentWhite, 900.0f, 330.0f, true));
    g.fillPath (body);
    g.setColour (Colour (0xffb3ac98));
    g.strokePath (body, PathStrokeType (1.6f));
    g.setColour (Colours::white.withAlpha (0.65f));
    g.strokePath (body, PathStrokeType (1.2f), AffineTransform::translation (0.9f, 0.9f));

    // ---- panneaux en creux
    auto panel = [&g] (Rectangle<float> r, float cs, bool leftCurve)
    {
        Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), cs, cs, leftCurve, false, leftCurve, false);
        g.setColour (Colour (0xffeeeadc));
        g.fillPath (p);
        g.setColour (Colours::black.withAlpha (0.09f));
        g.strokePath (p, PathStrokeType (2.4f), AffineTransform::translation (1.4f, 1.4f));
        g.setColour (kNavy.withAlpha (0.85f));
        g.strokePath (p, PathStrokeType (1.3f));
    };
    panel (kPanelLeftTop, 70.0f, true);
    panel (kPanelRhythm, 26.0f, true);
    panel (kPanelSound, 60.0f, true);
    panel (kPanelStrum, 6.0f, false);

    // ---- haut-parleur
    {
        const auto sp = makeSpeakerPath();
        g.setColour (Colour (0xffe6e1d2));
        g.fillPath (sp);
        g.setColour (Colours::black.withAlpha (0.10f));
        g.strokePath (sp, PathStrokeType (2.4f), AffineTransform::translation (1.4f, 1.4f));
        g.setColour (kNavy.withAlpha (0.85f));
        g.strokePath (sp, PathStrokeType (1.3f));

        int row = 0;
        for (float yy = 104.0f; yy < 408.0f; yy += 8.6f, ++row)
            for (float xx = 944.0f + (row % 2 == 0 ? 0.0f : 4.3f); xx < 1172.0f; xx += 8.6f)
                if (sp.contains (xx, yy, 0.5f) && sp.contains (xx - 4.0f, yy, 0.5f) && sp.contains (xx + 4.0f, yy, 0.5f)
                    && sp.contains (xx, yy - 4.0f, 0.5f) && sp.contains (xx, yy + 4.0f, 0.5f))
                {
                    g.setColour (Colour (0xff5d5a56));
                    g.fillEllipse (xx - 2.1f, yy - 2.1f, 4.2f, 4.2f);
                    g.setColour (Colours::white.withAlpha (0.45f));
                    g.fillEllipse (xx - 0.2f, yy + 0.4f, 2.2f, 1.8f);
                    g.setColour (Colour (0xff2e2c2a));
                    g.fillEllipse (xx - 1.6f, yy - 1.6f, 3.2f, 3.2f);
                }
    }

    // ---- libellés
    auto label = [&g] (const String& t, float cx, float y, float w = 80.0f, float size = 8.0f)
    {
        g.setColour (kNavy);
        g.setFont (Font (size, Font::plain));
        g.drawFittedText (t, Rectangle<float> (cx - w * 0.5f, y, w, size * 2.6f).toNearestInt(), Justification::centredTop, 2);
    };
    label ("MEMORY", 225.0f, 136.0f, 50.0f);
    label ("HARP VOLUME", 91.0f, 183.0f, 80.0f);
    label ("CHORD VOLUME", 173.0f, 183.0f, 80.0f);
    static const char* rhythmNames[6] = { "ROCK", "WALTZ", "SLOW\nROCK", "LATIN", "FOX\nTROT", "SWING" };
    for (int i = 0; i < 6; ++i) label (rhythmNames[i], 47.0f + (float) i * 34.5f, 269.0f, 34.0f, 7.0f);
    label ("RHYTHM TEMPO", 75.0f, 330.0f, 80.0f);
    label ("RHYTHM VOLUME", 183.0f, 330.0f, 80.0f);

    g.setColour (kNavy);
    g.setFont (Font (7.5f, Font::bold));
    g.drawText ("CHORD SOUND", Rectangle<float> (48.0f, 371.0f, 195.0f, 10.0f), Justification::centred, false);
    g.drawText ("HARP SOUND", Rectangle<float> (48.0f, 428.0f, 195.0f, 10.0f), Justification::centred, false);
    static const char* knobNames0[5] = { "ATTACK", "RELEASE", "CUTOFF", "DETUNE", "REVERB" };
    static const char* knobNames1[4] = { "DECAY", "TONE", "OCTAVE", "RANGE" };
    for (int i = 0; i < 5; ++i) label (knobNames0[i], kKnobX[i], kKnobCY[0] + 17.0f, 38.0f, 6.6f);
    for (int i = 0; i < 4; ++i) label (knobNames1[i], kKnobX[i], kKnobCY[1] + 17.0f, 38.0f, 6.6f);

    // témoin d'alimentation
    {
        ColourGradient led (Colour (0xffff6a5a), 77.0f, 491.0f, Colour (0xff5a0a0a), 82.0f, 496.0f, true);
        g.setGradientFill (led);
        g.fillEllipse (73.0f, 489.0f, 9.0f, 9.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (73.0f, 489.0f, 9.0f, 9.0f, 0.8f);
        g.setColour (Colour (0xffff3b2b).withAlpha (0.10f));
        g.fillEllipse (67.0f, 483.0f, 21.0f, 21.0f);
        g.setColour (kNavy);
        g.setFont (Font (8.0f, Font::plain));
        g.drawText ("POWER", Rectangle<float> (87.0f, 488.0f, 60.0f, 11.0f), Justification::centredLeft, false);
    }

    // ---- logo
    {
        const auto logoArea = Rectangle<float> (262.0f, 384.0f, 258.0f, 54.0f);
        g.setFont (Font (41.0f, Font::bold | Font::italic));
        g.setColour (Colours::white.withAlpha (0.9f));
        g.drawText ("OMNICHORD", logoArea.translated (1.4f, 1.4f), Justification::centredLeft, false);
        g.setColour (kNavy);
        g.drawText ("OMNICHORD", logoArea, Justification::centredLeft, false);

        for (int i = 0; i < 5; ++i)
        {
            g.setColour (kNavy.withAlpha (0.75f - 0.12f * (float) i));
            const float y = 442.0f + (float) i * 3.2f;
            g.drawLine (300.0f + (float) i * 14.0f, y, 520.0f, y, 1.0f);
        }
        g.setColour (kNavy);
        g.setFont (Font (11.0f, Font::bold | Font::italic));
        g.drawText ("F  L", Rectangle<float> (262.0f, 440.0f, 36.0f, 14.0f), Justification::centredLeft, false);
    }

    // ---- usure réaliste : micro-rayures, jaunissement, poussière
    g.saveState();
    {
        Path clip (body);
        g.reduceClipRegion (clip);
        Random rnd (1234);

        // jaunissement du plastique vers les bords
        g.setColour (Colour (0xffd8c58c).withAlpha (0.045f));
        for (int i = 0; i < 6; ++i)
            g.strokePath (body, PathStrokeType (6.0f + (float) i * 7.0f));

        // rayures fines
        for (int i = 0; i < 170; ++i)
        {
            const float x = rnd.nextFloat() * 1200.0f, y = 46.0f + rnd.nextFloat() * 520.0f;
            const float len = 3.0f + rnd.nextFloat() * 20.0f;
            const float ang = (rnd.nextFloat() - 0.5f) * 1.1f + (rnd.nextBool() ? 0.0f : 1.5708f);
            g.setColour (rnd.nextBool() ? Colours::white.withAlpha (0.10f + rnd.nextFloat() * 0.18f)
                                        : Colour (0xff6e6046).withAlpha (0.05f + rnd.nextFloat() * 0.09f));
            g.drawLine (x, y, x + std::cos (ang) * len, y + std::sin (ang) * len, 0.35f + rnd.nextFloat() * 0.5f);
        }

        // quelques éraflures plus marquées sur les bords
        for (int i = 0; i < 18; ++i)
        {
            const float x = rnd.nextFloat() * 1200.0f;
            const float y = rnd.nextBool() ? 60.0f + rnd.nextFloat() * 25.0f : 500.0f + rnd.nextFloat() * 50.0f;
            g.setColour (Colour (0xff7a6c52).withAlpha (0.10f + rnd.nextFloat() * 0.10f));
            g.drawLine (x, y, x + 8.0f + rnd.nextFloat() * 18.0f, y + (rnd.nextFloat() - 0.5f) * 4.0f, 0.7f);
        }

        // poussière / marques de doigts
        for (int i = 0; i < 520; ++i)
        {
            g.setColour (Colour (0xff6a5d46).withAlpha (0.03f + rnd.nextFloat() * 0.06f));
            const float s = 0.4f + rnd.nextFloat() * 0.9f;
            g.fillEllipse (rnd.nextFloat() * 1200.0f, 46.0f + rnd.nextFloat() * 520.0f, s, s);
        }
        for (int i = 0; i < 7; ++i)
        {
            const float x = 280.0f + rnd.nextFloat() * 480.0f, y = 180.0f + rnd.nextFloat() * 170.0f;
            g.setGradientFill (ColourGradient (Colour (0xff8a7a58).withAlpha (0.05f), x, y, Colours::transparentBlack, x + 22.0f, y, true));
            g.fillEllipse (x - 22.0f, y - 22.0f, 44.0f, 44.0f);
        }

        // léger reflet satiné
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), 0.0f, 46.0f, Colours::transparentWhite, 0.0f, 300.0f, false));
        g.fillPath (body);
    }
    g.restoreState();
}
