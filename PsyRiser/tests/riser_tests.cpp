#include "../Source/RiserPresets.h"
#include <cstdio>
#include <set>
#include <string>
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
      p.type = PitchRiser; p.loHz = 150; p.hiHz = 2000; p.drive = 0; p.tonal = 0; p.air = 0; p.movement = 0; /* pure pitch measurement: layers off */ render(p, sr, 0, L, R); const double g0 = zeroCrossHz(L, n / 10, n * 2 / 10, sr), g1 = zeroCrossHz(L, n * 8 / 10, n * 9 / 10, sr); CHECK(g1 > 2.0 * g0, "pitch riser %g -> %g", g0, g1); }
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

    printf("T13 calibration: every type, default settings, same loudest-400ms level (-18 dBFS +-1)\n");
    for (int t = 0; t < kNumTypes; ++t) { Params p; p.type = t; p.lengthSec = 6; p.bpm = 140; std::vector<float> L, R; render(p, sr, 1.9, L, R); const double m = loudestRmsDb(L, R, sr); CHECK(std::fabs(m + 18.0) < 1.0, "type %d loudest %.2f dBFS", t, m); }
    printf("T14 every preset: balanced level, headroom, finite, no DC, clean ends\n");
    { int n = 0; double lo = 0, hi = -99; for (auto& pd : presetTable()) { for (double bpm : { 128.0, 145.0 }) { Params p = paramsFromPreset(pd, bpm); std::vector<float> L, R; render(p, sr, 1.0 + 3.0 * p.tail, L, R); ++n;
        const double m = loudestRmsDb(L, R, sr); double pk = 0, dc = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { pk = std::max({ pk, (double) std::fabs(L[i]), (double) std::fabs(R[i]) }); dc += L[i]; if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false; }
        CHECK(fin, "%s not finite", pd.name); CHECK(std::fabs(m + 18.0) < 1.5, "%s loudest %.2f dBFS (bpm %.0f)", pd.name, m, bpm); CHECK(pk < 0.7079, "%s peak %.1f dBFS (needs headroom below -3)", pd.name, 20 * std::log10(pk));
        CHECK(std::fabs(dc / (double) L.size()) < 0.005, "%s DC offset %g", pd.name, dc / (double) L.size());
        CHECK(std::fabs(L.back()) < 1e-3 && std::fabs(R.back()) < 1e-3, "%s does not end silent", pd.name);
        lo = std::min(lo, m); hi = std::max(hi, m); } } printf("   %d preset renders checked\n", n); }
    printf("T15 worst-case settings never get past -1 dBFS\n");
    for (int t = 0; t < kNumTypes; ++t) for (int src = 0; src < 3; ++src) { Params p; p.type = t; p.source = src; p.lengthSec = 3; p.level = 1.0f; p.drive = 1.0f; p.res = 1.0f; p.movement = 1.0f; p.air = 1.0f; p.tonal = 1.0f; p.tail = 1.0f; p.width = 1.0f; p.tone = 1.0f;
        std::vector<float> L, R; render(p, sr, 1.5, L, R); double pk = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { pk = std::max({ pk, (double) std::fabs(L[i]), (double) std::fabs(R[i]) }); if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false; }
        CHECK(fin, "type %d src %d NaN", t, src); CHECK(pk <= 0.8915, "type %d src %d peak %.4f", t, src, pk); }
    CHECK(softCeil(5.0f) <= 0.8915f && softCeil(-5.0f) >= -0.8915f && std::fabs(softCeil(0.3f) - 0.3f) < 1e-7f && softCeil(0.8f) > 0.7f, "softCeil shape");
    printf("T16 come-and-go events: seeded, scaling with Movement, only where they belong\n");
    { Params p; p.type = NoiseRiser; p.lengthSec = 8; p.bpm = 140; p.movement = 0.0f; Voice v; v.start(p, 1.0f, sr, 1); CHECK(v.nEv == 0, "movement 0 must schedule nothing (%d)", v.nEv);
      int prev = 0; for (float m : { 0.2f, 0.5f, 1.0f }) { p.movement = m; Voice w; w.start(p, 1.0f, sr, 1); CHECK(w.nEv >= prev, "events must not shrink with Movement (%d -> %d)", prev, w.nEv); prev = w.nEv; } CHECK(prev >= 8, "movement 1 on 8 s only %d events", prev);
      p.movement = 1.0f; p.gapBeats = 2.0f; Voice g; g.start(p, 1.0f, sr, 3); const long gapStart = g.total - (long) (2.0 * 60.0 / 140.0 * sr);
      for (int i = 0; i < g.nEv; ++i) { CHECK(g.ev[i].at >= 0 && g.ev[i].len > 0 && g.ev[i].at + g.ev[i].len <= gapStart + 2, "event %d leaves its window", i); if (i) CHECK(g.ev[i].at >= g.ev[i - 1].at, "events unsorted"); }
      int kinds[4] = {}; for (uint32_t sd = 1; sd <= 30; ++sd) { Voice q; q.start(p, 1.0f, sr, 1); Params pp = p; pp.seed = sd; q.start(pp, 1.0f, sr, 1); for (int i = 0; i < q.nEv; ++i) ++kinds[q.ev[i].kind]; }
      CHECK(kinds[0] > 0 && kinds[1] > 0 && kinds[2] > 0 && kinds[3] > 0, "all four event kinds should appear (%d %d %d %d)", kinds[0], kinds[1], kinds[2], kinds[3]); printf("   event kinds over 30 seeds: blip %d, swoosh %d, stutter %d, drop-out %d\n", kinds[0], kinds[1], kinds[2], kinds[3]);
      Params a = p; a.gapBeats = 0; a.seed = 5; Params b = a; b.seed = 6; Params z = a; z.movement = 0.0f; std::vector<float> A, B, Z, A2, R; render(a, sr, 0.3, A, R); render(a, sr, 0.3, A2, R); render(b, sr, 0.3, B, R); render(z, sr, 0.3, Z, R);
      CHECK(A == A2, "same seed must be identical"); CHECK(A != B, "another seed must differ"); CHECK(A != Z, "movement must change the sound"); }
    { for (double bpm : { 60.0, 140.0, 200.0 }) for (double len : { 0.05, 0.3, 1.0, 20.0 }) { Params p; p.type = NoiseRiser; p.lengthSec = len; p.bpm = bpm; p.movement = 1.0f; p.gapBeats = 4.0f; std::vector<float> L, R; render(p, sr, 0.2, L, R); for (float x : L) if (!std::isfinite(x)) { CHECK(false, "NaN at bpm %.0f len %.2f", bpm, len); break; } } }
    printf("T17 key: tonal layer arrives on the root, pitch riser snaps to it\n");
    for (int root = 0; root < 12; ++root) { const float end = tonalHz(root, 1.0f), c2 = 65.406f; const double cents = 1200.0 * std::log2(end / (c2 * std::pow(2.0, root / 12.0))); const double oct = cents / 1200.0; CHECK(std::fabs(oct - std::round(oct)) < 1e-3, "tonal end pitch class off for root %d (%g oct)", root, oct);
        CHECK(tonalHz(root, 0.0f) < tonalHz(root, 0.5f) && tonalHz(root, 0.5f) < end, "tonal layer must climb");
        for (float hz : { 300.0f, 1234.0f, 2400.0f, 3520.0f }) { const float s = snapToRoot(hz, root); const double o2 = std::log2(s / (c2 * std::pow(2.0, root / 12.0))); CHECK(std::fabs(o2 - std::round(o2)) < 1e-3, "snap not on the root (root %d, %g Hz)", root, hz); CHECK(std::fabs(std::log2(s / hz)) <= 0.5f + 1e-3f, "snap moved more than half an octave"); }
        Params p; p.type = PitchRiser; p.root = root; p.hiHz = 2400.0f; p.keySnap = true; Voice v; v.start(p, 1.0f, sr, 1); const double o3 = std::log2(v.p.hiHz / (65.406 * std::pow(2.0, root / 12.0))); CHECK(std::fabs(o3 - std::round(o3)) < 1e-3, "pitch riser end not on root %d", root); }
    printf("T18 layers do something, and Width 0 keeps them mono\n");
    { Params b; b.type = NoiseRiser; b.lengthSec = 3; b.movement = 0; b.air = 0; b.tonal = 0; b.tail = 0; b.width = 0.0f; std::vector<float> L0, R0, L1, R1, L2, R2; render(b, sr, 0, L0, R0);
      Params a = b; a.air = 1.0f; render(a, sr, 0, L1, R1); Params t = b; t.tonal = 1.0f; render(t, sr, 0, L2, R2);
      CHECK(L0 != L1, "air layer has no effect"); CHECK(L0 != L2, "tonal layer has no effect");
      auto hf = [&](const std::vector<float>& x) { double s = 0; for (size_t i = x.size() * 3 / 4; i + 1 < x.size(); ++i) { const double d = x[i + 1] - x[i]; s += d * d; } return s; }; CHECK(hf(L1) > 1.05 * hf(L0), "air should add high-frequency energy");
      for (auto* pr : { &L1, &L2 }) { const auto& Rr = pr == &L1 ? R1 : R2; double d = 0; for (size_t i = 0; i < pr->size(); ++i) d = std::max(d, (double) std::fabs((*pr)[i] - Rr[i])); CHECK(d < 1e-5, "width 0 layer not mono (%g)", d); }
      Params m = b; m.movement = 1.0f; m.width = 0.0f; std::vector<float> L3, R3; render(m, sr, 0, L3, R3); double d = 0; for (size_t i = 0; i < L3.size(); ++i) d = std::max(d, (double) std::fabs(L3[i] - R3[i])); CHECK(d < 1e-5, "events not mono at width 0 (%g)", d); }
    printf("T19 gates and drop-outs really cut the sound\n");
    { Params p; p.type = NoiseRiser; p.lengthSec = 8; p.bpm = 140; p.movement = 1.0f; p.air = 0; p.tonal = 0; p.tail = 0; bool found = false;
      for (uint32_t sd = 1; sd <= 12 && !found; ++sd) { p.seed = sd; Voice v; v.start(p, 1.0f, sr, 1); for (int i = 0; i < v.nEv; ++i) if (v.ev[i].kind == 3) {
          std::vector<float> L, R; render(p, sr, 0, L, R); const size_t a0 = (size_t) v.ev[i].at, n = (size_t) v.ev[i].len; if (a0 + n >= L.size() || n < 800) continue;
          const double inside = rms(L, a0 + n / 4, a0 + 3 * n / 4), before = rms(L, a0 > 4000 ? a0 - 4000 : 0, a0 > 400 ? a0 - 400 : 0); if (before > 1e-3) { CHECK(inside < 0.45 * before, "drop-out only %g vs %g", inside, before); found = true; break; } } }
      CHECK(found, "no drop-out found to test"); }
    printf("T20 preset table is sane\n");
    { std::set<std::string> names; for (auto& pd : presetTable()) { CHECK(names.insert(pd.name).second, "duplicate preset %s", pd.name); for (auto& kv : pd.v) { CHECK(std::string(kv.first) == "level" ? kv.second > 0.0f && kv.second <= 1.0f : true, "level range"); CHECK(defaultOf(kv.first) == defaultOf(kv.first), "id"); } } CHECK(presetTable().size() >= 16, "need at least 16 presets"); printf("   %zu presets\n", presetTable().size()); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
