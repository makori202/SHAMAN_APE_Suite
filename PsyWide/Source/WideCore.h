// PsyWide core: 3 band stereo imager. Low band can be forced mono (sub safe). JUCE free.
#pragma once
#include "SaDsp.h"

namespace wide {

struct Params {
    float xoverLow = 150.0f, xoverHigh = 4500.0f;
    float widthLow = 0.0f, widthMid = 1.0f, widthHigh = 1.2f;   // 0 = mono, 1 = as is, 2 = double side
    float balance = 0.0f;                                        // -1 .. +1
    float midGainDb = 0.0f, sideGainDb = 0.0f;                   // global mid / side trim
    float stereoize = 0.0f;                                      // 0..1 adds a delayed copy of the mid/high mono into the SIDE (mono safe)
    float mix = 1.0f;
    float outDb = 0.0f;
};

class Imager {
public:
    Imager() { dly.init(4096); }
    void prepare(double sampleRate) { sr = sampleRate; dly.clear(); for (auto& c : ch) { c.hi.reset(); c.lo.reset(); c.apLo.reset(); } lastHigh = lastLow = -1.0f; first = true; }
    void reset() { for (auto& c : ch) { c.hi.reset(); c.lo.reset(); c.apLo.reset(); } }

    void process(float* L, float* R, int n, const Params& p) {
        if (p.xoverHigh != lastHigh || p.xoverLow != lastLow) {
            for (auto& c : ch) { c.hi.set(sr, p.xoverHigh); c.lo.set(sr, p.xoverLow); c.apLo.set(sr, p.xoverLow); }
            lastHigh = p.xoverHigh; lastLow = p.xoverLow;
        }
        const float tgt[9] = { p.widthLow, p.widthMid, p.widthHigh, p.balance, sa::dbToLin(p.midGainDb), sa::dbToLin(p.sideGainDb), sa::dbToLin(p.outDb), p.stereoize, p.mix };
        if (first) { for (int k = 0; k < 9; ++k) sm[k].snap(tgt[k]); first = false; }
        for (auto& s : sm) s.set(sr, 12.0);                       // smooth every control: no zipper noise when you automate or drag a knob
        const float decoDelay = std::min(4000.0f, (float) (0.016 * sr));   // 16 ms at any sample rate
        for (int i = 0; i < n; ++i) {
            float v[9]; for (int k = 0; k < 9; ++k) v[k] = sm[k].next(tgt[k]);
            const float w[3] = { v[0], v[1], v[2] }, midG = v[4], sideG = v[5], outG = v[6], stz = v[7], mixN = v[8];
            const float bl = v[3] <= 0.0f ? 1.0f : 1.0f - v[3], br = v[3] >= 0.0f ? 1.0f : 1.0f + v[3];
            const float in[2] = { L[i], R[i] };
            float band[2][3];
            for (int c = 0; c < 2; ++c) {
                float rest, hi, lo, mid, aLo, aHi;
                ch[c].hi.split(in[c], rest, hi);                  // split at the high crossover
                ch[c].lo.split(rest, lo, mid);                    // then split the rest at the low crossover
                ch[c].apLo.split(hi, aLo, aHi);                   // all-pass (lo+hi) keeps the high band in phase with the others
                band[c][0] = lo; band[c][1] = mid; band[c][2] = aLo + aHi;
            }
            float oL = 0.0f, oR = 0.0f;
            float mh = 0.5f * (band[0][1] + band[1][1] + band[0][2] + band[1][2]);   // mono of mid+high only (bass untouched)
            dly.push(mh);
            const float deco = dly.tap(decoDelay) * stz;
            for (int b = 0; b < 3; ++b) {
                const float m = 0.5f * (band[0][b] + band[1][b]) * midG, s = 0.5f * (band[0][b] - band[1][b]) * w[b] * sideG;
                oL += m + s; oR += m - s;
            }
            oL += deco * sideG; oR -= deco * sideG;      // side-only: cancels in mono
            oL *= bl * outG; oR *= br * outG;
            L[i] = in[0] * (1.0f - mixN) + oL * mixN;
            R[i] = in[1] * (1.0f - mixN) + oR * mixN;
            // meters
            const double l = oL, r = oR;
            sLL += l * l; sRR += r * r; sLR += l * r;
        }
    }
    // correlation of the output since the last call (-1 .. +1), then resets the accumulators
    float takeCorrelation() {
        const double d = std::sqrt(sLL * sRR);
        const float c = d > 1.0e-12 ? (float) (sLR / d) : 1.0f;
        sLL = sRR = sLR = 0.0; return c;
    }
private:
    struct Chain { sa::LR4 hi, lo, apLo; };
    sa::Smooth sm[9]; bool first = true;
    sa::DelayLine dly;
    Chain ch[2]; double sr = 44100.0; float lastHigh = -1.0f, lastLow = -1.0f;
    double sLL = 0, sRR = 0, sLR = 0;
};

} // namespace wide
