// PsyMorphFX core: an effect chain whose settings are morphed between 4 "corner" flavors with an XY position (JUCE free).
#pragma once
#include <array>
#include "SaDsp.h"

namespace morph {

enum { Cut, Res, Mode, Drive, Crush, Ring, RingHz, Phaser, PhRate, DlyMix, DlyFb, RevMix, RevSize, Width, kN };
using Vec = std::array<float, kN>;
struct Flavor { const char* name; Vec v; const char* tip; };

inline const std::vector<Flavor>& flavors() {
    static const std::vector<Flavor> f = {
        //                 Cut   Res   Mode  Drive Crush Ring  RngHz Phsr  PhRt  DlyMx DlyFb RevMx RevSz Width
        { "Clean",         { 1.00f, 0.10f, 0.00f, 0.00f, 0.00f, 0.00f, 0.50f, 0.00f, 0.30f, 0.00f, 0.30f, 0.00f, 0.50f, 0.50f }, "Nothing added. Use it as the calm corner." },
        { "Cosmic Echo",   { 0.85f, 0.20f, 0.00f, 0.00f, 0.00f, 0.00f, 0.50f, 0.25f, 0.30f, 0.55f, 0.68f, 0.45f, 0.80f, 0.80f }, "Long, wide echoes with a shimmer of phaser and space." },
        { "Acid Sweep",    { 0.50f, 0.60f, 0.25f, 0.30f, 0.00f, 0.00f, 0.50f, 0.00f, 0.30f, 0.15f, 0.30f, 0.10f, 0.40f, 0.50f }, "Squelchy resonant filter with a little drive. Move through it for acid sweeps." },
        { "Ring Madness", { 0.85f, 0.25f, 0.00f, 0.10f, 0.00f, 0.50f, 0.55f, 0.35f, 0.50f, 0.15f, 0.40f, 0.15f, 0.50f, 0.70f }, "Metallic ring modulation, kept musical: robot and alien colour." },
        { "Deep Space",    { 0.30f, 0.20f, 0.62f, 0.00f, 0.00f, 0.00f, 0.50f, 0.15f, 0.20f, 0.35f, 0.55f, 0.90f, 0.95f, 0.90f }, "Huge dark reverb, thin and distant. Great for breakdowns." },
        { "Bit Storm",     { 0.80f, 0.25f, 0.00f, 0.35f, 0.45f, 0.10f, 0.40f, 0.00f, 0.30f, 0.10f, 0.30f, 0.10f, 0.40f, 0.50f }, "Crushed digital grit, tamed so it stays fun." },
        { "Phase Tunnel",  { 0.90f, 0.25f, 0.00f, 0.10f, 0.00f, 0.00f, 0.50f, 1.00f, 0.35f, 0.40f, 0.50f, 0.25f, 0.60f, 1.00f }, "Deep swirling phaser through a stereo delay. Psychedelic." },
        { "Dub Muffle",    { 0.25f, 0.35f, 0.00f, 0.15f, 0.00f, 0.00f, 0.50f, 0.00f, 0.30f, 0.70f, 0.78f, 0.40f, 0.70f, 0.60f }, "Dark, underwater dub echoes." },
        { "Radio Zap",     { 0.60f, 0.50f, 0.50f, 0.40f, 0.25f, 0.10f, 0.65f, 0.00f, 0.30f, 0.05f, 0.30f, 0.05f, 0.30f, 0.40f }, "Narrow band, lightly crushed, like a radio between stations." },
        { "Frozen Verb",   { 0.60f, 0.10f, 0.10f, 0.00f, 0.00f, 0.00f, 0.50f, 0.10f, 0.20f, 0.25f, 0.72f, 0.75f, 0.90f, 0.95f }, "Long frozen reverb and soft feedback." },
        { "Telephone",     { 0.55f, 0.50f, 0.50f, 0.20f, 0.30f, 0.00f, 0.50f, 0.00f, 0.30f, 0.00f, 0.30f, 0.00f, 0.30f, 0.00f }, "Thin mono band-pass voice." },
        { "Sweep Up",      { 0.65f, 0.55f, 1.00f, 0.30f, 0.00f, 0.00f, 0.50f, 0.20f, 0.30f, 0.25f, 0.50f, 0.35f, 0.60f, 0.70f }, "High-pass with resonance. Move it for a classic riser sweep." },
    };
    return f;
}

inline Vec blend(const Vec& bl, const Vec& br, const Vec& tl, const Vec& tr, float x, float y) {
    x = sa::clampf(x, 0.0f, 1.0f); y = sa::clampf(y, 0.0f, 1.0f);
    const float wbl = (1 - x) * (1 - y), wbr = x * (1 - y), wtl = (1 - x) * y, wtr = x * y;
    Vec o; for (int i = 0; i < kN; ++i) o[(size_t) i] = bl[(size_t) i] * wbl + br[(size_t) i] * wbr + tl[(size_t) i] * wtl + tr[(size_t) i] * wtr;
    return o;
}

// automatic movement of the XY puck. phase 0..1 per cycle.
inline void motion(int mode, float phase, float depth, float cx, float cy, float& x, float& y) {
    const float tw = 2.0f * (float) sa::kPi * phase, r = 0.5f * depth;
    x = cx; y = cy;
    switch (mode) {
        case 1: x = cx + r * std::sin(tw); y = cy + r * std::cos(tw); break;                                        // circle
        case 2: x = cx + r * std::sin(tw); y = cy + r * std::sin(2.0f * tw); break;                                // figure 8
        case 3: x = cx + r * (0.6f * std::sin(tw) + 0.4f * std::sin(2.718f * tw + 1.0f));                          // wander
                y = cy + r * (0.6f * std::sin(1.618f * tw + 2.0f) + 0.4f * std::sin(3.14f * tw)); break;
        case 4: x = cx + r * std::sin(tw); break;                                                                  // left-right
        case 5: y = cy + r * std::sin(tw); break;                                                                  // up-down
        case 6: x = cx + r * std::sin(tw); y = cy + r * std::sin(tw); break;                                       // diagonal
        default: break;
    }
    x = sa::clampf(x, 0.0f, 1.0f); y = sa::clampf(y, 0.0f, 1.0f);
}

struct Params {
    Vec v = flavors()[0].v;
    double bpm = 140.0;
    int delayDiv = 1;                 // 0 1/4  1 1/8  2 1/8.  3 1/16  4 1/4.  5 1/2
    float mix = 1.0f, outDb = 0.0f, glideMs = 30.0f;
    float intensity = 0.7f;           // 0 = every corner sounds like Clean, 1 = full corner flavors
};
inline double delayQuarters(int d) { static const double q[6] = { 1.0, 0.5, 0.75, 0.25, 1.5, 2.0 }; return q[std::max(0, std::min(5, d))]; }

class Engine {
public:
    void prepare(double sampleRate) {
        sr = sampleRate;
        for (auto& c : ch) { c.svf.reset(); for (auto& z : c.ap) z = { 0.0f, 0.0f }; c.dly.init((int) (sr * 2.6)); c.dly.clear(); c.hold = 0.0f; c.cnt = 0.0f; c.fbLp = 0.0f; }
        verb.prepare(sr); ringPh = 0.0; lfoPh[0] = 0.0; lfoPh[1] = 0.25; first = true; for (auto& c : ch) c.phFb = 0.0f;
    }
    void process(float* L, float* R, int n, const Params& p) {
        float* io[2] = { L, R };
        if (first) { for (int i = 0; i < kN; ++i) sm[(size_t) i].snap(p.v[(size_t) i]); dlySm.snap((float) (delayQuarters(p.delayDiv) * 60.0 / std::max(20.0, p.bpm) * sr)); outSm.snap(sa::dbToLin(p.outDb)); mixSm.snap(p.mix); first = false; }
        for (auto& s : sm) s.set(sr, p.glideMs);
        dlySm.set(sr, 120.0); outSm.set(sr, 15.0); mixSm.set(sr, 15.0);
        const float outTarget = sa::dbToLin(p.outDb);
        for (int i = 0; i < n; ++i) {
            float v[kN]; for (int k = 0; k < kN; ++k) v[k] = sm[(size_t) k].next(p.v[(size_t) k]);
            if ((i & 7) == 0) updateCoefs(v);
            const float outG = outSm.next(outTarget), mixNow = mixSm.next(p.mix);
            const float dlySamples = dlySm.next((float) (delayQuarters(p.delayDiv) * 60.0 / std::max(20.0, p.bpm) * sr));
            const float drive = 1.0f + v[Drive] * 12.0f, driveComp = 1.0f / (1.0f + v[Drive] * 0.6f);
            ringPh += ringHz / sr; if (ringPh >= 1.0) ringPh -= 1.0;
            const float carrier = std::sin(2.0f * (float) sa::kPi * (float) ringPh);
            float dry[2], x[2];
            for (int c = 0; c < 2; ++c) {
                auto& st = ch[c]; dry[c] = io[c][i]; float s = dry[c];
                float lp, bp, hp; st.svf.process(s, lp, bp, hp);                                   // filter, LP -> BP -> HP
                s = lp * wl + bp * wb * 1.3f + hp * wh;
                if (v[Drive] > 0.002f) s = std::tanh(s * drive) * driveComp;                        // drive
                if (v[Crush] > 0.01f) {                                                             // bit + rate crush
                    st.cnt += 1.0f; if (st.cnt >= rateDiv) { st.cnt -= rateDiv; st.hold = std::round(s / bitStep) * bitStep; }
                    const float a = std::min(1.0f, v[Crush] * 6.0f); s = s * (1.0f - a) + st.hold * a;
                }
                s = s * (1.0f - v[Ring]) + s * carrier * v[Ring];                                   // ring modulation
                x[c] = s;
            }
            for (int c = 0; c < 2; ++c) {                                                           // phaser (4 all-pass, LFO 90 degrees apart L/R)
                auto& st = ch[c];
                if (v[Phaser] > 0.005f) {
                    float y = x[c] + st.phFb * 0.5f * v[Phaser];
                    for (auto& z : st.ap) { const float o = -apCoef[c] * y + z.x + apCoef[c] * z.y; z.x = y; z.y = o; y = o; }
                    st.phFb = y; x[c] = x[c] + y * v[Phaser] * 0.8f; x[c] *= 1.0f / (1.0f + 0.4f * v[Phaser]);
                }
            }
            float outS[2];                                                                          // ping-pong delay
            if (v[DlyMix] > 0.005f) {
                const float fb = std::min(0.92f, v[DlyFb] * 0.95f);
                const float tapL = ch[0].dly.tap(dlySamples), tapR = ch[1].dly.tap(dlySamples);
                ch[0].fbLp += 0.55f * (tapR - ch[0].fbLp); ch[1].fbLp += 0.55f * (tapL - ch[1].fbLp);   // cross feedback, darkened
                ch[0].dly.push(x[0] + ch[0].fbLp * fb); ch[1].dly.push(x[1] + ch[1].fbLp * fb);
                outS[0] = x[0] + tapL * v[DlyMix]; outS[1] = x[1] + tapR * v[DlyMix];
            } else { ch[0].dly.push(x[0]); ch[1].dly.push(x[1]); outS[0] = x[0]; outS[1] = x[1]; }
            if (v[RevMix] > 0.005f) {                                                               // reverb
                float rl, rr; verb.process(outS[0], outS[1], v[RevSize], 0.3f, rl, rr);
                outS[0] += rl * v[RevMix] * 1.4f; outS[1] += rr * v[RevMix] * 1.4f;
            }
            const float m = 0.5f * (outS[0] + outS[1]), sd = 0.5f * (outS[0] - outS[1]) * (2.0f * v[Width]);   // width: 0.5 = unchanged
            outS[0] = m + sd; outS[1] = m - sd;
            for (int c = 0; c < 2; ++c) {
                float w = outS[c] * outG;                                                           // soft safety limit on the effect part only: mix 0 stays the untouched dry signal
                const float a = std::fabs(w);
                if (a > 0.95f) w = (w < 0 ? -1.0f : 1.0f) * (0.95f + 0.05f * std::tanh((a - 0.95f) / 0.05f));
                float o = dry[c] * (1.0f - mixNow) * outG + w * mixNow;
                if (!std::isfinite(o)) o = 0.0f;
                io[c][i] = o;
            }
        }
    }
private:
    void updateCoefs(const float* v) {
        const double cut = 30.0 * std::pow(18000.0 / 30.0, (double) v[Cut]), q = 0.6 + (double) v[Res] * v[Res] * 14.0;
        ch[0].svf.set(sr, cut, q); ch[1].svf.set(sr, cut, q);
        const float m = v[Mode]; wl = std::max(0.0f, 1.0f - 2.0f * m); wb = 1.0f - std::fabs(2.0f * m - 1.0f); wh = std::max(0.0f, 2.0f * m - 1.0f);
        ringHz = 20.0 * std::pow(100.0, (double) v[RingHz]);
        rateDiv = 1.0f + v[Crush] * 30.0f; const float bits = 16.0f - v[Crush] * 12.0f; bitStep = std::pow(2.0f, 1.0f - bits);
        const double rate = 0.05 * std::pow(160.0, (double) v[PhRate]);
        for (int c = 0; c < 2; ++c) {
            lfoPh[c] += rate / sr * 8.0; if (lfoPh[c] >= 1.0) lfoPh[c] -= 1.0;
            const double f = 300.0 * std::pow(4000.0 / 300.0, 0.5 + 0.5 * std::sin(2.0 * sa::kPi * lfoPh[c])), t = std::tan(sa::kPi * f / sr);
            apCoef[c] = (float) ((t - 1.0) / (t + 1.0));
        }
    }
    struct Ap { float x = 0.0f, y = 0.0f; };
    struct Chan { sa::Svf svf; Ap ap[4]; sa::DelayLine dly; float hold = 0.0f, cnt = 0.0f, fbLp = 0.0f, phFb = 0.0f; };
    Chan ch[2]; sa::Verb verb; std::array<sa::Smooth, kN> sm; sa::Smooth dlySm, outSm, mixSm;
    double sr = 44100.0, ringPh = 0.0, lfoPh[2] = { 0.0, 0.25 }, ringHz = 200.0; bool first = true;
    float wl = 1, wb = 0, wh = 0, rateDiv = 1, bitStep = 1.0e-4f, apCoef[2] = { 0, 0 };
};

} // namespace morph
