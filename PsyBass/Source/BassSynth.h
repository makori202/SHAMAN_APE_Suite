// PsyBass - DSP core (no JUCE dependency, unit-testable offline)
// Mono psy-bass synth: clean sine SUB + filtered/driven saw MID layer (high-passed above the split,
// so the two never fight below it), built-in kick ducking (BPM grid or sidechain).
// (c) SHAMAN APE
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pb {

constexpr double kPi = 3.14159265358979323846;
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }

//==============================================================================
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline float process(float x) {
        const double xd = x;
        const double y = b0 * xd + z1;
        z1 = b1 * xd - a1 * y + z2;
        z2 = b2 * xd - a2 * y;
        return (float) y;
    }
    void setLowpass(double sr, double fc, double q) {
        fc = clampd(fc, 5.0, sr * 0.45);
        const double w0 = 2.0 * kPi * fc / sr, cs = std::cos(w0), sn = std::sin(w0);
        const double al = sn / (2.0 * q), a0 = 1.0 + al;
        b0 = ((1.0 - cs) * 0.5) / a0; b1 = (1.0 - cs) / a0; b2 = b0;
        a1 = (-2.0 * cs) / a0; a2 = (1.0 - al) / a0;
    }
    void setBandpass(double sr, double fc, double q) {   // constant 0 dB peak
        fc = clampd(fc, 20.0, sr * 0.45);
        const double w0 = 2.0 * kPi * fc / sr, cs = std::cos(w0), sn = std::sin(w0);
        const double al = sn / (2.0 * q), a0 = 1.0 + al;
        b0 = al / a0; b1 = 0.0; b2 = -al / a0;
        a1 = (-2.0 * cs) / a0; a2 = (1.0 - al) / a0;
    }
    void setHighpass(double sr, double fc, double q) {
        fc = clampd(fc, 5.0, sr * 0.45);
        const double w0 = 2.0 * kPi * fc / sr, cs = std::cos(w0), sn = std::sin(w0);
        const double al = sn / (2.0 * q), a0 = 1.0 + al;
        b0 = ((1.0 + cs) * 0.5) / a0; b1 = -(1.0 + cs) / a0; b2 = b0;
        a1 = (-2.0 * cs) / a0; a2 = (1.0 - al) / a0;
    }
};

// 4th-order Butterworth-style cascades (two biquads)
struct LP24 {
    Biquad a, b;
    void reset() { a.reset(); b.reset(); }
    void set(double sr, double fc, double res01) {
        a.setLowpass(sr, fc, 0.5412);
        b.setLowpass(sr, fc, 1.3065 * (1.0 + clampd(res01, 0.0, 1.0) * 6.0));
    }
    inline float process(float x) { return b.process(a.process(x)); }
};
struct HP4 {
    Biquad a, b;
    void reset() { a.reset(); b.reset(); }
    void set(double sr, double fc) { a.setHighpass(sr, fc, 0.70710678118654752); b = a; b.z1 = b.z2 = 0; }
    inline float process(float x) { return b.process(a.process(x)); }
};
struct LP4 {
    Biquad a, b;
    void reset() { a.reset(); b.reset(); }
    void set(double sr, double fc) { a.setLowpass(sr, fc, 0.70710678118654752); b = a; b.z1 = b.z2 = 0; }
    inline float process(float x) { return b.process(a.process(x)); }
};

inline float polyBlep(double t, double dt) {
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}
struct Saw {
    double ph = 0.0, ph2 = 0.0;
    inline float next(double inc) {
        ph += inc; if (ph >= 1.0) ph -= 1.0;
        return (float) (2.0 * ph - 1.0) - polyBlep(ph, inc);
    }
    // band-limited pulse = saw(ph) - saw(ph + width)
    inline float nextPulse(double inc, double pw) {
        ph += inc; if (ph >= 1.0) ph -= 1.0;
        double q = ph + pw; if (q >= 1.0) q -= 1.0;
        const float a = (float) (2.0 * ph - 1.0) - polyBlep(ph, inc);
        const float b = (float) (2.0 * q - 1.0) - polyBlep(q, inc);
        return 0.8f * (a - b);
    }
    // two-operator FM: sine carrier, sine modulator at carrier * ratio
    inline float nextFm(double inc, double ratio, double index) {
        ph += inc; if (ph >= 1.0) ph -= 1.0;
        ph2 += inc * ratio; if (ph2 >= 1.0) ph2 -= std::floor(ph2);
        return (float) std::sin(2.0 * kPi * ph + index * std::sin(2.0 * kPi * ph2));
    }
};


// 2x oversampled tanh waveshaper: removes most of the aliasing that distortion creates on bright saws.
// Linear-phase FIR (windowed sinc, cutoff = base Nyquist). Latency is kOsLat samples at the base rate.
struct OverSat {
    static constexpr int kTaps = 32;            // at the 2x rate
    static constexpr int kOsLat = 15;           // up + down filters: 2 x 15.5 samples at 2x = 15.5 base samples (rounded)
    float h[kTaps]; float xin[kTaps / 2 + 1] = {}; float xup[kTaps] = {}; int ip = 0, up = 0;
    OverSat() {
        double sum = 0.0; double t[kTaps];
        for (int n = 0; n < kTaps; ++n) {
            const double m = n - (kTaps - 1) * 0.5, x = m * 0.5;                 // cutoff at 0.25 of the 2x rate
            const double s = std::fabs(x) < 1e-9 ? 1.0 : std::sin(kPi * x) / (kPi * x);
            const double w = 0.42 - 0.5 * std::cos(2.0 * kPi * n / (kTaps - 1)) + 0.08 * std::cos(4.0 * kPi * n / (kTaps - 1));
            t[n] = s * w; sum += t[n];
        }
        for (int n = 0; n < kTaps; ++n) h[n] = (float) (t[n] / sum);
    }
    void reset() { for (auto& v : xin) v = 0; for (auto& v : xup) v = 0; ip = up = 0; }
    // gain: pre-gain, norm: post-gain
    inline float process(float x, double gain, double norm) {
        constexpr int H = kTaps / 2 + 1;
        xin[ip] = x; ip = (ip + 1) % H;
        float outS[2];
        for (int ph = 0; ph < 2; ++ph) {
            // zero-stuffed upsample: phase 0 uses the real sample, phase 1 a zero. Compute the interpolated value directly.
            float acc = 0.f;
            for (int k = ph; k < kTaps; k += 2) {
                const int idx = (ip - 1 - (k >> 1) + 2 * H) % H;
                acc += h[k] * xin[idx];
            }
            const float y = (float) (std::tanh(gain * 2.0 * acc) * norm);       // x2: zero-stuffing gain compensation
            xup[up] = y; up = (up + 1) % kTaps; outS[ph] = y;
        }
        // decimate: FIR at the 2x rate, keep every 2nd output
        float acc = 0.f;
        for (int k = 0; k < kTaps; ++k) acc += h[k] * xup[(up - 1 - k + 2 * kTaps) % kTaps];
        return acc;
    }
};

struct Smoother {
    double v = 0; bool init = false;
    double step(double target, double c) { if (!init) { v = target; init = true; } else v += (target - v) * c; return v; }
    void reset() { init = false; }
};

//==============================================================================
struct Transport { bool valid = false, playing = false; double bpm = 145.0, ppq = 0.0; };

struct BassParams {
    // sound
    float subLevel = 0.9f; int subOct = 0; float subDrive = 0.15f;
    float midLevel = 0.5f, detuneCents = 12.0f, width = 0.6f;
    float cutoffHz = 500.0f, res = 0.2f, envAmt = 0.5f, envDecayMs = 180.0f, drive = 0.3f;
    float splitHz = 120.0f;
    // play
    float glideMs = 0.0f, attackMs = 1.0f, releaseMs = 25.0f;
    bool phaseReset = true; float startPhaseDeg = 0.0f; float outDb = 0.0f;
    // oscillator / filter / tone (v1.1)
    int wave = 0;                           // 0 saw, 1 pulse, 2 FM growl
    int unison = 4;                         // 1..7 voices
    float pulseWidth = 0.5f, fmAmt = 0.4f, fmRatio = 2.0f;
    int filterMode = 0;                     // 0 low-pass, 1 formant, 2 band-pass
    float vowel = 0.15f, click = 0.0f; int subShape = 0; float fineCents = 0.0f;
    // kick lock
    int duckMode = 1;                       // 0 off, 1 auto, 2 sidechain, 3 BPM grid, 4 MIDI kick note
    float threshDb = -30.0f, scFilterHz = 220.0f, gridDiv = 1.0f, gridOffsetMs = 0.0f;
    float subDepth = 0.90f, midDepth = 0.50f;
    float duckAttackMs = 0.5f, holdMs = 30.0f, duckReleaseMs = 110.0f, shape = 1.5f;
};

//==============================================================================
class BassEngine {
public:
    static constexpr int kChunk = 32;
    static constexpr int kScopeN = 256;

    std::atomic<float> grSubDb { 0.0f }, grMidDb { 0.0f };
    std::atomic<bool> scActive { false };
    std::atomic<int> scopeHead { 0 };
    std::array<std::atomic<float>, kScopeN> scopeOut {}, scopeGain {}, scopeTrig {};

    long long dbgTriggers = 0;
    std::vector<long long>* dbgTickLog = nullptr;
    std::vector<long long>* dbgStartLog = nullptr;
    long long absSample = 0;
    double sampleRate = 48000.0;

    void prepare(double sr) {
        sampleRate = sr > 8000.0 ? sr : 48000.0;
        colSamples = std::max(1, (int) std::lround(0.004 * sampleRate));
        for (int i = 0; i < kScopeN; ++i) { scopeOut[(size_t) i] = 0.f; scopeGain[(size_t) i] = 1.f; scopeTrig[(size_t) i] = 0.f; }
        scopeHead = 0;
        reset();
    }

    void reset() {
        for (int c = 0; c < 2; ++c) { lp[c].reset(); hp[c].reset(); }
        osL.reset(); osR.reset(); for (auto& v : dlyBuf) v = 0.f; dlyPos = 0;
        scHp.reset(); scLp.reset();
        for (auto& s : saw) { s.ph = 0.0; s.ph2 = 0.0; }
        for (int c = 0; c < 2; ++c) { bpA[c].reset(); bpB[c].reset(); }
        clickEnv = 0.0; clkPrevL = clkPrevR = 0.f; extTrig = false;
        subPh = 0.0; ampEnv = 0.0; fEnv = 0.0; gate = false; restart = false; nHeld = 0; voiceVel = 1.0;
        curNote = targetNote = 45.0; freq = 55.0;
        env2 = 0.0; gateOpen = false; holdCounter = 0; lin = 0.0; scHold = 0; gridValid = false; lastK = 0;
        lastUseSc = false; lastScF = -1; lastSplit = -1; lastCut = -1; lastRes = -1;
        smSubL.reset(); smMidL.reset(); smDrive.reset(); smWidth.reset(); smCut.reset(); smSplit.reset();
        smSubDrv.reset(); smOut.reset(); smDet.reset();
        colCount = 0; colO = 0; colG = 1; colT = 0; trigPending = 0; holdSub = holdMid = 0.f;
    }

    //---------------------------------------------------------------- MIDI
    void noteOn(int note, float vel, const BassParams& p) {
        for (int i = 0; i < nHeld; ++i) if (held[i] == note) { held[i] = held[--nHeld]; break; }
        if (nHeld < kMaxHeld) held[nHeld++] = note;
        const bool wasGate = gate;
        if (p.phaseReset && ampEnv >= 0.02) {
            // a previous note is still sounding (release tail): fade it out in ~0.7 ms, THEN start the new
            // note with a reset phase. This keeps the sub phase identical on every hit without any click.
            restart = true; pendNote = note; pendVel = vel; pendPhase = p.startPhaseDeg;
            return;
        }
        beginNote(note, vel, wasGate, p.glideMs, p.phaseReset, p.startPhaseDeg);
    }
    void noteOff(int note, const BassParams& p) {
        for (int i = 0; i < nHeld; ++i) if (held[i] == note) { held[i] = held[--nHeld]; break; }
        if (nHeld == 0) { gate = false; restart = false; }
        else if (restart) { pendNote = held[nHeld - 1]; }
        else {   // fall back to the most recent still-held note (we keep the stack unordered; use highest-index = last pushed)
            targetNote = (double) held[nHeld - 1];
            if (p.glideMs <= 0.05f) curNote = targetNote;
            updateFreq(p);
        }
    }
    void allNotesOff() { nHeld = 0; gate = false; restart = false; }
    // MIDI-kick mode: call when the kick note arrives; the duck starts on the next processed sample.
    void kickTrigger() { extTrig = true; }

    //---------------------------------------------------------------- audio
    void process(float* L, float* R, const float* scL, const float* scR, int n, const BassParams& p, const Transport& tr) {
        if (n <= 0) return;
        const double sr = sampleRate;

        float scPeak = 0.0f;
        if (scL) for (int i = 0; i < n; ++i) { scPeak = std::max(scPeak, std::fabs(scL[i])); if (scR) scPeak = std::max(scPeak, std::fabs(scR[i])); }
        if (scPeak > 0.001f) scHold = (int) (1.5 * sr); else if (scHold > 0) scHold = std::max(0, scHold - n);
        scActive.store(scHold > 0, std::memory_order_relaxed);

        if (p.duckMode != 4) extTrig = false;
        const bool duckOn = p.duckMode != 0;
        const bool useSc = duckOn && ((p.duckMode == 2) || (p.duckMode == 1 && scHold > 0));
        if (useSc != lastUseSc) { lastUseSc = useSc; gateOpen = false; holdCounter = 0; gridValid = false; }

        const float thrLin = (float) dbToLin(p.threshDb);
        const int holdSamp = (int) (p.holdMs * 0.001 * sr);
        const double attInc = 1.0 / std::max(1.0, (double) p.duckAttackMs * 0.001 * sr);
        const double relDec = 1.0 / std::max(1.0, (double) p.duckReleaseMs * 0.001 * sr);
        const double shape = clampd(p.shape, 0.2, 4.0);
        const double bpm = clampd(tr.bpm, 20.0, 400.0);
        const double beatsPerSample = bpm / 60.0 / sr;
        const double offBeats = (double) p.gridOffsetMs * 0.001 * bpm / 60.0;
        const double aAtt = 1.0 - std::exp(-1.0 / (0.0002 * sr)), aRel = 1.0 - std::exp(-1.0 / (0.005 * sr));
        const double smC = 1.0 - std::exp(-(double) kChunk / (sr * 0.02));

        if (std::fabs((double) p.scFilterHz - lastScF) > 1e-3) {
            lastScF = p.scFilterHz; scLp.set(sr, p.scFilterHz); scHp.setHighpass(sr, 30.0, 0.7071);
        }

        // amp envelope + glide coefficients
        const double ampAtt = 1.0 / std::max(1.0, (double) std::max(0.3f, p.attackMs) * 0.001 * sr);
        const double ampRel = 1.0 / std::max(1.0, (double) std::max(3.0f, p.releaseMs) * 0.001 * sr);
        const double fDec = std::exp(-1.0 / std::max(1.0, (double) p.envDecayMs * 0.001 * sr));
        const double glideC = p.glideMs <= 0.05f ? 1.0 : 1.0 - std::exp(-1.0 / (p.glideMs * 0.001 * sr / 3.0));
        const double octMul = (p.subOct < 0) ? 0.5 : 1.0;
        const double fineMul = std::exp2((double) p.fineCents / 1200.0);
        const int U = std::max(1, std::min(kMaxUni, p.unison));
        const double clickDec = std::exp(-1.0 / (0.004 * sr));
        static const float waveGain[3] = { 1.0f, 0.85f, 0.75f };
        const float wG = waveGain[std::max(0, std::min(2, p.wave))];
        const double outLin = dbToLin(p.outDb);
        const double fastDec = 1.0 / std::max(8.0, 0.0007 * sr);

        float maxSub = 0.f, maxMid = 0.f;
        int pos = 0;
        while (pos < n) {
            const int len = std::min(kChunk, n - pos);

            const double subL = smSubL.step(p.subLevel, smC), midL = smMidL.step(p.midLevel, smC);
            const double drv = smDrive.step(p.drive, smC), wid = smWidth.step(p.width, smC);
            const double sdrv = smSubDrv.step(p.subDrive, smC), det = smDet.step(p.detuneCents, smC);
            const double outG = smOut.step(outLin, smC);
            const double splitV = smSplit.step(p.splitHz, smC);
            const double cutBase = std::exp(smCut.step(std::log(std::max(20.0f, p.cutoffHz)), smC));

            if (std::fabs(splitV - lastSplit) > 1e-3 * splitV) { lastSplit = splitV; hp[0].set(sr, splitV); hp[1].set(sr, splitV); }
            {   // filter coefficients follow the filter envelope (sampled once per chunk)
                const double envMod = clampd(p.envAmt, 0, 1) * fEnv * voiceVel;
                const double fc = clampd(cutBase * std::exp2(6.0 * envMod), 30.0, sr * 0.45);
                if (p.filterMode == 1) {           // formant: two vowel resonances
                    static const double F1[5] = { 800, 400, 350, 450, 325 }, F2[5] = { 1150, 1600, 2300, 800, 700 };
                    const double pos = clampd((double) p.vowel + 0.6 * envMod, 0.0, 1.0) * 4.0;
                    const int i0 = std::min(3, (int) pos); const double fr = pos - (double) i0;
                    const double sc = clampd(cutBase / 500.0, 0.5, 3.0);
                    const double f1 = (F1[i0] + (F1[i0 + 1] - F1[i0]) * fr) * sc, f2 = (F2[i0] + (F2[i0 + 1] - F2[i0]) * fr) * sc;
                    const double q = 2.0 + clampd(p.res, 0, 1) * 12.0;
                    for (int c = 0; c < 2; ++c) { bpA[c].setBandpass(sr, f1, q); bpB[c].setBandpass(sr, f2, q); }
                } else if (p.filterMode == 2) {    // band-pass
                    const double q = 0.7 + clampd(p.res, 0, 1) * 9.0;
                    for (int c = 0; c < 2; ++c) bpA[c].setBandpass(sr, fc, q);
                } else {
                    lp[0].set(sr, fc, p.res); lp[1].set(sr, fc, p.res);
                }
            }
            const double drvG = 1.0 + 6.0 * drv, drvN = 1.0 / std::tanh(drvG);
            const double sdG = 1.0 + 4.0 * sdrv, sdN = 1.0 / std::tanh(sdG);
            double dMul[kMaxUni];
            for (int k = 0; k < kMaxUni; ++k)
                dMul[k] = std::exp2((U > 1 ? det * ((2.0 * k) / (double) (U - 1) - 1.0) : 0.0) / 1200.0);
            const double fmIdx = clampd((double) p.fmAmt, 0, 1) * 7.0 *
                                 (1.0 - clampd(p.envAmt, 0, 1) * 0.85 * (1.0 - clampd(fEnv, 0.0, 1.0)));

            for (int i = 0; i < len; ++i) {
                const int s = pos + i;

                // ---- kick detector / grid ----
                const float scMono = scL ? 0.5f * (scL[s] + (scR ? scR[s] : scL[s])) : 0.0f;
                bool trig = false;
                if (duckOn) {
                    if (useSc) {
                        const float scf = scLp.process(scHp.process(scMono));
                        const double e = (double) scf * (double) scf;
                        env2 += (e - env2) * (e > env2 ? aAtt : aRel);
                        const float det2 = (float) std::sqrt(env2);
                        if (!gateOpen) { if (det2 > thrLin) { gateOpen = true; trig = true; } }
                        else if (det2 < thrLin * 0.5f) gateOpen = false;
                        if (gateOpen) holdCounter = holdSamp;
                    } else if (p.duckMode == 4) {
                        if (extTrig) { trig = true; extTrig = false; holdCounter = holdSamp + 1; }
                        gateOpen = false;
                    } else {
                        if (tr.valid && tr.playing) {
                            const double gp = (tr.ppq + (double) s * beatsPerSample + offBeats) * (double) p.gridDiv;
                            const long long k = (long long) std::floor(gp);
                            if (!gridValid) { gridValid = true; lastK = k; if (gp - (double) k < 1e-6) trig = true; }
                            else if (k != lastK) { lastK = k; trig = true; }
                        } else gridValid = false;
                        if (trig) holdCounter = holdSamp + 1;
                        gateOpen = false;
                    }
                }
                if (trig) { ++dbgTriggers; trigPending = 1; if (dbgTickLog) dbgTickLog->push_back(absSample); }
                const bool ducking = duckOn && (gateOpen || holdCounter > 0);
                if (!gateOpen && holdCounter > 0) --holdCounter;
                if (ducking) lin = std::min(1.0, lin + attInc); else lin = std::max(0.0, lin - relDec);
                const double amt = duckOn ? ((shape == 1.0) ? lin : std::pow(lin, shape)) : 0.0;
                const float gSub = (float) (1.0 - p.subDepth * amt), gMid = (float) (1.0 - p.midDepth * amt);
                maxSub = std::max(maxSub, 1.0f - gSub); maxMid = std::max(maxMid, 1.0f - gMid);

                // ---- voice ----
                if (restart) {
                    ampEnv -= fastDec;
                    if (ampEnv <= 0.0) { ampEnv = 0.0; restart = false; beginNote(pendNote, pendVel, false, p.glideMs, true, pendPhase); }
                } else if (gate) ampEnv = std::min(1.0, ampEnv + ampAtt);
                else ampEnv = std::max(0.0, ampEnv - ampRel);
                fEnv *= fDec;
                float oL = 0.0f, oR = 0.0f;
                if (ampEnv > 0.0) {
                    if (std::fabs(targetNote - curNote) > 1e-5) {
                        curNote += (targetNote - curNote) * glideC;
                        if (std::fabs(targetNote - curNote) < 1e-5) curNote = targetNote;
                        updateFreq(p);
                    }
                    const double f = freq * fineMul;
                    // sub: sine / warm / triangle (+ optional gentle saturation for small speakers)
                    subPh += f * octMul / sr; if (subPh >= 1.0) subPh -= 1.0;
                    float sub;
                    if (p.subShape == 1) sub = (float) ((std::sin(2.0 * kPi * subPh) + 0.22 * std::sin(4.0 * kPi * subPh + 0.9)) / 1.1);
                    else if (p.subShape == 2) { const double q = subPh + 0.25; sub = (float) (1.15 * (1.0 - 4.0 * std::fabs((q - std::floor(q)) - 0.5))); }
                    else sub = (float) std::sin(2.0 * kPi * subPh);
                    if (sdrv > 0.001) sub = (float) (std::tanh(sdG * sub) * sdN);
                    // mid: unison voices (saw / pulse / FM) -> M/S width -> drive -> filter -> HP at split
                    float sumE = 0.f, sumO = 0.f;
                    for (int k = 0; k < U; ++k) {
                        const double inc = clampd(f * dMul[k] / sr, 1e-5, 0.45);
                        float v;
                        if (p.wave == 1) v = saw[k].nextPulse(inc, clampd(p.pulseWidth, 0.05, 0.5));
                        else if (p.wave == 2) v = saw[k].nextFm(inc, clampd(p.fmRatio, 0.25, 8.0), fmIdx);
                        else v = saw[k].next(inc);
                        if (k & 1) sumO += v; else sumE += v;
                    }
                    const int nE = (U + 1) / 2, nO = U / 2;
                    const float mE = sumE / (float) nE, mO = nO ? sumO / (float) nO : mE;
                    const float M = nO ? 0.5f * (mE + mO) : mE;
                    const float S = nO ? 0.5f * (mE - mO) : 0.0f;
                    float xl = (M + (float) wid * S) * wG, xr = (M - (float) wid * S) * wG;
                    xl = osL.process(xl, drvG, drvN); xr = osR.process(xr, drvG, drvN);
                    xl = hp[0].process(filt(0, xl, p.filterMode)); xr = hp[1].process(filt(1, xr, p.filterMode));
                    const double g = ampEnv * voiceVel * outG;
                    const float subOut = (float) (sub * subL * 0.80 * g) * gSub;
                    // the oversampled mid layer is kOsLat samples late: delay the sub the same amount so they stay phase aligned
                    float subD = dlyBuf[dlyPos];
                    dlyBuf[dlyPos] = subOut; dlyPos = (dlyPos + 1) % OverSat::kOsLat;
                    oL = subD + (float) (xl * midL * 0.45 * g) * gMid;
                    oR = subD + (float) (xr * midL * 0.45 * g) * gMid;
                    if (p.click > 0.001f && clickEnv > 1e-4) {   // short bright transient (not filtered)
                        const float nl = noise(rngL), nr = noise(rngR);
                        const float hl = nl - clkPrevL, hr = nr - clkPrevR; clkPrevL = nl; clkPrevR = nr;
                        const float cg = (float) (clickEnv * p.click * voiceVel * outG * 0.35) * gMid;
                        oL += hl * cg; oR += hr * cg;
                    }
                    clickEnv *= clickDec;
                } else {
                    // keep the (stateful) filters from holding stale energy
                    lp[0].reset(); lp[1].reset(); hp[0].reset(); hp[1].reset();
                    osL.reset(); osR.reset(); for (auto& v : dlyBuf) v = 0.f;
                    for (int c = 0; c < 2; ++c) { bpA[c].reset(); bpB[c].reset(); }
                }
                L[s] = softClip(oL); R[s] = softClip(oR);

                colO = std::max(colO, std::max(std::fabs(oL), std::fabs(oR)));
                colG = std::min(colG, gSub);
                if (trigPending) { colT = 1.0f; trigPending = 0; }
                if (++colCount >= colSamples) {
                    const int h = scopeHead.load(std::memory_order_relaxed);
                    scopeOut[(size_t) h].store(colO, std::memory_order_relaxed);
                    scopeGain[(size_t) h].store(colG, std::memory_order_relaxed);
                    scopeTrig[(size_t) h].store(colT, std::memory_order_relaxed);
                    scopeHead.store((h + 1) % kScopeN, std::memory_order_release);
                    colCount = 0; colO = 0; colG = 1; colT = 0;
                }
                ++absSample;
            }
            pos += len;
        }
        const float dk = (float) std::exp(-(double) n / (0.15 * sr));
        holdSub = std::max(maxSub, holdSub * dk); holdMid = std::max(maxMid, holdMid * dk);
        grSubDb.store((float) (20.0 * std::log10(std::max(1e-3f, 1.0f - holdSub))), std::memory_order_relaxed);
        grMidDb.store((float) (20.0 * std::log10(std::max(1e-3f, 1.0f - holdMid))), std::memory_order_relaxed);
    }

    double currentFreq() const { return freq; }
    bool voiceActive() const { return ampEnv > 0.0 || gate; }

private:
    void updateFreq(const BassParams&) { freq = 440.0 * std::exp2((curNote - 69.0) / 12.0); }

    void beginNote(int note, float vel, bool wasGate, float glideMs, bool phaseReset, float startPhaseDeg) {
        targetNote = (double) note;
        if (!wasGate || glideMs <= 0.05f) curNote = targetNote;
        freq = 440.0 * std::exp2((curNote - 69.0) / 12.0);
        if (phaseReset) {
            subPh = std::fmod(startPhaseDeg / 360.0, 1.0);
            static const double off[kMaxUni] = { 0.0, 0.13, 0.37, 0.61, 0.23, 0.79, 0.51 };
            for (int i = 0; i < kMaxUni; ++i) { saw[i].ph = off[i]; saw[i].ph2 = 0.0; }
        }
        clickEnv = 1.0;
        gate = true; fEnv = 1.0; voiceVel = 0.4 + 0.6 * clampd(vel, 0.0, 1.0);
        if (dbgStartLog) dbgStartLog->push_back(absSample);
    }

    inline float filt(int c, float x, int mode) {
        if (mode == 1) return (bpA[c].process(x) + 0.8f * bpB[c].process(x)) * 2.2f;
        if (mode == 2) return bpA[c].process(x) * 1.6f;
        return lp[c].process(x);
    }
    static inline float noise(uint32_t& s) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) ((double) s * (2.0 / 4294967295.0) - 1.0);
    }

    static inline float softClip(float x) {
        const float a = std::fabs(x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh((a - 0.8f) * 5.0f);
        return x < 0 ? -y : y;
    }

    static constexpr int kMaxHeld = 16;
    int held[kMaxHeld] = {}; int nHeld = 0;

    static constexpr int kMaxUni = 7;
    OverSat osL, osR; float dlyBuf[OverSat::kOsLat] = {}; int dlyPos = 0;
    LP24 lp[2]; HP4 hp[2]; Biquad bpA[2], bpB[2]; Saw saw[kMaxUni]; double subPh = 0.0;
    double clickEnv = 0.0; float clkPrevL = 0.f, clkPrevR = 0.f; uint32_t rngL = 0x12345678u, rngR = 0x9e3779b9u;
    bool extTrig = false;
    bool restart = false; int pendNote = 0; float pendVel = 1.0f, pendPhase = 0.0f;
    double ampEnv = 0.0, fEnv = 0.0, voiceVel = 1.0, curNote = 45.0, targetNote = 45.0, freq = 55.0; bool gate = false;

    Biquad scHp; LP4 scLp;
    double env2 = 0.0, lin = 0.0; bool gateOpen = false, gridValid = false, lastUseSc = false;
    int holdCounter = 0, scHold = 0; long long lastK = 0;

    Smoother smSubL, smMidL, smDrive, smWidth, smCut, smSplit, smSubDrv, smOut, smDet;
    double lastScF = -1, lastSplit = -1, lastCut = -1, lastRes = -1;

    float holdSub = 0.f, holdMid = 0.f;
    int colCount = 0, colSamples = 192, trigPending = 0; float colO = 0, colG = 1, colT = 0;
};

//==============================================================================
// ROLLER: turns ONE held note into a rolling 16th-note psy-bass line, locked to the host grid.
// Pattern is 16 steps per bar (4/4). Events are sample accurate; the caller feeds them to the engine.
struct RollerCfg {
    int pattern = 0;       // 0 off, 1 Rolling 3, 2 Rolling 4, 3 Offbeat 1/8, 4 Gallop, 5 Syncopated
    float gate = 0.6f;     // note length as a fraction of a 16th step
    int octMode = 0;       // 0 off, 1 last step of each beat +1 octave, 2 bounce (every other step +1 octave)
    float offsetMs = 0.0f; // roll notes start this many ms after the grid (lets the kick tail breathe)
    float accent = 0.5f;   // 0..1: how much stronger the first step after the kick is
};

inline bool rollerStep(int pattern, int idx) {
    static const char* pat[6] = {
        "................",   // off
        ".xxx.xxx.xxx.xxx",   // Rolling 3: kick on the 1, three bass notes
        "xxxxxxxxxxxxxxxx",   // Rolling 4
        "..x...x...x...x.",   // Offbeat 1/8
        ".xx..xx..xx..xx.",   // Gallop
        ".x.x.x.x.x.x.x.x",   // Syncopated 16th
    };
    return pat[std::max(0, std::min(5, pattern))][idx & 15] == 'x';
}

class Roller {
public:
    struct Ev { int sample; bool on; int note; float vel; };

    void reset() { nHeld = 0; sounding = false; soundingNote = -1; offAt = 0.0; }
    void noteOn(int n) { noteOff(n); if (nHeld < 16) held[nHeld++] = n; }
    void noteOff(int n) { for (int i = 0; i < nHeld; ++i) if (held[i] == n) { held[i] = held[--nHeld]; break; } }
    bool hasHeld() const { return nHeld > 0; }
    int lowest() const { int m = 127; for (int i = 0; i < nHeld; ++i) m = std::min(m, held[i]); return m; }

    // Appends events for samples [0, len) of a segment that starts at ppq0. Sample offsets are relative to the segment.
    void render(double ppq0, double bpm, double sr, int len, const RollerCfg& c, bool playing, std::vector<Ev>& out) {
        if (!playing) {   // transport stopped: behave like a normal held note so you can audition
            if (nHeld > 0 && !sounding) { soundingNote = lowest(); sounding = true; out.push_back({ 0, true, soundingNote, 0.9f }); }
            else if (nHeld == 0 && sounding) { out.push_back({ 0, false, soundingNote, 0.f }); sounding = false; }
            else if (nHeld > 0 && sounding && soundingNote != lowest()) {
                out.push_back({ 0, false, soundingNote, 0.f }); soundingNote = lowest(); out.push_back({ 0, true, soundingNote, 0.9f });
            }
            holdSteps = true; return;
        }
        if (holdSteps) { if (sounding) out.push_back({ 0, false, soundingNote, 0.f }); sounding = false; holdSteps = false; }
        const double sps = clampd(bpm, 20.0, 400.0) / 60.0 / sr * 4.0;      // 16th steps per sample
        const double s0 = ppq0 * 4.0, end = s0 + (double) len * sps;
        long long k = (long long) std::ceil(s0 - 1e-9);
        for (;;) {
            const double offT = sounding ? offAt : 1e300;
            const double kT = (double) k;
            const double t = std::min(kT, offT);
            if (t >= end - 1e-12) break;
            const int smp = std::max(0, std::min(len - 1, (int) std::lround((t - s0) / sps)));
            if (offT <= kT) { out.push_back({ smp, false, soundingNote, 0.f }); sounding = false; continue; }
            const int idx = (int) (((k % 16) + 16) % 16);
            if (nHeld == 0 && sounding) { out.push_back({ smp, false, soundingNote, 0.f }); sounding = false; }
            if (nHeld > 0 && rollerStep(c.pattern, idx)) {
                if (sounding) out.push_back({ smp, false, soundingNote, 0.f });
                int note = lowest();
                if (c.octMode == 1 && (idx & 3) == 3) note += 12;
                else if (c.octMode == 2 && (idx & 1) == 1) note += 12;
                note = std::min(note, 127);
                const float vel = 0.78f + ((idx & 3) == 1 ? 0.22f * clampd(c.accent, 0, 1) : 0.0f);
                out.push_back({ smp, true, note, vel });
                sounding = true; soundingNote = note; offAt = kT + clampd(c.gate, 0.05, 1.0);
            }
            ++k;
        }
    }

private:
    int held[16] = {}; int nHeld = 0;
    bool sounding = false, holdSteps = false; int soundingNote = -1; double offAt = 0.0;
};

} // namespace pb
