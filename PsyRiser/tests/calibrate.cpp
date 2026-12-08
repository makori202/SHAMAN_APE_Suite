// Calibration tool (not part of the plugin): prints the per-type trim values for typeTrim() and the level for every preset,
// so that all of them reach the same loudest-400ms RMS. Build: g++ -std=c++17 -O2 -I../shared calibrate.cpp -o calibrate
#include "../Source/RiserPresets.h"
#include <cstdio>
using namespace riser;
int main() {
    const double sr = 44100, target = -18.0;
    printf("typeTrim table:\n{ ");
    for (int t = 0; t < kNumTypes; ++t) {
        for (int it = 0; it < 8; ++it) { Params p; p.type = t; p.lengthSec = 6; p.bpm = 140; std::vector<float> L, R; render(p, sr, 1.9, L, R); trimTable()[t] *= (float) std::pow(10.0, (target - loudestRmsDb(L, R, sr)) / 20.0); }
        printf("%.4ff%s ", trimTable()[t], t + 1 < kNumTypes ? "," : "");
    }
    printf("}\n\npreset levels:\n");
    for (auto& pd : presetTable()) {
        Params p = paramsFromPreset(pd, 140.0); float lv = p.level;
        for (int it = 0; it < 6; ++it) { p.level = lv; std::vector<float> L, R; render(p, sr, 1.0 + 3.0 * p.tail, L, R); lv *= (float) std::pow(10.0, (target - loudestRmsDb(L, R, sr)) / 20.0); }
        printf("%s|%.3f\n", pd.name, lv);
    }
}
