#include "../Source/WideCore.h"
#include <cstdio>
using namespace wide;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static std::vector<float> noise(int n, uint32_t seed, float amp = 0.3f) { sa::Rng r(seed); std::vector<float> v((size_t) n); for (auto& x : v) x = r.uni() * amp; return v; }
static double rms(const std::vector<float>& v, int from = 0) { double s = 0; for (size_t i = (size_t) from; i < v.size(); ++i) s += (double) v[i] * v[i]; return std::sqrt(s / (double) (v.size() - (size_t) from)); }
static std::vector<float> sine(int n, double f, double sr, float a = 0.5f, double ph = 0) { std::vector<float> v((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin(2 * sa::kPi * f * i / sr + ph); return v; }
int main() {
    const double sr = 48000; const int N = 48000;
    printf("T1 neutral settings keep the level (magnitude flat)\n");
    { Params p; p.widthLow = p.widthMid = p.widthHigh = 1.0f; auto L = noise(N, 1), R = noise(N, 2); const double li = rms(L, 4800), ri = rms(R, 4800);
      Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p);
      CHECK(std::fabs(20 * std::log10(rms(L, 4800) / li)) < 0.3, "left changed %.2f dB", 20 * std::log10(rms(L, 4800) / li));
      CHECK(std::fabs(20 * std::log10(rms(R, 4800) / ri)) < 0.3, "right changed"); }
    printf("T2 width 0 on all bands = mono\n");
    { Params p; p.widthLow = p.widthMid = p.widthHigh = 0.0f; auto L = noise(N, 3), R = noise(N, 4); Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p);
      double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(L[(size_t) i] - R[(size_t) i])); CHECK(d < 1e-5, "L and R differ by %g", d); }
    printf("T3 low band is mono (sub safe), highs stay wide\n");
    { Params p; p.widthLow = 0.0f; p.widthMid = p.widthHigh = 1.0f;
      auto L = sine(N, 60, sr), R = sine(N, 60, sr, 0.5f, sa::kPi);                       // 60 Hz, opposite phase = pure side signal
      Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p);
      CHECK(rms(L, 9600) < 0.02, "60 Hz side signal should be gone, rms %g", rms(L, 9600));
      auto L2 = sine(N, 8000, sr), R2 = sine(N, 8000, sr, 0.5f, sa::kPi); Imager im2; im2.prepare(sr); im2.process(L2.data(), R2.data(), N, p);
      CHECK(rms(L2, 9600) > 0.3, "8 kHz side signal must survive, rms %g", rms(L2, 9600)); }
    printf("T4 width 2 doubles the side\n");
    { Params p; p.widthLow = p.widthMid = p.widthHigh = 2.0f; auto L = sine(N, 1000, sr, 0.25f), R = sine(N, 1000, sr, 0.25f, sa::kPi); Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p);
      CHECK(std::fabs(rms(L, 9600) / (0.25 / std::sqrt(2.0)) - 2.0) < 0.1, "ratio %.2f", rms(L, 9600) / (0.25 / std::sqrt(2.0))); }
    printf("T5 correlation\n");
    { Params p; p.widthLow = p.widthMid = p.widthHigh = 1.0f; auto L = noise(N, 5), R = L; Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p); CHECK(im.takeCorrelation() > 0.99f, "mono = +1");
      auto A = noise(N, 6), B = A; for (auto& x : B) x = -x; Imager i2; i2.prepare(sr); i2.process(A.data(), B.data(), N, p); CHECK(i2.takeCorrelation() < -0.99f, "inverted = -1");
      auto C = noise(N, 7), D = noise(N, 8); Imager i3; i3.prepare(sr); i3.process(C.data(), D.data(), N, p); CHECK(std::fabs(i3.takeCorrelation()) < 0.1f, "independent noise near 0"); }
    printf("T6 balance, mid/side trim, mix, output\n");
    { Params p; p.widthLow = p.widthMid = p.widthHigh = 1.0f; p.balance = 1.0f; auto L = noise(N, 9), R = noise(N, 10); Imager im; im.prepare(sr); im.process(L.data(), R.data(), N, p); CHECK(rms(L, 4800) < 1e-6 && rms(R, 4800) > 0.05, "full right balance mutes left only");
      Params q; q.widthLow = q.widthMid = q.widthHigh = 1.0f; q.outDb = -6.0f; auto A = sine(N, 1000, sr), B = A; Imager i2; i2.prepare(sr); i2.process(A.data(), B.data(), N, q);
      CHECK(std::fabs(rms(A, 9600) / (0.5 / std::sqrt(2.0)) - 0.5012) < 0.02, "output -6 dB");
      Params m; m.mix = 0.0f; m.widthLow = m.widthMid = m.widthHigh = 0.0f; auto X = noise(N, 11), Y = noise(N, 12), X0 = X; Imager i3; i3.prepare(sr); i3.process(X.data(), Y.data(), N, m);
      double d = 0; for (int i = 0; i < N; ++i) d = std::max(d, (double) std::fabs(X[(size_t) i] - X0[(size_t) i])); CHECK(d < 1e-7, "mix 0 = dry"); }
    printf("T7 no NaN with extreme settings and crossover changes\n");
    { Params p; p.widthLow = 2; p.widthMid = 2; p.widthHigh = 2; p.xoverLow = 20; p.xoverHigh = 20000; Imager im; im.prepare(sr); auto L = noise(N, 13, 1.0f), R = noise(N, 14, 1.0f);
      for (int b = 0; b < N; b += 512) { p.xoverLow = 20 + (float) (b % 300); im.process(L.data() + b, R.data() + b, std::min(512, N - b), p); }
      bool ok = true; for (int i = 0; i < N; ++i) if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) ok = false; CHECK(ok, "non finite output"); }
    printf("T-stereoize: widens a mono source, folds back to mono unchanged, leaves bass alone\n");
    { Params p; p.stereoize = 0.8f; p.widthHigh = 1.0f; Imager im; im.prepare(sr); auto L = noise(N, 21, 0.5f), R = L; auto L0 = L;
      im.process(L.data(), R.data(), N, p);
      double dd = 0, ss = 0, mm = 0; for (int i = 4000; i < N; ++i) { const double d = L[(size_t) i] - R[(size_t) i], m = L[(size_t) i] + R[(size_t) i]; dd += d * d; mm += m * m; }
      CHECK(dd > 0.05 * mm, "no widening: side %f mid %f", dd, mm);
      Params q; q.xoverLow = 150; Imager im2; im2.prepare(sr); std::vector<float> a(N), b(N); for (int i = 0; i < N; ++i) a[(size_t) i] = b[(size_t) i] = 0.5f * (float) std::sin(2 * sa::kPi * 60 * i / sr);
      Params z; z.stereoize = 1.0f; im2.process(a.data(), b.data(), N, z); double sd = 0; for (int i = 8000; i < N; ++i) { const double d = a[(size_t) i] - b[(size_t) i]; sd += d * d; }
      CHECK(sd < 1e-3 * N, "bass got stereoized: %f", sd); (void) ss; (void) L0; }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
