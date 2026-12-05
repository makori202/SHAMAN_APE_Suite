// PsyEcho core: tempo-synced ping-pong delay that ducks while the dry sound plays (JUCE free).
// The repeats sit back while the lead plays and come up in the gaps. Low and high cut sit inside
// the feedback loop, so every repeat gets thinner and darker and the low end stays clean.
#pragma once
#include "SaDsp.h"

namespace echo {

// note values in quarter-note beats: 1/16, 1/8T, 1/8, 3/16 (dotted 1/8), 1/4T, 1/4, 3/8 (dotted 1/4), 1/2
constexpr int kNumTimes = 8;
inline float beatsFor(int idx) {
    static const float b[kNumTimes] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f };
    return b[idx < 0 ? 0 : (idx >= kNumTimes ? kNumTimes - 1 : idx)];
}

struct Params {
    int time = 3;                 // index into beatsFor (default 3/16)
    float feedback = 0.45f;       // 0..0.95
    bool pingPong = true;
    float lowCutHz = 250.0f, highCutHz = 6000.0f;
    float duck = 0.6f;            // 0..1: how much the repeats drop while the dry sound plays
    float duckReleaseMs = 250.0f; // how fast the repeats come back after the dry sound stops
    float wobble = 0.0f;          // 0..1: slow tape-like drift of the delay time
    float mix = 0.35f, outDb = 0.0f;
};

class Echo {
public:
    static constexpr double kMaxSeconds = 4.5;     // 1/2 note at 27 BPM

    void prepare(double sampleRate) {
        sr = sampleRate;
        for (auto& c : ch) { c.line.init((int) (sr * kMaxSeconds) + 8); c.line.clear(); c.hp.reset(); c.lp.reset(); }
        env = 0.0f; lfo = 0.0; lastLow = lastHigh = -1.0f; first = true;
        timeSm.set(sr, 60.0); fbSm.set(sr, 20.0); mixSm.set(sr, 20.0); outSm.set(sr, 20.0); duckG = 1.0f;
    }

    static double delaySamples(int timeIdx, double bpm, double sr) {
        bpm = std::max(20.0, std::min(400.0, bpm));
        return std::min((double) beatsFor(timeIdx) * 60.0 / bpm * sr, kMaxSeconds * sr);
    }

    // L/R in place. bpm comes from the host.
    void process(float* L, float* R, int n, const Params& p, double bpm) {
        if (p.lowCutHz != lastLow || p.highCutHz != lastHigh) {
            for (auto& c : ch) { c.hp.highpass(sr, std::max(20.0f, p.lowCutHz)); c.lp.lowpass(sr, std::max(p.lowCutHz + 100.0f, p.highCutHz)); }
            lastLow = p.lowCutHz; lastHigh = p.highCutHz;
        }
        const float target = (float) delaySamples(p.time, bpm, sr);
        const float fbT = sa::clampf(p.feedback, 0.0f, 0.95f), mixT = sa::clampf(p.mix, 0.0f, 1.0f), outT = sa::dbToLin(p.outDb);
        if (first) { timeSm.snap(target); fbSm.snap(fbT); mixSm.snap(mixT); outSm.snap(outT); first = false; }
        const float envAtk = (float) (1.0 - std::exp(-1.0 / (0.001 * sr)));     // detector: 1 ms up, 10 ms down
        const float envRel = (float) (1.0 - std::exp(-1.0 / (0.010 * sr)));
        const float gAtk = (float) (1.0 - std::exp(-1.0 / (0.004 * sr)));       // repeats go down in 4 ms
        const float gRel = (float) (1.0 - std::exp(-1.0 / (std::max(10.0f, p.duckReleaseMs) * 0.001 * sr)));   // and come back at Release speed
        const double lfoInc = 0.35 / sr;                                   // 0.35 Hz drift
        const float wobbleDepth = sa::clampf(p.wobble, 0.0f, 1.0f) * 0.004f * (float) sr;   // up to 4 ms
        float pk = 0.0f;

        for (int i = 0; i < n; ++i) {
            const float inL = L[i], inR = R[i];
            // envelope of the dry sound (fast attack, adjustable release)
            const float a = std::max(std::fabs(inL), std::fabs(inR));
            env += (a > env ? envAtk : envRel) * (a - env);
            // full duck once the dry is above about -12 dBFS, nothing below about -48 dBFS
            const float envDb = sa::linToDb(env);
            const float amount = sa::clampf((envDb + 48.0f) / 36.0f, 0.0f, 1.0f);
            const float duckT = sa::dbToLin(-30.0f * sa::clampf(p.duck, 0.0f, 1.0f) * amount);
            duckG += (duckT < duckG ? gAtk : gRel) * (duckT - duckG);

            float d = timeSm.next(target);
            if (wobbleDepth > 0.0f) { lfo += lfoInc; if (lfo >= 1.0) lfo -= 1.0; d += wobbleDepth * (0.5f + 0.5f * (float) std::sin(2.0 * sa::kPi * lfo)); }
            const float fb = fbSm.next(fbT), mix = mixSm.next(mixT), outG = outSm.next(outT);

            const float tapL = ch[0].line.tap(d - 1.0f), tapR = ch[1].line.tap(d - 1.0f);   // read before write: tap(k) is k+1 samples old
            float wL, wR;
            if (p.pingPong) {                     // mono in on the left, then bounce L -> R -> L
                wL = 0.5f * (inL + inR) + fb * tapR;
                wR = fb * tapL;
            } else {
                wL = inL + fb * tapL;
                wR = inR + fb * tapR;
            }
            // filters inside the loop; tanh keeps a runaway loop bounded
            wL = std::tanh(ch[0].lp.process(ch[0].hp.process(wL)));
            wR = std::tanh(ch[1].lp.process(ch[1].hp.process(wR)));
            ch[0].line.push(wL); ch[1].line.push(wR);

            const float wetL = tapL * duckG, wetR = tapR * duckG;
            const float dryG = mix <= 0.5f ? 1.0f : 2.0f * (1.0f - mix), wetG = mix >= 0.5f ? 1.0f : 2.0f * mix;
            L[i] = (inL * dryG + wetL * wetG) * outG;
            R[i] = (inR * dryG + wetR * wetG) * outG;
            pk = std::max(pk, std::max(std::fabs(wetL), std::fabs(wetR)));
        }
        lastDuckDb = -sa::linToDb(duckG);
        lastWetPeak = pk;
    }

    float lastDuckDb = 0.0f, lastWetPeak = 0.0f;   // for the meter

private:
    struct Chan { sa::DelayLine line; sa::Biquad hp, lp; };
    Chan ch[2];
    double sr = 44100.0, lfo = 0.0;
    float env = 0.0f, duckG = 1.0f, lastLow = -1.0f, lastHigh = -1.0f; bool first = true;
    sa::Smooth timeSm, fbSm, mixSm, outSm;
};

} // namespace echo
