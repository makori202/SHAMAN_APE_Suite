#include "../Source/MorphCore.h"
#include <cstdio>
#include <string>
using namespace morph;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static std::vector<float> sine(int n, double f, double sr, float a) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin(2 * sa::kPi * f * i / sr); return v; }
static double goertzel(const std::vector<float>& x, double f, double sr, int from) {
    double w = 2 * sa::kPi * f / sr, c = 2 * std::cos(w), s0 = 0, s1 = 0, s2 = 0; int n = 0;
    for (size_t i = (size_t) from; i < x.size(); ++i, ++n) { s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / n * 2;
}
static Vec flav(const char* name) { for (auto& f : flavors()) if (std::string(f.name) == name) return f.v; return flavors()[0].v; }
int main() {
    const double sr = 44100; const int N = 44100;
    printf("T1 XY blend: corners are exact, centre is the average\n");
    { const auto& F = flavors(); Vec a = F[0].v, b = F[1].v, c = F[2].v, d = F[3].v;
      auto eq = [](const Vec& p, const Vec& q) { for (int i = 0; i < kN; ++i) if (std::fabs(p[(size_t) i] - q[(size_t) i]) > 1e-6f) return false; return true; };
      CHECK(eq(blend(a, b, c, d, 0, 0), a), "BL"); CHECK(eq(blend(a, b, c, d, 1, 0), b), "BR"); CHECK(eq(blend(a, b, c, d, 0, 1), c), "TL"); CHECK(eq(blend(a, b, c, d, 1, 1), d), "TR");
      const Vec m = blend(a, b, c, d, 0.5f, 0.5f); for (int i = 0; i < kN; ++i) CHECK(std::fabs(m[(size_t) i] - 0.25f * (a[(size_t) i] + b[(size_t) i] + c[(size_t) i] + d[(size_t) i])) < 1e-6f, "centre %d", i);
      const Vec o = blend(a, b, c, d, -3, 9); CHECK(eq(o, c), "inputs are clamped"); }
    printf("T2 Clean flavor is transparent\n");
    { Params p; p.v = flav("Clean"); Engine e; e.prepare(sr); auto L = sine(N, 1000, sr, 0.3f), R = L; e.process(L.data(), R.data(), N, p);
      CHECK(std::fabs(20 * std::log10(goertzel(L, 1000, sr, 8000) / 0.3)) < 0.3, "level change %.2f dB", 20 * std::log10(goertzel(L, 1000, sr, 8000) / 0.3)); }
    printf("T3 safe for every flavor corner and random settings (no NaN, never above 1.0)\n");
    { sa::Rng rng(5); bool fin = true; float pk = 0;
      for (int trial = 0; trial < 120; ++trial) { Params p; for (int i = 0; i < kN; ++i) p.v[(size_t) i] = (trial < 12 ? flavors()[(size_t) trial].v[(size_t) i] : rng.pos()); if (trial % 5 == 0) for (auto& x : p.v) x = 1.0f;
          p.delayDiv = trial % 6; p.bpm = 60 + trial; Engine e; e.prepare(sr); std::vector<float> L(N), R(N); for (int i = 0; i < N; ++i) { L[(size_t) i] = rng.uni() * 0.9f; R[(size_t) i] = rng.uni() * 0.9f; }
          for (int b = 0; b < N; b += 256) e.process(L.data() + b, R.data() + b, std::min(256, N - b), p);
          for (int i = 0; i < N; ++i) { if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) fin = false; pk = std::max({ pk, std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i]) }); } }
      CHECK(fin, "non finite output"); CHECK(pk <= 1.0001f, "peak %f", pk); }
    printf("T4 filter: low cutoff removes highs, high-pass removes lows\n");
    { Params p; p.v = flav("Clean"); p.v[Cut] = 0.35f; Engine e; e.prepare(sr); auto A = sine(N, 200, sr, 0.3f), B = sine(N, 8000, sr, 0.3f), A2 = A, B2 = B; e.process(A.data(), A2.data(), N, p);
      Engine e2; e2.prepare(sr); e2.process(B.data(), B2.data(), N, p); CHECK(goertzel(A, 200, sr, 8000) > 0.25 && goertzel(B, 8000, sr, 8000) < 0.02, "LP: low %g high %g", goertzel(A, 200, sr, 8000), goertzel(B, 8000, sr, 8000));
      p.v[Mode] = 1.0f; p.v[Cut] = 0.6f; Engine e3; e3.prepare(sr); auto C = sine(N, 100, sr, 0.3f), C2 = C; e3.process(C.data(), C2.data(), N, p); CHECK(goertzel(C, 100, sr, 8000) < 0.02, "HP leaves %g at 100 Hz", goertzel(C, 100, sr, 8000)); }
    printf("T5 ring modulation makes sum and difference tones\n");
    { Params p; p.v = flav("Clean"); p.v[Ring] = 1.0f; p.v[RingHz] = 0.5f;                     // carrier = 20 * 100^0.5 = 200 Hz
      Engine e; e.prepare(sr); auto L = sine(N, 1000, sr, 0.3f), R = L; e.process(L.data(), R.data(), N, p);
      CHECK(goertzel(L, 800, sr, 8000) > 0.05 && goertzel(L, 1200, sr, 8000) > 0.05, "sidebands %g %g", goertzel(L, 800, sr, 8000), goertzel(L, 1200, sr, 8000)); CHECK(goertzel(L, 1000, sr, 8000) < 0.03, "original tone should be gone: %g", goertzel(L, 1000, sr, 8000)); }
    printf("T6 delay time follows the tempo division\n");
    { Params p; p.v = flav("Clean"); p.v[DlyMix] = 1.0f; p.v[DlyFb] = 0.0f; p.bpm = 120; p.delayDiv = 0; Engine e; e.prepare(sr); std::vector<float> L(N, 0.0f), R(N, 0.0f); L[100] = 0.5f; R[100] = 0.5f;
      e.process(L.data(), R.data(), N, p); size_t pk = 0; float m = 0; for (size_t i = 2000; i < L.size(); ++i) if (std::fabs(L[i]) > m) { m = std::fabs(L[i]); pk = i; }
      CHECK(std::abs((int) pk - (100 + 22050)) < 40, "1/4 at 120 BPM: echo at %zu, expected %d", pk, 100 + 22050);
      p.delayDiv = 1; Engine e2; e2.prepare(sr); std::vector<float> A(N, 0.0f), B(N, 0.0f); A[100] = 0.5f; B[100] = 0.5f; e2.process(A.data(), B.data(), N, p); pk = 0; m = 0; for (size_t i = 2000; i < A.size(); ++i) if (std::fabs(A[i]) > m) { m = std::fabs(A[i]); pk = i; }
      CHECK(std::abs((int) pk - (100 + 11025)) < 40, "1/8: echo at %zu", pk); }
    printf("T7 maximum feedback stays stable and decays\n");
    { Params p; p.v = flav("Frozen Verb"); for (auto& x : p.v) x = 1.0f; p.v[Drive] = 0.0f; p.v[Crush] = 0.0f; p.v[Ring] = 0.0f; Engine e; e.prepare(sr); sa::Rng rng(9); const int T = (int) sr * 20; std::vector<float> L((size_t) T, 0.0f), R((size_t) T, 0.0f);
      for (int i = 0; i < (int) sr / 2; ++i) { L[(size_t) i] = rng.uni() * 0.3f; R[(size_t) i] = rng.uni() * 0.3f; } for (int b = 0; b < T; b += 512) e.process(L.data() + b, R.data() + b, std::min(512, T - b), p);
      double a = 0, c = 0; for (int i = (int) sr; i < (int) sr * 3; ++i) a += (double) L[(size_t) i] * L[(size_t) i]; for (int i = T - (int) sr * 2; i < T; ++i) c += (double) L[(size_t) i] * L[(size_t) i];
      bool fin = true; for (float x : L) if (!std::isfinite(x) || std::fabs(x) > 1.0f) fin = false; CHECK(fin, "unstable"); CHECK(c < a, "tail should decay (%g -> %g)", a, c); }
    printf("T8 mix 0 is the dry signal\n");
    { Params p; p.v = flav("Bit Storm"); p.mix = 0.0f; Engine e; e.prepare(sr); auto L = sine(N, 440, sr, 0.4f), R = L, ref = L; e.process(L.data(), R.data(), N, p); double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(L[(size_t) i] - ref[(size_t) i])); CHECK(d < 1e-6, "differs by %g", d); }
    printf("T9 motion\n");
    { float x, y; motion(0, 0.3f, 1.0f, 0.4f, 0.6f, x, y); CHECK(x == 0.4f && y == 0.6f, "off keeps the centre"); motion(1, 0.25f, 0.6f, 0.5f, 0.5f, x, y); CHECK(std::fabs(x - 0.8f) < 1e-4f && std::fabs(y - 0.5f) < 1e-3f, "circle at quarter: %f %f", x, y);
      bool inRange = true; for (int m = 1; m <= 6; ++m) for (int i = 0; i < 200; ++i) { motion(m, i / 200.0f, 1.0f, 0.9f, 0.1f, x, y); if (x < 0 || x > 1 || y < 0 || y > 1) inRange = false; } CHECK(inRange, "motion must stay inside the pad"); }
    printf("T10 moving the puck fast does not click\n");
    { Params p; p.v = flav("Clean"); Engine e; e.prepare(sr); auto L = sine(N, 300, sr, 0.3f), R = L; float maxJump = 0;
      for (int b = 0; b < N; b += 64) { const float x = (b / 64) % 2 ? 0.0f : 1.0f; p.v = blend(flav("Clean"), flav("Acid Sweep"), flav("Clean"), flav("Acid Sweep"), x, 0.0f); e.process(L.data() + b, R.data() + b, std::min(64, N - b), p); }
      for (size_t i = 1; i < L.size(); ++i) maxJump = std::max(maxJump, std::fabs(L[i] - L[i - 1])); CHECK(maxJump < 0.2f, "max sample jump %f", maxJump); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
