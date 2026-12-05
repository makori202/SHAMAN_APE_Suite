// PsyRoll - rolling bass generator for psytrance, progressive psy and Goa.
// SHAMAN APE. Core DSP: no JUCE dependency, so it can be unit-tested anywhere.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace psyroll {

constexpr double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------- styles
enum class Style : int {
    FullOn = 0,   // K B B B   - classic full-on, locked to root
    FullOnJump,   // K B B B   - full-on with octave jumps
    ProgKxBB,     // K _ B B   - progressive
    ProgKBxB,     // K B _ B   - progressive
    Offbeat,      // K _ B _   - offbeat / progressive trance (8th grid)
    Triplet,      // K b b     - triplet grid
    Goa,          // "Goa Roll": 16ths, legato, glides, root/octave/5th, may touch the kick
    GoaOctave,    // legato 16ths jumping between root and octave
    GoaSync,      // syncopated Goa groove with rests and tied (long) notes
    GoaMelodic,   // more melodic hooks and walk-ups, glides
    GoaSquelch,   // Goa Roll pattern with a resonant, squelchy filter sound
    Count
};

enum class ScaleType : int { Minor = 0, Phrygian, HarmonicMinor, Dorian, Count };

inline const std::array<int, 7>& scaleIntervals (ScaleType s)
{
    static const std::array<int, 7> minor { 0, 2, 3, 5, 7, 8, 10 };
    static const std::array<int, 7> phryg { 0, 1, 3, 5, 7, 8, 10 };
    static const std::array<int, 7> harm  { 0, 2, 3, 5, 7, 8, 11 };
    static const std::array<int, 7> dor   { 0, 2, 3, 5, 7, 9, 10 };
    switch (s)
    {
        case ScaleType::Phrygian:      return phryg;
        case ScaleType::HarmonicMinor: return harm;
        case ScaleType::Dorian:        return dor;
        default:                       return minor;
    }
}

// Scale degree (0 = root, 7 = octave, negative allowed) -> semitones.
inline int degreeToSemis (ScaleType s, int degree)
{
    int oct = degree >= 0 ? degree / 7 : -((-degree + 6) / 7);
    int d = degree - oct * 7;
    return oct * 12 + scaleIntervals (s)[(size_t) d];
}

inline int stepsPerBeat (Style s)
{
    switch (s)
    {
        case Style::Offbeat: return 2;
        case Style::Triplet: return 3;
        default:             return 4;
    }
}

// ---------------------------------------------------------------- pattern
struct Step
{
    bool  on       = false;
    int   degree   = 0;     // scale degree
    int   octave   = 0;     // extra octaves
    float velocity = 1.0f;  // 0..1
    float length   = 1.0f;  // fraction of a step (multiplied by global Length)
    bool  glide    = false; // slide into this note
};

struct PatternParams
{
    Style    style        = Style::FullOn;
    float    variation    = 0.0f;  // 0..1
    float    firstNoteVel = 0.8f;  // velocity of the first bass note after the kick
    uint32_t seed         = 1;
};

struct BarPattern
{
    int subdiv = 4;
    std::vector<Step> steps;   // subdiv * 4 steps (4/4)
};

inline uint32_t hash3 (uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t h = a * 0x9E3779B1u;
    h ^= (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du;
    h ^= h >> 12; h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

inline float rnd01 (uint32_t seed, uint32_t bar, uint32_t idx)
{
    return (float) (hash3 (seed, bar, idx) >> 8) * (1.0f / 16777216.0f);
}

// The pattern repeats every 4 bars; bar 4 of the cycle is the "fill" bar.
// Same seed + same bar => same notes every time you press play.
inline BarPattern generateBar (const PatternParams& p, int64_t barIndex)
{
    BarPattern bp;
    bp.subdiv = stepsPerBeat (p.style);
    const int n = bp.subdiv * 4;
    bp.steps.assign ((size_t) n, Step {});

    const uint32_t bar = (uint32_t) (((barIndex % 4) + 4) % 4);
    const bool fillBar = (bar == 3);
    const float v = std::clamp (p.variation, 0.0f, 1.0f);
    const float firstVel = std::clamp (p.firstNoteVel, 0.0f, 1.0f);
    auto R = [&] (int i) { return rnd01 (p.seed, bar, (uint32_t) i); };

    // Goa variants repeat one bar 3 times and vary only in the fill bar (like Goa Roll).
    auto RM = [&] (int i) { return rnd01 (p.seed, fillBar ? 3u : 0u, (uint32_t) (5000 + i)); };
    auto setOn = [&] (int i, float vel) { bp.steps[(size_t) i].on = true; bp.steps[(size_t) i].velocity = vel; };

    switch (p.style)
    {
        case Style::FullOn:
        case Style::FullOnJump:
        {
            for (int beat = 0; beat < 4; ++beat)
            {
                setOn (beat * 4 + 1, firstVel);
                setOn (beat * 4 + 2, 1.0f);
                setOn (beat * 4 + 3, 1.0f);
            }
            if (p.style == Style::FullOn)
            {
                // Mostly locked to the root; variation adds rare octave notes in the fill bar.
                if (fillBar)
                    for (int i = 12; i < 16; ++i)
                        if (bp.steps[(size_t) i].on && R (i) < v * 0.6f)
                            bp.steps[(size_t) i].octave = 1;
            }
            else
            {
                // Base jump figure: last 16th of every beat up an octave.
                for (int beat = 0; beat < 4; ++beat)
                    bp.steps[(size_t) (beat * 4 + 3)].octave = 1;
                // Variation moves/adds jumps.
                for (int i = 0; i < n; ++i)
                {
                    auto& s = bp.steps[(size_t) i];
                    if (! s.on) continue;
                    if (R (i) < v * 0.35f) s.octave = 1 - s.octave;
                }
                if (fillBar && R (100) < v)
                {
                    // Fill: walk the last beat through 5th / b7 / octave
                    const int deg[3] = { 4, 6, 7 };
                    for (int k = 0; k < 3; ++k) { bp.steps[(size_t) (13 + k)].degree = deg[k]; bp.steps[(size_t) (13 + k)].octave = 0; }
                }
            }
            break;
        }
        case Style::ProgKxBB:
        case Style::ProgKBxB:
        {
            const int a = (p.style == Style::ProgKxBB) ? 2 : 1;
            for (int beat = 0; beat < 4; ++beat)
            {
                setOn (beat * 4 + a, firstVel);
                setOn (beat * 4 + 3, 1.0f);
            }
            if (fillBar && R (50) < v)
                bp.steps[15].octave = 1;
            break;
        }
        case Style::Offbeat:
        {
            for (int beat = 0; beat < 4; ++beat)
                setOn (beat * 2 + 1, 1.0f);
            if (fillBar && R (50) < v)
                bp.steps[7].octave = 1;
            break;
        }
        case Style::Triplet:
        {
            for (int beat = 0; beat < 4; ++beat)
            {
                setOn (beat * 3 + 1, firstVel);
                setOn (beat * 3 + 2, 1.0f);
            }
            if (fillBar && R (50) < v)
                bp.steps[11].octave = 1;
            break;
        }
        case Style::Goa:
        case Style::GoaSquelch:
        {
            // A 2-beat motif repeated; the fill bar gets its own motif.
            const uint32_t motifBar = fillBar ? 3u : 0u;
            auto M = [&] (int i) { return rnd01 (p.seed, motifBar, (uint32_t) (1000 + i)); };
            // Weighted toward root / octave / 5th; 3rd and b7 are rare colour notes.
            const int pool[10] = { 0, 0, 0, 0, 0, 7, 7, 4, 4, 2 };
            int prevDeg = 0;
            for (int i = 0; i < n; ++i)
            {
                const int m = i % 8;            // motif position
                const bool onKick = (i % 4) == 0;
                auto& s = bp.steps[(size_t) i];
                if (onKick)
                {
                    // Goa lines may overlap the kick; only with variation, and softly.
                    if (M (m + 40) < v * 0.3f) { s.on = true; s.velocity = 0.6f; s.degree = 0; s.length = 1.0f; prevDeg = 0; }
                    continue;   // notes touching the kick stay on the root
                }
                else
                {
                    s.on = true;
                    s.velocity = ((i % 4) == 1) ? firstVel : (M (m + 60) < 0.35f ? 1.0f : 0.85f);
                }
                int deg = 0;
                if (M (m) < 0.25f + v * 0.6f)
                    deg = pool[(int) (M (m + 20) * 10.0f) % 10];
                s.degree = deg;
                s.glide = (deg != prevDeg) && (M (m + 80) < 0.3f + v * 0.5f);
                s.length = 1.0f;
                prevDeg = deg;
            }
            break;
        }
        case Style::GoaOctave:
        {
            for (int i = 0; i < n; ++i)
            {
                if (i % 4 == 0) continue;
                auto& s = bp.steps[(size_t) i];
                s.on = true;
                s.velocity = (i % 4 == 1) ? firstVel : 1.0f;
                s.degree = (i % 2 == 0) ? 7 : 0;           // root on odd 16ths, octave on even
                if (RM (i) < v * 0.3f) s.degree = 7 - s.degree;
                s.glide = RM (i + 200) < 0.1f + 0.25f * v;
            }
            if (fillBar && R (100) < v)                       // fill: last beat rises through the 5th
            {
                bp.steps[13].degree = 4; bp.steps[14].degree = 7; bp.steps[15].degree = 9;
            }
            break;
        }
        case Style::GoaSync:
        {
            // x = note, - = tie (previous note keeps sounding), . = rest. Index 0,4,8,12 = kick.
            static const char* templates[3] = {
                ".x-x.xx-.x-x.xxx",
                ".xx--x.x.xx--xxx",
                ".x.xx-.x.x.xxx-x" };
            const int t = (int) (rnd01 (p.seed, 0u, 999u) * 3.0f) % 3;
            const char* pat = templates[t];
            int last = -1;
            for (int i = 0; i < 16; ++i)
            {
                const char c = pat[i];
                if (c == 'x')
                {
                    auto& s = bp.steps[(size_t) i];
                    s.on = true;
                    s.velocity = (i % 4 == 0) ? 0.6f : ((i % 4 == 1) ? firstVel : 1.0f);
                    s.degree = 0;
                    if (i % 4 != 0 && RM (i) < 0.15f + 0.5f * v) s.degree = (RM (i + 300) < 0.6f) ? 7 : 4;
                    s.glide = RM (i + 200) < 0.2f + 0.4f * v;
                    last = i;
                }
                else if (c == '-' && last >= 0)
                    bp.steps[(size_t) last].length += 1.0f;
            }
            if (fillBar && R (100) < v)
                for (int i = 12; i < 16; ++i)
                    if (bp.steps[(size_t) i].on && i % 4 != 0) bp.steps[(size_t) i].degree = (i == 15) ? 7 : 4;
            break;
        }
        case Style::GoaMelodic:
        {
            // 2-beat hooks built from root / 4th / 5th / octave / 3rd, chosen by seed.
            static const int hooks[4][8] = {
                { -1, 0, 0, 7,  -1, 0, 4, 7 },
                { -1, 0, 7, 4,  -1, 0, 3, 4 },
                { -1, 0, 0, 4,  -1, 7, 4, 2 },
                { -1, 0, 4, 0,  -1, 7, 0, 4 } };
            const int h = (int) (rnd01 (p.seed, 0u, 998u) * 4.0f) % 4;
            for (int i = 0; i < n; ++i)
            {
                const int deg = hooks[h][i % 8];
                if (deg < 0) continue;                     // kick position
                auto& s = bp.steps[(size_t) i];
                s.on = true;
                s.velocity = (i % 4 == 1) ? firstVel : (RM (i + 400) < 0.3f ? 1.0f : 0.88f);
                s.degree = deg;
                if (deg != 0 && RM (i) < v * 0.25f) s.degree = 0;      // variation thins the hook
                s.glide = RM (i + 200) < 0.2f + 0.3f * v;
            }
            if (fillBar && R (100) < v * 1.2f)               // walk-up into the next phrase
            {
                const int walk[3] = { 2, 4, 7 };
                for (int k = 0; k < 3; ++k) { bp.steps[(size_t) (13 + k)].degree = walk[k]; bp.steps[(size_t) (13 + k)].glide = true; }
            }
            break;
        }
        default: break;
    }
    return bp;
}

// ---------------------------------------------------------------- synth
struct SynthParams
{
    int   wave          = 0;      // 0 saw, 1 square
    float subLevel      = 0.0f;   // 0..1 sine one octave below
    float cutoffHz      = 120.0f; // filter base cutoff
    float resonance     = 0.1f;   // 0..1
    float envOctaves    = 6.0f;   // filter env depth in octaves
    float filterDecayMs = 60.0f;
    float attackMs      = 0.5f;
    float ampDecayMs    = 400.0f;
    float length        = 0.85f;  // gate length as fraction of a step (>1 = legato into the next note)
    float releaseMs     = 5.0f;   // fade-out after the gate closes
    float accent        = 0.6f;   // how much velocity matters (0..1)
    float glideMs       = 0.0f;   // portamento time when a step asks for glide
    float drive         = 0.2f;   // 0..1 saturation
    float gainDb        = -6.0f;
    bool  retrigger     = true;   // reset oscillator phase on each note
    float keyTrack      = 0.5f;   // 0..1: higher notes open the filter (keeps octave notes as bright as the root)
    float analog        = 0.0f;   // 0..1: tiny per-note pitch / cutoff differences, like an analog synth
};

inline float polyBlep (double t, double dt)
{
    if (t < dt)        { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt)  { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

// Topology-preserving-transform state variable filter (lowpass output).
struct Svf
{
    double ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    inline double processLP (double x, double g, double k)
    {
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return v2;
    }
    inline double processHP (double x, double g, double k)
    {
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return x - k * v1 - v2;
    }
};

class Voice
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lowCutG = std::tan (kPi * 18.0 / sr);   // 18 Hz, 12 dB/oct: removes DC / rumble under the sub
        reset();
    }
    void reset()
    {
        phase = subPhase = 0; amp = 0; fenv = 0; stage = Stage::Off; gate = 0; fenvRising = false;
        f1.reset(); f2.reset(); lowCut.reset(); freq = target = 55.0; cutSmooth = -1.0;
        keyRatio = 1.0; noteCutMul = 1.0;
    }

    // rootHz: the pattern's root (for key tracking). driftCents / cutMul: analog drift for this note.
    void noteOn (double hz, float vel, int64_t gateSamples, bool glide, const SynthParams& p,
                 double rootHz = 0.0, double driftCents = 0.0, double cutMul = 1.0)
    {
        hz *= std::exp2 (driftCents / 1200.0);
        keyRatio = rootHz > 0.0 ? std::pow (hz / rootHz, (double) std::clamp (p.keyTrack, 0.0f, 1.0f)) : 1.0;
        noteCutMul = cutMul;
        const bool wasSounding = stage != Stage::Off;
        target = hz;
        if (! (glide && wasSounding && p.glideMs > 0.0f)) freq = hz;
        // Reset phase only when the previous note has died out; resetting a sounding
        // oscillator would click (relevant for long, legato Goa notes).
        if (p.retrigger && amp < 0.01) { phase = 0.0; subPhase = 0.0; }
        velTarget = 1.0f - std::clamp (p.accent, 0.0f, 1.0f) * (1.0f - std::clamp (vel, 0.0f, 1.0f));
        if (! wasSounding) { amp = 0.0; velGain = velTarget; fenv = 1.0; fenvRising = false; }  // fresh note: full pluck
        else fenvRising = true;   // legato: filter env rises over ~3 ms instead of jumping (a jump clicks)
        stage = Stage::Attack;
        gate = std::max<int64_t> (1, gateSamples);
    }

    void release() { if (stage != Stage::Off) stage = Stage::Release; }
    bool isActive() const { return stage != Stage::Off; }

    inline float render (const SynthParams& p)
    {
        if (stage == Stage::Off) return 0.0f;

        // glide
        if (freq != target)
        {
            const double tc = std::max (0.1, (double) p.glideMs) * 0.001 * sr;
            const double coef = std::exp (-1.0 / tc);
            freq = target + (freq - target) * coef;
            if (std::abs (freq - target) < 0.01) freq = target;
        }

        // amp envelope: attack -> exponential decay while gate is open -> fast release
        const double attackSamples = std::max (1.0, (double) p.attackMs * 0.001 * sr);
        switch (stage)
        {
            case Stage::Attack:
                amp += 1.0 / attackSamples;
                if (amp >= 1.0) { amp = 1.0; stage = Stage::Decay; }
                break;
            case Stage::Decay:
                amp *= std::exp (-1.0 / (std::max (1.0f, p.ampDecayMs) * 0.001 * sr));
                break;
            case Stage::Release:
                amp *= std::exp (-1.0 / (std::max (1.0f, p.releaseMs) * 0.001 * sr));
                if (amp < 1.0e-5) { stage = Stage::Off; amp = 0.0; return 0.0f; }
                break;
            default: break;
        }
        if (stage == Stage::Attack || stage == Stage::Decay)
            if (--gate <= 0) stage = Stage::Release;

        // velocity smoothing (~2 ms) - an instant level jump on a sounding note clicks
        velGain += (velTarget - velGain) * (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));

        // filter envelope: short rise, then exponential decay
        if (fenvRising)
        {
            fenv += (1.0 - fenv) * (1.0 - std::exp (-1.0 / (0.003 * sr)));
            if (fenv > 0.98) { fenv = 1.0; fenvRising = false; }
        }
        else
            fenv *= std::exp (-1.0 / (std::max (1.0f, p.filterDecayMs) * 0.001 * sr));

        // oscillators
        const double dt = freq / sr;
        float osc;
        if (p.wave == 1)
        {
            osc = phase < 0.5 ? 1.0f : -1.0f;
            osc += polyBlep (phase, dt);
            osc -= polyBlep (std::fmod (phase + 0.5, 1.0), dt);
        }
        else
        {
            osc = (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
        }
        const float sub = (float) std::sin (2.0 * kPi * subPhase);
        phase += dt;          if (phase >= 1.0) phase -= 1.0;
        subPhase += dt * 0.5; if (subPhase >= 1.0) subPhase -= 1.0;

        // filter: 24 dB lowpass (two SVF stages, resonance on the second)
        // cutoff smoothing (~15 ms) so automated filter sweeps don't zipper
        if (cutSmooth < 0.0) cutSmooth = p.cutoffHz;
        cutSmooth += ((double) p.cutoffHz - cutSmooth) * (1.0 - std::exp (-1.0 / (0.015 * sr)));
        const double envDepth = (double) p.envOctaves * fenv * (0.5 + 0.5 * velGain);
        double fc = cutSmooth * keyRatio * noteCutMul * std::exp2 (envDepth);
        fc = std::clamp (fc, 20.0, 0.45 * sr);
        const double g = std::tan (kPi * fc / sr);
        const double k = 2.0 - 1.9 * std::clamp ((double) p.resonance, 0.0, 1.0);
        double y = f1.processLP ((double) osc, g, 1.41421356);
        y = f2.processLP (y, g, k);

        double out = y + (double) p.subLevel * sub;
        out *= amp * velGain;
        out = lowCut.processHP (out, lowCutG, 1.41421356);   // before drive, so the output stays within +-1

        if (p.drive > 0.001f)
        {
            const double d = 1.0 + 9.0 * (double) p.drive;
            out = std::tanh (d * out) / std::tanh (d);
        }
        return (float) out;
    }

private:
    enum class Stage { Off, Attack, Decay, Release };

    double sr = 44100.0;
    double phase = 0, subPhase = 0, freq = 55, target = 55;
    double amp = 0, fenv = 0;
    float velGain = 1.0f, velTarget = 1.0f;
    bool fenvRising = false;
    double lowCutG = 0.0, cutSmooth = -1.0, keyRatio = 1.0, noteCutMul = 1.0;
    Svf lowCut;
    int64_t gate = 0;
    Stage stage = Stage::Off;
    Svf f1, f2;
};

// ---------------------------------------------------------------- engine
inline double midiToHz (double note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }

class Engine
{
public:
    void prepare (double sampleRate) { sr = sampleRate; voice.prepare (sampleRate); resetTransport(); }

    PatternParams pattern;
    SynthParams synth;
    ScaleType scale = ScaleType::Minor;
    int rootMidi = 28;   // E (41.2 Hz) by default
    int octaveShift = 0;

    void resetTransport() { lastTriggeredPpq = -1.0e18; lastEndPpq = -1.0e18; }
    void release() { voice.release(); }

    // Renders n samples (mono). If 'running' is false, no new notes start; tails finish.
    void render (float* out, int n, double ppqStart, double bpm, bool running)
    {
        if (bpm <= 0.0) bpm = 120.0;
        const double samplesPerPpq = sr * 60.0 / bpm;
        const double ppqEnd = ppqStart + n / samplesPerPpq;

        if (ppqStart < lastEndPpq - 1.0e-3) lastTriggeredPpq = -1.0e18;   // loop / jump back
        lastEndPpq = ppqEnd;

        // collect step events inside this block
        struct Ev { int offset; Step step; };
        Ev evs[64];
        int numEv = 0;
        int subdiv = stepsPerBeat (pattern.style);
        if (running)
        {
            int64_t k = (int64_t) std::ceil (ppqStart * subdiv - 1.0e-6);
            for (;; ++k)
            {
                const double sp = (double) k / subdiv;
                if (sp >= ppqEnd - 1.0e-9 || numEv >= 64) break;
                if (sp <= lastTriggeredPpq + 1.0e-7) continue;
                const int64_t bar = (int64_t) std::floor (sp / 4.0 + 1.0e-9);
                int idx = (int) (k - bar * 4 * subdiv);
                idx = std::clamp (idx, 0, 4 * subdiv - 1);
                if (bar != cachedBar || pattern.style != cachedStyle || ! sameParams())
                {
                    cachedPattern = generateBar (pattern, bar);
                    cachedBar = bar; cachedStyle = pattern.style; cachedParams = pattern;
                }
                const Step& s = cachedPattern.steps[(size_t) idx];
                lastTriggeredPpq = sp;
                if (! s.on) continue;
                int off = (int) std::llround ((sp - ppqStart) * samplesPerPpq);
                evs[numEv++] = { std::clamp (off, 0, std::max (0, n - 1)), s };
            }
        }

        const double stepSamples = samplesPerPpq / subdiv;
        const float gainTarget = (float) std::pow (10.0, (double) synth.gainDb / 20.0);
        if (gainSmooth < 0.0f) gainSmooth = gainTarget;
        const float gainCoef = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));   // ~10 ms
        int e = 0;
        for (int i = 0; i < n; ++i)
        {
            while (e < numEv && evs[e].offset == i)
            {
                const Step& s = evs[e].step;
                const double note = rootMidi + 12 * octaveShift + degreeToSemis (scale, s.degree) + 12 * s.octave;
                const int64_t gate = (int64_t) (std::clamp (synth.length, 0.05f, 2.0f) * s.length * stepSamples);
                const double rootHz = midiToHz (rootMidi + 12 * octaveShift);
                const float a = std::clamp (synth.analog, 0.0f, 1.0f);
                const uint32_t nid = (uint32_t) ++noteCounter;
                const double cents = a * 4.0 * (rnd01 (0xA11Au, nid, 1u) * 2.0 - 1.0);          // up to +-4 cents
                const double cutMul = std::exp2 (a * 0.12 * (rnd01 (0xA11Au, nid, 2u) * 2.0 - 1.0)); // up to +-0.12 oct
                voice.noteOn (midiToHz (note), s.velocity, gate, s.glide, synth, rootHz, cents, cutMul);
                ++e;
            }
            gainSmooth += (gainTarget - gainSmooth) * gainCoef;
            out[i] = voice.render (synth) * gainSmooth;
        }
        if (! running) voice.release();
    }

    const Voice& getVoice() const { return voice; }

private:
    bool sameParams() const
    {
        return cachedParams.variation == pattern.variation && cachedParams.firstNoteVel == pattern.firstNoteVel
            && cachedParams.seed == pattern.seed;
    }

    double sr = 44100.0;
    Voice voice;
    float gainSmooth = -1.0f;
    uint64_t noteCounter = 0;
    double lastTriggeredPpq = -1.0e18, lastEndPpq = -1.0e18;
    int64_t cachedBar = std::numeric_limits<int64_t>::min();
    Style cachedStyle = Style::Count;
    PatternParams cachedParams;
    BarPattern cachedPattern;
};

// Suggested starting sound per style (from the research notes in the guide).
inline SynthParams presetFor (Style s)
{
    SynthParams p;
    switch (s)
    {
        case Style::FullOn:
        case Style::FullOnJump:
            p.cutoffHz = 110; p.envOctaves = 6.5f; p.filterDecayMs = 45; p.ampDecayMs = 400;
            p.length = 0.8f; p.releaseMs = 4; p.subLevel = 0.0f; p.drive = 0.25f; p.glideMs = 0; break;
        case Style::ProgKxBB:
        case Style::ProgKBxB:
        case Style::Offbeat:
            p.cutoffHz = 140; p.envOctaves = 5.0f; p.filterDecayMs = 70; p.ampDecayMs = 500;
            p.length = 0.9f; p.subLevel = 0.35f; p.drive = 0.2f; p.glideMs = 0; break;
        case Style::Triplet:
            p.cutoffHz = 120; p.envOctaves = 5.5f; p.filterDecayMs = 55; p.ampDecayMs = 450;
            p.length = 0.85f; p.subLevel = 0.2f; p.drive = 0.25f; break;
        case Style::Goa:
            // v0.2: darker and smoother (v0.1 was reported harsh and choppy)
            p.cutoffHz = 100; p.envOctaves = 3.8f; p.filterDecayMs = 110; p.ampDecayMs = 900;
            p.attackMs = 4.0f; p.length = 1.6f; p.releaseMs = 60; p.subLevel = 0.25f; p.drive = 0.12f;
            p.resonance = 0.05f; p.glideMs = 35; p.analog = 0.3f; break;
        case Style::GoaOctave:
            p.cutoffHz = 100; p.envOctaves = 3.6f; p.filterDecayMs = 100; p.ampDecayMs = 900;
            p.attackMs = 4.0f; p.length = 1.5f; p.releaseMs = 50; p.subLevel = 0.2f; p.drive = 0.12f;
            p.resonance = 0.05f; p.glideMs = 25; p.analog = 0.3f; break;
        case Style::GoaSync:
            p.cutoffHz = 105; p.envOctaves = 3.8f; p.filterDecayMs = 130; p.ampDecayMs = 1000;
            p.attackMs = 4.0f; p.length = 0.95f; p.releaseMs = 60; p.subLevel = 0.25f; p.drive = 0.12f;
            p.resonance = 0.05f; p.glideMs = 40; p.analog = 0.3f; break;
        case Style::GoaMelodic:
            p.cutoffHz = 105; p.envOctaves = 3.8f; p.filterDecayMs = 120; p.ampDecayMs = 900;
            p.attackMs = 4.0f; p.length = 1.6f; p.releaseMs = 60; p.subLevel = 0.2f; p.drive = 0.12f;
            p.resonance = 0.05f; p.glideMs = 45; p.analog = 0.35f; break;
        case Style::GoaSquelch:
            p.cutoffHz = 90; p.envOctaves = 3.4f; p.filterDecayMs = 170; p.ampDecayMs = 900;
            p.attackMs = 4.0f; p.length = 1.6f; p.releaseMs = 60; p.subLevel = 0.25f; p.drive = 0.1f;
            p.resonance = 0.5f; p.glideMs = 35; p.analog = 0.3f; break;
        default: break;
    }
    return p;
}

} // namespace psyroll
