#include "../Source/Params.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>

using namespace pb;
static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++fails; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } else { printf("  ok:   "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const double SR = 48000.0;
static double midiHz(int n) { return 440.0 * std::pow(2.0, (n - 69) / 12.0); }

struct Ev { int sample; bool on; int note; float vel; };

static void render(BassEngine& e, std::vector<float>& L, std::vector<float>& R, const std::vector<Ev>& evs,
                   const BassParams& p, const Transport* tr0 = nullptr, const std::vector<float>* sc = nullptr, int block = 512) {
    const int n = (int) L.size();
    Transport tr; if (tr0) tr = *tr0;
    size_t ei = 0;
    for (int pos = 0; pos < n; pos += block) {
        const int len = std::min(block, n - pos);
        int cur = 0;
        while (cur < len) {
            int next = len;
            while (ei < evs.size() && evs[ei].sample - pos <= cur) {
                if (evs[ei].on) e.noteOn(evs[ei].note, evs[ei].vel, p); else e.noteOff(evs[ei].note, p);
                ++ei;
            }
            if (ei < evs.size() && evs[ei].sample - pos < len) next = evs[ei].sample - pos;
            const float* s = sc ? sc->data() + pos + cur : nullptr;
            Transport t2 = tr; t2.ppq += cur * (tr.bpm / 60.0 / SR);
            e.process(L.data() + pos + cur, R.data() + pos + cur, s, s, next - cur, p, t2);
            cur = next;
        }
        tr.ppq += len * (tr.bpm / 60.0 / SR);
    }
}

static double lockin(const std::vector<float>& x, int s0, int len, double f) {
    double I = 0, Q = 0;
    for (int i = 0; i < len; ++i) { double t = (double) (s0 + i) / SR; I += x[(size_t) (s0 + i)] * std::sin(2 * kPi * f * t); Q += x[(size_t) (s0 + i)] * std::cos(2 * kPi * f * t); }
    return 2.0 * std::sqrt(I * I + Q * Q) / len;
}
static double rms(const std::vector<float>& x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt(s / std::max(1, b - a)); }

int main() {
    // ------------------------------------------------------------ T1 pitch
    printf("T1 sub pitch accuracy + stable level\n");
    for (int note : { 28, 33, 40, 45, 57 }) {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 0; p.midLevel = 0.0f; p.subDrive = 0.0f;
        const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, { { 0, true, note, 1.0f } }, p);
        const double f = midiHz(note), a = lockin(L, n / 2, 48000, f);
        const double aOff = lockin(L, n / 2, 48000, f * 1.15);
        CHECK(std::fabs(a - 0.72) < 0.02 && aOff < 0.1 * a, "note %d (%.1f Hz): amp %.3f (want ~0.72), 15%% off-pitch %.3f", note, f, a, aOff);
    }

    // ------------------------------------------------------------ T2 mid is high-passed
    printf("T2 mid layer has no energy below the split\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 0; p.subLevel = 0.0f; p.splitHz = 120; p.drive = 0.6f; p.cutoffHz = 3000; p.envAmt = 0;
        const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, { { 0, true, 28, 1.0f } }, p);      // E1 = 41.2 Hz
        LP4 lo; lo.set(SR, 50.0); std::vector<float> low(L.size()); for (size_t i = 0; i < L.size(); ++i) low[i] = lo.process(L[i]);
        const double rl = rms(low, n / 2, n), rt = rms(L, n / 2, n);
        printf("  energy below 50 Hz (split is 120 Hz) is %.1f dB relative to the whole mid layer\n", 20 * std::log10(rl / rt));
        CHECK(20 * std::log10(rl / rt) < -28.0, "mid layer stays out of the sub region (24 dB/oct high-pass)");
    }

    // ------------------------------------------------------------ T3 stereo: mono below split, wide above
    printf("T3 stereo image: sub mono, mids wide\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 0; p.width = 1.0f; p.detuneCents = 25; p.cutoffHz = 4000; p.envAmt = 0; p.drive = 0.2f;
        const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, { { 0, true, 33, 1.0f } }, p);
        // low band L-R vs high band L-R
        auto band = [&](double fc, bool low, std::vector<float>& out, const std::vector<float>& in) { LP4 lp; HP4 hp; lp.set(SR, fc); hp.set(SR, fc); out.resize(in.size()); for (size_t i = 0; i < in.size(); ++i) out[i] = low ? lp.process(in[i]) : hp.process(in[i]); };
        std::vector<float> Ll, Rl, Lh, Rh; band(100, true, Ll, L); band(100, true, Rl, R); band(1000, false, Lh, L); band(1000, false, Rh, R);
        auto corr = [&](const std::vector<float>& a, const std::vector<float>& b) { double d = 0, ea = 0, eb = 0; for (int i = n / 2; i < n; ++i) { d += (double) a[(size_t) i] * b[(size_t) i]; ea += (double) a[(size_t) i] * a[(size_t) i]; eb += (double) b[(size_t) i] * b[(size_t) i]; } return d / std::sqrt(ea * eb + 1e-30); };
        const double cLow = corr(Ll, Rl), cHigh = corr(Lh, Rh);
        printf("  L/R correlation: below 100 Hz = %.4f, above 1 kHz = %.3f\n", cLow, cHigh);
        CHECK(cLow > 0.995, "bass band is mono (corr %.4f)", cLow);
        CHECK(cHigh < 0.9, "upper band is stereo (corr %.3f)", cHigh);
    }

    // ------------------------------------------------------------ T4 phase reset
    printf("T4 phase reset: every note starts the sub on the same phase (even over a release tail)\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        std::vector<long long> starts; e->dbgStartLog = &starts;
        BassParams p; p.duckMode = 0; p.midLevel = 0.0f; p.subDrive = 0.0f; p.phaseReset = true; p.startPhaseDeg = 90.0f; p.attackMs = 0.3f; p.releaseMs = 60.0f;
        const int step = (int) (60.0 / 145 / 4 * SR);  // 16th notes
        std::vector<Ev> ev; const int notes[] = { 33, 33, 45, 33, 36, 33, 33, 45 };
        for (int i = 0; i < 8; ++i) { ev.push_back({ i * step + 7, true, notes[i], 1.0f }); ev.push_back({ i * step + step - 700, false, notes[i], 0 }); }
        const int n = step * 9; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, ev, p);
        double maxDev = 0;
        for (size_t i = 0; i < starts.size(); ++i) {
            const long long s = starts[i] + 200; const double f = midiHz(notes[i]);
            const double expect = 0.72 * std::sin(2 * kPi * (0.25 + f * (double) (200 + 1 - OverSat::kOsLat) / SR));   // the sub is delayed by the oversampler's latency
            maxDev = std::max(maxDev, std::fabs(expect - (double) L[(size_t) s]));
        }
        CHECK(starts.size() == 8 && maxDev < 0.02, "%zu note starts, max deviation from the expected phase %.4f", starts.size(), maxDev);
    }

    // ------------------------------------------------------------ T5 no clicks on fast rolling bass
    printf("T5 rolling 16th bass: no clicks, finite, headroom\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 0; p.glideMs = 0; p.releaseMs = 30; p.drive = 0.5f; p.envAmt = 0.8f; p.cutoffHz = 700; p.res = 0.4f;
        const int step = (int) (60.0 / 145 / 4 * SR); std::vector<Ev> ev; const int pat[] = { 33, 33, 33, 45, 33, 33, 36, 33, 33, 45, 33, 33 };
        const int total = 16 * 8;
        for (int i = 0; i < total; ++i) { if (i % 4 == 0) continue; int nt = pat[i % 12]; ev.push_back({ i * step, true, nt, 0.9f }); ev.push_back({ i * step + (int) (step * 0.85), false, nt, 0 }); }
        const int n = step * total; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, ev, p);
        double pk = 0, maxStep = 0; bool fin = true;
        for (int i = 0; i < n; ++i) { if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) fin = false; pk = std::max(pk, (double) std::fabs(L[(size_t) i])); if (i) maxStep = std::max(maxStep, (double) std::fabs(L[(size_t) i] - L[(size_t) i - 1])); }
        printf("  peak %.3f, biggest sample-to-sample jump %.3f\n", pk, maxStep);
        CHECK(fin && pk <= 1.0, "finite and peak %.2f dBFS (never above 0)", 20 * std::log10(pk));
        CHECK(maxStep < 0.45, "no discontinuities (max jump %.3f; a bright open-filter pluck edge is ~0.35, a real click is > 0.6)", maxStep);
    }

    // ------------------------------------------------------------ T6 BPM-grid ducking
    printf("T6 built-in kick ducking (BPM grid)\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        std::vector<long long> ticks; e->dbgTickLog = &ticks;
        BassParams p; p.duckMode = 3; p.gridDiv = 1; p.subDepth = 0.9f; p.midDepth = 0.5f; p.duckAttackMs = 0.5f; p.holdMs = 30; p.duckReleaseMs = 110; p.shape = 1.5f;
        p.midLevel = 0.0f; p.subDrive = 0.0f; p.releaseMs = 30;
        Transport tr; tr.valid = true; tr.playing = true; tr.bpm = 145; tr.ppq = 0.0;
        const int n = (int) (SR * 4); std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, { { 0, true, 33, 1.0f } }, p, &tr);
        const double period = 60.0 / 145 * SR;
        bool ok = ticks.size() >= 9; for (size_t i = 0; i < ticks.size(); ++i) if (std::fabs((double) ticks[i] - std::ceil(i * period)) > 1.5) ok = false;
        CHECK(ok, "%zu kicks detected on the grid (sample accurate)", ticks.size());
        const int b = (int) std::ceil(6 * period);
        const double during = lockin(L, b + (int) (0.006 * SR), 960, midiHz(33)), before = lockin(L, b - (int) (0.04 * SR), 960, midiHz(33));
        const double later = lockin(L, b + (int) (0.36 * SR), 960, midiHz(33));
        printf("  sub level: before kick %.3f | during %.3f | 360 ms later %.3f\n", before, during, later);
        CHECK(during / before < 0.2, "sub ducked to %.0f%% of its level", 100 * during / before);
        CHECK(later / before > 0.95, "sub is back at %.0f%% before the next kick", 100 * later / before);
        CHECK(e->grSubDb.load() < -0.5, "GR meter still shows %.1f dB 276 ms after the last kick (hold + decay works)", e->grSubDb.load());
    }

    // ------------------------------------------------------------ T7 sidechain mode + auto fallback
    printf("T7 sidechain trigger and Auto fallback\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 1; p.midLevel = 0.0f; p.subDrive = 0.0f; p.releaseMs = 30; p.subDepth = 1.0f;
        const int n = (int) (SR * 3); std::vector<float> L((size_t) n), R((size_t) n), sc((size_t) n, 0.f);
        const double period = 60.0 / 145 * SR; int kicks = 0;
        for (double st = 0.1 * SR; st < n; st += period) { ++kicks; for (int i = 0; i < (int) (0.12 * SR) && (int) st + i < n; ++i) sc[(size_t) ((int) st + i)] = (float) (0.9 * std::sin(2 * kPi * 55 * i / SR) * std::exp(-i / (0.05 * SR))); }
        std::vector<long long> ticks; e->dbgTickLog = &ticks;
        render(*e, L, R, { { 0, true, 33, 1.0f } }, p, nullptr, &sc);
        CHECK(std::abs((int) ticks.size() - kicks) <= 1, "triggers %zu vs kicks %d", ticks.size(), kicks);
        CHECK(e->scActive.load(), "sidechain detected (Auto mode switched to it)");
        auto e2 = std::make_unique<BassEngine>(); e2->prepare(SR); std::vector<long long> t2; e2->dbgTickLog = &t2;
        Transport tr; tr.valid = true; tr.playing = true; tr.bpm = 145;
        std::vector<float> L2((size_t) n), R2((size_t) n);
        render(*e2, L2, R2, { { 0, true, 33, 1.0f } }, p, &tr);   // no sidechain at all
        CHECK(t2.size() >= 6, "no sidechain signal -> Auto falls back to the BPM grid (%zu ticks)", t2.size());
    }

    // ------------------------------------------------------------ T8 glide
    printf("T8 glide\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; p.duckMode = 0; p.glideMs = 80; p.midLevel = 0.0f; p.subDrive = 0.0f; p.releaseMs = 30;
        const int n = (int) SR; std::vector<float> L((size_t) n), R((size_t) n);
        render(*e, L, R, { { 0, true, 33, 1.0f }, { 9600, true, 45, 1.0f } }, p);   // legato overlap, up an octave
        const double fa = lockin(L, 9000, 480, midiHz(33)) / 0.72;
        const double early = e->currentFreq();
        const double fEnd = lockin(L, 30000, 4800, midiHz(45)) / 0.72;
        (void) early;
        CHECK(fa > 0.9 && fEnd > 0.9, "settles on both notes (start %.2f, end %.2f)", fa, fEnd);
        int crossings = 0; for (int i = 9601 + OverSat::kOsLat; i < 9601 + OverSat::kOsLat + 4800; ++i) if (L[(size_t) i - 1] < 0 && L[(size_t) i] >= 0) ++crossings;
        const double avgF = crossings / 0.1;
        CHECK(avgF > midiHz(33) * 1.05 && avgF < midiHz(45) * 1.05, "pitch is in between during the slide (%.0f Hz avg)", avgF);
    }

    // ------------------------------------------------------------ T9 stability sweep
    printf("T9 random parameter abuse stays finite and bounded\n");
    {
        std::mt19937 rng(7); std::uniform_real_distribution<float> u(0, 1);
        bool fin = true; double pk = 0;
        for (int trial = 0; trial < 40; ++trial) {
            auto e = std::make_unique<BassEngine>(); e->prepare(trial % 2 ? 44100.0 : 96000.0);
            BassParams p; p.cutoffHz = 30 + u(rng) * 9000; p.res = u(rng); p.envAmt = u(rng); p.envDecayMs = 5 + u(rng) * 800; p.drive = u(rng); p.width = u(rng);
            p.detuneCents = u(rng) * 50; p.splitHz = 80 + u(rng) * 170; p.subLevel = u(rng); p.midLevel = u(rng); p.subDrive = u(rng); p.glideMs = u(rng) * 300;
            p.duckMode = (int) (u(rng) * 3.99f); p.subDepth = u(rng); p.midDepth = u(rng); p.attackMs = 0.3f + u(rng) * 20; p.releaseMs = 3 + u(rng) * 300;
            Transport tr; tr.valid = true; tr.playing = true; tr.bpm = 100 + u(rng) * 100;
            const int n = 48000; std::vector<float> L((size_t) n), R((size_t) n); std::vector<Ev> ev;
            for (int k = 0; k < 30; ++k) { int nt = 24 + (int) (u(rng) * 36); int at = (int) (u(rng) * 40000); ev.push_back({ at, true, nt, u(rng) }); ev.push_back({ at + 1500 + (int) (u(rng) * 4000), false, nt, 0 }); }
            std::sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.sample < b.sample; });
            render(*e, L, R, ev, p, &tr);
            for (int i = 0; i < n; ++i) { if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) fin = false; pk = std::max(pk, std::max((double) std::fabs(L[(size_t) i]), (double) std::fabs(R[(size_t) i]))); }
        }
        CHECK(fin && pk <= 1.0001, "40 random patches finite, worst peak %.2f (%.1f dBFS)", pk, 20 * std::log10(pk));
    }

    // ------------------------------------------------------------ T10 CPU
    printf("T10 CPU\n");
    {
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        BassParams p; Transport tr; tr.valid = true; tr.playing = true; tr.bpm = 145;
        const int n = (int) SR * 10; std::vector<float> L((size_t) n), R((size_t) n);
        auto t0 = std::chrono::steady_clock::now();
        render(*e, L, R, { { 0, true, 33, 1.0f } }, p, &tr);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("  10 s of audio rendered in %.3f s => %.2f%% of one core\n", sec, 100 * sec / 10);
        CHECK(sec < 2.0, "well under real-time");
    }

    // ------------------------------------------------------------ T11 new oscillators / filters
    printf("T11 waves, unison, filter modes: finite, bounded, audibly different\n");
    {
        auto bandRms = [&](const std::vector<float>& x, double f0, double f1) {   // crude DFT band energy
            const int N = 8192, s0 = (int) x.size() / 2; double e = 0;
            for (double f = f0; f <= f1; f += 12.0) { double I = 0, Q = 0;
                for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos(2 * kPi * i / N); const double t = (double) i / SR;
                    I += w * x[(size_t) (s0 + i)] * std::sin(2 * kPi * f * t); Q += w * x[(size_t) (s0 + i)] * std::cos(2 * kPi * f * t); }
                e += I * I + Q * Q; }
            return e;
        };
        double centroid[3] = {};
        for (int w = 0; w < 3; ++w) {
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            BassParams p; p.duckMode = 0; p.subLevel = 0.0f; p.midLevel = 1.0f; p.wave = w; p.unison = 5; p.cutoffHz = 3000; p.envAmt = 0; p.pulseWidth = 0.3f; p.fmAmt = 0.6f;
            const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 40, 1.0f } }, p);
            bool fin = true; float pk = 0; for (float v : L) { if (!std::isfinite(v)) fin = false; pk = std::max(pk, std::fabs(v)); }
            double lo = bandRms(L, 80, 400), hi = bandRms(L, 1500, 6000);
            centroid[w] = hi / std::max(1e-12, lo);
            CHECK(fin && pk < 1.0f && rms(L, n / 2, n) > 0.02, "wave %d: finite, peak %.2f, rms %.3f, hi/lo energy %.3f", w, pk, rms(L, n / 2, n), centroid[w]);
        }
        CHECK(std::fabs(centroid[0] - centroid[1]) > 0.05 * centroid[0] || std::fabs(centroid[0] - centroid[2]) > 0.05 * centroid[0], "waves differ spectrally");
        double side[2];
        for (int k = 0; k < 2; ++k) {
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            BassParams p; p.duckMode = 0; p.subLevel = 0.0f; p.unison = k ? 7 : 1; p.width = 1.0f; p.detuneCents = 25;
            const int n = (int) SR; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 40, 1.0f } }, p);
            double s = 0; for (int i = n / 2; i < n; ++i) { const double d = L[(size_t) i] - R[(size_t) i]; s += d * d; }
            side[k] = std::sqrt(s / (n / 2));
        }
        CHECK(side[0] < 1e-4 && side[1] > 0.02, "stereo side energy: 1 voice %.5f, 7 voices %.4f", side[0], side[1]);
        double eb[2];
        for (int k = 0; k < 2; ++k) {
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            BassParams p; p.duckMode = 0; p.subLevel = 0.0f; p.filterMode = 1; p.vowel = k ? 1.0f : 0.0f; p.envAmt = 0; p.res = 0.6f; p.cutoffHz = 500; p.unison = 1; p.detuneCents = 0; p.drive = 0.0f;
            const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 45, 1.0f } }, p);
            eb[k] = bandRms(L, 700, 1300) / std::max(1e-12, bandRms(L, 200, 600));
        }
        CHECK(eb[0] > 1.5 * eb[1], "formant vowel A vs U: 700-1300 Hz energy ratio %.2f vs %.2f", eb[0], eb[1]);
        {
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            BassParams p; p.duckMode = 0; p.midLevel = 0.0f; p.fineCents = 50.0f; p.subDrive = 0;
            const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 45, 1.0f } }, p);
            const double f = midiHz(45) * std::pow(2.0, 50.0 / 1200.0);
            CHECK(lockin(L, n / 2, 48000, f) > 0.6 && lockin(L, n / 2, 48000, midiHz(45)) < 0.2, "fine +50 ct lands on %.2f Hz", f);
        }
        double hf[2];
        for (int k = 0; k < 2; ++k) {
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            BassParams p; p.duckMode = 0; p.subLevel = 0.3f; p.midLevel = 0.3f; p.click = k ? 1.0f : 0.0f; p.cutoffHz = 200; p.envAmt = 0;
            const int n = (int) SR; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 40, 1.0f } }, p);
            double s = 0; for (int i = 1; i < 400; ++i) { const double d = L[(size_t) i] - L[(size_t) i - 1]; s += d * d; } hf[k] = s;
        }
        CHECK(hf[1] > 4.0 * hf[0], "click adds transient energy (%.4f vs %.4f)", hf[1], hf[0]);
    }

    // ------------------------------------------------------------ T12 MIDI kick
    printf("T12 MIDI-kick duck\n");
    {
        BassParams p; p.duckMode = 4; p.subDepth = 1.0f; p.midDepth = 1.0f; p.holdMs = 30; p.duckReleaseMs = 100; p.duckAttackMs = 0.5f; p.midLevel = 0.0f; p.subDrive = 0;
        const int n = (int) SR;
        auto e2 = std::make_unique<BassEngine>(); e2->prepare(SR);
        std::vector<float> L2((size_t) n), R2((size_t) n);
        e2->noteOn(45, 1.0f, p);
        e2->process(L2.data(), R2.data(), nullptr, nullptr, 24000, p, Transport());
        const double steady = rms(L2, 20000, 22000);
        e2->kickTrigger();
        e2->process(L2.data() + 24000, R2.data() + 24000, nullptr, nullptr, n - 24000, p, Transport());
        double ducked = rms(L2, 24200, 24800), after = rms(L2, 24000 + 12000, 24000 + 12000 + 2000);
        CHECK(ducked < 0.2 * steady && after > 0.9 * steady, "duck %.4f vs steady %.4f, recovered %.4f", ducked, steady, after);
        CHECK(e2->dbgTriggers == 1, "exactly one trigger (%lld)", e2->dbgTriggers);
    }

    // ------------------------------------------------------------ T13 Roller
    printf("T13 Roller: 16th grid, sample accuracy, segment-split invariance\n");
    {
        const double bpm = 145.0;
        RollerCfg c; c.pattern = 1; c.gate = 0.5f;
        auto run = [&](int block) {
            Roller r; r.noteOn(40);
            std::vector<Roller::Ev> all;
            const int n = (int) (SR * 60.0 / bpm * 8.0);
            double ppq = 0.0;
            for (int pos = 0; pos < n; pos += block) {
                const int len = std::min(block, n - pos);
                std::vector<Roller::Ev> ev; r.render(ppq, bpm, SR, len, c, true, ev);
                for (auto& e : ev) { e.sample += pos; all.push_back(e); }
                ppq += len * bpm / 60.0 / SR;
            }
            return all;
        };
        auto a = run(512), b = run(97), d = run(4096);
        int ons = 0; for (auto& e : a) if (e.on) ++ons;
        CHECK(ons == 24, "2 bars of Rolling 3 = 24 notes (%d)", ons);
        bool same = a.size() == b.size() && a.size() == d.size();
        for (size_t i = 0; same && i < a.size(); ++i) same = std::abs(a[i].sample - b[i].sample) <= 1 && a[i].on == b[i].on && a[i].note == d[i].note && std::abs(a[i].sample - d[i].sample) <= 1;
        CHECK(same, "same events with 512 / 97 / 4096 sample blocks (%zu events)", a.size());
        const double stepS = SR * 60.0 / bpm / 4.0; bool acc = true, noKick = true;
        for (auto& e : a) if (e.on) {
            const double k = e.sample / stepS; const double fr = std::fabs(k - std::round(k));
            if (fr * stepS > 1.5) acc = false;
            if (((long long) std::llround(k)) % 4 == 0) noKick = false;
        }
        CHECK(acc && noKick, "every note on a 16th boundary (+-1 sample) and none on the kick step");
        RollerCfg c2 = c; c2.octMode = 2; Roller r2; r2.noteOn(40); std::vector<Roller::Ev> ev; r2.render(0.0, bpm, SR, (int) (SR * 60.0 / bpm), c2, true, ev);
        int hi = 0, lo = 0; for (auto& e : ev) if (e.on) { if (e.note == 52) ++hi; else if (e.note == 40) ++lo; }
        CHECK(hi >= 1 && lo >= 1, "bounce uses both octaves (%d high, %d low)", hi, lo);
        Roller r3; r3.noteOn(43); std::vector<Roller::Ev> e3; r3.render(0.0, bpm, SR, 512, c, false, e3);
        CHECK(e3.size() == 1 && e3[0].on && e3[0].note == 43, "stopped transport: plain sustained note for auditioning");
    }

    // ------------------------------------------------------------ T14 presets
    printf("T14 all presets: finite, no clipping, audible\n");
    {
        int bad = 0;
        for (int i = 0; i < (int) presets().size(); ++i) {
            auto vals = presetValues(i);
            auto get = [&](const char* id) { return vals.at(id); };
            BassParams p = toParams(get); p.duckMode = 0;
            auto e = std::make_unique<BassEngine>(); e->prepare(SR);
            const int n = (int) SR * 2; std::vector<float> L((size_t) n), R((size_t) n);
            render(*e, L, R, { { 0, true, 41, 1.0f }, { (int) SR, true, 48, 0.8f } }, p);
            bool fin = true; float pk = 0; for (int k = 0; k < n; ++k) { if (!std::isfinite(L[(size_t) k]) || !std::isfinite(R[(size_t) k])) fin = false; pk = std::max({ pk, std::fabs(L[(size_t) k]), std::fabs(R[(size_t) k]) }); }
            const double r = rms(L, 20000, 60000);
            const bool ok = fin && pk < 1.0f && r > 0.03 && r < 0.6;
            if (!ok) ++bad;
            printf("    %-26s peak %.2f rms %.3f %s\n", presets()[(size_t) i].name, pk, r, ok ? "" : "<-- CHECK");
        }
        CHECK(bad == 0, "all %zu presets pass level/finite checks", presets().size());
    }

    printf("\n%s (%d failures)\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED", fails);
    return fails ? 1 : 0;
}
