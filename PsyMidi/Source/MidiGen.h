// PsyMIDI - pattern generator core (no JUCE: unit-testable offline).
// Rules of thumb used here come from common psytrance practice: kick on every beat, rolling bass = the three 16ths after the
// kick, first note after the kick slightly softer (bonedo.de psytrance workshop), full-on 140-148 BPM, dark 150+ (Wikipedia),
// progressive = 8th off-beat bass, uplifting = off-beat 8th bass + minor-key chords.
// (c) SHAMAN APE
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace pm {

constexpr int kPPQ = 480;

struct Note { int tick = 0, len = 120, pitch = 36, vel = 100; bool slide = false; int voice = 0; };   // voice 1 = polyphonic accompaniment (drone)
struct Pattern {
    int bars = 2;
    std::vector<Note> notes;
    int lengthTicks() const { return bars * 4 * kPPQ; }
};

enum Style { FullOn, Goa, Dark, ProgPsy, Uplifting, PsyTech, kNumStyles };
enum Role { Bass, Acid, Lead, Pluck, Arp, Chords, Pad, Atmos, FxZap, Drums, Guitar, Violin, Flute, Sitar, kNumRoles };
enum FxType { FxAuto, FxRiser, FxFall, FxSwell, FxImpact, FxStab, FxZapBurst, FxPing, FxSweep, kNumFxTypes };
inline const char* fxTypeName(int t) {
    static const char* n[kNumFxTypes] = { "Auto mix", "Riser", "Fall", "Swell", "Impact", "Stab", "Zap burst", "Ping echo", "Sweep in-out" };
    return n[std::max(0, std::min(kNumFxTypes - 1, t))];
}
struct Profile { int lo, hi, maxLeap; };   // playable range (MIDI) and the biggest step inside a phrase
inline Profile profileOf(int role) {
    switch (role) {
        case 10: return { 40, 76, 12 };   // guitar E2-E5
        case 11: return { 55, 96, 5 };    // violin G3-C7 (the comfortable part of the range)
        case 12: return { 60, 96, 4 };    // flute C4-C7
        case 13: return { 48, 84, 5 };    // sitar / oud
        default: return { 0, 127, 127 };
    }
}

struct Scale { const char* name; std::vector<int> iv; };
inline const std::vector<Scale>& scales() {
    static const std::vector<Scale> s = {
        { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } },
        { "Phrygian Dom", { 0, 1, 4, 5, 7, 8, 10 } },
        { "Double Harm", { 0, 1, 4, 5, 7, 8, 11 } },
        { "Hungarian Min", { 0, 2, 3, 6, 7, 8, 11 } },
        { "Harmonic Min", { 0, 2, 3, 5, 7, 8, 11 } },
        { "Natural Minor", { 0, 2, 3, 5, 7, 8, 10 } },
        { "Hirajoshi", { 0, 2, 3, 7, 8 } },
        { "Dorian #4", { 0, 2, 3, 6, 7, 9, 10 } },
        { "Locrian", { 0, 1, 3, 5, 6, 8, 10 } },
        { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "Melodic Min", { 0, 2, 3, 5, 7, 9, 11 } },
        { "Persian", { 0, 1, 4, 5, 6, 8, 11 } },
        { "Minor Penta", { 0, 3, 5, 7, 10 } },
    };
    return s;
}

struct StyleInfo { const char* name; int bpmLo, bpmHi, bpmDef; const char* tip; };
inline const StyleInfo& styleInfo(int s) {
    static const StyleInfo t[kNumStyles] = {
        { "FULL-ON", 140, 148, 145, "Full-On: 140-148 BPM. Crisp, energetic rolling bass (3 short 16ths after every kick), melodic hooks, Phrygian or Harmonic Minor." },
        { "GOA", 135, 145, 140, "Goa: 135-145 BPM. Bass with octave jumps and gallops, long arching melodies, exotic scales (Double Harmonic, Phrygian Dominant)." },
        { "DARK / FOREST", 148, 165, 150, "Dark / Forest: 150+ BPM. Heavy sparse bass, lots of b2 and tritone tension, eerie slow melodies, Phrygian or Locrian." },
        { "PROG PSY", 128, 136, 132, "Progressive: about 128-136 BPM. Off-beat 8th bass, smooth minor scales, minimal repeating motifs, long evolving pads." },
        { "UPLIFTING", 136, 142, 138, "Uplifting: about 136-142 BPM. Off-beat 8th bass, big minor chords (i-VI-III-VII), emotional long leads." },
        { "PSY-TECH", 145, 155, 148, "Psy-Tech / Hi-Tech: 145+ BPM. Tight, syncopated, glitchy: rests, 32nd bursts, chromatic stabs, short notes." },
    };
    return t[std::max(0, std::min(kNumStyles - 1, s))];
}
inline const char* roleName(int r) {
    static const char* n[kNumRoles] = { "BASS", "ACID", "LEAD", "PLUCK", "ARP", "CHORDS", "PAD", "ATMOS", "FX / ZAP", "DRUMS", "GUITAR", "VIOLIN", "FLUTE", "SITAR / OUD" };
    return n[std::max(0, std::min(kNumRoles - 1, r))];
}

struct GenParams {
    int style = FullOn, role = Bass, root = 5 /*F*/, scale = 0, bars = 2, grid = 0 /*0 1/16, 1 1/16T, 2 1/8, 3 1/32*/;
    int octave = 0;                 // -2..+2 octaves relative to the role's default register
    float density = 0.85f, variation = 0.35f, swing = 0.0f, humanize = 0.25f, length = 0.9f;
    // note control (0.5 = neutral, except slide)
    float range = 0.5f;             // how far the line may wander from the root (0 narrow, 1 two octaves)
    float tension = 0.5f;           // 0 = root and consonant notes, 1 = more b2 / tritone / colour notes
    float jumps = 0.5f;             // octave jumps
    float repeat = 0.5f;            // 0 = every bar differs, 1 = the motif repeats exactly
    float slide = 0.3f;             // glide/legato notes
    float dynamics = 0.5f;          // velocity spread
    int fxType = 0;                 // FxType, used by the FX part only
    int accent = 0;                 // 0 first note after the kick softer, 1 louder, 2 flat
    bool kickHole = true;           // leave the kick step free (bass-like roles)
    uint32_t seed = 1;
};

//==============================================================================
namespace detail {

struct Rng {
    std::mt19937 g;
    explicit Rng(uint32_t s) : g(s * 2654435761u + 12345u) {}
    float f() { return (float) (g() >> 8) * (1.0f / 16777216.0f); }
    bool chance(float p) { return f() < p; }
    int range(int lo, int hi) { return lo + (int) (f() * (float) (hi - lo + 1)) % (hi - lo + 1); }   // inclusive
    template <class T> const T& pick(const std::vector<T>& v) { return v[(size_t) (f() * (float) v.size()) % v.size()]; }
};

inline int floorDiv(int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }

struct Gen {
    GenParams p; Rng r; const Scale& sc; std::vector<Note> out;
    int n = 7, stepTicks = 120, spb = 4, beats = 8, baseMidi = 41;
    Gen(const GenParams& gp) : p(gp), r(gp.seed), sc(scales()[(size_t) std::max(0, std::min((int) scales().size() - 1, gp.scale))]) {
        n = (int) sc.iv.size();
        static const int st[4] = { 120, 80, 240, 60 };
        stepTicks = st[std::max(0, std::min(3, p.grid))];
        spb = kPPQ / stepTicks;
        p.bars = std::max(1, std::min(16, p.bars));
        beats = p.bars * 4;
        static const int regBase[kNumRoles] = { 36, 48, 72, 60, 60, 60, 60, 72, 84, 0, 48, 60, 72, 60 };   // all multiples of 12: the root note decides the pitch class
        baseMidi = regBase[p.role] + p.root + 12 * p.octave;
        while (baseMidi > 100) baseMidi -= 12;
        while (baseMidi < 24 && p.role != Drums) baseMidi += 12;
        if (p.role >= Guitar) { const auto pr = profileOf(p.role); while (baseMidi < pr.lo) baseMidi += 12; }
    }
    // range knob -> scale degree limits
    int melLo() const { return -(int) std::lround(p.range * 4.0f); }
    int melHi() const { return (int) std::lround((float) n * (0.5f + p.range * 1.7f)); }
    int acidLo() const { return -(int) std::lround(p.range * (float) n * 0.7f); }
    int acidHi() const { return (int) std::lround((float) n * (0.8f + p.range * 2.0f)); }
    float octChance(float base) const { return std::min(0.95f, base * 2.0f * p.jumps); }
    float repeatChance() const { return 2.0f * (1.0f - p.repeat); }   // 1.0 at the default
    float slideChance() const { return p.slide; }
    int pitchOf(int deg, int oct = 0) const {
        const int o = floorDiv(deg, n), i = deg - o * n;
        return std::max(0, std::min(127, baseMidi + (o + oct) * 12 + sc.iv[(size_t) i]));
    }
    // degree weights per style (index = scale degree); root first, tension notes by style
    int pickDeg() {
        static const float W[kNumStyles][7] = {
            { 10, 2, 1, 1, 3, 1, 2 },   // full-on: root, b2, 5th, b7
            { 8, 4, 1, 3, 4, 2, 2 },    // goa: more melodic
            { 12, 5, 1, 3, 2, 2, 1 },   // dark: root + b2 + tritone-ish
            { 8, 1, 3, 1, 4, 1, 3 },    // prog: 3rd, 5th, b7
            { 6, 1, 4, 1, 5, 2, 3 },    // uplifting
            { 8, 4, 1, 2, 2, 1, 2 },    // psy-tech
        };
        // tension: below 0.5 favours root/5th, above 0.5 favours the colour notes (b2 and the tritone-ish degree)
        const float f = (p.tension - 0.5f) * 2.0f;
        float w[7];
        for (int i = 0; i < 7; ++i) {
            w[i] = W[p.style][i];
            if (i == 0) w[i] *= std::max(0.15f, 1.0f - 0.55f * f);
            else if (i == 1 || i == 3) w[i] *= std::max(0.15f, 1.0f + 1.6f * f);
            else if (i == 4) w[i] *= std::max(0.3f, 1.0f - 0.3f * f);
        }
        float tot = 0; for (int i = 0; i < n; ++i) tot += w[std::min(i, 6)];
        float x = r.f() * tot;
        for (int i = 0; i < n; ++i) { x -= w[std::min(i, 6)]; if (x <= 0) return i; }
        return 0;
    }
    int vel(int base, int stepInBeat) {
        float d = 0.0f;
        if (stepInBeat == 1 && p.accent == 0) d -= 14.0f;
        if (stepInBeat == 1 && p.accent == 1) d += 10.0f;
        d += (r.f() - 0.5f) * 2.0f * p.humanize * 14.0f;
        d *= 0.3f + 1.4f * p.dynamics;                 // dynamics knob stretches the spread (1.0 at the default)
        return std::max(1, std::min(127, base + (int) std::lround(d)));
    }
    void add(int tick, int len, int pitch, int v, bool slide = false, int voice = 0) {
        if (tick < 0 || tick >= p.bars * 4 * kPPQ) return;
        Note nt; nt.tick = tick; nt.len = std::max(10, len); nt.pitch = pitch; nt.vel = std::max(1, std::min(127, v)); nt.slide = slide; nt.voice = voice;
        out.push_back(nt);
    }
    int stepLen(float steps) const { return std::max(10, (int) std::lround((float) stepTicks * steps * p.length)); }
    float keep() const { return 0.45f + 0.55f * p.density; }
    // very low density can drop every note; one root note keeps the pattern playable
    static void fallbackNote(std::vector<Note>& v, const Gen& g) {
        Note nt; nt.tick = g.stepTicks; nt.len = g.stepTicks; nt.pitch = g.pitchOf(0); nt.vel = 90; v.push_back(nt);
    }
};

//------------------------------------------------------------------------------ roles
inline void genBass(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    static const float oct[kNumStyles] = { 0.18f, 0.30f, 0.10f, 0.05f, 0.0f, 0.15f };
    for (int b = 0; b < g.beats; ++b) {
        const int bar = b / 4, bib = b % 4, t0 = b * kPPQ;
        const bool lastBar = bar == p.bars - 1;
        int barDeg = (bar % 2 == 1 && r.chance(std::min(1.0f, p.variation * 0.6f * g.repeatChance()))) ? g.pickDeg() : 0;
        std::vector<int> steps;
        const int style = p.style;
        if (style == ProgPsy) {            // off-beat 8th (+ ghost pickups)
            steps.push_back(g.spb / 2);
            if (bib % 2 == 1 && r.chance(p.variation * 0.8f)) steps.push_back(g.spb - 1);
            if (r.chance(p.variation * 0.25f)) steps.push_back(std::max(1, g.spb / 4));
        } else if (style == Uplifting) {   // off-beat 8th, long
            steps.push_back(g.spb / 2);
            if (lastBar && bib == 3 && r.chance(0.7f)) steps.push_back(g.spb - 1);
        } else {                           // rolling family
            const int first = p.kickHole ? 1 : 0;
            const float shape = r.f();
            for (int s = first; s < g.spb; ++s) steps.push_back(s);
            if (style == Goa && g.spb == 4) {
                if (shape < 0.20f) steps = { 1, 2 };                 // gallop
                else if (shape < 0.35f) steps = { 1, 3 };
            }
            if (style == Dark) { if (shape < 0.25f) steps = { 1, 3 }; else if (shape < 0.40f) steps = { 2, 3 }; }
            if (style == PsyTech && shape < 0.25f && g.spb == 4) steps = { 1, 2, 3 };
        }
        for (size_t si = 0; si < steps.size(); ++si) {
            const int s = steps[si];
            if (!r.chance(g.keep())) continue;
            int deg = barDeg;
            if (r.chance(p.variation * 0.45f)) deg = g.pickDeg();
            if (lastBar && bib == 3 && s == g.spb - 1 && r.chance(p.variation)) deg = g.pickDeg();
            int o = 0;
            if (s >= g.spb / 2 && r.chance(g.octChance(oct[style] * (0.5f + p.variation)))) o = 1;
            const bool offbeat = (style == ProgPsy || style == Uplifting);
            const int len = offbeat ? g.stepLen((float) g.spb / 2.0f * (style == Uplifting ? 0.85f : 1.0f)) : g.stepLen(1.0f);
            const int sib = (s * 4) / g.spb;    // position inside the beat in 16th terms (0..3) for accents
            const bool glide = style == Goa && si + 1 < steps.size() && steps[si + 1] == s + 1 && r.chance(g.slideChance() * 0.5f);
            g.add(t0 + s * g.stepTicks, len, g.pitchOf(deg, o), g.vel(offbeat ? 104 : 100, sib), glide);
            if (style == PsyTech && p.density > 0.7f && g.stepTicks >= 120 && r.chance(p.variation * 0.35f) && s == g.spb - 1)
                g.add(t0 + s * g.stepTicks + g.stepTicks / 2, g.stepLen(0.4f), g.pitchOf(deg, o), g.vel(72, 3));   // 32nd ghost
        }
    }
}

inline void genAcid(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    int deg = 0;
    const int total = g.beats * g.spb;
    const float rest = (p.style == Dark) ? 0.45f : (p.style == PsyTech ? 0.35f : 0.25f);
    for (int s = 0; s < total; ++s) {
        const int beatStep = s % g.spb;
        if (!r.chance(g.keep() * (1.0f - rest * (1.0f - p.density * 0.5f)))) continue;
        if (r.chance(0.55f)) deg += r.range(-2, 2); else deg = g.pickDeg() + (r.chance(g.octChance(0.3f)) ? g.n : 0);
        deg = std::max(g.acidLo(), std::min(g.acidHi(), deg));
        const bool acc = r.chance(0.28f);
        const bool slide = r.chance(std::min(0.9f, 0.08f + 0.75f * g.slideChance() * (0.6f + 0.4f * p.variation)));
        const int len = g.stepLen(slide ? 1.6f : 0.8f);
        g.add(s * g.stepTicks, len, g.pitchOf(deg), acc ? 118 : g.vel(92, beatStep), slide);
    }
}

// Motif based melodic line (lead, pluck, live instruments). reg = octave offset, orn = ornament probability.
inline void genMelody(Gen& g, int reg, float orn, bool longEnds, float density, bool stacc) {
    auto& p = g.p; auto& r = g.r;
    std::vector<std::pair<int, int>> motif;                 // (onset in steps, degree)
    const int motifSteps = 8 * g.spb / 2 * 2;               // 2 beats * ... = 8 steps at 16th grid per half bar => build 1 bar rhythm
    const int barSteps = 4 * g.spb;
    // rhythm template by style: onsets on a 16th-based mask
    static const char* tpl[kNumStyles][3] = {
        { "x..xx.x.x..xx.x.", "x.x.xx..x.xxx...", "xx.x.x..xx.x.x.." },   // full-on
        { "x..x..x.x..xx...", "x.xx..x.x...xx..", "x...x.x.xxx.x..." },   // goa
        { "x.....x...x.....", "x...x.....x...x.", "x.......x.x....." },   // dark
        { "x...x...x.x.....", "x.x...x...x.x...", "x.....x.x......." },   // prog
        { "x.......x.....x.", "x...x...x...x...", "x.x...x...x....." },   // uplifting
        { "x.x..x.xx..x.xx.", "xx.x..x.x.x..x.x", "x..x.xx..x.x.xx." },   // psytech
    };
    (void) motifSteps;
    const char* t = tpl[p.style][r.range(0, 2)];
    int deg = 0, dir = 1;
    std::vector<char> grace;                                      // decided once per motif note, so a repeated motif repeats its ornaments too
    for (int i = 0; i < 16; ++i) {
        if (t[i] != 'x') continue;
        if (!r.chance(0.35f + 0.65f * density * (0.7f + 0.3f * g.keep()))) continue;
        const int onset = (int) std::lround((float) i * (float) g.spb / 4.0f);
        if (motif.empty()) deg = r.chance(0.7f) ? 0 : g.pickDeg();
        else { const int stepD = r.range(1, 2) * dir; deg += stepD; if (r.chance(0.25f)) dir = -dir; if (r.chance(0.2f)) deg = g.pickDeg(); }
        deg = std::max(g.melLo(), std::min(g.melHi(), deg));
        motif.push_back({ onset, deg });
        grace.push_back(r.chance(orn) ? 1 : 0);
    }
    if (motif.empty()) { motif.push_back({ 0, 0 }); grace.push_back(0); }
    for (int bar = 0; bar < p.bars; ++bar) {
        const bool answer = (bar % 2 == 1);
        for (size_t k = 0; k < motif.size(); ++k) {
            int d = motif[k].second;
            bool gr = grace[k] != 0;
            if (answer && r.chance(std::min(1.0f, p.variation * g.repeatChance()))) { d += r.range(-2, 2); gr = r.chance(orn); }                 // call and answer
            d = std::max(g.melLo(), std::min(g.melHi(), d));
            if (bar == p.bars - 1 && k + 1 == motif.size() && r.chance(0.7f)) d = 0;      // resolve to the root
            const int onset = bar * barSteps + motif[k].first;
            const int nextOn = (k + 1 < motif.size()) ? bar * barSteps + motif[k + 1].first : (bar + 1) * barSteps;
            float lenSteps = (float) (nextOn - onset);
            if (stacc) lenSteps = std::min(lenSteps, 1.0f);
            else if (longEnds && k + 1 == motif.size()) lenSteps = (float) (g.spb * 3);
            const int pitch = g.pitchOf(d, reg);
            if (gr && onset > 0) {                                      // grace note a step above, 1/32 long
                g.add(onset * g.stepTicks - g.stepTicks / 4, g.stepTicks / 4, g.pitchOf(d + 1, reg), 78);
            }
            const bool glide = !stacc && k + 1 < motif.size() && nextOn == onset + (int) std::lround(lenSteps) && r.chance(g.slideChance() * 0.6f);
            g.add(onset * g.stepTicks, g.stepLen(lenSteps), pitch, g.vel(98, onset % g.spb), glide);
        }
    }
}

inline void genArp(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    const int mode = r.range(0, 3);                           // up, down, up-down, random
    const int pat[3][4] = { { 0, 2, 4, 7 }, { 0, 3, 4, 7 }, { 0, 4, 7, 4 } };
    const int* shape = pat[r.range(0, 2)];
    const int total = g.beats * g.spb;
    int idx = 0;
    for (int s = 0; s < total; ++s) {
        const int barOf = s / (4 * g.spb);
        const int chordRoot = (p.style == Goa && barOf % 2 == 1) ? 1 : 0;
        if (!r.chance(g.keep() + 0.1f)) { ++idx; continue; }
        int k;
        if (mode == 0) k = idx % 4; else if (mode == 1) k = 3 - (idx % 4);
        else if (mode == 2) { const int m = idx % 6; k = m < 4 ? m : 6 - m; } else k = r.range(0, 3);
        const int off = shape[k];
        const int oct = off >= g.n ? 1 : 0;
        const int d = chordRoot + off % g.n;
        const bool acc = (s % g.spb) == 0;
        g.add(s * g.stepTicks, g.stepLen(0.85f), g.pitchOf(d, oct), g.vel(acc ? 104 : 88, s % g.spb));
        ++idx;
    }
}

inline std::vector<int> chordDegrees(Gen& g, int rootDeg, bool seventh, bool sus) {
    std::vector<int> d;
    d.push_back(rootDeg); d.push_back(rootDeg + (sus ? 3 : 2)); d.push_back(rootDeg + 4);
    if (seventh) d.push_back(rootDeg + 6);
    (void) g; return d;
}

inline void genChords(Gen& g, bool pad) {
    auto& p = g.p; auto& r = g.r;
    static const int prog[kNumStyles][4] = { { 0, 0, 5, 6 }, { 0, 1, 0, 6 }, { 0, 1, 0, 1 }, { 0, 5, 3, 6 }, { 0, 5, 2, 6 }, { 0, 0, 1, 0 } };
    for (int bar = 0; bar < p.bars; ++bar) {
        int deg = prog[p.style][bar % 4];
        if (r.chance(p.variation * 0.3f)) deg = g.pickDeg();
        auto ch = chordDegrees(g, deg, r.chance(0.35f + p.variation * 0.3f), r.chance(0.12f));
        const int t0 = bar * 4 * kPPQ;
        if (pad) {
            for (int d : ch) g.add(t0, 4 * kPPQ - 20, g.pitchOf(d), g.vel(78, 0));
        } else {
            std::vector<int> hits;                        // beat positions in ticks within the bar
            if (p.style == Uplifting || p.style == ProgPsy) hits = { 240, 720, 1200, 1680 };           // off-beat 8ths
            else if (p.style == Dark) hits = { 0, 960 };
            else if (p.style == PsyTech) hits = { 120, 360, 840, 1320, 1680 };
            else hits = { 0, 360, 720, 1200, 1560 };
            bool any = false;
            for (size_t hi = 0; hi < hits.size(); ++hi) {
                const int h = hits[hi];
                if (!r.chance(g.keep() + 0.1f) && !(hi + 1 == hits.size() && !any && bar == 0)) continue;
                any = true;
                const int len = (p.style == Uplifting) ? 200 : 150;
                for (int d : ch) g.add(t0 + h, (int) (len * p.length / 0.9f), g.pitchOf(d), g.vel(94, 0));
            }
        }
    }
}

inline void genAtmos(Gen& g) {
    auto& r = g.r; auto& p = g.p;
    int t = 0; const int end = p.bars * 4 * kPPQ;
    while (t < end) {
        const int len = std::min(end - t, kPPQ * 4 * r.range(1, 2));
        const int d = r.chance(0.5f) ? 0 : g.pickDeg();
        g.add(t, len - 30, g.pitchOf(d), g.vel(66, 0));
        if (r.chance(0.45f + p.variation * 0.3f)) g.add(t + (r.chance(0.5f) ? 0 : kPPQ * 2), std::max(kPPQ, len - kPPQ), g.pitchOf(d + 4, 1), g.vel(58, 0));
        t += len;
    }
}

//------------------------------------------------------------------------------ FX gestures
// Every gesture is note-only on purpose (works with any synth, no CC mapping needed) and is built from scale degrees.
// The rising / falling ones never overlap themselves; the others are polyphonic by design.
namespace fx {
inline int gapAt(float prog, float from, float to) { return std::max(20, (int) std::lround(from * std::pow(to / from, prog))); }

// riser: gaps shrink 1/4 -> 1/32 and pitch climbs about 2.5 octaves while the velocity grows. fall: the mirror image.
inline void run(Gen& g, int t0, int span, bool up) {
    const int end = std::min(t0 + span, g.p.bars * 4 * kPPQ);
    const float slow = g.r.chance(0.5f) ? 240.0f : 320.0f, reach = 2.0f + 1.0f * g.r.f();   // start gap and how many octaves it climbs
    int t = t0; float prog = 0.0f;
    while (t < end - 40) {
        prog = (float) (t - t0) / (float) span;
        const int gap = up ? gapAt(prog, slow, 30.0f) : gapAt(prog, 30.0f, slow);
        const float pos = up ? prog : 1.0f - prog;
        const int deg = (int) std::lround(pos * (float) g.n * reach);
        const int v = up ? 45 + (int) std::lround(78.0f * prog) : 122 - (int) std::lround(80.0f * prog);
        g.add(t, std::max(10, (int) std::lround((float) (gap - 6) * std::min(1.0f, g.p.length / 0.9f))), g.pitchOf(deg, -2), v);
        t += gap;
    }
}
// swell: layered long notes fade in one after another (root, 5th, octave) and all let go together
inline void swell(Gen& g, int t0, int span) {
    const int end = std::min(t0 + span, g.p.bars * 4 * kPPQ);
    const int degs[3] = { 0, 4, g.n };
    for (int i = 0; i < 3; ++i) {
        const int on = t0 + i * span / 5;
        g.add(on, std::max(60, end - on - 20), g.pitchOf(degs[i], -2), 52 + i * 26);
    }
}
// impact: one big low hit with an octave on top, followed by quiet echoes that die away
inline void impact(Gen& g, int t0) {
    g.add(t0, kPPQ, g.pitchOf(0, -3), 127);
    g.add(t0, kPPQ / 2, g.pitchOf(0, -2), 118);
    const int ev[4] = { 90, 62, 40, 24 };
    for (int i = 0; i < 4; ++i) g.add(t0 + kPPQ + i * 240, 110, g.pitchOf(g.r.chance(0.5f) ? 4 : 0, -1), ev[i]);
}
// stab: short chord hits on syncopated 16ths inside one bar
inline void stab(Gen& g, int bar, int hits) {
    static const int pos[] = { 0, 180, 360, 600, 840, 1080, 1320, 1560 };
    std::vector<int> pool(pos, pos + 8);
    const int base = bar * 4 * kPPQ;
    const int d0 = g.r.chance(0.7f) ? 0 : g.pickDeg();
    for (int h = 0; h < hits && !pool.empty(); ++h) {
        const size_t k = (size_t) g.r.range(0, (int) pool.size() - 1); const int t = base + pool[k]; pool.erase(pool.begin() + (long) k);
        for (int d : { d0, d0 + 2, d0 + 4 }) g.add(t, 100, g.pitchOf(d, -1), 100 + g.r.range(-8, 8));
    }
}
// zap: a fast 1/32 dive (or climb) of 3-6 notes
inline void zap(Gen& g, int t0, bool down) {
    const int cnt = g.r.range(3, 6); int deg = down ? g.n + g.r.range(0, 3) : g.r.range(0, 2);
    for (int i = 0; i < cnt; ++i) {
        g.add(t0 + i * 60, 54, g.pitchOf(deg, 0), 104 - i * 4);
        deg += down ? -g.r.range(1, 3) : g.r.range(1, 3);
    }
}
// ping: one note and its echoes at a dotted 8th, each softer (a delay you can see in the piano roll)
inline void ping(Gen& g, int t0) {
    static const int degs[] = { 0, 2, 4, 7 };
    const int d = degs[g.r.range(0, 3)];
    float v = 96.0f;
    for (int e = 0; e < 4; ++e) { g.add(t0 + e * 360, 110, g.pitchOf(d, 0), (int) std::lround(v)); v *= 0.62f; }
}
// sweep: climbs and falls back; the density is highest in the middle, so it comes in and goes out
inline void sweep(Gen& g, int t0, int span) {
    const int end = std::min(t0 + span, g.p.bars * 4 * kPPQ);
    int t = t0;
    while (t < end - 40) {
        const float prog = (float) (t - t0) / (float) span, a = std::sin(3.14159265f * prog);
        const int gap = std::max(30, (int) std::lround(240.0f - 200.0f * a));
        g.add(t, std::max(10, gap - 6), g.pitchOf((int) std::lround(a * (float) g.n * 2.0f), -1), 40 + (int) std::lround(84.0f * a));
        t += gap;
    }
}
} // namespace fx

inline void genFx(Gen& g) {
    auto& r = g.r; auto& p = g.p;
    const int bars = p.bars, barT = 4 * kPPQ, total = bars * barT;
    const int type = std::max(0, std::min(kNumFxTypes - 1, p.fxType));
    auto spanFor = [&](int want) { return std::min(want, total); };
    switch (type) {
        case FxRiser: { const int sp = spanFor(bars >= 4 ? 2 * barT : (bars >= 2 ? barT * 2 : barT)); fx::run(g, total - sp, sp, true); break; }
        case FxFall:  { const int sp = spanFor(bars >= 4 ? 2 * barT : (bars >= 2 ? barT * 2 : barT)); fx::run(g, 0, sp, false); break; }
        case FxSwell: { const int sp = spanFor(bars >= 2 ? 2 * barT : barT); fx::swell(g, 0, sp); if (bars >= 4) fx::swell(g, total / 2, sp); break; }
        case FxImpact:{ fx::impact(g, 0); if (bars >= 4) fx::impact(g, total / 2); break; }
        case FxStab:  { for (int b = 0; b < bars; ++b) if (b == 0 || r.chance(0.35f + 0.5f * p.density)) fx::stab(g, b, r.range(2, 2 + (int) std::lround(3.0f * p.density))); break; }
        case FxZapBurst: { for (int b = 0; b < bars; ++b) { const int n = r.range(1, 1 + (int) std::lround(2.0f * p.density));
                           for (int i = 0; i < n; ++i) fx::zap(g, b * barT + r.range(0, 12) * 120, r.chance(0.5f)); } break; }
        case FxPing:  { for (int b = 0; b < bars; ++b) { const int n = r.range(1, 1 + (int) std::lround(2.0f * p.density));
                           for (int i = 0; i < n; ++i) fx::ping(g, b * barT + r.range(0, 5) * 240); } break; }
        case FxSweep: { const int sp = spanFor(bars >= 2 ? 2 * barT : barT); for (int t = 0; t + sp <= total; t += sp) fx::sweep(g, t, sp); break; }
        default: {   // auto: a little scene - impact up front, random sparkle in the middle, a riser (or a fall in dark music) into the end
            if (bars == 1) {
                switch (r.range(0, 3)) {
                    case 0: fx::run(g, 0, barT, r.chance(0.5f)); break;
                    case 1: fx::sweep(g, 0, barT); break;
                    case 2: fx::ping(g, r.range(0, 3) * 240); fx::zap(g, 1680, true); break;
                    default: fx::stab(g, 0, r.range(2, 4)); break;
                }
                break;
            }
            const int rs = (bars >= 4 && r.chance(0.6f)) ? 2 * barT : barT;   // riser region at the end
            if (r.chance(0.75f)) fx::impact(g, 0); else fx::sweep(g, 0, barT);
            for (int b = 1; b < bars - rs / barT; ++b) {
                if (!r.chance(0.35f + 0.5f * p.density)) continue;
                switch (r.range(0, 4)) {
                    case 0: fx::ping(g, b * barT + r.range(0, 5) * 240); break;
                    case 1: fx::zap(g, b * barT + r.range(0, 12) * 120, r.chance(0.5f)); break;
                    case 2: fx::stab(g, b, r.range(2, 4)); break;
                    case 3: fx::sweep(g, b * barT, barT); break;
                    default: fx::ping(g, b * barT + r.range(0, 3) * 240); fx::zap(g, b * barT + 1680, true); break;
                }
            }
            fx::run(g, total - rs, rs, p.style != Dark || r.chance(0.3f));
            if (r.chance(0.5f)) fx::zap(g, total - 240, r.chance(0.5f));       // a last flick at the end
            break;
        }
    }
}

//------------------------------------------------------------------------------ live instruments
// Each instrument has a real playing range (profileOf) and its own idiom. All of it is plain notes: no keyswitches,
// because every sample library maps those differently.
inline int fold(int pitch, int lo, int hi) { while (pitch < lo) pitch += 12; while (pitch > hi) pitch -= 12; return std::max(lo, std::min(hi, pitch)); }

// keeps a step inside the profile's maximum leap by moving the degree towards the previous pitch
inline int limitLeap(Gen& g, int deg, int prevPitch, int maxLeap, int oct) {
    for (int guard = 0; guard < 24 && prevPitch >= 0; ++guard) {
        const int pit = g.pitchOf(deg, oct);
        if (std::abs(pit - prevPitch) <= maxLeap) break;
        deg += pit > prevPitch ? -1 : 1;
    }
    return deg;
}

inline void strum(Gen& g, int t, int len, const std::vector<int>& degs, int v, bool down) {
    const auto pr = profileOf(Guitar);
    std::vector<int> pit; for (int d : degs) pit.push_back(fold(g.pitchOf(d), pr.lo, pr.hi));
    std::sort(pit.begin(), pit.end());
    if (!down) std::reverse(pit.begin(), pit.end());
    const int off = 7 + (int) std::lround(6.0f * g.p.humanize);                 // ticks between strings
    for (size_t i = 0; i < pit.size(); ++i) g.add(t + (int) i * off, std::max(20, len - (int) i * off), pit[i], std::max(1, v - (down ? 0 : 14) - (int) i * 2));
}

inline void genGuitar(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    const int steps = g.beats * g.spb;
    const bool heavy = p.style == FullOn || p.style == Dark || p.style == PsyTech;
    const bool strummed = p.style == Uplifting;
    int deg = 0;
    for (int s = 0; s < steps; ++s) {
        const int bar = s / (4 * g.spb), sib = s % g.spb, beat = (s % (4 * g.spb)) / g.spb, t = s * g.stepTicks;
        if (sib == 0 && beat == 0 && r.chance(p.variation * 0.5f * g.repeatChance() + (bar % 2 ? 0.15f : 0.0f))) deg = r.chance(0.6f) ? 0 : g.pickDeg();
        if (strummed) {                       // off-beat chord strums, down on the beat side, up on the off-beat
            if (sib != g.spb / 2 || !r.chance(g.keep() + 0.1f)) continue;
            strum(g, t, g.stepLen((float) g.spb / 2.0f * 1.6f), { deg, deg + 2, deg + 4, deg + g.n }, g.vel(96, 0), beat % 2 == 0);
        } else if (heavy) {                   // palm-muted 16ths on the root, a power chord on beat 1 of some bars
            if (sib == 0 && beat == 0 && r.chance(0.35f + 0.5f * p.density) && bar % 2 == 0) { strum(g, t, g.stepLen((float) g.spb * 1.8f), { deg, deg + 4, deg + g.n }, g.vel(108, 0), true); continue; }
            if (sib == 0 && beat == 0 && p.kickHole) continue;
            if (!r.chance(g.keep())) continue;
            const int pit = fold(g.pitchOf(deg, r.chance(g.octChance(0.12f)) ? 1 : 0), 40, 76);
            g.add(t, g.stepLen(0.55f), pit, g.vel(sib == 0 ? 98 : 80, sib));
        } else {                              // picked arpeggio over the chord tones: bass string on the beat, high strings between
            static const int tones[4] = { 0, 4, 2, 4 };
            if (!r.chance(g.keep() + 0.12f)) continue;
            const int idx = (s / std::max(1, g.spb / 2)) % 4;
            const bool bassStr = sib == 0;
            const int d = bassStr ? deg : deg + tones[idx] + (idx == 3 ? g.n : 0);
            g.add(t, g.stepLen(bassStr ? 1.6f : 0.9f), fold(g.pitchOf(d, bassStr ? -1 : 0), 40, 76), g.vel(bassStr ? 100 : 82, sib));
        }
    }
}

// phrase based line (violin, flute): arches, breaths, optional trills. legato: connected notes glide; maxLeap enforced inside a phrase
inline void genPhrased(Gen& g, int role, float noteBeats, float breathBeats, float trillChance, bool legato) {
    auto& p = g.p; auto& r = g.r;
    const auto pr = profileOf(role);
    const int total = g.p.bars * 4 * kPPQ;
    const float lenK = std::max(0.3f, std::min(1.1f, p.length / 0.9f));
    int winLo = -40, winHi = 40;                                     // scale degrees whose pitch lies inside the instrument's range
    while (winLo < 40 && g.pitchOf(winLo) < pr.lo) ++winLo;
    while (winHi > -40 && g.pitchOf(winHi) > pr.hi) --winHi;
    const int dLo = std::max(g.melLo(), winLo), dHi = std::max(dLo, std::min(g.melHi(), winHi));
    int t = 0; int prev = -1;
    while (t < total - 60) {
        const int phraseBeats = r.chance(0.5f) ? 4 : 8;
        const int phraseEnd = std::min(total, t + phraseBeats * kPPQ);
        int deg = r.chance(0.65f) ? 0 : g.pickDeg();
        deg = std::max(dLo, std::min(dHi, deg));
        const int peak = std::min(dHi, deg + r.range(2, 4) + (int) std::lround(p.range * 2.0f));
        bool up = true; std::vector<size_t> idx;
        const size_t first = g.out.size();
        const float prog0 = (float) t;
        while (t < phraseEnd - 60) {
            const float prog = (float) (t - prog0) / (float) std::max(1, phraseEnd - (int) prog0);
            if (deg >= peak || prog > 0.6f) up = false;
            const int step = r.chance(0.8f) ? 1 : 2;
            if (!idx.empty() || r.chance(0.3f)) deg += up ? step : -step;
            deg = std::max(dLo, std::min(dHi, deg));
            deg = limitLeap(g, deg, prev, pr.maxLeap, 0);
            deg = std::max(dLo, std::min(dHi, deg));
            int dur = (int) std::lround(noteBeats * kPPQ * (0.5f + r.f()) * (r.chance(0.2f) ? 2.0f : 1.0f));
            dur = std::max(120, std::min(dur, phraseEnd - t));
            if (phraseEnd - t - dur < 120) dur = phraseEnd - t;
            const int pit = fold(g.pitchOf(deg), pr.lo, pr.hi);
            const float arch = std::sin(3.14159265f * std::min(1.0f, prog + 0.05f));
            const int v = (int) std::lround((role == Violin ? 62.0f : 58.0f) + 38.0f * arch * (0.6f + 0.8f * p.dynamics)) + r.range(-3, 3);
            g.add(t, std::max(40, (int) std::lround((float) dur * lenK)), pit, v);
            idx.push_back(g.out.size() - 1);
            prev = pit; t += dur;
        }
        if (!idx.empty() && r.chance(trillChance)) {            // trill on the last note of the phrase
            auto& last = g.out[idx.back()];
            const int lt = last.tick, base = last.pitch, up2 = fold(g.pitchOf(std::min(dHi, deg + 1) == deg ? deg - 1 : deg + 1), pr.lo, pr.hi), cnt = std::min(8, std::max(2, last.len / 60));
            g.out.pop_back();
            for (int i = 0; i < cnt; ++i) g.add(lt + i * 60, 56, (i & 1) ? up2 : base, 84 - i);
        }
        if (legato) for (size_t k = first; k + 1 < g.out.size(); ++k) if (g.out[k].tick + g.out[k].len >= g.out[k + 1].tick - 2 && g.out[k].len >= 100) g.out[k].slide = r.chance(0.35f + 0.6f * g.slideChance());
        t = phraseEnd + (int) std::lround(breathBeats * kPPQ * (1.4f - p.density));        // breath
        prev = -1;                                                                         // a new phrase may start with a bigger interval
    }
}

inline void genViolin(Gen& g) { genPhrased(g, Violin, 1.6f, 0.4f, 0.25f + 0.2f * g.p.variation, true); }
inline void genFlute(Gen& g)  { genPhrased(g, Flute, 0.8f, 0.5f, 0.15f + 0.25f * g.p.variation, false); }

inline void genSitar(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    const auto pr = profileOf(Sitar);
    // drone (chikari strings): Sa - Pa - Sa' - Sa under the melody, one strike per beat, very quiet
    for (int b = 0; b < g.beats; ++b) {
        static const int dd[4] = { 0, 4, 0, 0 }, doct[4] = { -1, -1, 0, -1 };
        const int d = dd[b % 4], o = doct[b % 4];
        g.add(b * kPPQ, kPPQ - 30, fold(g.pitchOf(d, o), pr.lo - 12, pr.hi), 52 + (b % 4 == 0 ? 10 : 0), false, 1);
    }
    // melody with meend (glides) and grace notes
    const size_t before = g.out.size();
    genMelody(g, 0, 0.55f, false, 0.65f + 0.3f * p.density, false);
    int prev = -1;
    for (size_t i = before; i < g.out.size(); ++i) {
        auto& n = g.out[i];
        if (n.voice != 0) continue;
        n.pitch = fold(n.pitch, pr.lo, pr.hi);
        if (prev >= 0 && std::abs(n.pitch - prev) > pr.maxLeap + 2) n.pitch = fold(n.pitch + (n.pitch > prev ? -12 : 12), pr.lo, pr.hi);
        prev = n.pitch;
    }
    // jhala: a burst of fast strikes on Sa/Pa at the end of the phrase
    if (r.chance(0.4f + 0.5f * p.variation)) {
        const int t0 = g.p.bars * 4 * kPPQ - kPPQ;
        for (int i = 0; i < 8; ++i) g.add(t0 + i * 60, 56, fold(g.pitchOf(i % 2 ? 4 : 0, 0), pr.lo, pr.hi), 70 + i * 4, false, 1);
    }
}

inline void genDrums(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    enum { K = 36, SN = 38, CL = 39, CH = 42, OH = 46, RD = 51, TM = 45, CG = 47, RM = 37, SH = 70 };
    for (int b = 0; b < g.beats; ++b) {
        const int bar = b / 4, bib = b % 4, t0 = b * kPPQ;
        const bool fillBar = (bar % 4 == 3) || bar == p.bars - 1;
        g.add(t0, 100, K, 118);                                                    // four on the floor
        if (p.style != Dark || r.chance(0.8f)) g.add(t0 + 240, 90, OH, 96);        // open hat on the off-beat
        if (p.style == Goa || p.style == FullOn) { g.add(t0 + 120, 60, CH, g.vel(70, 0)); g.add(t0 + 360, 60, CH, g.vel(70, 0)); }
        if (p.style == PsyTech || p.style == Dark) for (int s : { 1, 3 }) if (r.chance(0.35f + p.density * 0.4f)) g.add(t0 + s * 120, 50, CH, g.vel(64, 0));
        if (p.style == ProgPsy || p.style == Uplifting) { g.add(t0 + 120, 60, CH, g.vel(66, 0)); g.add(t0 + 360, 60, CH, g.vel(62, 0)); }
        if ((p.style == Uplifting || p.style == ProgPsy) && (bib == 1 || bib == 3)) g.add(t0, 120, CL, 100);
        if (p.style == PsyTech && r.chance(p.variation * 0.6f)) g.add(t0 + r.range(1, 3) * 120, 50, r.pick(std::vector<int>{ CG, RM, SH }), g.vel(82, 0));
        if (p.style == Goa && r.chance(p.variation * 0.5f)) g.add(t0 + 360, 60, CG, g.vel(80, 0));
        if (fillBar && bib == 3 && p.variation > 0.05f) {                          // snare roll into the next section
            const int hits = 8;
            for (int i = 0; i < hits; ++i) g.add(t0 + i * 60, 50, SN, 70 + i * 7);
        }
    }
}

inline void generateInto(Gen& g) {
    switch (g.p.role) {
        case Bass: genBass(g); break;
        case Acid: genAcid(g); break;
        case Lead: genMelody(g, 0, g.p.style == Goa ? 0.30f : 0.08f, g.p.style == Uplifting || g.p.style == Goa || g.p.style == ProgPsy, 0.55f + 0.4f * g.p.density, false); break;
        case Pluck: genMelody(g, 0, 0.0f, false, 0.7f + 0.3f * g.p.density, true); break;
        case Arp: genArp(g); break;
        case Chords: genChords(g, false); break;
        case Pad: genChords(g, true); break;
        case Atmos: genAtmos(g); break;
        case FxZap: genFx(g); break;
        case Drums: genDrums(g); break;
        case Guitar: genGuitar(g); break;        // riffs, picked arpeggios, strums
        case Violin: genViolin(g); break;        // long bowed phrases with arches and trills
        case Flute: genFlute(g); break;          // breathing phrases, light and ornamented
        case Sitar: genSitar(g); break;          // drone strings + meend melody + jhala
    }
}

} // namespace detail

//==============================================================================
inline Pattern generate(const GenParams& gp) {
    detail::Gen g(gp);
    detail::generateInto(g);
    Pattern pat; pat.bars = g.p.bars;
    auto& v = g.out;
    // swing on odd grid steps, humanised micro timing (never on the kick-like on-beat notes)
    if (v.empty() && gp.role != Drums) detail::Gen::fallbackNote(v, g);
    detail::Rng rr(gp.seed ^ 0x9e3779b9u);
    for (auto& nt : v) {
        if (gp.swing > 0.001f && ((nt.tick / g.stepTicks) & 1)) nt.tick += (int) std::lround(gp.swing * g.stepTicks * 0.5f);
        if (gp.humanize > 0.001f && gp.role != Drums && (nt.tick % kPPQ) != 0) nt.tick += (int) std::lround((rr.f() - 0.5f) * gp.humanize * 8.0f);
        nt.tick = std::max(0, std::min(nt.tick, gp.bars * 4 * kPPQ - 10));
    }
    std::stable_sort(v.begin(), v.end(), [](const Note& a, const Note& b) { return a.tick != b.tick ? a.tick < b.tick : a.pitch < b.pitch; });
    // remove duplicates (same tick + pitch)
    std::vector<Note> clean;
    for (auto& nt : v) if (clean.empty() || clean.back().tick != nt.tick || clean.back().pitch != nt.pitch) clean.push_back(nt);
    // safety net: live instruments never leave their real playing range (octave folding keeps the scale)
    if (gp.role >= Guitar) { const auto pr = profileOf(gp.role); for (auto& n : clean) n.pitch = detail::fold(n.pitch, n.voice == 1 ? pr.lo - 12 : pr.lo, pr.hi); }
    // monophonic roles: a note ends where the next one of the same voice starts (slides overlap slightly so a synth glides);
    // polyphonic parts (chords, strums, drone, FX gestures) only never let the same pitch overlap itself
    const bool mono = gp.role == Bass || gp.role == Acid || gp.role == Lead || gp.role == Pluck || gp.role == Arp
                   || gp.role == Violin || gp.role == Flute || gp.role == Sitar;
    const int endT = gp.bars * 4 * kPPQ;
    for (size_t i = 0; i < clean.size(); ++i) {
        int maxEnd = endT;
        for (size_t j = i + 1; j < clean.size(); ++j) {
            if (clean[j].tick <= clean[i].tick) continue;
            const bool sameVoiceMono = mono && clean[i].voice == 0 && clean[j].voice == 0;
            if (sameVoiceMono || clean[j].pitch == clean[i].pitch) { maxEnd = std::min(maxEnd, clean[j].tick); if (sameVoiceMono) break; }
        }
        if (mono && clean[i].slide && clean[i].voice == 0 && maxEnd < endT) maxEnd += 12;
        clean[i].len = std::max(1, std::min(clean[i].len, maxEnd - clean[i].tick));
        if (clean[i].tick + clean[i].len > endT) clean[i].len = endT - clean[i].tick;
    }
    pat.notes = std::move(clean);
    return pat;
}

//==============================================================================
// Standard MIDI File (format 0, 480 PPQ, 4/4). Drum patterns go to channel 10.
// Text form of a pattern, stored in the plugin state so locked bars survive closing and reopening a project.
inline std::string patternToString(const Pattern& p) {
    std::string s = std::to_string(p.bars);
    for (auto& n : p.notes) s += ";" + std::to_string(n.tick) + "," + std::to_string(n.len) + "," + std::to_string(n.pitch) + "," + std::to_string(n.vel) + "," + (n.slide ? "1" : "0") + "," + std::to_string(n.voice);
    return s;
}
inline bool patternFromString(const std::string& s, Pattern& out) {
    Pattern p; size_t i = 0; auto next = [&](char sep, long& v) { size_t j = s.find(sep, i); if (j == std::string::npos) j = s.size(); if (j == i) return false; char* e = nullptr; v = std::strtol(s.substr(i, j - i).c_str(), &e, 10); if (e == nullptr || *e != 0) return false; i = j + (j < s.size() ? 1 : 0); return true; };
    long v = 0; if (!next(';', v) || v < 1 || v > 16) return false; p.bars = (int) v;
    while (i < s.size()) {
        Note n; long a[6]; for (int k = 0; k < 6; ++k) if (!next(k < 5 ? ',' : ';', a[k])) return false;
        n.tick = (int) a[0]; n.len = (int) a[1]; n.pitch = (int) a[2]; n.vel = (int) a[3]; n.slide = a[4] != 0; n.voice = (int) a[5];
        if (n.tick < 0 || n.len <= 0 || n.pitch < 0 || n.pitch > 127 || n.vel < 1 || n.vel > 127 || n.tick + n.len > p.lengthTicks()) return false;
        p.notes.push_back(n);
    }
    out = p; return true;
}

// Bar lock: bars whose bit is set in `mask` keep their notes from `old` (notes belong to the bar they start in);
// everything else comes from `fresh`. If the two patterns do not have the same length nothing is locked.
inline Pattern spliceLocked(const Pattern& fresh, const Pattern& old, int mask) {
    if (mask == 0 || fresh.bars != old.bars) return fresh;
    Pattern out; out.bars = fresh.bars;
    const int barT = 4 * kPPQ;
    auto locked = [&](int tick) { const int b = std::max(0, std::min(fresh.bars - 1, tick / barT)); return b < 16 && ((mask >> b) & 1); };
    for (auto& n : old.notes) if (locked(n.tick)) { Note c = n; c.len = std::min(c.len, out.lengthTicks() - c.tick); if (c.len > 0) out.notes.push_back(c); }
    for (auto& n : fresh.notes) if (!locked(n.tick)) out.notes.push_back(n);
    std::stable_sort(out.notes.begin(), out.notes.end(), [](const Note& x, const Note& y) { return x.tick < y.tick; });
    return out;
}

inline std::vector<uint8_t> toMidiFile(const Pattern& p, double bpm, bool drums = false) {
    std::vector<uint8_t> trk;
    auto vlq = [&](uint32_t v) { uint8_t b[5]; int n = 0; b[n++] = v & 0x7f; while ((v >>= 7)) b[n++] = (uint8_t) ((v & 0x7f) | 0x80); while (n--) trk.push_back(b[n]); };
    const uint32_t us = (uint32_t) std::lround(60000000.0 / std::max(20.0, std::min(400.0, bpm)));
    vlq(0); trk.insert(trk.end(), { 0xFF, 0x51, 0x03, (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    vlq(0); trk.insert(trk.end(), { 0xFF, 0x58, 0x04, 4, 2, 24, 8 });
    struct Ev { int tick, order; uint8_t a, b; };
    std::vector<Ev> ev;
    const uint8_t ch = drums ? 9 : 0;
    for (auto& n : p.notes) {
        ev.push_back({ n.tick, 1, (uint8_t) (0x90 | ch), 0 });  ev.back().b = (uint8_t) n.pitch; ev.push_back({ n.tick, 1, (uint8_t) n.vel, 255 });
        ev.push_back({ n.tick + n.len, 0, (uint8_t) (0x80 | ch), 0 }); ev.back().b = (uint8_t) n.pitch;
    }
    // simple, explicit encoding instead: rebuild as 3-byte events
    struct E3 { int tick, order; uint8_t s, d1, d2; };
    std::vector<E3> e3;
    for (auto& n : p.notes) {
        e3.push_back({ n.tick, 1, (uint8_t) (0x90 | ch), (uint8_t) n.pitch, (uint8_t) n.vel });
        e3.push_back({ n.tick + n.len, 0, (uint8_t) (0x80 | ch), (uint8_t) n.pitch, 0 });
    }
    std::stable_sort(e3.begin(), e3.end(), [](const E3& a, const E3& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
    int last = 0;
    for (auto& e : e3) { vlq((uint32_t) (e.tick - last)); last = e.tick; trk.push_back(e.s); trk.push_back(e.d1); trk.push_back(e.d2); }
    vlq((uint32_t) std::max(0, p.lengthTicks() - last)); trk.insert(trk.end(), { 0xFF, 0x2F, 0x00 });
    std::vector<uint8_t> f = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (kPPQ >> 8), (uint8_t) (kPPQ & 255), 'M', 'T', 'r', 'k',
                               (uint8_t) (trk.size() >> 24), (uint8_t) (trk.size() >> 16), (uint8_t) (trk.size() >> 8), (uint8_t) trk.size() };
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace pm
