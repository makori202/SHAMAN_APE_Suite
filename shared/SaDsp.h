// SHAMAN APE shared DSP helpers (no JUCE, unit-testable).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sa {
constexpr double kPi = 3.14159265358979323846;
inline float dbToLin(float d) { return std::pow(10.0f, d / 20.0f); }
inline float linToDb(float l) { return 20.0f * std::log10(std::max(l, 1.0e-9f)); }
inline float clampf(float x, float lo, float hi) { return std::max(lo, std::min(hi, x)); }

// Replace NaN, Inf and absurd values (>1e6) in an input block with silence, so one bad upstream plug-in cannot kill our filters for good.
inline void scrub(float* x, int n) { for (int i = 0; i < n; ++i) if (!(std::fabs(x[i]) < 1.0e6f)) x[i] = 0.0f; }

struct Rng {                                 // xorshift32, deterministic
    uint32_t s;
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 8388608.0f) - 1.0f; }        // -1..1
    float pos() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }               // 0..1
};

struct Smooth {                              // one pole parameter smoother
    float v = 0.0f, a = 1.0f;
    void set(double sr, double ms) { a = ms <= 0.0 ? 1.0f : (float) (1.0 - std::exp(-1.0 / (ms * 0.001 * sr))); }
    void snap(float x) { v = x; }
    float next(float target) { v += a * (target - v); return v; }
};

struct Biquad {                              // RBJ, transposed direct form II
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process(float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
    void set(double nb0, double nb1, double nb2, double a0, double na1, double na2) { b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0; }
    void lowpass(double sr, double f, double q = 0.70710678) {
        f = std::min(f, sr * 0.49); const double w = 2 * kPi * f / sr, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double sr, double f, double q = 0.70710678) {
        f = std::min(f, sr * 0.49); const double w = 2 * kPi * f / sr, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(double sr, double f, double q) {          // constant 0 dB peak gain
        f = std::min(f, sr * 0.49); const double w = 2 * kPi * f / sr, c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
};

struct LR4 {                                 // Linkwitz-Riley 4th order split
    Biquad lp[2], hp[2];
    void set(double sr, double f) { for (auto& b : lp) b.lowpass(sr, f); for (auto& b : hp) b.highpass(sr, f); }
    void reset() { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); }
    void split(float x, float& lo, float& hi) { lo = lp[1].process(lp[0].process(x)); hi = hp[1].process(hp[0].process(x)); }
};

// Zero delay feedback state variable filter (TPT). Outputs LP, BP, HP at once.
struct Svf {
    double ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void reset() { ic1 = ic2 = 0; }
    void set(double sr, double f, double q) {
        f = std::max(10.0, std::min(f, sr * 0.45)); q = std::max(0.5, q);
        g = std::tan(kPi * f / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void process(float x, float& lp, float& bp, float& hp) {
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        bp = (float) v1; lp = (float) v2; hp = (float) (x - k * v1 - v2);
    }
};

struct DelayLine {                            // fractional delay (linear interpolation)
    std::vector<float> buf; int w = 0;
    void init(int maxSamples) { buf.assign((size_t) std::max(4, maxSamples + 4), 0.0f); w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
    void push(float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    float tap(float d) const {
        const int n = (int) buf.size(); d = std::max(1.0f, std::min(d, (float) (n - 3)));
        const int di = (int) d; const float fr = d - (float) di;
        int i0 = w - 1 - di; while (i0 < 0) i0 += n;
        int i1 = i0 - 1; if (i1 < 0) i1 += n;
        return buf[(size_t) i0] * (1.0f - fr) + buf[(size_t) i1] * fr;
    }
};

// Freeverb style stereo room (4 combs + 2 all-pass per side). size 0..1 sets the decay.
class Verb {
public:
    void prepare(double sr) {
        const double k = sr / 44100.0;
        static const int cl[4] = { 1557, 1617, 1491, 1422 }, ap[2] = { 225, 556 };
        for (int c = 0; c < 2; ++c) {
            for (int i = 0; i < 4; ++i) { comb[c][i].buf.assign((size_t) ((cl[i] + c * 23) * k) + 8, 0.0f); comb[c][i].idx = 0; comb[c][i].store = 0.0f; }
            for (int i = 0; i < 2; ++i) { all[c][i].buf.assign((size_t) (ap[i] * k) + 8, 0.0f); all[c][i].idx = 0; }
        }
    }
    void process(float inL, float inR, float size, float damp, float& oL, float& oR) {
        const float fb = 0.70f + 0.26f * clampf(size, 0.0f, 1.0f), in = (inL + inR) * 0.15f;
        float* o[2] = { &oL, &oR };
        for (int c = 0; c < 2; ++c) {
            float s = 0.0f;
            for (auto& cb : comb[c]) {
                const float y = cb.buf[(size_t) cb.idx];
                cb.store = y * (1.0f - damp) + cb.store * damp;
                cb.buf[(size_t) cb.idx] = in + cb.store * fb;
                if (++cb.idx >= (int) cb.buf.size()) cb.idx = 0;
                s += y;
            }
            for (auto& a : all[c]) {
                const float b = a.buf[(size_t) a.idx], y = -s + b;
                a.buf[(size_t) a.idx] = s + b * 0.5f;
                if (++a.idx >= (int) a.buf.size()) a.idx = 0;
                s = y;
            }
            *o[c] = s;
        }
    }
private:
    struct Comb { std::vector<float> buf; int idx = 0; float store = 0.0f; };
    struct All { std::vector<float> buf; int idx = 0; };
    Comb comb[2][4]; All all[2][2];
};
} // namespace sa
