#include "../Source/ClipCore.h"
#include <cstdio>
using namespace clip;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static std::vector<float> sine(int n, double f, double sr, float a) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin(2 * sa::kPi * f * i / sr); return v; }
static double goertzel(const std::vector<float>& x, double f, double sr, int from) {
    double w = 2 * sa::kPi * f / sr, c = 2 * std::cos(w), s0 = 0, s1 = 0, s2 = 0; int n = 0;
    for (size_t i = (size_t) from; i < x.size(); ++i, ++n) { s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / n * 2;
}
int main() {
    const double sr = 44100; const int N = 44100;
    printf("T1 curves: transparent below the knee, bounded above\n");
    { for (int s = 0; s < kNumShapes; ++s) { CHECK(std::fabs(curve(0.05f, s, 0.5f) - 0.05f) < 0.01f, "shape %d not linear for small signals: %f", s, curve(0.05f, s, 0.5f));
        for (float x = -8; x <= 8; x += 0.01f) CHECK(std::fabs(curve(x, s, 0.5f)) <= 1.0001f, "shape %d exceeds 1 at %f -> %f", s, x, curve(x, s, 0.5f)); }
      for (int s = 0; s < kNumShapes; ++s) { float prev = -2; bool mono = true; for (float x = 0; x <= 6; x += 0.01f) { const float y = curve(x, s, 0.5f); if (y < prev - 1e-5f) mono = false; prev = y; } CHECK(mono, "shape %d not monotonic", s); } }
    printf("T2 the ceiling is never exceeded (all shapes, all oversampling, +18 dB drive)\n");
    for (int os : { 1, 2, 4 }) for (int s = 0; s < kNumShapes; ++s) {
        Params p; p.shape = s; p.oversample = os; p.driveDb = 18.0f; p.ceilingDb = -1.0f; Clipper c; c.prepare(sr);
        auto L = sine(N, 997, sr, 0.9f), R = sine(N, 1500, sr, 0.9f); c.process(L.data(), R.data(), N, p);
        float pk = 0; for (int i = 0; i < N; ++i) pk = std::max({ pk, std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i]) });
        CHECK(pk <= sa::dbToLin(-1.0f) + 1e-4f, "os %d shape %d peak %f", os, s, pk); }
    printf("T3 latency matches what we report\n");
    for (int os : { 2, 4 }) { Params p; p.oversample = os; p.shape = Hard; p.ceilingDb = 0.0f; Clipper c; c.prepare(sr); std::vector<float> L(2000, 0.0f), R(2000, 0.0f); L[500] = 0.5f; R[500] = 0.5f;
        c.process(L.data(), R.data(), 2000, p); int pkI = 0; float pk = 0; for (int i = 0; i < 2000; ++i) if (std::fabs(L[(size_t) i]) > pk) { pk = std::fabs(L[(size_t) i]); pkI = i; }
        CHECK(pkI - 500 == Clipper::latencySamples(os), "os %d: impulse peak at +%d, reported %d", os, pkI - 500, Clipper::latencySamples(os)); }
    printf("T4 quiet material passes unchanged (level and wet/dry alignment)\n");
    for (int os : { 1, 2, 4 }) { Params p; p.oversample = os; p.shape = Soft; p.knee = 0.3f; Clipper c; c.prepare(sr); auto L = sine(N, 440, sr, 0.1f), R = L;
        c.process(L.data(), R.data(), N, p); const double a = goertzel(L, 440, sr, 4000); CHECK(std::fabs(20 * std::log10(a / 0.1)) < 0.2, "os %d level error %.3f dB", os, 20 * std::log10(a / 0.1)); }
    printf("T5 mix = 0 gives the delayed dry signal (no phase smear)\n");
    { Params p; p.oversample = 4; p.mix = 0.0f; p.driveDb = 12.0f; Clipper c; c.prepare(sr); auto L = sine(N, 440, sr, 0.3f), R = L, ref = L; c.process(L.data(), R.data(), N, p);
      const int lat = Clipper::latencySamples(4); double d = 0; for (int i = lat + 10; i < N; ++i) d = std::max(d, (double) std::fabs(L[(size_t) i] - ref[(size_t) (i - lat)])); CHECK(d < 1e-5, "dry path off by %g", d); }
    printf("T6 oversampling reduces aliasing\n");
    { Params p; p.shape = Hard; p.driveDb = 12.0f; p.ceilingDb = -6.0f; const double f0 = 9100;           // 5th harmonic 45.5 kHz folds to 1.4 kHz
      double al[3]; int k = 0; for (int os : { 1, 2, 4 }) { p.oversample = os; Clipper c; c.prepare(sr); auto L = sine(N, f0, sr, 0.5f), R = L; c.process(L.data(), R.data(), N, p); al[k++] = goertzel(L, 1400, sr, 4000); }
      CHECK(al[1] < al[0] * 0.6, "2x should alias less than 1x: %g vs %g", al[1], al[0]); CHECK(al[2] < al[0] * 0.5, "4x should alias less than 1x: %g vs %g", al[2], al[0]); }
    printf("T7 block size independence and no NaN\n");
    { Params p; p.oversample = 4; p.driveDb = 20; Clipper a, b; a.prepare(sr); b.prepare(sr); auto A = sine(N, 777, sr, 0.8f), A2 = A, B = A, B2 = A; a.process(A.data(), A2.data(), N, p);
      for (int pos = 0; pos < N; pos += 123) { const int n = std::min(123, N - pos); b.process(B.data() + pos, B2.data() + pos, n, p); }
      double d = 0; bool fin = true; for (int i = 0; i < N; ++i) { d = std::max(d, (double) std::fabs(A[(size_t) i] - B[(size_t) i])); if (!std::isfinite(A[(size_t) i])) fin = false; } CHECK(d < 1e-6, "block size changes output by %g", d); CHECK(fin, "NaN"); }
    printf("T8 reduction meter\n");
    { Params p; p.shape = Hard; p.driveDb = 12.0f; p.ceilingDb = 0.0f; Clipper c; c.prepare(sr); auto L = sine(4410, 100, sr, 0.5f), R = L; c.process(L.data(), R.data(), 4410, p); CHECK(c.lastReductionDb > 5.0f, "reduction %f dB", c.lastReductionDb); }
    printf("T9 low protect keeps the bass clean but the ceiling still holds\n");
    { Params p; p.oversample = 2; p.driveDb = 12.0f; p.shape = Hard; p.ceilingDb = -1.0f;
      Params q = p; q.lowProtectHz = 250.0f; Clipper a, b; a.prepare(sr); b.prepare(sr);
      auto A = sine(N, 50, sr, 0.9f), A2 = A, B = A, B2 = A; a.process(A.data(), A2.data(), N, p); b.process(B.data(), B2.data(), N, q);
      const double h3a = goertzel(A, 150, sr, 4000), h3b = goertzel(B, 150, sr, 4000);
      CHECK(h3b < h3a * 0.4, "3rd harmonic of 50 Hz not reduced: %f vs %f", h3b, h3a);
      float pk = 0; for (float v : B) pk = std::max(pk, std::fabs(v)); CHECK(pk <= sa::dbToLin(-1.0f) + 1e-4f, "ceiling exceeded with low protect: %f", pk); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
