// Renders every PsyBass preset (2 bars each, 146 BPM, rolling line + synthetic kick) into one WAV so you can audition them.
#include "../Source/Params.h"
#include <cstdio>
#include <cstdint>
#include <memory>
using namespace pb;
static const double SR = 48000.0;

int main(int argc, char** argv) {
    const char* outPath = argc > 1 ? argv[1] : "presets_demo.wav";
    const double bpm = 146.0;
    const int bar = (int) std::lround(SR * 60.0 / bpm * 4.0);
    std::vector<float> L, R;
    FILE* idx = fopen((std::string(outPath) + ".txt").c_str(), "w");
    for (int pi = 0; pi < (int) presets().size(); ++pi) {
        auto vals = presetValues(pi);
        const Getter get = [&](const char* id) { return vals.at(id); };
        BassParams p = toParams(get);
        RollerCfg rc = toRoller(get);
        if (rc.pattern == 0) { rc.pattern = 1; rc.gate = 0.55f; }       // show every sound as a rolling line
        p.duckMode = 3; p.gridDiv = 1.0f;                                 // kick lock from the BPM grid
        auto e = std::make_unique<BassEngine>(); e->prepare(SR);
        Roller r;
        const int n = bar * 2;
        std::vector<float> bl((size_t) n, 0.f), br((size_t) n, 0.f), kick((size_t) n, 0.f);
        // synthetic kick on every beat
        const double beat = SR * 60.0 / bpm;
        for (double st = 0; st < n; st += beat) {
            double ph = 0;
            for (int i = 0; i < (int) (0.25 * SR) && (int) st + i < n; ++i) {
                const double t = i / SR; ph += 2 * kPi * (48.0 + 90.0 * std::exp(-t / 0.018)) / SR;
                kick[(size_t) ((int) st + i)] += (float) (0.55 * std::sin(ph) * std::exp(-t / 0.11));
            }
        }
        const int notes[2] = { 41, 43 };
        double ppq = 0.0; int prev = -1;
        const int block = 256;
        for (int pos = 0; pos < n; pos += block) {
            const int len = std::min(block, n - pos);
            const int b = pos / bar;
            if (b != prev) { if (prev >= 0) r.noteOff(notes[prev]); r.noteOn(notes[b]); prev = b; }
            std::vector<Roller::Ev> ev; r.render(ppq, bpm, SR, len, rc, true, ev);
            int cur = 0;
            auto go = [&](int to) {
                if (to > cur) {
                    Transport t; t.valid = true; t.playing = true; t.bpm = bpm; t.ppq = ppq + cur * bpm / 60.0 / SR;
                    e->process(bl.data() + pos + cur, br.data() + pos + cur, nullptr, nullptr, to - cur, p, t); cur = to;
                }
            };
            for (auto& x : ev) { go(x.sample); if (x.on) e->noteOn(x.note, x.vel, p); else e->noteOff(x.note, p); }
            go(len);
            ppq += len * bpm / 60.0 / SR;
        }
        for (int i = 0; i < n; ++i) { L.push_back(bl[(size_t) i] + kick[(size_t) i]); R.push_back(br[(size_t) i] + kick[(size_t) i]); }
        const double startSec = (double) (L.size() - n) / SR;
        fprintf(idx, "%02d  %5.1fs  %s\n", pi + 1, startSec, presets()[(size_t) pi].name);
    }
    fclose(idx);
    float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max({ pk, std::fabs(L[i]), std::fabs(R[i]) });
    const float g = 0.89f / pk;
    FILE* f = fopen(outPath, "wb");
    const uint32_t dataBytes = (uint32_t) (L.size() * 4), sr = (uint32_t) SR;
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + dataBytes); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    fwrite("data", 1, 4, f); w32(dataBytes);
    for (size_t i = 0; i < L.size(); ++i) { int16_t a = (int16_t) std::lround(L[i] * g * 32767), b = (int16_t) std::lround(R[i] * g * 32767); fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f); }
    fclose(f);
    printf("wrote %s: %.1f s, normalised by %.2f dB\n", outPath, L.size() / SR, 20 * std::log10(g));
    return 0;
}
