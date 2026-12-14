#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Moteur sonore d'OmniChord FL : voix d'accords (pad) et voix d'arpège (pincé).
namespace omni
{
constexpr double kPi    = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// Zones MIDI (canal 1) :
//   36-47 accords majeurs, 48-59 mineurs, 60-71 septièmes (racine = note % 12, C = 0)
//   72-83 touches de la "strumplate" (12 touches)
constexpr int kChordFoldLow = 24;   // 24-35 : accords majeurs aussi (octave en dessous)
constexpr int kChordLow     = 36;
constexpr int kChordHigh    = 71;
constexpr int kStrumLow     = 72;
constexpr int kStrumHigh    = 95;   // 72-95 : strumplate, repliée sur 12 touches
constexpr int kNumStrumKeys = 12;

// Colonnes de l'Omnichord : cycle des quintes.
inline constexpr int kColumnRoots[12] = { 3, 10, 5, 0, 7, 2, 9, 4, 11, 6, 1, 8 }; // Eb Bb F C G D A E B F# Db Ab
inline constexpr const char* kRootNames[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
inline constexpr const char* kQualitySuffix[3] = { "", "m", "7" };

inline std::vector<int> intervalsFor (int quality)
{
    switch (quality)
    {
        case 1:  return { 0, 3, 7 };
        case 2:  return { 0, 4, 7, 10 };
        default: return { 0, 4, 7 };
    }
}

inline float polyBlep (double t, double dt)
{
    if (t < dt)       { t /= dt;               return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt;    return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

inline double midiToHz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

// Pad : deux dents de scie légèrement désaccordées + passe-bas 12 dB + enveloppe A/R.
struct ChordVoice
{
    bool active = false, releasing = false;
    int note = -1;
    uint32_t age = 0;
    double ph1 = 0.0, ph2 = 0.37, inc1 = 0.0, inc2 = 0.0;
    float env = 0.0f, vel = 1.0f, lp1 = 0.0f, lp2 = 0.0f, gL = 0.7f, gR = 0.7f;

    void start (int midiNote, float velocity, double sr, float detuneCents, float pan, uint32_t a)
    {
        note = midiNote; vel = velocity; age = a;
        active = true; releasing = false; env = 0.0f; lp1 = lp2 = 0.0f;
        const double f = midiToHz (midiNote);
        const double d = std::pow (2.0, detuneCents / 1200.0);
        inc1 = f / d / sr;
        inc2 = f * d / sr;
        ph1 = 0.0; ph2 = 0.37;
        const double ang = (pan + 1.0) * kPi * 0.25;
        gL = (float) std::cos (ang);
        gR = (float) std::sin (ang);
    }

    void release() { if (active) releasing = true; }

    static float saw (double ph, double inc) { return (float) (2.0 * ph - 1.0) - polyBlep (ph, inc); }

    void render (float atkInc, float relCoef, float g, float& outL, float& outR)
    {
        if (! active) return;
        if (releasing)
        {
            env *= relCoef;
            if (env < 1.0e-4f) { active = false; return; }
        }
        else env = std::min (1.0f, env + atkInc);

        const float s = 0.5f * (saw (ph1, inc1) + saw (ph2, inc2));
        ph1 += inc1; if (ph1 >= 1.0) ph1 -= 1.0;
        ph2 += inc2; if (ph2 >= 1.0) ph2 -= 1.0;

        lp1 += g * (s - lp1);
        lp2 += g * (lp1 - lp2);
        const float y = lp2 * env * vel;
        outL += y * gL;
        outR += y * gR;
    }
};

// Arpège : son pincé de type harpe (sinus + harmoniques qui s'éteignent plus vite).
struct ArpVoice
{
    bool active = false;
    int note = -1;
    uint32_t age = 0;
    double ph = 0.0, inc = 0.0;
    float env = 1.0f, atk = 0.0f, vel = 1.0f, gL = 0.7f, gR = 0.7f;

    void start (int midiNote, float velocity, double sr, uint32_t a)
    {
        note = midiNote; vel = velocity; age = a;
        active = true; env = 1.0f; atk = 0.0f; ph = 0.0;
        inc = midiToHz (midiNote) / sr;
        const double pan = std::clamp ((midiNote - 66) / 40.0, -0.6, 0.6);
        const double ang = (pan + 1.0) * kPi * 0.25;
        gL = (float) std::cos (ang);
        gR = (float) std::sin (ang);
    }

    void render (float decCoef, float atkInc, float tone, float& outL, float& outR)
    {
        if (! active) return;
        env *= decCoef;
        if (env < 1.0e-4f) { active = false; return; }
        atk = std::min (1.0f, atk + atkInc);

        const double p = kTwoPi * ph;
        float s = (float) std::sin (p)
                + tone * 0.60f * env * (float) std::sin (2.0 * p)
                + tone * 0.35f * env * env * (float) std::sin (3.0 * p);
        ph += inc; if (ph >= 1.0) ph -= 1.0;

        const float y = s * env * atk * vel * 0.5f;
        outL += y * gL;
        outR += y * gR;
    }
};

// ---------------------------------------------------------------- Boîte à rythmes
struct RhythmPattern
{
    int steps;
    float stepsPerBeat;
    const char* row[5]; // 0 grosse caisse, 1 caisse claire, 2 charley, 3 charley ouvert, 4 clave
};

// 1 ROCK, 2 WALTZ, 3 SLOW ROCK, 4 LATIN, 5 FOX TROT, 6 SWING
inline const RhythmPattern& rhythmPattern (int style)
{
    static const RhythmPattern p[6] = {
        { 16, 4.0f, { "x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "..............x.", "................" } },
        { 12, 4.0f, { "x...........",     "....x...x...",     "x.x.x.x.x.x.",     "............",     "............" } },
        { 12, 3.0f, { "x.....x.....",     "...x.....x..",     "x..x..x..x..",     "............",     "............" } },
        { 16, 4.0f, { "x..x..x...x..x..", "................", "x.x.x.x.x.x.x.x.", "................", "x..x..x...x.x..." } },
        { 16, 4.0f, { "x.......x.......", "....x.......x...", "x...x...x...x...", "................", "..x...x...x...x." } },
        { 12, 3.0f, { "x.....x.....",     "...x.....x..",     "x.xx.xx.xx.x",     "............",     "............" } }
    };
    return p[std::clamp (style, 1, 6) - 1];
}

// Petite batterie synthétique (kick, caisse claire, charleys, clave).
struct Drums
{
    double sr = 44100.0;
    float kAmp = 0.0f, kPitch = 0.0f, sNoise = 0.0f, sTone = 0.0f, hAmp = 0.0f, hDecay = 0.99f, hLp = 0.0f, cAmp = 0.0f;
    double kPh = 0.0, sPh = 0.0, cPh = 0.0;
    float kPitchC = 0.99f, kAmpC = 0.99f, sNoiseC = 0.99f, sToneC = 0.99f, hClosedC = 0.99f, hOpenC = 0.99f, cAmpC = 0.99f;
    uint32_t seed = 22222u;

    float coef (double seconds) const { return (float) std::pow (0.001, 1.0 / (seconds * sr)); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        kPitchC = coef (0.035); kAmpC = coef (0.28);
        sNoiseC = coef (0.16);  sToneC = coef (0.09);
        hClosedC = coef (0.035); hOpenC = coef (0.22);
        cAmpC = coef (0.025);
        reset();
    }

    void reset() { kAmp = kPitch = sNoise = sTone = hAmp = hLp = cAmp = 0.0f; kPh = sPh = cPh = 0.0; }

    void trigger (int inst, float v)
    {
        switch (inst)
        {
            case 0: kAmp = v; kPitch = 1.0f; kPh = 0.0; break;
            case 1: sNoise = v; sTone = v; break;
            case 2: hAmp = 0.6f * v; hDecay = hClosedC; break;
            case 3: hAmp = 0.6f * v; hDecay = hOpenC; break;
            default: cAmp = v; cPh = 0.0; break;
        }
    }

    float noise()
    {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return (float) (seed & 0xffffu) / 32768.0f - 1.0f;
    }

    float render()
    {
        float out = 0.0f;
        const float n = noise();
        if (kAmp > 1.0e-4f)
        {
            kPh += (45.0 + 120.0 * (double) kPitch) / sr; if (kPh >= 1.0) kPh -= 1.0;
            out += (float) std::sin (kTwoPi * kPh) * kAmp;
            kAmp *= kAmpC; kPitch *= kPitchC;
        }
        if (sNoise > 1.0e-4f || sTone > 1.0e-4f)
        {
            sPh += 185.0 / sr; if (sPh >= 1.0) sPh -= 1.0;
            out += 0.55f * n * sNoise + 0.45f * (float) std::sin (kTwoPi * sPh) * sTone;
            sNoise *= sNoiseC; sTone *= sToneC;
        }
        if (hAmp > 1.0e-4f)
        {
            hLp += 0.35f * (n - hLp);
            out += (n - hLp) * hAmp;
            hAmp *= hDecay;
        }
        if (cAmp > 1.0e-4f)
        {
            cPh += 1750.0 / sr; if (cPh >= 1.0) cPh -= 1.0;
            out += 0.6f * (float) std::sin (kTwoPi * cPh) * cAmp;
            cAmp *= cAmpC;
        }
        return out;
    }
};
} // namespace omni
