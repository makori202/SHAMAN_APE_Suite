// SHAMAN APE fuzz test: random parameters, odd block sizes, many sample rates, nasty inputs.
// Checks: no NaN/Inf, bounded output, silence in -> silence out (effects), no crash (build with -fsanitize).
#include <cstdio>
#include <chrono>
#include "SaDsp.h"
#include "ClipCore.h"
#include "GateCore.h"
#include "WideCore.h"
#include "MorphCore.h"
#include "RiserCore.h"
#include "RampCore.h"

static int fails = 0;
static sa::Rng R(12345);
static float rr(float lo, float hi) { return lo + (hi - lo) * R.pos(); }
static int ri(int lo, int hi) { return lo + (int) (R.pos() * (float) (hi - lo + 1)) % (hi - lo + 1); }
static const double kSr[] = { 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000 };
enum Inp { Silence, Noise, Sine, Hot, Dc, Tiny, Burst, kInp };
static float gen(int kind, long i, double sr) {
    switch (kind) {
        case Silence: return 0.0f;
        case Noise:   return 0.5f * R.uni();
        case Sine:    return 0.7f * (float) std::sin(2 * sa::kPi * 110.0 * (double) i / sr);
        case Hot:     return 4.0f * R.uni();                       // +12 dBFS noise
        case Dc:      return 0.4f;
        case Tiny:    return 1.0e-30f * R.uni();                   // denormal territory
        default:      return ((i / 2000) % 5 == 0) ? 1.0f * R.uni() : 0.0f;
    }
}
static void check(const char* who, const std::vector<float>& L, const std::vector<float>& R2, double sr, int inp, bool effect, float limit) {
    float pk = 0; bool bad = false; long badAt = -1;
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R2[i])) { bad = true; badAt = (long) i; break; }
        pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R2[i])));
    }
    if (bad) { ++fails; std::printf("FAIL %s: non finite at %ld (sr %.0f, input %d)\n", who, badAt, sr, inp); return; }
    if (pk > limit) { ++fails; std::printf("FAIL %s: peak %.2f > %.1f (sr %.0f, input %d)\n", who, pk, limit, sr, inp); }
    if (effect && inp == Silence) {                               // last 0.25 s must be silent
        float tail = 0; for (size_t i = L.size() * 3 / 4; i < L.size(); ++i) tail = std::max(tail, std::max(std::fabs(L[i]), std::fabs(R2[i])));
        if (tail > 1.0e-3f) { ++fails; std::printf("FAIL %s: silence in, tail %.5f out (sr %.0f)\n", who, tail, sr); }
    }
}
template <class F> static void drive(const char* who, double sr, int inp, bool effect, float limit, F&& run) {
    const long N = (long) (sr * 1.5);
    std::vector<float> L((size_t) N), Rr((size_t) N);
    for (long i = 0; i < N; ++i) { L[(size_t) i] = gen(inp, i, sr); Rr[(size_t) i] = gen(inp, i + 7, sr); }
    long pos = 0;
    while (pos < N) {
        int n = (R.pos() < 0.15f) ? ri(1, 3) : ri(1, 1500);
        n = (int) std::min<long>(n, N - pos);
        run(L.data() + pos, Rr.data() + pos, n, pos);
        pos += n;
    }
    check(who, L, Rr, sr, inp, effect, limit);
}

int main(int argc, char** argv) {
    const int iters = argc > 1 ? std::atoi(argv[1]) : 40;
    auto t0 = std::chrono::steady_clock::now();
    for (int it = 0; it < iters; ++it) {
        const double sr = kSr[ri(0, 7)]; const int inp = ri(0, kInp - 1);
        const double bpm = rr(20.0f, 300.0f);
        { // PsyClip
            clip::Clipper c; c.prepare(sr); clip::Params p;
            p.driveDb = rr(0, 24); p.ceilingDb = rr(-12, 0); p.shape = ri(0, 2); p.knee = rr(0, 1); p.mix = rr(0, 1); p.outDb = rr(-12, 6);
            static const int os[3] = { 1, 2, 4 }; p.oversample = os[ri(0, 2)]; static const float lp[5] = { 0, 60, 100, 150, 250 }; p.lowProtectHz = lp[ri(0, 4)];
            const float lim = sa::dbToLin(p.outDb) * (sa::dbToLin(p.ceilingDb) * p.mix + 4.0f * (1.0f - p.mix)) * 1.01f + 0.01f;   // wet never passes the ceiling, dry leaks through by (1-mix)
            drive("PsyClip", sr, inp, true, lim, [&](float* L, float* Rr, int n, long) { c.process(L, Rr, n, p); });
        }
        { // PsyGate
            gate::Gate g; g.prepare(sr); gate::Params p; for (auto& l : p.lvl) l = R.pos() < 0.3f ? 0.0f : rr(0, 1);
            static const double spb[6] = { 1, 2, 3, 4, 6, 8 }; p.stepsPerBeat = spb[ri(0, 5)]; p.len = ri(1, 16); p.offset = ri(0, 15); p.swing = rr(0, 1);
            p.attackMs = rr(0, 50); p.releaseMs = rr(0, 500); p.gateLen = rr(0.1f, 1); p.shape = rr(-1, 1); p.depth = rr(0, 1); p.mix = rr(0, 1);
            const double start = (double) rr(0, 5000);
            drive("PsyGate", sr, inp, true, 4.01f, [&](float* L, float* Rr, int n, long pos) { g.process(L, Rr, n, p, start + (double) pos / (sr * 60.0 / bpm), bpm); });
        }
        { // PsyWide
            wide::Imager w; w.prepare(sr); wide::Params p;
            p.xoverLow = rr(40, 400); p.xoverHigh = rr(1000, 12000); p.widthLow = rr(0, 2); p.widthMid = rr(0, 2); p.widthHigh = rr(0, 2);
            p.stereoize = rr(0, 1); p.balance = rr(-1, 1); p.midGainDb = rr(-12, 12); p.sideGainDb = rr(-12, 12); p.mix = rr(0, 1); p.outDb = rr(-12, 12);
            drive("PsyWide", sr, inp, true, 4.0f * 4.0f * 4.0f * 4.0f * 2.0f, [&](float* L, float* Rr, int n, long) { w.process(L, Rr, n, p); });
        }
        { // PsyMorphFX
            morph::Engine e; e.prepare(sr); morph::Params p; p.bpm = bpm;
            const auto& fl = morph::flavors();
            for (int k = 0; k < morph::kN; ++k) p.v[(size_t) k] = rr(0, 1);
            if (R.pos() < 0.5f) p.v = fl[(size_t) ri(0, (int) fl.size() - 1)].v;
            p.delayDiv = ri(0, 5); p.mix = rr(0, 1); p.outDb = rr(-12, 6); p.glideMs = rr(1, 500); p.intensity = rr(0, 1);
            drive("PsyMorphFX", sr, inp, true, sa::dbToLin(p.outDb) * (4.0f * (1.0f - p.mix)) + 1.05f, [&](float* L, float* Rr, int n, long pos) {
                if ((pos / 4000) % 3 == 0) for (int k = 0; k < morph::kN; ++k) p.v[(size_t) k] = rr(0, 1);   // jump all params around mid stream
                e.process(L, Rr, n, p); });
        }
        { // PsyRamp
            ramp::Filter f; f.prepare(sr); ramp::Params p;
            p.mode = ri(0, 1) ? ramp::Lfo : ramp::Rise; p.type = (ramp::Type) ri(0, 2);
            static const int ph[5] = { 4, 8, 16, 32, 64 }; p.phraseBars = ph[ri(0, 4)]; p.riseBars = ri(1, 32); p.offsetBars = ri(0, 63);
            p.startHz = rr(20, 20000); p.endHz = rr(20, 20000); p.curve = rr(-1, 1); p.hold = R.pos() < 0.5f; p.resRise = rr(0, 1);
            p.beatsPerCycle = rr(0.25f, 64.0f); p.shape = (ramp::Shape) ri(0, 5); p.centerHz = rr(40, 12000); p.octaves = rr(0, 5); p.stereo = rr(0, 1); p.glideMs = rr(0, 500);
            p.seed = (uint32_t) ri(1, 9999); p.res = rr(0, 1); p.drive = rr(0, 1); p.mix = rr(0, 1);
            const double start = (double) rr(0, 400);
            drive("PsyRamp", sr, inp, true, 8.0f, [&](float* L, float* Rr, int n, long pos) { f.process(L, Rr, n, p, start + (double) pos / (sr * 60.0 / bpm), bpm); });
        }
        { // PsyRiser (generator: not an effect)
            riser::Engine e; e.prepare(sr); riser::Params p;
            p.type = ri(0, 7); p.lengthSec = rr(0.05f, 6.0f); p.loHz = rr(20, 2000); p.hiHz = rr(500, 16000); p.res = rr(0, 1); p.drive = rr(0, 1); p.tone = rr(0, 1);
            p.width = rr(0, 1); p.level = rr(0, 1); p.tail = rr(0, 1); p.source = ri(0, 2); p.lowCutHz = rr(0, 250); p.widthMotion = rr(0, 1); p.rollSteps = R.pos() < 0.5f;
            p.gapBeats = rr(0, 4); p.bpm = bpm; p.seed = (uint32_t) ri(1, 99999);
            e.trigger(p, rr(0.0f, 1.0f));
            drive("PsyRiser", sr, Silence, false, 2.0f, [&](float* L, float* Rr, int n, long pos) { if (pos > 0 && R.pos() < 0.02f) e.trigger(p, 1.0f); e.process(L, Rr, n); });
        }
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%s (%d iterations, %.1f s, %d failures)\n", fails ? "FUZZ FAILED" : "FUZZ OK", iters, s, fails);
    return fails ? 1 : 0;
}
