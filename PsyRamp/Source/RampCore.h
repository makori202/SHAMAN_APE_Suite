// PsyRamp core: tempo-locked filter movement (JUCE free).
//  RISE: once per phrase, in the last N bars the filter sweeps from Start to End (then snaps back at the next phrase).
//  LFO : cutoff follows a tempo-synced shape (sine, triangle, saws, square, 16 random steps). Good for acid and pads.
#pragma once
#include "SaDsp.h"

namespace ramp {

enum Mode { Rise = 0, Lfo = 1 };
enum Type { LP = 0, HP = 1, BP = 2 };
enum Shape { Sine = 0, Tri, SawDown, SawUp, Square, Steps };

struct Params {
    int mode = Rise, type = HP;
    // Rise
    double phraseBars = 8.0, riseBars = 8.0, offsetBars = 0.0;
    float startHz = 20.0f, endHz = 2000.0f;
    float curve = 0.0f;                  // -1..1, > 0 = slow start and fast finish
    bool hold = false;                   // keep the filter at Start before the ramp window (otherwise it is bypassed)
    float resRise = 0.0f;                // extra resonance reached at the end of the ramp
    // LFO
    double beatsPerCycle = 4.0;
    int shape = Sine;
    float centerHz = 1000.0f, octaves = 2.0f, stereo = 0.0f, glideMs = 0.0f;
    int seed = 1;
    // common
    float res = 0.2f, drive = 0.0f, mix = 1.0f;
};

inline double posMod(double a, double m) { const double r = std::fmod(a, m); return r < 0.0 ? r + m : r; }

// position in the phrase: t in bars, u = 0..1 progress through the ramp window (0 outside)
inline void risePos(double ppq, const Params& p, double& t, float& u, bool& inWindow) {
    const double ph = std::max(1.0, p.phraseBars), rb = std::max(0.25, std::min(p.riseBars, ph));
    t = posMod(ppq / 4.0 - p.offsetBars, ph);
    const double rs = ph - rb;
    if (t >= rs) { inWindow = true; u = (float) sa::clampf((float) ((t - rs) / rb), 0.0f, 1.0f); }
    else { inWindow = false; u = 0.0f; }
}

inline float rampFreq(float u, const Params& p) {
    const float s = std::max(20.0f, p.startHz), e = std::max(20.0f, p.endHz);
    const float g = std::pow(sa::clampf(u, 0.0f, 1.0f), std::pow(3.0f, sa::clampf(p.curve, -1.0f, 1.0f)));
    return s * std::pow(e / s, g);
}

inline float stepHash(int idx, int seed) {
    uint32_t x = (uint32_t) (idx + 1) * 2654435761u ^ (uint32_t) (seed + 7) * 40503u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5; x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return (float) (x >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

// cycles = position in LFO cycles (any real number); returns -1..1
inline float lfoValue(double cycles, int shape, int seed) {
    const float ph = (float) (cycles - std::floor(cycles));
    switch (shape) {
        case Sine:    return std::sin(2.0f * (float) sa::kPi * ph);
        case Tri:     return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
        case SawDown: return 1.0f - 2.0f * ph;
        case SawUp:   return 2.0f * ph - 1.0f;
        case Square:  return ph < 0.5f ? 1.0f : -1.0f;
        default:      return stepHash((int) std::floor(ph * 16.0f), seed);
    }
}

inline float lfoFreq(float v, const Params& p) {
    return sa::clampf(p.centerHz * std::pow(2.0f, p.octaves * v), 20.0f, 20000.0f);
}

class Filter {
public:
    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (int c = 0; c < 2; ++c) for (int s = 0; s < 2; ++s) f[c][s].reset(); active = 0.0f; glide[0] = glide[1] = 0.0f; haveGlide = false; }
    float currentFreq() const { return curFreq; }
    double currentPos() const { return curPos; }           // Rise: 0..1 through the phrase. LFO: 0..1 through the cycle.

    void process(float* L, float* R, int n, const Params& p, double ppq0, double bpm) {
        const double spq = sr * 60.0 / std::max(20.0, bpm);
        const float aAct = (float) (1.0 - std::exp(-1.0 / (0.005 * sr)));
        const float g = 1.0f + sa::clampf(p.drive, 0.0f, 1.0f) * 7.0f, makeup = 1.0f + sa::clampf(p.drive, 0.0f, 1.0f) * 0.6f;
        const bool drv = p.drive > 0.01f;
        for (int i = 0; i < n; ++i) {
            if ((i & 15) == 0) control(p, ppq0 + (double) i / spq);
            active += aAct * (targetActive - active);
            float* io[2] = { L + i, R + i };
            for (int c = 0; c < 2; ++c) {
                const float dry = *io[c];
                float x = drv ? std::tanh(dry * g) / g * makeup : dry;
                float lp, bp, hp, y;
                f[c][0].process(x, lp, bp, hp);
                if (p.type == LP) { f[c][1].process(lp, lp, bp, hp); y = lp; }
                else if (p.type == HP) { f[c][1].process(hp, lp, bp, hp); y = hp; }
                else { y = bp * (float) f[c][0].k; }
                const float w = p.mix * active;
                *io[c] = dry + w * (y - dry);
            }
        }
    }

private:
    void control(const Params& p, double ppq) {
        float freqL, freqR, resv = p.res;
        if (p.mode == Rise) {
            double t; float u; bool win;
            risePos(ppq, p, t, u, win);
            curPos = t / std::max(1.0, p.phraseBars);
            targetActive = (win || p.hold) ? 1.0f : 0.0f;
            freqL = freqR = rampFreq(win ? u : 0.0f, p);
            resv = sa::clampf(p.res + p.resRise * u, 0.0f, 1.0f);
        } else {
            const double cyc = ppq / std::max(0.0625, p.beatsPerCycle);
            curPos = cyc - std::floor(cyc);
            float vL = lfoValue(cyc, p.shape, p.seed), vR = lfoValue(cyc + 0.5 * sa::clampf(p.stereo, 0.0f, 1.0f), p.shape, p.seed);
            if (p.glideMs > 0.5f) {
                const float a = (float) (1.0 - std::exp(-16.0 / (p.glideMs * 0.001 * sr)));
                if (!haveGlide) { glide[0] = vL; glide[1] = vR; haveGlide = true; }
                glide[0] += a * (vL - glide[0]); glide[1] += a * (vR - glide[1]); vL = glide[0]; vR = glide[1];
            }
            targetActive = 1.0f;
            freqL = lfoFreq(vL, p); freqR = lfoFreq(vR, p);
        }
        curFreq = freqL;
        const double q = 0.707 + (double) resv * resv * 11.0;
        for (int c = 0; c < 2; ++c) {
            const double fr = c == 0 ? freqL : freqR;
            f[c][0].set(sr, fr, p.type == BP ? 0.6 + (double) resv * 10.0 : q);
            f[c][1].set(sr, fr, 0.707);
        }
    }
    double sr = 44100.0, curPos = 0.0; float curFreq = 1000.0f, active = 0.0f, targetActive = 0.0f, glide[2] = { 0, 0 }; bool haveGlide = false;
    sa::Svf f[2][2];
};

} // namespace ramp
