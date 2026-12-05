#include "../Source/GateCore.h"
#include <cstdio>
using namespace gate;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
int main() {
    const double sr = 48000, bpm = 120; const int stepLen = (int) (sr * 60 / bpm / 4);   // 1/16 = 6000 samples
    printf("T1 on/off pattern follows the grid\n");
    { Params p; for (int i = 0; i < 16; ++i) p.lvl[i] = (i % 2 == 0) ? 1.0f : 0.0f; p.attackMs = 0.5f; p.releaseMs = 1.0f;
      Gate g; g.prepare(sr); std::vector<float> L(stepLen * 4, 1.0f), R = L; g.process(L.data(), R.data(), (int) L.size(), p, 0.0, bpm);
      CHECK(L[stepLen / 2] > 0.99f, "step 0 should be open: %f", L[stepLen / 2]);
      CHECK(L[stepLen + stepLen / 2] < 0.01f, "step 1 should be closed: %f", L[stepLen + stepLen / 2]);
      CHECK(L[2 * stepLen + stepLen / 2] > 0.99f, "step 2 open");
      CHECK(R[stepLen + stepLen / 2] < 0.01f, "right channel too"); }
    printf("T2 block boundaries do not matter\n");
    { Params p; fromString("X.xX.x.XX.x.X.xX", p.lvl); std::vector<float> A(48000, 1.0f), B = A, a2 = A, b2 = A;
      Gate g1; g1.prepare(sr); g1.process(A.data(), a2.data(), 48000, p, 0.0, bpm);
      Gate g2; g2.prepare(sr); for (int pos = 0; pos < 48000; pos += 333) { const int n = std::min(333, 48000 - pos); g2.process(B.data() + pos, b2.data() + pos, n, p, (double) pos / (sr * 60 / bpm), bpm); }
      double d = 0; for (int i = 0; i < 48000; ++i) d = std::max(d, (double) std::fabs(A[i] - B[i])); CHECK(d < 1e-4, "block size changes output by %g", d); }
    printf("T3 attack and release are smooth (no clicks)\n");
    { Params p; for (int i = 0; i < 16; ++i) p.lvl[i] = (i % 2 == 0) ? 1.0f : 0.0f; p.attackMs = 5; p.releaseMs = 20;
      Gate g; g.prepare(sr); std::vector<float> L(stepLen * 8, 1.0f), R = L; g.process(L.data(), R.data(), (int) L.size(), p, 0.0, bpm);
      float maxJump = 0; for (size_t i = 1; i < L.size(); ++i) maxJump = std::max(maxJump, std::fabs(L[i] - L[i - 1])); CHECK(maxJump < 0.02f, "jump %f", maxJump); }
    printf("T4 depth and mix\n");
    { Params p; for (int i = 0; i < 16; ++i) p.lvl[i] = 0.0f; p.depth = 0.5f; Gate g; g.prepare(sr); std::vector<float> L(stepLen * 4, 1.0f), R = L;
      g.process(L.data(), R.data(), (int) L.size(), p, 0.0, bpm); CHECK(std::fabs(L.back() - 0.5f) < 0.02f, "depth 50%% gives %f", L.back());
      p.depth = 1.0f; p.mix = 0.0f; Gate g2; g2.prepare(sr); std::vector<float> A(stepLen * 4, 1.0f), B = A; g2.process(A.data(), B.data(), (int) A.size(), p, 0.0, bpm);
      CHECK(std::fabs(A.back() - 1.0f) < 1e-6f, "mix 0 must be dry"); }
    printf("T5 gate length closes the end of each step\n");
    { Params p; p.gateLen = 0.5f; p.attackMs = 0.1f; p.releaseMs = 0.1f; Gate g; g.prepare(sr); std::vector<float> L(stepLen * 2, 1.0f), R = L; g.process(L.data(), R.data(), (int) L.size(), p, 0.0, bpm);
      CHECK(L[stepLen / 4] > 0.99f, "first half open"); CHECK(L[stepLen * 3 / 4] < 0.05f, "second half closed %f", L[stepLen * 3 / 4]); }
    printf("T6 offset and pattern length\n");
    { Params p; p.len = 4; fromString("X...", p.lvl); int s; float f; locate(0.0, p, s, f); CHECK(s == 0, "start step"); locate(1.0, p, s, f); CHECK(s == 0, "step 4 wraps to 0: %d", s);
      locate(0.25, p, s, f); CHECK(s == 1, "second step"); p.offset = 1; locate(0.25, p, s, f); CHECK(s == 0, "offset 1: %d", s); locate(0.0, p, s, f); CHECK(s == 3, "offset wraps backwards: %d", s); }
    printf("T7 swing makes the 2nd step of each pair longer\n");
    { Params p; p.swing = 1.0f; int s; float f; locate(0.25 * 1.2 / 1.0, p, s, f);   // 0.3 quarters = 1.2 steps
      CHECK(s == 0, "with full swing 1.2 steps is still step 0: %d", s); p.swing = 0.0f; locate(0.3, p, s, f); CHECK(s == 1, "no swing: step 1"); }
    printf("T8 patterns from strings\n");
    { float l[16]; fromString("X.x", l); CHECK(l[0] == 1.0f && l[1] == 0.0f && std::fabs(l[2] - 0.7f) < 1e-6f && l[3] == 0.0f, "string parse"); }
    printf("T9 step shape: pluck decays inside a step, swell rises\n");
    { Params p; p.attackMs = 0; p.releaseMs = 0; p.shape = -1.0f; Gate g; g.prepare(44100); std::vector<float> L(44100 / 8, 1.0f), R = L; g.process(L.data(), R.data(), (int) L.size(), p, 0.0, 120.0);
      CHECK(L[10] > 0.9f && L[(size_t) (L.size() / 2 - 20)] < 0.55f, "pluck: %f -> %f", L[10], L[L.size() / 2 - 20]);
      p.shape = 1.0f; Gate g2; g2.prepare(44100); std::vector<float> M(44100 / 8, 1.0f), N2 = M; g2.process(M.data(), N2.data(), (int) M.size(), p, 0.0, 120.0);
      CHECK(M[10] < 0.2f && M[M.size() / 2 - 20] > 0.4f, "swell: %f -> %f", M[10], M[M.size() / 2 - 20]); }
    printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}
