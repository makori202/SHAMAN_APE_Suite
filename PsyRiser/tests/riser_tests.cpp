#include "../Source/RiserCore.h"
#include <cstdio>
using namespace riser;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static double rms(const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt(s / (double) std::max<size_t>(1, b - a)); }
static double zeroCrossHz(const std::vector<float>& v, size_t a, size_t b, double sr) { int z = 0; for (size_t i = a + 1; i < b; ++i) if ((v[i - 1] < 0) != (v[i] < 0)) ++z; return z / 2.0 / ((double) (b - a) / sr); }
int main() {
    const double sr = 44100;
    printf("T1 every type: finite, audible, bounded, ends cleanly\n");
    for (int t = 0; t < kNumTypes; ++t) {
        Params p; p.type = t; p.lengthSec = 2.0; p.tail = 0.0f; p.drive = 0.5f; std::vector<float> L, R; render(p, sr, 0.5, L, R);
        bool fin = true; float pk = 0; for (size_t i = 0; i < L.size(); ++i) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false; pk = std::max({ pk, std::fabs(L[i]), std::fabs(R[i]) }); }
        CHECK(fin, "type %d NaN", t); CHECK(pk <= 1.0f, "type %d peak %f", t, pk); CHECK(pk > 0.05f, "type %d too quiet (%f)", t, pk);
        CHECK(rms(L, (size_t) (2.05 * sr), L.size()) < 1e-4, "type %d not silent after its length (tail 0): %g", t, rms(L, (size_t) (2.05 * sr), L.size()));
    }
    printf("T2 noise riser gets louder, downlifter gets quieter\n");
    { Params p; p.lengthSec = 4; p.tail = 0; p.type = NoiseRiser; std::vector<float> L, R; render(p, sr, 0, L, R); const size_t q = L.size() / 4;
      const double a = rms(L, 0, q), b = rms(L, q, 2 * q), c = rms(L, 2 * q, 3 * q), d = rms(L, 3 * q, 4 * q); CHECK(a < b && b < c && c < d, "riser rms %g %g %g %g", a, b, c, d);
      p.type = Downlifter; render(p, sr, 0, L, R); const double a2 = rms(L, 0, q), b2 = rms(L, q, 2 * q), c2 = rms(L, 2 * q, 3 * q), d2 = rms(L, 3 * q, 4 * q); CHECK(a2 > b2 && b2 > c2 && c2 > d2, "downlifter rms %g %g %g %g", a2, b2, c2, d2); }
    printf("T3 impact hits hard then decays\n");
    { Params p; p.type = Impact; p.lengthSec = 3; p.loHz = 45; p.tail = 0; std::vector<float> L, R; render(p, sr, 0, L, R); float pk = 0; size_t pi = 0; for (size_t i = 0; i < L.size(); ++i) if (std::fabs(L[i]) > pk) { pk = std::fabs(L[i]); pi = i; }
      CHECK(pi < (size_t) (0.1 * sr), "peak at %zu samples", pi); const size_t q = L.size() / 4; CHECK(rms(L, 3 * q, 4 * q) < 0.05 * rms(L, 0, q), "tail %g vs head %g", rms(L, 3 * q, 4 * q), rms(L, 0, q)); }
    printf("T4 sub drop falls, pitch riser climbs\n");
    { Params p; p.type = SubDrop; p.lengthSec = 3; p.loHz = 35; p.hiHz = 200; p.tail = 0; p.drive = 0; std::vector<float> L, R; render(p, sr, 0, L, R); const size_t n = L.size();
      const double f0 = zeroCrossHz(L, 0, n / 10, sr), f1 = zeroCrossHz(L, n * 8 / 10, n * 95 / 100, sr); CHECK(f0 > 2.0 * f1, "sub drop %g Hz -> %g Hz", f0, f1);
      p.type = PitchRiser; p.loHz = 150; p.hiHz = 2000; p.drive = 0; render(p, sr, 0, L, R); const double g0 = zeroCrossHz(L, n / 10, n * 2 / 10, sr), g1 = zeroCrossHz(L, n * 8 / 10, n * 9 / 10, sr); CHECK(g1 > 2.0 * g0, "pitch riser %g -> %g", g0, g1); }
    printf("T5 snare roll speeds up\n");
    { Params p; p.type = SnareRoll; p.lengthSec = 4; p.bpm = 140; p.tail = 0; std::vector<float> L, R; render(p, sr, 0, L, R);
      auto period = [&](size_t a, size_t b) { std::vector<double> e(b - a); double s = 0, m = 0; for (size_t i = a; i < b; ++i) { s += 0.01 * (std::fabs(L[i]) - s); e[i - a] = s; m += s; } m /= (double) e.size(); for (auto& v : e) v -= m;
          int best = 0; double bv = -1e30; for (int lag = (int) (0.035 * sr); lag < (int) (0.25 * sr); ++lag) { double c = 0; for (size_t i = 0; i + (size_t) lag < e.size(); ++i) c += e[i] * e[i + (size_t) lag]; c /= (double) (e.size() - (size_t) lag); if (c > bv) { bv = c; best = lag; } } return best / sr * 1000.0; };
      const size_t q = L.size() / 4; const double p0 = period(0, q), p3 = period(3 * q, 4 * q);
      CHECK(std::fabs(p0 - 156.0) < 20.0, "first quarter hit spacing %g ms (expected ~156)", p0); CHECK(std::fabs(p3 - 59.0) < 10.0, "last quarter hit spacing %g ms (expected ~59)", p3); }
    printf("T6 deterministic\n");
    { Params p; p.type = NoiseRiser; p.lengthSec = 1; std::vector<float> A, B, R; render(p, sr, 0.2, A, R); render(p, sr, 0.2, B, R); CHECK(A == B, "two renders differ"); p.seed = 2; std::vector<float> C; render(p, sr, 0.2, C, R); CHECK(A != C, "seed has no effect"); }
    printf("T7 fit to the next grid line\n");
    { const double bpm = 120; CHECK(std::fabs(fitLengthSec(33, bpm, 8) - 31 * 0.5) < 1e-9, "33 -> %g", fitLengthSec(33, bpm, 8));
      CHECK(std::fabs(fitLengthSec(32, bpm, 8) - 32 * 0.5) < 1e-9, "32 -> %g", fitLengthSec(32, bpm, 8));
      CHECK(std::fabs(fitLengthSec(63.9, bpm, 8) - (0.1 + 32) * 0.5) < 1e-6, "63.9 -> %g", fitLengthSec(63.9, bpm, 8));
      CHECK(std::fabs(fitLengthSec(5, bpm, 1) - 3 * 0.5) < 1e-9, "1 bar grid"); }
    printf("T8 reverb tail rings after the riser, and only when asked\n");
    { Params p; p.type = Impact; p.lengthSec = 0.5; p.tail = 1.0f; std::vector<float> L, R; render(p, sr, 2.0, L, R); const size_t s = (size_t) (0.6 * sr);
      CHECK(rms(L, s, s + (size_t) (0.5 * sr)) > 1e-3, "tail silent %g", rms(L, s, s + (size_t) (0.5 * sr)));
      p.tail = 0.0f; render(p, sr, 2.0, L, R); CHECK(rms(L, s, L.size()) < 1e-5, "tail 0 should be silent"); }
    printf("T9 polyphony limit and length\n");
    { Engine e; e.prepare(sr); Params p; p.lengthSec = 0.5; for (int i = 0; i < 7; ++i) e.trigger(p); CHECK(e.activeVoices() == Engine::kVoices, "voices %d", e.activeVoices());
      std::vector<float> L(512), R(512); int blocks = 0; while (e.activeVoices() > 0 && blocks < 100) { e.process(L.data(), R.data(), 512); ++blocks; }
      CHECK(std::abs(blocks * 512 - (int) (0.5 * sr)) < 512 + 8, "voice lasted %d samples", blocks * 512); }
    printf("T10 stereo width: width 0 = mono for noise riser\n");
    { Params p; p.type = NoiseRiser; p.width = 0.0f; p.lengthSec = 1; p.tail = 0; std::vector<float> L, R; render(p, sr, 0, L, R); double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max(d, (double) std::fabs(L[i] - R[i])); CHECK(d < 1e-6, "L-R %g", d);
      p.width = 1.0f; render(p, sr, 0, L, R); d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max(d, (double) std::fabs(L[i] - R[i])); CHECK(d > 0.01, "width 1 should be stereo"); }
    printf("T11 drop gap: silence just before the end, sound before it\n");
    { Params p; p.type = NoiseRiser; p.lengthSec = 2; p.tail = 0; p.bpm = 120; p.gapBeats = 0.5f; std::vector<float> L, R; render(p, sr, 0, L, R);
      const size_t n = (size_t) (2 * sr), gap = (size_t) (0.25 * sr);
      CHECK(rms(L, n - gap + 50, n - 10) < 1e-6, "gap not silent: %g", rms(L, n - gap + 50, n - 10)); CHECK(rms(L, n - gap - 4000, n - gap - 400) > 1e-3, "no sound before gap"); }
    printf("T12 sound colours, low cut, width motion, snare steps, tail in gap\n");
    { double rms0 = 0; for (int src = 0; src < 3; ++src) { Params p; p.type = NoiseRiser; p.source = src; p.lengthSec = 2; p.tail = 0; p.drive = 0; std::vector<float> L, R; render(p, sr, 0, L, R);
        const double r = rms(L, L.size() / 2, L.size()); if (src == 0) rms0 = r; CHECK(r > 0.4 * rms0 && r < 2.5 * rms0, "source %d level %g vs %g", src, r, rms0);
        for (float v : L) if (!std::isfinite(v)) { CHECK(false, "nan src %d", src); break; } } }
    { Params p; p.type = NoiseRiser; p.lengthSec = 2; p.tail = 0; p.drive = 0; p.loHz = 20; p.hiHz = 300; std::vector<float> L, R; render(p, sr, 0, L, R); const double a = rms(L, L.size() / 2, L.size());
      p.lowCutHz = 250.0f; render(p, sr, 0, L, R); const double b = rms(L, L.size() / 2, L.size()); CHECK(b < a * 0.7, "low cut did not remove low energy %g vs %g", b, a); }
    { Params p; p.type = NoiseRiser; p.lengthSec = 2; p.tail = 0; p.width = 1.0f; p.widthMotion = 1.0f; std::vector<float> L, R; render(p, sr, 0, L, R);
      auto side = [&](size_t a, size_t b) { double d = 0; for (size_t i = a; i < b; ++i) d += (L[i] - R[i]) * (L[i] - R[i]); return d / (double) (b - a); };
      const size_t n = L.size(); CHECK(side(n / 20, n / 5) < 0.5 * side(n * 4 / 5, n - 100), "width motion: start not narrower than end"); }
    { Params p; p.type = SnareRoll; p.lengthSec = 4; p.bpm = 120; p.tail = 0; p.rollSteps = true; std::vector<float> L, R; render(p, sr, 0, L, R);
      auto hits = [&](size_t a, size_t b) { int c = 0; float prev = 0; for (size_t i = a; i < b; ++i) { const float v = std::fabs(L[i]); if (v > 0.15f && prev <= 0.15f) ++c; prev = v; } return c; };
      const size_t q = L.size() / 4; const int h1 = hits(0, q), h4 = hits(3 * q, 4 * q); CHECK(h4 > 3 * h1, "steps: last quarter %d hits vs first %d", h4, h1); }
    { Params p; p.type = NoiseRiser; p.lengthSec = 2; p.bpm = 120; p.gapBeats = 2.0f; p.tail = 1.0f; std::vector<float> L, R; render(p, sr, 0, L, R);
      const size_t n = (size_t) (2 * sr), gap = (size_t) (1.0 * sr); CHECK(rms(L, n - gap + 2000, n - 2000) > 1e-4, "no reverb tail inside the gap"); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
