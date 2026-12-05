// PsyClip core: oversampled master clipper with a hard ceiling guard (JUCE free).
#pragma once
#include "SaDsp.h"

namespace clip {

enum Shape { Hard, Soft, Smooth, kNumShapes };

struct Params {
    float driveDb = 0.0f, ceilingDb = -0.3f, knee = 0.5f, mix = 1.0f, outDb = 0.0f;
    float lowProtectHz = 0.0f;                 // 0 = off; else distortion is kept above this frequency (bass stays clean)
    int shape = Soft, oversample = 2;          // oversample: 1, 2 or 4
};

// transfer curve, input already scaled so that 1.0 = ceiling
inline float curve(float x, int shape, float knee) {
    const float a = std::fabs(x), s = x < 0 ? -1.0f : 1.0f;
    switch (shape) {
        case Hard: return a > 1.0f ? s : x;
        case Soft: {                                        // linear up to 'start', then tanh into the ceiling
            const float st = 1.0f - 0.9f * sa::clampf(knee, 0.0f, 1.0f);   // knee 0 = hard-ish, 1 = starts at 0.1
            if (a <= st) return x;
            const float r = 1.0f - st; return s * (st + r * std::tanh((a - st) / r));
        }
        default: {                                          // Smooth: cubic soft clip x - x^3/3 scaled, reaches 1.0 at 1.5
            const float v = sa::clampf(x / 1.5f, -1.0f, 1.0f); return 1.5f * (v - v * v * v / 3.0f);
        }
    }
}

// 2x oversampling stage: windowed sinc halfband-ish FIR, linear phase
class Stage2x {
public:
    static constexpr int N = 33;                 // taps (odd)
    static constexpr int latency = (N - 1) / 2;  // in samples at the high rate, for EACH of up and down
    Stage2x() {
        for (int i = 0; i < N; ++i) {
            const double m = i - (N - 1) / 2.0, x = m * 0.5;                          // cutoff at fs_high/4
            const double sinc = (std::fabs(m) < 1e-9) ? 0.5 : std::sin(sa::kPi * x) / (sa::kPi * m);
            const double w = 0.42 - 0.5 * std::cos(2 * sa::kPi * i / (N - 1)) + 0.08 * std::cos(4 * sa::kPi * i / (N - 1));
            h[i] = (float) (sinc * w * 2.0);
        }
        double s = 0; for (int i = 0; i < N; ++i) s += h[i]; for (int i = 0; i < N; ++i) h[i] = (float) (h[i] / s);   // unity DC gain
        reset();
    }
    void reset() { std::fill(upz, upz + N, 0.0f); std::fill(dnz, dnz + N, 0.0f); up = dn = 0; }
    // one input sample -> two samples at the high rate
    void upsample(float x, float& o0, float& o1) { o0 = firUp(x); o1 = firUp(0.0f); o0 *= 2.0f; o1 *= 2.0f; }
    // two samples at the high rate -> one at the low rate
    float downsample(float a, float b) { const float r = firDn(a); firDn(b); return r; }
private:
    float firUp(float x) { upz[up] = x; float acc = 0; int j = up; for (int i = 0; i < N; ++i) { acc += h[i] * upz[j]; if (--j < 0) j = N - 1; } if (++up >= N) up = 0; return acc; }
    float firDn(float x) { dnz[dn] = x; float acc = 0; int j = dn; for (int i = 0; i < N; ++i) { acc += h[i] * dnz[j]; if (--j < 0) j = N - 1; } if (++dn >= N) dn = 0; return acc; }
    float h[N], upz[N], dnz[N]; int up = 0, dn = 0;
};

class Clipper {
public:
    void prepare(double sampleRate) { sr = sampleRate; lastHz = -1.0f; first = true; for (auto& c : ch) c.reset(); }
    static int latencySamples(int os) { return os == 2 ? Stage2x::latency : (os == 4 ? Stage2x::latency + Stage2x::latency / 2 : 0); }

    void process(float* L, float* R, int n, const Params& p) {
        float* io[2] = { L, R };
        const float driveT = sa::dbToLin(p.driveDb), ceil = sa::dbToLin(p.ceilingDb), outT = sa::dbToLin(p.outDb), invCeil = 1.0f / ceil;
        if (first) { for (auto& c : ch) { c.drvSm.snap(driveT); c.outSm.snap(outT); c.mixSm.snap(p.mix); } first = false; }
        for (auto& c : ch) { c.drvSm.set(sr, 12.0); c.outSm.set(sr, 12.0); c.mixSm.set(sr, 12.0); }
        const int os = (p.oversample >= 4) ? 4 : (p.oversample >= 2 ? 2 : 1);
        const int lat = latencySamples(os);
        float inPk = 0.0f, outPk = 0.0f;
        if (p.lowProtectHz != lastHz) { for (auto& c : ch) { c.hp1.highpass(sr, std::max(20.0f, p.lowProtectHz)); c.hp2.highpass(sr, std::max(20.0f, p.lowProtectHz)); c.lp1.lowpass(sr, std::max(20.0f, p.lowProtectHz)); c.lp2.lowpass(sr, std::max(20.0f, p.lowProtectHz)); } lastHz = p.lowProtectHz; }
        for (int c = 0; c < 2; ++c) {
            auto& st = ch[c];
            for (int i = 0; i < n; ++i) {
                const float dry = io[c][i];
                st.dryDly.push(dry);
                const float drive = st.drvSm.next(driveT), outG = st.outSm.next(outT), mixN = st.mixSm.next(p.mix);
                const float x = dry * drive * invCeil;
                inPk = std::max(inPk, std::fabs(x));
                float y;
                if (os == 1) y = curve(x, p.shape, p.knee);
                else if (os == 2) {
                    float a, b; st.s1.upsample(x, a, b);
                    y = st.s1.downsample(curve(a, p.shape, p.knee), curve(b, p.shape, p.knee));
                } else {
                    float a, b; st.s1.upsample(x, a, b);                  // base -> 2x
                    float a0, a1, b0, b1; st.s2.upsample(a, a0, a1); st.s2.upsample(b, b0, b1);   // 2x -> 4x
                    const float ya = st.s2.downsample(curve(a0, p.shape, p.knee), curve(a1, p.shape, p.knee));
                    const float yb = st.s2.downsample(curve(b0, p.shape, p.knee), curve(b1, p.shape, p.knee));
                    y = st.s1.downsample(ya, yb);
                }
                if (p.lowProtectHz > 0.0f) {                              // keep the low end clean: only the added distortion above the cutoff is used
                    // below the cutoff the signal is NOT driven or clipped (LR4 split): bass stays clean, only the highs get loud
                    const float lowDry = st.lp2.process(st.lp1.process(st.dryDly.tap((float) lat) * invCeil));
                    y = lowDry + st.hp2.process(st.hp1.process(y));
                }
                y = sa::clampf(y, -1.0f, 1.0f);                           // ceiling guard: no sample can pass the ceiling
                outPk = std::max(outPk, std::fabs(y));
                const float wet = y * ceil;
                const float d = st.dryDly.tap((float) lat + 0.0f) ;
                io[c][i] = ((lat == 0 ? dry : d) * (1.0f - mixN) + wet * mixN) * outG;
            }
        }
        lastReductionDb = outPk > 1.0e-6f ? std::max(0.0f, sa::linToDb(inPk / std::max(outPk, 1.0e-6f))) : 0.0f;
    }
    float lastReductionDb = 0.0f;
private:
    struct Chan { sa::Smooth drvSm, outSm, mixSm; Stage2x s1, s2; sa::Biquad hp1, hp2, lp1, lp2; sa::DelayLine dryDly; Chan() { dryDly.init(256); } void reset() { s1.reset(); s2.reset(); hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); dryDly.clear(); } };
    Chan ch[2]; double sr = 44100.0; float lastHz = -1.0f; bool first = true;
};

} // namespace clip
