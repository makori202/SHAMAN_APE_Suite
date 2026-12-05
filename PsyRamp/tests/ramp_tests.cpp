#include "../Source/RampCore.h"
#include <cstdio>
using namespace ramp;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static const double sr = 48000, bpm = 120;            // 1 beat = 24000 samples, 1 bar = 96000
static double spq() { return sr * 60.0 / bpm; }

// run a sine of freq hz through the filter for [bar0, bar1) and return RMS of the last 0.2 s window
static float rmsAt(const Params& p, double hz, double ppqStart, double seconds) {
    Filter f; f.prepare(sr); const int n = (int) (sr * seconds);
    std::vector<float> L(n), R;
    for (int i = 0; i < n; ++i) L[i] = (float) std::sin(2.0 * sa::kPi * hz * i / sr);
    R = L; f.process(L.data(), R.data(), n, p, ppqStart, bpm);
    const int w = (int) (sr * 0.2); double s = 0; for (int i = n - w; i < n; ++i) s += (double) L[i] * L[i];
    return (float) std::sqrt(s / w) * 1.41421356f;
}
int main() {
    printf("T1 HP rise: 100 Hz passes at the start of the ramp and is cut at the end\n");
    { Params p; p.mode = Rise; p.type = HP; p.phraseBars = 8; p.riseBars = 8; p.startHz = 20; p.endHz = 1500; p.res = 0.0f;
      const float a = rmsAt(p, 100.0, 0.5 * 4, 0.6);                 // early in the window: HP is near 20 Hz
      const float e = rmsAt(p, 100.0, 7.74 * 4, 0.3);                // measured part is bars 7.79-7.89, still inside the window (HP near 1.3 kHz); the first 0.1 s is skipped for the 5 ms fade-in
      CHECK(a > 0.9f, "start of ramp should pass 100 Hz: %f", a);
      CHECK(e < 0.05f, "end of ramp should cut 100 Hz hard: %f", e); }
    printf("T2 phrase wrap: after the phrase ends the filter is bypassed (the snap)\n");
    { Params p; p.mode = Rise; p.type = HP; p.phraseBars = 8; p.riseBars = 4; p.startHz = 20; p.endHz = 2000; p.res = 0.0f; p.hold = false;
      const float a = rmsAt(p, 100.0, 8.5 * 4, 0.5);          // bar 8.5 = early in the next phrase, outside the window
      CHECK(a > 0.97f, "outside the ramp window the signal must be dry: %f", a); }
    printf("T3 hold keeps the filter at Start before the ramp\n");
    { Params p; p.mode = Rise; p.type = LP; p.phraseBars = 8; p.riseBars = 2; p.startHz = 300; p.endHz = 20000; p.res = 0.0f;
      p.hold = true; const float held = rmsAt(p, 5000.0, 1.0 * 4 + 0.0, 0.6);
      p.hold = false; const float free = rmsAt(p, 5000.0, 1.0 * 4, 0.6);
      CHECK(held < 0.05f, "LP hold at 300 Hz must kill 5 kHz: %f", held); CHECK(free > 0.97f, "no hold = bypass: %f", free); }
    printf("T4 block size does not change the output\n");
    { Params p; p.mode = Rise; p.type = LP; p.phraseBars = 4; p.riseBars = 4; p.startHz = 200; p.endHz = 12000; p.res = 0.4f;
      const int N = 96000; std::vector<float> A(N), B, a2, b2; sa::Rng rg(5); for (auto& x : A) x = 0.3f * rg.uni(); B = A; a2 = A; b2 = A;
      Filter f1; f1.prepare(sr); f1.process(A.data(), a2.data(), N, p, 8.0, bpm);
      Filter f2; f2.prepare(sr); for (int pos = 0; pos < N; pos += 512) { const int n = std::min(512, N - pos); f2.process(B.data() + pos, b2.data() + pos, n, p, 8.0 + pos / spq(), bpm); }
      double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(A[i] - B[i]));
      CHECK(d < 1e-3, "512-sample blocks differ from one block by %g", d); }
    printf("T5 curve: positive = slow start, fast finish\n");
    { Params p; p.startHz = 100; p.endHz = 10000; p.curve = 0.0f; const float mid0 = rampFreq(0.5f, p); p.curve = 0.8f; const float mid1 = rampFreq(0.5f, p);
      CHECK(std::fabs(mid0 - 1000.0f) < 1.0f, "linear-in-octaves midpoint = geometric mean: %f", mid0); CHECK(mid1 < mid0 * 0.7f, "curve 0.8 should be lower at the middle: %f vs %f", mid1, mid0);
      CHECK(std::fabs(rampFreq(0.0f, p) - 100.0f) < 0.01f && std::fabs(rampFreq(1.0f, p) - 10000.0f) < 1.0f, "ends"); }
    printf("T6 ramp window position\n");
    { Params p; p.phraseBars = 16; p.riseBars = 4; double t; float u; bool w;
      risePos(11.0 * 4, p, t, u, w); CHECK(!w, "bar 11 is before the window (bars 12-16)");
      risePos(14.0 * 4, p, t, u, w); CHECK(w && std::fabs(u - 0.5f) < 1e-4f, "bar 14 is halfway: %f", u);
      p.offsetBars = 2; risePos(14.0 * 4, p, t, u, w); CHECK(w && std::fabs(u - 0.0f) < 1e-4f, "offset shifts the window: u=%f", u);
      risePos(-1.0, p, t, u, w); CHECK(t >= 0.0 && t < 16.0, "negative positions wrap: %f", t); }
    printf("T7 LFO sine: cutoff swings with the cycle\n");
    { Params p; p.mode = Lfo; p.type = LP; p.shape = Sine; p.beatsPerCycle = 4.0; p.centerHz = 1000; p.octaves = 3.0f; p.res = 0.0f;
      // the cycle is 4 beats. Around beat 1.4 the sine is high (cutoff about 5 kHz, 3 kHz passes); around beat 3.4 it is low (about 200 Hz, 3 kHz is gone)
      const int n = (int) (sr * 0.3); std::vector<float> L(n), R;
      auto run = [&](double ppq) { Filter ff; ff.prepare(sr); for (int i = 0; i < n; ++i) L[i] = (float) std::sin(2.0 * sa::kPi * 3000.0 * i / sr); R = L;
          ff.process(L.data(), R.data(), n, p, ppq, bpm); double s = 0; for (int i = n - 4800; i < n; ++i) s += (double) L[i] * L[i]; return (float) std::sqrt(s / 4800) * 1.4142f; };
      const float hi = run(0.93), lo = run(2.93);
      CHECK(hi > 0.7f, "cutoff high: %f", hi); CHECK(lo < 0.1f, "cutoff low: %f", lo); }
    printf("T8 stereo phase: left and right cutoffs differ\n");
    { Params p; p.mode = Lfo; p.type = LP; p.shape = Sine; p.centerHz = 1000; p.octaves = 3; p.stereo = 1.0f; p.res = 0.0f;
      Filter f; f.prepare(sr); const int n = 48000; std::vector<float> L(n), R(n); for (int i = 0; i < n; ++i) L[i] = R[i] = (float) std::sin(2.0 * sa::kPi * 2500.0 * i / sr);
      f.process(L.data(), R.data(), n, p, 0.0, bpm); double d = 0; for (int i = 0; i < n; ++i) d = std::max(d, (double) std::fabs(L[i] - R[i]));
      CHECK(d > 0.3, "channels should differ: %g", d);
      p.stereo = 0.0f; Filter g; g.prepare(sr); for (int i = 0; i < n; ++i) L[i] = R[i] = (float) std::sin(2.0 * sa::kPi * 2500.0 * i / sr);
      g.process(L.data(), R.data(), n, p, 0.0, bpm); d = 0; for (int i = 0; i < n; ++i) d = std::max(d, (double) std::fabs(L[i] - R[i])); CHECK(d < 1e-6, "stereo 0 = identical channels: %g", d); }
    printf("T9 shapes stay in range, steps are deterministic and differ per seed\n");
    { for (int s = 0; s < 6; ++s) for (int k = 0; k < 1000; ++k) { const float v = lfoValue(k * 0.00137, s, 3); CHECK(v >= -1.0001f && v <= 1.0001f, "shape %d out of range %f", s, v); }
      CHECK(lfoValue(0.3, Steps, 5) == lfoValue(0.3, Steps, 5), "deterministic"); int diff = 0; for (int k = 0; k < 16; ++k) if (lfoValue((k + 0.5) / 16.0, Steps, 1) != lfoValue((k + 0.5) / 16.0, Steps, 2)) ++diff;
      CHECK(diff >= 12, "seeds should give different patterns (%d/16 differ)", diff);
      CHECK(std::fabs(lfoValue(0.75, Steps, 4) - lfoValue(1.75, Steps, 4)) < 1e-6f, "pattern repeats every cycle"); }
    printf("T10 stability: max resonance + drive on noise stays finite and bounded\n");
    { for (int type = 0; type < 3; ++type) { Params p; p.mode = Lfo; p.type = type; p.shape = Steps; p.centerHz = 800; p.octaves = 4; p.res = 1.0f; p.drive = 1.0f; p.beatsPerCycle = 0.25;
        const int N = 96000; std::vector<float> L(N), R; sa::Rng rg(9); for (auto& x : L) x = 0.5f * rg.uni(); R = L;
        Filter f; f.prepare(sr); f.process(L.data(), R.data(), N, p, 0.0, bpm); float pk = 0; bool ok = true;
        for (float x : L) { if (!std::isfinite(x)) ok = false; pk = std::max(pk, std::fabs(x)); }
        CHECK(ok, "type %d produced NaN/inf", type); CHECK(pk < 12.0f, "type %d peak %f too high", type, pk); printf("   type %d peak %.2f\n", type, pk); } }
    printf("T11 mix 0 is dry, and glide smooths the steps\n");
    { Params p; p.mode = Lfo; p.type = LP; p.mix = 0.0f; std::vector<float> A(4800, 0.5f), B = A; Filter f; f.prepare(sr); f.process(A.data(), B.data(), 4800, p, 0.0, bpm);
      CHECK(std::fabs(A.back() - 0.5f) < 1e-6f, "mix 0 must be dry");
      Params q; q.mode = Lfo; q.type = LP; q.shape = Steps; q.centerHz = 800; q.octaves = 3; q.beatsPerCycle = 1.0; q.res = 0.0f; q.mix = 1.0f;
      auto maxStep = [&](float gl) { Params r = q; r.glideMs = gl; Filter ff; ff.prepare(sr); std::vector<float> L(16), R(16); float prev = -1, mx = 0;
          for (int k = 0; k < 6000; ++k) { std::fill(L.begin(), L.end(), 0.0f); R = L; ff.process(L.data(), R.data(), 16, r, k * 16 / spq(), bpm);
              const float fr = ff.currentFreq(); if (prev > 0) mx = std::max(mx, std::fabs(std::log2(fr / prev))); prev = fr; } return mx; };
      const float j0 = maxStep(0.0f), j1 = maxStep(120.0f);
      CHECK(j0 > 0.5f, "random steps without glide should jump (octaves %f)", j0); CHECK(j1 < j0 * 0.2f, "glide should smooth the jumps: %f vs %f", j1, j0); }
    printf(fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
