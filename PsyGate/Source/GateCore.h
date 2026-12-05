// PsyGate core: 16 step trance gate, locked to the host position (JUCE free).
#pragma once
#include "SaDsp.h"

namespace gate {

struct Params {
    float lvl[16];                 // step levels 0..1
    int len = 16;                  // pattern length in steps (1..16)
    double stepsPerBeat = 4.0;     // 4 = 1/16 notes
    float attackMs = 2.0f, releaseMs = 25.0f;
    float depth = 1.0f;            // 1 = closed steps are silent, 0 = no gating
    float gateLen = 1.0f;          // fraction of each step that is open
    float swing = 0.0f;            // 0..1
    int offset = 0;                // shift pattern by N steps
    float shape = 0.0f;            // -1 = pluck (each step decays), 0 = flat, +1 = swell (each step ramps up)
    float mix = 1.0f;
    Params() { for (auto& l : lvl) l = 1.0f; }
};

// position inside the pattern: which step and how far into it (0..1). Swing delays every 2nd step.
inline void locate(double ppq, const Params& p, int& step, float& frac) {
    double s = ppq * p.stepsPerBeat - p.offset;
    const double pair = std::floor(s / 2.0), f = s / 2.0 - pair;
    const double b = 0.5 + 0.25 * sa::clampf(p.swing, 0.0f, 1.0f);
    int idx; double fr;
    if (f < b) { idx = (int) pair * 2; fr = f / b; } else { idx = (int) pair * 2 + 1; fr = (f - b) / (1.0 - b); }
    const int L = std::max(1, std::min(16, p.len));
    step = ((idx % L) + L) % L; frac = (float) fr;
}

class Gate {
public:
    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { gain = 1.0f; first = true; }
    int currentStep() const { return lastStep; }
    // ppq0 = position of the first sample in quarter notes
    void process(float* L, float* R, int n, const Params& p, double ppq0, double bpm) {
        const double spq = sr * 60.0 / std::max(20.0, bpm);
        const float aA = p.attackMs <= 0.01f ? 1.0f : (float) (1.0 - std::exp(-1.0 / (p.attackMs * 0.001 * sr)));
        const float aR = p.releaseMs <= 0.01f ? 1.0f : (float) (1.0 - std::exp(-1.0 / (p.releaseMs * 0.001 * sr)));
        if (first) { depthSm.snap(sa::clampf(p.depth, 0.0f, 1.0f)); mixSm.snap(p.mix); first = false; }
        depthSm.set(sr, 10.0); mixSm.set(sr, 10.0);
        for (int i = 0; i < n; ++i) {
            int step; float frac;
            locate(ppq0 + (double) i / spq, p, step, frac);
            lastStep = step;
            float t = sa::clampf(p.lvl[step], 0.0f, 1.0f);
            if (p.shape < 0.0f) t *= 1.0f + p.shape * frac;
            else if (p.shape > 0.0f) t *= (1.0f - p.shape) + p.shape * frac;
            if (frac > p.gateLen) t = 0.0f;
            const float floorG = 1.0f - depthSm.next(sa::clampf(p.depth, 0.0f, 1.0f)), mixN = mixSm.next(p.mix);
            const float target = floorG + (1.0f - floorG) * t;
            gain += (target > gain ? aA : aR) * (target - gain);
            const float g = (1.0f - mixN) + mixN * gain;
            L[i] *= g; R[i] *= g;
        }
    }
    float lastGain() const { return gain; }
private:
    double sr = 44100.0; float gain = 1.0f; int lastStep = 0; bool first = true; sa::Smooth depthSm, mixSm;
};

// pattern strings: 'X' = 1.0 (accent), 'x' = 0.7, '.' = 0
inline void fromString(const char* s, float* lvl) {
    for (int i = 0; i < 16; ++i) { const char c = s[i]; lvl[i] = c == 'X' ? 1.0f : (c == 'x' ? 0.7f : 0.0f); if (c == 0) { for (int j = i; j < 16; ++j) lvl[j] = 0.0f; break; } }
}

} // namespace gate
