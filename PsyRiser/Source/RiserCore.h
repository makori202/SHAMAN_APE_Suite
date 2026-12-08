// PsyRiser core: risers, downlifters, impacts, sub drops, zaps, reverse crashes and snare rolls (JUCE free).
#pragma once
#include "SaDsp.h"

namespace riser {

enum Type { NoiseRiser, PitchRiser, Downlifter, Impact, SubDrop, Zap, ReverseCrash, SnareRoll, kNumTypes };

struct Params {
    int type = NoiseRiser;
    double lengthSec = 4.0;
    // the defaults here are the plugin defaults too (Plugin.cpp makeDefs must match)
    float loHz = 200.0f, hiHz = 9000.0f;
    float res = 0.2f, drive = 0.1f, tone = 0.5f, width = 0.7f, level = 0.55f, tail = 0.3f;
    int source = 0;                // 0 bright (white noise / saw), 1 warm (pink noise / pulse), 2 dark (brown noise / triangle)
    float lowCutHz = 0.0f;         // high-pass on the riser-like types so the sub stays free for the drop (0 = off)
    float widthMotion = 0.0f;      // 0..1: starts narrow and opens to Width by the end
    bool rollSteps = false;        // snare roll: speed doubles in steps (1/4, 1/8, 1/16, 1/32) instead of gliding
    float gapBeats = 0.0f;         // silence right before the end (a short gap before the drop hits harder)
    double bpm = 140.0;
    uint32_t seed = 1;
    // layers and movement
    float movement = 0.35f;        // 0..1: how many "come and go" events (blips, swooshes, stutters, drop-outs) happen during the build
    float air = 0.25f;             // 0..1: high airy noise layer that grows with the build
    float tonal = 0.3f;            // 0..1: climbing supersaw layer that ends exactly on the root note
    int root = 5;                  // 0..11 (C..B), the key for the tonal layer, the blips and (with keySnap) the pitch riser
    bool keySnap = true;           // pitch riser / tonal layer end on the root note
};

// Output ceiling: everything leaves the plugin below -1 dBFS.
inline float softCeil(float x) {
    constexpr float knee = 0.70f, ceil = 0.891f;
    const float a = std::fabs(x);
    if (a <= knee) return x;
    const float y = knee + (ceil - knee) * std::tanh((a - knee) / (ceil - knee));
    return x < 0.0f ? -y : y;
}
// Frequency of the root note's nearest pitch to hz (so a riser can end in tune with the bass).
inline float snapToRoot(float hz, int root) {
    const float base = 65.406f * std::pow(2.0f, (float) root / 12.0f);   // C2 + root
    const float k = std::round(std::log2(std::max(20.0f, hz) / base));
    return base * std::pow(2.0f, k);
}
// Pitch of the tonal layer at position uu (0..1): climbs two octaves and arrives exactly on the root (two octaves above the root's C2 octave).
inline float tonalHz(int root, float uu) {
    const float rootHz = 65.406f * std::pow(2.0f, (float) (root % 12) / 12.0f) * 2.0f;
    return rootHz * std::pow(2.0f, 2.0f * std::pow(std::max(0.0f, std::min(1.0f, uu)), 1.3f));
}
// Loudness calibration. Measured with calibrate(): the loudest 400 ms of every type at the default settings sits at the same RMS.
inline float* trimTable() { static float t[kNumTypes] = { 0.3313f, 0.6299f, 0.3311f, 0.3418f, 0.1988f, 1.1690f, 0.3987f, 0.4770f }; return t; }   // calibration writes here; the shipped values are the initialiser above
inline float typeTrim(int type) { return trimTable()[std::max(0, std::min(kNumTypes - 1, type))]; }
// Loudest 400 ms RMS (dBFS) of a stereo render - the measure the calibration and the tests use.
inline double loudestRmsDb(const std::vector<float>& L, const std::vector<float>& R, double sr) {
    const size_t w = (size_t) (0.4 * sr), hop = w / 4; double best = 0.0;
    for (size_t a = 0; a + w <= L.size(); a += hop) { double s = 0; for (size_t i = a; i < a + w; ++i) s += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]); best = std::max(best, s / (double) w); }
    return 10.0 * std::log10(best + 1e-12);
}

// The one definition of how each type moves over time. u = 0..1 position in the sound. UI and audio both use this.
inline void shape(int type, float u, float lo, float hi, float& freq, float& amp) {
    lo = std::max(20.0f, lo); hi = std::max(lo * 1.01f, hi);
    const float r = hi / lo;
    switch (type) {
        case NoiseRiser:   freq = lo * std::pow(r, std::pow(u, 1.6f)); amp = std::pow(u, 2.2f); break;
        case PitchRiser:   freq = lo * std::pow(r, std::pow(u, 1.4f)); amp = 0.15f + 0.85f * std::pow(u, 1.5f); break;
        case Downlifter:   freq = hi * std::pow(1.0f / r, std::pow(u, 0.8f)); amp = std::pow(1.0f - u, 1.3f); break;
        case Impact:       freq = hi * std::pow(1.0f / r, std::pow(u, 0.5f)); amp = std::exp(-5.0f * u); break;
        case SubDrop:      freq = hi * std::pow(1.0f / r, std::pow(u, 0.35f)); amp = 1.0f - std::pow(u, 4.0f); break;
        case Zap:          freq = hi * std::pow(1.0f / r, std::pow(u, 0.3f)); amp = std::sqrt(std::max(0.0f, 1.0f - u)); break;
        case ReverseCrash: freq = lo * std::pow(r, std::pow(u, 1.2f)); amp = std::pow(u, 3.0f); break;
        default:           freq = lo * std::pow(r, u); amp = 0.25f + 0.75f * u; break;       // SnareRoll
    }
}

struct Voice {
    bool on = false; Params p; long t = 0, total = 0; float vel = 1.0f; double sr = 44100.0;
    sa::Rng rng; sa::Svf s0[2], s1[2]; sa::Biquad lc[2][2]; bool useLc = false; float nz[3][4] = {}; double ph[4] = { 0, 0, 0, 0 }; double snPh = 0.0; float env = 0.0f;
    float cF = 1000.0f, cA = 0.0f; int ctr = 0;
    // "come and go" events, scheduled once at the start from the seed (no allocation while playing)
    struct Ev { long at = 0, len = 0; int kind = 0; float freq = 440.0f, amp = 0.0f, pan = 0.0f; };   // kind 0 blip, 1 swoosh, 2 stutter gate, 3 drop-out
    static constexpr int kMaxEv = 48;
    Ev ev[kMaxEv]; int nEv = 0;
    float gate = 1.0f, airLp[2] = { 0, 0 }; sa::Svf s2[2], s3[2]; double tph[4] = { 0, 0, 0, 0 }; float tphSmooth = 0.0f;
    static bool eventType(int ty) { return ty == NoiseRiser || ty == PitchRiser || ty == Downlifter || ty == ReverseCrash || ty == SnareRoll; }
    void schedule() {
        nEv = 0;
        if (!eventType(p.type) || p.movement < 0.02f) return;
        const double beat = sr * 60.0 / std::max(20.0, p.bpm);
        const long step = std::max(64L, (long) (beat * 0.5));
        const long usable = total - (long) (p.gapBeats * beat) - step;
        const long nSteps = usable / step;
        if (nSteps < 3) return;
        const int want = std::min(kMaxEv, (int) std::floor(p.movement * (float) nSteps * 0.45f + 1.0f));
        sa::Rng er(p.seed * 2246822519u + 97u);
        static const int deg[7] = { 0, 3, 5, 7, 10, 12, 15 };                   // minor pentatonic-ish colour tones above the root
        std::vector<char> used((size_t) nSteps + 1, 0);
        int tries = 0;
        while (nEv < want && tries++ < want * 6) {
            const float pos = er.pos();
            const bool rising = p.type != Downlifter;
            const float u = rising ? std::pow(pos, 0.65f) : 1.0f - std::pow(pos, 0.65f);          // events thicken toward the drop on a riser, toward the start on a downlifter
            long k = (long) (u * (float) (nSteps - 2)) + 1;
            k = std::max(1L, std::min(nSteps - 1, k));
            if (used[(size_t) k]) continue;
            used[(size_t) k] = 1;
            Ev e; e.at = k * step; e.pan = er.uni() * 0.7f;
            const float r = er.pos();
            if (r < 0.40f) { e.kind = 0; e.len = (long) (0.30 * sr); e.amp = 0.50f; const int d = deg[(int) (er.pos() * 6.99f)]; const float up = (float) k / (float) nSteps > 0.6f ? 12.0f : 0.0f;
                             e.freq = 261.63f * std::pow(2.0f, ((float) ((p.root % 12) + d) + up) / 12.0f); }
            else if (r < 0.65f) { e.kind = 1; e.len = (long) (beat * (er.pos() < 0.5f ? 1.0 : 2.0)); e.amp = 0.45f; e.freq = 500.0f + 1500.0f * er.pos(); }
            else if (r < 0.85f) { e.kind = 2; e.len = (long) (beat * 0.5 * 4.0 / 2.0 * (er.pos() < 0.5f ? 1.0 : 2.0) ); e.amp = 1.0f; e.freq = (float) beat / 4.0f; }   // 4 or 8 sixteenth gates
            else { e.kind = 3; e.len = (long) (beat * 0.5); e.amp = 1.0f; }
            if (e.at + e.len > total - (long) (p.gapBeats * beat)) e.len = std::max(0L, total - (long) (p.gapBeats * beat) - e.at);
            if (e.len < 16) continue;
            ev[nEv++] = e;
        }
        std::sort(ev, ev + nEv, [](const Ev& a, const Ev& b) { return a.at < b.at; });
    }

    void start(const Params& prm, float v, double sampleRate, uint32_t seed) {
        p = prm; vel = v; sr = sampleRate; t = 0;
        if (p.keySnap && p.type == PitchRiser) { p.hiHz = snapToRoot(p.hiHz, p.root); if (p.hiHz < p.loHz * 1.2f) p.hiHz *= 2.0f; } total = std::max(64L, (long) std::lround(prm.lengthSec * sampleRate)); on = true;
        rng = sa::Rng(seed * 2654435761u + 7u);
        for (auto& s : s0) s.reset();
        for (auto& s : s1) s.reset();
        for (auto& x : ph) x = 0.0;
        snPh = 0.0; snTone = 0.0; env = 0.0f; ctr = 0;
        for (auto& x : tph) x = 0.0;
        for (auto& x : airLp) x = 0.0f;
        for (auto& f : s2) f.reset();
        for (auto& f : s3) f.reset();
        gate = 1.0f;
        schedule();
        for (auto& a : nz) for (auto& x : a) x = 0.0f;
        useLc = p.lowCutHz > 20.0f && (p.type == NoiseRiser || p.type == PitchRiser || p.type == Downlifter || p.type == ReverseCrash || p.type == SnareRoll);
        for (auto& c : lc) for (auto& b : c) { b.reset(); if (useLc) b.highpass(sampleRate, p.lowCutHz); }
    }
    // noise with the chosen colour (stream k = 0..2), roughly level-matched to white
    float colored(int k) {
        const float wn = rng.uni();
        if (p.source == 1) { float* b = nz[k]; b[0] = 0.99765f * b[0] + wn * 0.0990460f; b[1] = 0.96300f * b[1] + wn * 0.2965164f; b[2] = 0.57000f * b[2] + wn * 1.0526913f; return (b[0] + b[1] + b[2] + wn * 0.1848f) * 0.32f; }
        if (p.source == 2) { float* b = nz[k]; b[3] = (b[3] + 0.02f * wn) / 1.02f; return b[3] * 14.0f; }
        return wn;
    }
    // returns false when the voice has finished
    bool render(float& outL, float& outR) {
        if (!on) return false;
        const float u = (float) t / (float) total;
        if (ctr-- <= 0) { shape(p.type, u, p.loHz, p.hiHz, cF, cA); ctr = 7; }
        const float freq = cF, amp = cA, w = p.width * (1.0f - p.widthMotion * (1.0f - u)), ts = (float) t / (float) sr;
        float l = 0.0f, r = 0.0f, lp, bp, hp;
        const float drv = 1.0f + p.drive * 5.0f;
        switch (p.type) {
            case NoiseRiser: case Downlifter: case ReverseCrash: {
                const float nC = colored(0), nL = colored(1), nR = colored(2);
                const float inL = nC * (1 - w) + nL * w, inR = nC * (1 - w) + nR * w;
                const double q = (p.type == ReverseCrash ? 0.7 : 0.7) + p.res * (p.type == ReverseCrash ? 4.0 : 12.0);
                if (ctr == 6) { s0[0].set(sr, freq, q); s0[1].set(sr, freq, q); }
                const float comp = 1.0f + p.res * 2.0f + (p.type == ReverseCrash ? 0.0f : 0.5f);
                s0[0].process(inL, lp, bp, hp); const float aL = p.type == ReverseCrash ? hp : bp;
                s0[1].process(inR, lp, bp, hp); const float aR = p.type == ReverseCrash ? hp : bp;
                l = aL * comp; r = aR * comp; break; }
            case PitchRiser: {
                const float vib = 1.0f + 0.004f * std::sin(2.0f * (float) sa::kPi * 5.5f * ts) * u;
                const double f = std::min(freq * vib, 6000.0f);
                const double fr[3] = { f * 0.994, f * 1.006, f };
                float s[3];
                for (int i = 0; i < 3; ++i) { ph[i] += fr[i] / sr; if (ph[i] >= 1.0) ph[i] -= 1.0; s[i] = p.source == 1 ? (ph[i] < 0.5 ? 0.8f : -0.8f) : (p.source == 2 ? (float) (4.0 * std::fabs(ph[i] - 0.5) - 1.0) : (float) (2.0 * ph[i] - 1.0)); }
                if (ctr == 6) { const double cut = std::min(f * (2.0 + p.tone * 10.0), 16000.0); s0[0].set(sr, cut, 0.8); s0[1].set(sr, cut, 0.8); }
                const float mL = s[0] + (0.5f + 0.5f * (1 - w)) * s[2], mR = s[1] + (0.5f + 0.5f * (1 - w)) * s[2];
                s0[0].process(mL, lp, bp, hp); l = lp * 0.35f; s0[1].process(mR, lp, bp, hp); r = lp * 0.35f; break; }
            case Impact: {
                const float fs = std::max(20.0f, p.loHz) * (1.0f + 3.0f * std::exp(-ts / 0.045f));
                ph[0] += fs / sr; if (ph[0] >= 1.0) ph[0] -= 1.0;
                const float sub = std::sin(2.0f * (float) sa::kPi * (float) ph[0]) * std::exp(-ts / (0.25f + 0.12f * (float) p.lengthSec));
                const float nL = rng.uni(), nR = rng.uni(), nC = rng.uni();
                const float inL = nC * (1 - w) + nL * w, inR = nC * (1 - w) + nR * w;
                if (ctr == 6) { s0[0].set(sr, std::max(60.0f, freq), 0.7); s0[1].set(sr, std::max(60.0f, freq), 0.7); s1[0].set(sr, 3000.0, 0.7); s1[1].set(sr, 3000.0, 0.7); }
                float lpL, lpR, d1, d2;
                s0[0].process(inL, lpL, d1, d2); s0[1].process(inR, lpR, d1, d2);
                float hpL, hpR, d3;
                s1[0].process(inL, d3, d1, hpL); s1[1].process(inR, d3, d1, hpR);
                const float bodyE = std::exp(-ts / 0.15f), clickE = std::exp(-ts / 0.004f) * (0.3f + p.tone);
                l = sub * 0.9f + lpL * bodyE * 0.9f + hpL * clickE * 0.5f + lpL * amp * 0.25f;
                r = sub * 0.9f + lpR * bodyE * 0.9f + hpR * clickE * 0.5f + lpR * amp * 0.25f; break; }
            case SubDrop: {
                ph[0] += freq / sr; if (ph[0] >= 1.0) ph[0] -= 1.0;
                const float s = std::tanh(std::sin(2.0f * (float) sa::kPi * (float) ph[0]) * (1.0f + p.drive * 4.0f));
                l = r = s * 0.9f; break; }
            case Zap: {
                const double fl = freq, fr = freq * (1.0 + 0.004 * w);
                ph[0] += fl / sr; ph[1] += fr / sr; if (ph[0] >= 1.0) ph[0] -= 1.0; if (ph[1] >= 1.0) ph[1] -= 1.0;
                const float sL = 0.6f * (float) (2.0 * ph[0] - 1.0) + 0.4f * (ph[0] < 0.5 ? 1.0f : -1.0f);
                const float sR = 0.6f * (float) (2.0 * ph[1] - 1.0) + 0.4f * (ph[1] < 0.5 ? 1.0f : -1.0f);
                if (ctr == 6) { const double cut = std::min((double) freq * 3.0, 16000.0), q = 1.0 + p.res * 8.0; s0[0].set(sr, cut, q); s0[1].set(sr, cut, q); }
                s0[0].process(sL, lp, bp, hp); l = lp * 0.5f; s0[1].process(sR, lp, bp, hp); r = lp * 0.5f; break; }
            default: {                                                                       // SnareRoll
                static const double stepMul[4] = { 1.0, 2.0, 4.0, 8.0 };
                const double rate = (p.bpm / 60.0) * (p.rollSteps ? stepMul[std::min(3, (int) (u * 4.0f))] : (2.0 + 6.0 * u));
                snPh += rate / sr; if (snPh >= 1.0) { snPh -= 1.0; env = 1.0f; }
                env *= (float) std::exp(-1.0 / (0.045 * sr));
                const float nL = colored(1), nR = colored(2);
                if (ctr == 6) { s0[0].set(sr, std::max(1500.0f, freq), 0.9 + p.res * 3.0); s0[1].set(sr, std::max(1500.0f, freq), 0.9 + p.res * 3.0); }
                s0[0].process(nL, lp, bp, hp); const float bL = bp;
                s0[1].process(nR, lp, bp, hp); const float bR = bp;
                const float tone = std::sin(2.0f * (float) sa::kPi * (float) (snTone += (190.0 * (1.0 + u)) / sr)) * 0.5f;
                l = (bL * 1.6f + tone) * env; r = ((bL * (1.0f - w) + bR * w) * 1.6f + tone) * env; break; }
        }
        if (useLc) { l = lc[0][1].process(lc[0][0].process(l)); r = lc[1][1].process(lc[1][0].process(r)); }
        // ---- come-and-go events: gates act on the main sound, blips and swooshes are added on top
        float eL = 0.0f, eR = 0.0f; float gateTarget = 1.0f;
        for (int i = 0; i < nEv; ++i) {
            const Ev& e = ev[i];
            if (t < e.at) break;
            const long k = t - e.at; if (k >= e.len) continue;
            const float x = (float) k / (float) e.len;
            if (e.kind == 0) {
                const float fr = e.freq, te = (float) k / (float) sr;
                const float s1v = std::sin(2.0f * (float) sa::kPi * fr * te) + 0.35f * std::sin(4.0f * (float) sa::kPi * fr * te);
                const float en = std::exp(-te / 0.07f) * std::min(1.0f, te / 0.002f);
                const float v = s1v * en * e.amp * (0.5f + 0.5f * amp);
                eL += v * (1.0f - std::max(0.0f, e.pan)); eR += v * (1.0f + std::min(0.0f, e.pan));
            } else if (e.kind == 1) {
                const float fr = e.freq * (1.0f + 5.0f * x * x);
                if (((int) (t & 7)) == 0) { s2[0].set(sr, fr, 1.6); s2[1].set(sr, fr, 1.6); }
                float l0, b0, h0, l1, b1, h1;
                s2[0].process(rng.uni(), l0, b0, h0); s2[1].process(rng.uni(), l1, b1, h1);
                const float en = std::sin((float) sa::kPi * x); const float w = en * en * e.amp * (0.5f + 0.5f * amp) * 1.4f;
                eL += b0 * w; eR += b1 * w;
            } else if (e.kind == 2) {
                const long sx = std::max(1L, (long) e.freq);
                if (((k / sx) & 1) == 1) gateTarget = 0.0f;
            } else gateTarget = 0.0f;
        }
        gate += (gateTarget - gate) * 0.004f;
        l *= gate; r *= gate;
        // ---- layers: air (bright noise that grows) and tonal (a supersaw that climbs and ends on the root)
        if (eventType(p.type) || p.type == Zap) {
            if (p.air > 0.01f && eventType(p.type)) {
                const float aL = rng.uni(), aR = rng.uni();
                airLp[0] += 0.45f * (aL - airLp[0]); airLp[1] += 0.45f * (aR - airLp[1]);
                eL += (aL - airLp[0]) * p.air * 0.7f * gate; eR += (aR - airLp[1]) * p.air * 0.7f * gate;      // follows the main loudness curve (amp is applied below)
            }
            if (p.tonal > 0.01f && (p.type == NoiseRiser || p.type == PitchRiser || p.type == Downlifter)) {
                const float uu = p.type == Downlifter ? 1.0f - u : u;
                const float fHz = tonalHz(p.root, uu);
                static const double det[4] = { 0.989, 0.997, 1.003, 1.011 };
                float sL = 0.0f, sR = 0.0f;
                for (int i = 0; i < 4; ++i) { tph[i] += fHz * det[i] / sr; if (tph[i] >= 1.0) tph[i] -= 1.0; const float sw = (float) (2.0 * tph[i] - 1.0); if (i < 2) sL += sw; else sR += sw; }
                if (ctr == 6) { const double cut = std::min(2.0 * fHz + 800.0 * (double) p.tone + 600.0, 9000.0); s3[0].set(sr, cut, 0.8); s3[1].set(sr, cut, 0.8); }
                float lp2, bp2, hp2; s3[0].process(sL, lp2, bp2, hp2); const float tl = lp2; s3[1].process(sR, lp2, bp2, hp2);
                const float ta = (p.type == Downlifter ? std::pow(1.0f - u, 1.2f) : (0.1f + 0.9f * std::pow(u, 1.5f))) * p.tonal * 0.30f * gate;
                eL += tl * ta; eR += lp2 * ta;
            }
        }
        { const float m = 0.5f * (eL + eR), sd = 0.5f * (eL - eR) * w; l += m + sd; r += m - sd; }     // the extra layers obey the Width knob too (0 = mono)
        // drive + envelope + fades
        float g = amp * p.level * vel * typeTrim(p.type);
        if (p.type == Impact || p.type == SubDrop) g = p.level * vel * typeTrim(p.type) * (p.type == SubDrop ? amp : 1.0f);
        if (p.type == SnareRoll) g = amp * p.level * vel * typeTrim(p.type);
        if (p.gapBeats > 0.0f && (p.type == NoiseRiser || p.type == PitchRiser || p.type == ReverseCrash || p.type == SnareRoll)) {
            const double gapS = p.gapBeats * 60.0 / std::max(20.0, p.bpm) * sr; const double left = (double) (total - t);
            const double d = left - gapS, fade = 0.004 * sr;
            if (d <= 0.0) g = 0.0f; else if (d < fade) g *= (float) (d / fade);
        }
        if (p.type != SubDrop && p.type != Impact && p.drive > 0.01f) { l = std::tanh(l * drv) * 0.9f; r = std::tanh(r * drv) * 0.9f; }
        else if (p.type == Impact && p.drive > 0.01f) { l = std::tanh(l * drv) * 0.9f; r = std::tanh(r * drv) * 0.9f; }
        const long left = total - t;
        float fade = 1.0f;
        if (t < 32 && p.type != Impact) fade = (float) t / 32.0f;
        if (left < 96) fade *= (float) left / 96.0f;
        outL = l * g * fade; outR = r * g * fade;
        if (++t >= total) on = false;
        return true;
    }
    double snTone = 0.0;
};

// Freeverb style room for the tail (stereo, fixed size, damping)
class Reverb {
public:
    void prepare(double sr) {
        const double k = sr / 44100.0;
        static const int cl[4] = { 1557, 1617, 1491, 1422 }, ap[2] = { 225, 556 };
        for (int c = 0; c < 2; ++c) {
            for (int i = 0; i < 4; ++i) { comb[c][i].buf.assign((size_t) ((cl[i] + c * 23) * k) + 8, 0.0f); comb[c][i].idx = 0; comb[c][i].store = 0.0f; }
            for (int i = 0; i < 2; ++i) { all[c][i].buf.assign((size_t) (ap[i] * k) + 8, 0.0f); all[c][i].idx = 0; }
        }
    }
    void reset() { for (auto& c : comb) for (auto& x : c) { std::fill(x.buf.begin(), x.buf.end(), 0.0f); x.store = 0.0f; } for (auto& c : all) for (auto& x : c) std::fill(x.buf.begin(), x.buf.end(), 0.0f); }
    void process(float inL, float inR, float tail, float& oL, float& oR) {
        const float fb = 0.72f + 0.2f * tail, damp = 0.35f, in = (inL + inR) * 0.15f;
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
                const float b = a.buf[(size_t) a.idx];
                const float y = -s + b;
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

class Engine {
public:
    static constexpr int kVoices = 4;
    void prepare(double sampleRate) { sr = sampleRate; rv.prepare(sr); killAll(); }
    void killAll() { for (auto& v : voices) v.on = false; rv.reset(); }
    void trigger(const Params& p, float vel = 1.0f) {
        int slot = -1; long oldest = -1;
        for (int i = 0; i < kVoices; ++i) { if (!voices[i].on) { slot = i; break; } if (voices[i].t > oldest) { oldest = voices[i].t; slot = i; } }
        tail = p.tail;
        voices[slot].start(p, vel, sr, p.seed + (uint32_t) (counter++));
    }
    int activeVoices() const { int n = 0; for (auto& v : voices) if (v.on) ++n; return n; }
    bool tailRinging() const { return ringLevel > 1.0e-5f; }
    void process(float* L, float* R, int n) {
        for (int i = 0; i < n; ++i) {
            float sL = 0.0f, sR = 0.0f;
            for (auto& v : voices) if (v.on) { float a, b; v.render(a, b); sL += a; sR += b; }
            float rl, rr; rv.process(sL, sR, tail, rl, rr);
            const float wet = tail;
            float oL = sL + rl * wet * 1.5f, oR = sR + rr * wet * 1.5f;
            oL = softCeil(oL); oR = softCeil(oR);
            L[i] = oL; R[i] = oR;
            ringLevel = std::max(std::fabs(rl) * wet, ringLevel * 0.9999f);
        }
    }
private:
    Voice voices[kVoices]; Reverb rv; double sr = 44100.0; float tail = 0.3f, ringLevel = 0.0f; uint32_t counter = 0;
};

// Render one riser to audio (for the DRAG WAV button). Includes the reverb tail.
inline void render(const Params& p, double sr, double extraTailSec, std::vector<float>& L, std::vector<float>& R) {
    Engine e; e.prepare(sr); e.trigger(p, 1.0f);
    const long n = (long) std::lround((p.lengthSec + extraTailSec) * sr);
    L.assign((size_t) n, 0.0f); R.assign((size_t) n, 0.0f);
    for (long pos = 0; pos < n; pos += 512) e.process(L.data() + pos, R.data() + pos, (int) std::min(512L, n - pos));
}

// How long a riser must be so that it ends exactly on the next grid line (grid = bars*4 quarter notes).
inline double fitLengthSec(double ppqAtNote, double bpm, double gridBars) {
    const double G = std::max(1.0, gridBars * 4.0);
    double rem = G - std::fmod(std::max(0.0, ppqAtNote), G);
    if (rem < 0.5) rem += G;
    return rem * 60.0 / std::max(20.0, bpm);
}

} // namespace riser
