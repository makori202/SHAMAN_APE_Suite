// Renders a demo: 16 bars @145 BPM. Bars 1-8: PsyBass with Kick Lock OFF. Bars 9-16: Kick Lock ON (BPM grid).
#include "../Source/BassSynth.h"
#include <cstdio>
#include <cstdint>
using namespace pb;
int main(int argc, char** argv) {
    const double SR = 48000.0, bpm = 145.0; const int beat = (int) std::lround(60.0 / bpm * SR), step = beat / 4;
    const int bars = 16, total = beat * 4 * bars;
    std::vector<float> L((size_t) total), R((size_t) total), kick((size_t) total, 0.f);
    for (int b = 0; b < bars * 4; ++b) { double ph = 0; for (int i = 0; i < (int) (0.32 * SR) && b * beat + i < total; ++i) {
        double t = i / SR, f = 48.0 + 120.0 * std::exp(-t / 0.018); ph += 2 * kPi * f / SR;
        double click = (i < 90) ? 0.3 * std::exp(-i / 25.0) * std::sin(2 * kPi * 2200.0 * t) : 0.0;
        kick[(size_t) (b * beat + i)] += (float) (0.85 * std::sin(ph) * std::exp(-t / 0.13) + click); } }
    BassEngine e; e.prepare(SR);
    BassParams p; p.cutoffHz = 520; p.res = 0.25f; p.envAmt = 0.55f; p.envDecayMs = 150; p.drive = 0.35f; p.releaseMs = 22; p.subDepth = 0.92f; p.midDepth = 0.5f;
    const int pat[] = { 33, 33, 33, 45, 33, 33, 36, 33, 33, 45, 33, 33 };
    for (int half = 0; half < 2; ++half) {
        p.duckMode = half == 0 ? 0 : 3;
        Transport tr; tr.valid = true; tr.playing = true; tr.bpm = bpm;
        const int s0 = half * total / 2, s1 = s0 + total / 2;
        int idx = 0;
        for (int pos = s0; pos < s1; ) {
            const int rel = pos - s0; const int stepIdx = rel / step; const int into = rel % step;
            if (into == 0) e.noteOn(pat[stepIdx % 12], 0.9f, p);
            if (into == (int) (step * 0.82)) e.noteOff(pat[stepIdx % 12], p);
            int next = std::min(s1, pos + (into == 0 ? std::min(step - 0, (int) (step * 0.82)) : (into < (int) (step * 0.82) ? (int) (step * 0.82) - into : step - into)));
            if (next <= pos) next = pos + 1;
            tr.ppq = (double) pos / beat;
            e.process(L.data() + pos, R.data() + pos, nullptr, nullptr, next - pos, p, tr);
            pos = next; (void) idx;
        }
    }
    double eOff = 0, eOn = 0; int nOff = 0, nOn = 0;
    for (int b = 0; b < bars * 4; ++b) { const int a = b * beat, z = a + (int) (0.04 * SR); double acc = 0; for (int i = a; i < z; ++i) acc += (double) L[(size_t) i] * L[(size_t) i];
        if (b < bars * 2) { eOff += acc; ++nOff; } else { eOn += acc; ++nOn; } }
    printf("bass energy in the first 40 ms of each kick: OFF %.1f dB | ON %.1f dB  (difference %.1f dB)\n", 10 * std::log10(eOff / nOff / (0.04 * SR)), 10 * std::log10(eOn / nOn / (0.04 * SR)), 10 * std::log10(eOn / nOn) - 10 * std::log10(eOff / nOff));
    double pk1 = 0, pk2 = 0;
    for (int i = 0; i < total; ++i) { L[(size_t) i] = L[(size_t) i] * 0.9f + kick[(size_t) i]; R[(size_t) i] = R[(size_t) i] * 0.9f + kick[(size_t) i];
        double a = std::max(std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i])); if (i < total / 2) pk1 = std::max(pk1, a); else pk2 = std::max(pk2, a); }
    printf("mix peak: kick lock OFF %.2f (%.1f dBFS) | ON %.2f (%.1f dBFS)\n", pk1, 20 * std::log10(pk1), pk2, 20 * std::log10(pk2));
    const double norm = 0.89 / std::max(pk1, pk2);
    FILE* f = fopen(argv[1], "wb"); const uint32_t dataBytes = (uint32_t) total * 4, sr = (uint32_t) SR, br = sr * 4; const uint16_t ch = 2, bits = 16, ba = 4, fmt = 1; const uint32_t fmtLen = 16, riff = 36 + dataBytes;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f);
    for (int i = 0; i < total; ++i) { int16_t a = (int16_t) std::lround(L[(size_t) i] * norm * 32767), b = (int16_t) std::lround(R[(size_t) i] * norm * 32767); fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f); }
    fclose(f); return 0;
}
