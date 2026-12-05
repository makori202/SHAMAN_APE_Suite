// PsyEcho core tests. Build: g++ -std=c++17 -O2 -I../../shared echo_tests.cpp -o echo_tests && ./echo_tests
#include "../Source/EchoCore.h"
#include <cstdio>
using namespace echo;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static std::vector<float> sine(int n, double f, double sr, float a) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin(2 * sa::kPi * f * i / sr); return v; }
static int argmaxAbs(const std::vector<float>& x, int from, int to) { int k = from; float m = -1; for (int i = from; i < to && i < (int) x.size(); ++i) if (std::fabs(x[(size_t) i]) > m) { m = std::fabs(x[(size_t) i]); k = i; } return k; }
static float peak(const std::vector<float>& x, int from, int to) { float m = 0; for (int i = from; i < to && i < (int) x.size(); ++i) m = std::max(m, std::fabs(x[(size_t) i])); return m; }
static double rms(const std::vector<float>& x, int from, int to) { double s = 0; int n = 0; for (int i = from; i < to && i < (int) x.size(); ++i, ++n) s += (double) x[(size_t) i] * x[(size_t) i]; return n ? std::sqrt(s / n) : 0; }

// open filters, no ducking: makes timing tests exact
static Params clean() { Params p; p.lowCutHz = 20.0f; p.highCutHz = 20000.0f; p.duck = 0.0f; p.mix = 1.0f; p.feedback = 0.5f; return p; }

int main() {
    const double sr = 48000, bpm = 140;
    printf("T1 delay time follows tempo and note value\n");
    { // 1/8 at 140 BPM = 0.5 beat = 0.2142857 s = 10285.7 samples
      CHECK(std::fabs(Echo::delaySamples(2, bpm, sr) - 0.5 * 60.0 / 140.0 * sr) < 1e-6, "1/8 wrong");
      CHECK(std::fabs(Echo::delaySamples(3, 140, sr) / Echo::delaySamples(2, 140, sr) - 1.5) < 1e-6, "3/16 should be 1.5x of 1/8");
      CHECK(Echo::delaySamples(7, 20, sr) <= Echo::kMaxSeconds * sr + 1, "max length not clamped"); }

    printf("T2 first echo lands on time, ping-pong alternates L then R\n");
    for (int t : { 0, 2, 3, 5 }) {
        Params p = clean(); p.time = t; p.pingPong = true;
        Echo e; e.prepare(sr); const int N = (int) (sr * 2.5);
        std::vector<float> L((size_t) N, 0.0f), R((size_t) N, 0.0f); L[1000] = 0.8f; R[1000] = 0.8f;
        e.process(L.data(), R.data(), N, p, bpm);
        const int D = (int) std::lround(Echo::delaySamples(t, bpm, sr));
        const int k1 = argmaxAbs(L, 1100, 1000 + D + 200);
        CHECK(std::abs(k1 - (1000 + D)) <= 3, "time %d: first echo at +%d, expected +%d", t, k1 - 1000, D);
        CHECK(peak(R, 1100, 1000 + D + 200) < 0.01f, "time %d: ping-pong first echo leaked to R", t);
        if (1000 + 2 * D + 200 < N) { const int k2 = argmaxAbs(R, 1000 + D + 200, 1000 + 2 * D + 200);
            CHECK(std::abs(k2 - (1000 + 2 * D)) <= 4, "time %d: second echo on R at +%d, expected +%d", t, k2 - 1000, 2 * D); } }

    printf("T3 stereo mode keeps sides apart\n");
    { Params p = clean(); p.pingPong = false; p.time = 2; Echo e; e.prepare(sr); const int N = 30000;
      std::vector<float> L((size_t) N, 0.0f), R((size_t) N, 0.0f); L[100] = 0.8f; e.process(L.data(), R.data(), N, p, bpm);
      CHECK(peak(R, 0, N) < 1e-4f, "R should stay silent, got %f", peak(R, 0, N)); CHECK(peak(L, 200, N) > 0.2f, "L echo missing"); }

    printf("T4 feedback decays; max feedback with loud input stays bounded\n");
    { Params p = clean(); p.time = 0; p.feedback = 0.5f; Echo e; e.prepare(sr); const int N = (int) sr * 3;
      std::vector<float> L((size_t) N, 0.0f), R((size_t) N, 0.0f); L[10] = 1.0f; R[10] = 1.0f; e.process(L.data(), R.data(), N, p, bpm);
      const int D = (int) Echo::delaySamples(0, bpm, sr);
      CHECK(peak(L, N - D * 2, N) < 1e-3f, "echoes not decaying: %f", peak(L, N - D * 2, N)); }
    { Params p = clean(); p.time = 0; p.feedback = 0.95f; p.lowCutHz = 20; Echo e; e.prepare(sr); const int N = (int) sr * 10;
      auto L = sine(N, 300, sr, 1.0f), R = L; e.process(L.data(), R.data(), N, p, bpm);
      bool fin = true; for (float v : L) if (!std::isfinite(v)) fin = false; CHECK(fin, "NaN/Inf");
      CHECK(peak(L, 0, N) < 3.0f, "runaway: peak %f", peak(L, 0, N)); }

    printf("T5 ducking: repeats drop while the dry plays, come back in the gap\n");
    { const int N = (int) sr * 3; Params p = clean(); p.time = 0; p.feedback = 0.6f; p.mix = 1.0f;
      auto make = [&](float duck, std::vector<float>& Lw) {
          Params q = p; q.duck = duck; Echo e; e.prepare(sr);
          std::vector<float> L((size_t) N, 0.0f), R((size_t) N, 0.0f), dry((size_t) N, 0.0f);
          auto s = sine(N, 440, sr, 0.5f); for (int i = 0; i < N / 2; ++i) { L[(size_t) i] = s[(size_t) i]; R[(size_t) i] = s[(size_t) i]; dry[(size_t) i] = s[(size_t) i]; }
          e.process(L.data(), R.data(), N, q, bpm);
          Lw = L; };   // mix 1 = wet only
      std::vector<float> w0, w1; make(0.0f, w0); make(1.0f, w1);
      const double during0 = rms(w0, N / 4, N / 2), during1 = rms(w1, N / 4, N / 2);
      CHECK(during1 < during0 * 0.1, "duck while playing too weak: %.4f vs %.4f", during1, during0);
      const int gapFrom = N / 2 + (int) (0.05 * sr), gapTo = N / 2 + (int) (0.35 * sr);
      const double gap0 = rms(w0, gapFrom, gapTo), gap1 = rms(w1, gapFrom, gapTo);
      CHECK(gap1 > gap0 * 0.3, "echoes did not come back in the gap: %.4f vs %.4f", gap1, gap0); }

    printf("T6 low cut keeps the low end out of the repeats\n");
    { const int N = (int) sr * 2; auto run = [&](float lowCut) { Params p = clean(); p.time = 2; p.lowCutHz = lowCut; p.feedback = 0.3f; Echo e; e.prepare(sr);
          std::vector<float> L((size_t) N, 0.0f), R((size_t) N, 0.0f); auto s = sine(N, 60, sr, 0.5f); for (int i = 0; i < 4000; ++i) { L[(size_t) i] = s[(size_t) i]; R[(size_t) i] = s[(size_t) i]; }
          e.process(L.data(), R.data(), N, p, bpm); const int D = (int) Echo::delaySamples(2, bpm, sr); return rms(L, D + 500, D + 3500); };
      const double open = run(20.0f), cut = run(300.0f); CHECK(cut < open * 0.1, "60 Hz not removed from echo: %.4f vs %.4f", cut, open); }

    printf("T7 mix 0 = dry exactly; block size does not change the sound\n");
    { Params p; p.mix = 0.0f; Echo e; e.prepare(sr); const int N = 20000; auto L = sine(N, 300, sr, 0.4f), R = L, ref = L; e.process(L.data(), R.data(), N, p, bpm);
      double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(L[(size_t) i] - ref[(size_t) i])); CHECK(d < 1e-6, "mix 0 not dry: %g", d); }
    { Params p; p.wobble = 0.7f; Echo a, b; a.prepare(sr); b.prepare(sr); const int N = 60000; auto A = sine(N, 523, sr, 0.6f), A2 = A, B = A, B2 = A;
      a.process(A.data(), A2.data(), N, p, bpm); for (int pos = 0; pos < N; pos += 97) { const int n = std::min(97, N - pos); b.process(B.data() + pos, B2.data() + pos, n, p, bpm); }
      double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(A[(size_t) i] - B[(size_t) i])); CHECK(d < 1e-5, "block size changes output by %g", d); }

    printf("T8 tempo change glides without NaN; other sample rates work\n");
    for (double rate : { 44100.0, 96000.0 }) { Params p; Echo e; e.prepare(rate); const int N = (int) rate; auto L = sine(N, 200, rate, 0.5f), R = L;
      e.process(L.data(), L.data() + 0, 0, p, 140); e.process(L.data(), R.data(), N / 2, p, 140); e.process(L.data() + N / 2, R.data() + N / 2, N / 2, p, 90);
      bool fin = true; for (int i = 0; i < N; ++i) if (!std::isfinite(L[(size_t) i]) || std::fabs(L[(size_t) i]) > 4) fin = false; CHECK(fin, "sr %.0f: bad output", rate); }

    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
