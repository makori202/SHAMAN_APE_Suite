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

struct Note { int tick = 0, len = 120, pitch = 36, vel = 100; bool slide = false; };
struct Pattern {
    int bars = 2;
    std::vector<Note> notes;
    int lengthTicks() const { return bars * 4 * kPPQ; }
};

enum Style { FullOn, Goa, Dark, ProgPsy, Uplifting, PsyTech, kNumStyles };
enum Role { Bass, Acid, Lead, Pluck, Arp, Chords, Pad, Atmos, FxZap, Drums, Guitar, Violin, Flute, Sitar, kNumRoles };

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
        static const int regBase[kNumRoles] = { 36, 48, 72, 60, 60, 60, 60, 72, 84, 0, 48, 72, 84, 60 };
        baseMidi = regBase[p.role] + p.root + 12 * p.octave;
        while (baseMidi > 100) baseMidi -= 12;
        while (baseMidi < 24 && p.role != Drums) baseMidi += 12;
    }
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
        float tot = 0; for (int i = 0; i < n; ++i) tot += W[p.style][std::min(i, 6)];
        float x = r.f() * tot;
        for (int i = 0; i < n; ++i) { x -= W[p.style][std::min(i, 6)]; if (x <= 0) return i; }
        return 0;
    }
    int vel(int base, int stepInBeat) {
        int v = base;
        if (stepInBeat == 1 && p.accent == 0) v -= 14;
        if (stepInBeat == 1 && p.accent == 1) v += 10;
        v += (int) ((r.f() - 0.5f) * 2.0f * p.humanize * 14.0f);
        return std::max(1, std::min(127, v));
    }
    void add(int tick, int len, int pitch, int v, bool slide = false) {
        if (tick < 0 || tick >= p.bars * 4 * kPPQ) return;
        Note nt; nt.tick = tick; nt.len = std::max(10, len); nt.pitch = pitch; nt.vel = std::max(1, std::min(127, v)); nt.slide = slide;
        out.push_back(nt);
    }
    int stepLen(float steps) const { return std::max(10, (int) std::lround((float) stepTicks * steps * p.length)); }
    float keep() const { return 0.45f + 0.55f * p.density; }
};

//------------------------------------------------------------------------------ roles
inline void genBass(Gen& g) {
    auto& p = g.p; auto& r = g.r;
    static const float oct[kNumStyles] = { 0.18f, 0.30f, 0.10f, 0.05f, 0.0f, 0.15f };
    for (int b = 0; b < g.beats; ++b) {
        const int bar = b / 4, bib = b % 4, t0 = b * kPPQ;
        const bool lastBar = bar == p.bars - 1;
        int barDeg = (bar % 2 == 1 && r.chance(p.variation * 0.6f)) ? g.pickDeg() : 0;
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
            if (s >= g.spb / 2 && r.chance(oct[style] * (0.5f + p.variation))) o = 1;
            const bool offbeat = (style == ProgPsy || style == Uplifting);
            const int len = offbeat ? g.stepLen((float) g.spb / 2.0f * (style == Uplifting ? 0.85f : 1.0f)) : g.stepLen(1.0f);
            const int sib = (s * 4) / g.spb;    // position inside the beat in 16th terms (0..3) for accents
            g.add(t0 + s * g.stepTicks, len, g.pitchOf(deg, o), g.vel(offbeat ? 104 : 100, sib));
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
        if (r.chance(0.55f)) deg += r.range(-2, 2); else deg = g.pickDeg() + (r.chance(0.3f) ? g.n : 0);
        deg = std::max(-g.n / 2, std::min(g.n * 2, deg));
        const bool acc = r.chance(0.28f);
        const bool slide = r.chance(0.22f + 0.2f * p.variation);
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
    for (int i = 0; i < 16; ++i) {
        if (t[i] != 'x') continue;
        if (!r.chance(0.35f + 0.65f * density * (0.7f + 0.3f * g.keep()))) continue;
        const int onset = (int) std::lround((float) i * (float) g.spb / 4.0f);
        if (motif.empty()) deg = r.chance(0.7f) ? 0 : g.pickDeg();
        else { const int stepD = r.range(1, 2) * dir; deg += stepD; if (r.chance(0.25f)) dir = -dir; if (r.chance(0.2f)) deg = g.pickDeg(); }
        deg = std::max(-2, std::min(g.n + 3, deg));
        motif.push_back({ onset, deg });
    }
    if (motif.empty()) motif.push_back({ 0, 0 });
    for (int bar = 0; bar < p.bars; ++bar) {
        const bool answer = (bar % 2 == 1);
        for (size_t k = 0; k < motif.size(); ++k) {
            int d = motif[k].second;
            if (answer && r.chance(p.variation)) d += r.range(-2, 2);                 // call and answer
            if (bar == p.bars - 1 && k + 1 == motif.size() && r.chance(0.7f)) d = 0;      // resolve to the root
            const int onset = bar * barSteps + motif[k].first;
            const int nextOn = (k + 1 < motif.size()) ? bar * barSteps + motif[k + 1].first : (bar + 1) * barSteps;
            float lenSteps = (float) (nextOn - onset);
            if (stacc) lenSteps = std::min(lenSteps, 1.0f);
            else if (longEnds && k + 1 == motif.size()) lenSteps = (float) (g.spb * 3);
            const int pitch = g.pitchOf(d, reg);
            if (orn > 0.0f && r.chance(orn) && onset > 0) {            // grace note a step above, 1/32 long
                g.add(onset * g.stepTicks - g.stepTicks / 4, g.stepTicks / 4, g.pitchOf(d + 1, reg), 78);
            }
            g.add(onset * g.stepTicks, g.stepLen(lenSteps), pitch, g.vel(98, onset % g.spb));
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
            for (int h : hits) {
                if (!r.chance(g.keep() + 0.1f)) continue;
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

inline void genFx(Gen& g) {
    auto& r = g.r; auto& p = g.p;
    for (int bar = 0; bar < p.bars; ++bar) {
        if (!r.chance(0.35f + 0.5f * p.density) && bar != p.bars - 1) continue;
        const bool down = r.chance(0.5f);
        const int count = r.range(5, 12);
        const int startTick = bar * 4 * kPPQ + (bar == p.bars - 1 ? 3 * kPPQ : r.range(0, 3) * kPPQ);
        const int step = g.stepTicks >= 120 ? 60 : g.stepTicks;
        int deg = down ? g.n + 2 : 0;
        for (int i = 0; i < count; ++i) {
            deg += down ? -r.range(1, 2) : r.range(1, 2);
            g.add(startTick + i * step, step, g.pitchOf(deg), g.vel(90 - (down ? 0 : (count - i)), 0));
        }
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
        case Guitar: genMelody(g, 0, 0.10f, false, 0.7f + 0.3f * g.p.density, true); break;       // picked line
        case Violin: genMelody(g, 0, 0.20f, true, 0.45f + 0.4f * g.p.density, false); break;        // long bowed phrases
        case Flute: genMelody(g, 0, 0.35f, true, 0.5f + 0.4f * g.p.density, false); break;         // airy, ornamented
        case Sitar: genMelody(g, 0, 0.55f, false, 0.65f + 0.3f * g.p.density, false); break;        // grace notes everywhere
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
    detail::Rng rr(gp.seed ^ 0x9e3779b9u);
    for (auto& nt : v) {
        if (gp.swing > 0.001f && ((nt.tick / g.stepTicks) & 1)) nt.tick += (int) std::lround(gp.swing * g.stepTicks * 0.5f);
        if (gp.humanize > 0.001f && gp.role != Drums && (nt.tick % kPPQ) != 0) nt.tick += (int) std::lround((rr.f() - 0.5f) * gp.humanize * 8.0f);
        nt.tick = std::max(0, nt.tick);
    }
    std::stable_sort(v.begin(), v.end(), [](const Note& a, const Note& b) { return a.tick != b.tick ? a.tick < b.tick : a.pitch < b.pitch; });
    // remove duplicates (same tick + pitch)
    std::vector<Note> clean;
    for (auto& nt : v) if (clean.empty() || clean.back().tick != nt.tick || clean.back().pitch != nt.pitch) clean.push_back(nt);
    // monophonic roles: a note ends where the next one starts (slides overlap slightly so a synth glides)
    const bool mono = gp.role == Bass || gp.role == Acid || gp.role == Lead || gp.role == Pluck || gp.role == Arp || gp.role == Guitar
                   || gp.role == Violin || gp.role == Flute || gp.role == Sitar || gp.role == FxZap;
    const int endT = gp.bars * 4 * kPPQ;
    for (size_t i = 0; i < clean.size(); ++i) {
        int maxEnd = endT;
        if (mono) {
            for (size_t j = i + 1; j < clean.size(); ++j) if (clean[j].tick > clean[i].tick) { maxEnd = clean[j].tick; break; }
            if (clean[i].slide) maxEnd += 12;
        }
        clean[i].len = std::max(1, std::min(clean[i].len, maxEnd - clean[i].tick));
        if (clean[i].tick + clean[i].len > endT) clean[i].len = endT - clean[i].tick;
    }
    pat.notes = std::move(clean);
    return pat;
}

//==============================================================================
// Standard MIDI File (format 0, 480 PPQ, 4/4). Drum patterns go to channel 10.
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
