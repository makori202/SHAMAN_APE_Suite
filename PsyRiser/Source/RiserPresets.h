// PsyRiser presets and the parameter mapping, JUCE free so the tests can render every preset.
#pragma once
#include "RiserCore.h"
#include <functional>
#include <string>

namespace riser {

constexpr double kQuarters[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

struct PresetDef { const char* name; std::vector<std::pair<const char*, float>> v; };

inline const std::vector<PresetDef>& presetTable() {
    using P = std::vector<std::pair<const char*, float>>;
    static const std::vector<PresetDef> t = {
        { "Init (balanced)", P { { "level", 0.56f } } },
        { "Goa Long Build (16 bars)", P { { "type", 0 }, { "length", 6 }, { "gap", 2 }, { "lo", 250 }, { "hi", 11000 }, { "res", 0.35f }, { "air", 0.35f }, { "tonal", 0.4f }, { "movement", 0.5f }, { "widthMove", 0.6f }, { "tail", 0.35f }, { "level", 0.45f } } },
        { "Full-On Drop Build (8 bars)", P { { "type", 0 }, { "length", 5 }, { "gap", 3 }, { "lo", 300 }, { "hi", 13000 }, { "res", 0.4f }, { "drive", 0.2f }, { "movement", 0.45f }, { "tonal", 0.25f }, { "level", 0.47f } } },
        { "Dark Forest Crawl (16 bars)", P { { "type", 0 }, { "length", 6 }, { "source", 2 }, { "lo", 60 }, { "hi", 3500 }, { "lowCut", 120 }, { "widthMove", 0.8f }, { "tail", 0.45f }, { "res", 0.3f }, { "movement", 0.3f }, { "air", 0.15f }, { "tonal", 0.2f }, { "level", 0.49f } } },
        { "Prog Smooth Lift (8 bars)", P { { "type", 0 }, { "length", 5 }, { "source", 1 }, { "lo", 200 }, { "hi", 7000 }, { "res", 0.15f }, { "movement", 0.2f }, { "air", 0.3f }, { "tonal", 0.5f }, { "level", 0.71f } } },
        { "Busy Build (8 bars, many pops)", P { { "type", 0 }, { "length", 5 }, { "gap", 2 }, { "lo", 250 }, { "hi", 12000 }, { "res", 0.35f }, { "movement", 0.9f }, { "air", 0.4f }, { "tonal", 0.35f }, { "level", 0.48f } } },
        { "Quick Lift (1 bar)", P { { "type", 0 }, { "length", 2 }, { "lo", 300 }, { "hi", 11000 }, { "res", 0.3f }, { "drive", 0.15f }, { "movement", 0.2f }, { "tonal", 0.0f }, { "level", 0.61f } } },
        { "Psy Pitch Climb (4 bars)", P { { "type", 1 }, { "length", 4 }, { "lo", 110 }, { "hi", 2400 }, { "tone", 0.6f }, { "drive", 0.2f }, { "movement", 0.35f }, { "tonal", 0.0f }, { "level", 0.47f } } },
        { "Goa Siren Rise (8 bars)", P { { "type", 1 }, { "length", 5 }, { "lo", 220 }, { "hi", 3520 }, { "tone", 0.4f }, { "tail", 0.4f }, { "movement", 0.45f }, { "level", 0.46f } } },
        { "Warm Siren (4 bars)", P { { "type", 1 }, { "length", 4 }, { "source", 1 }, { "lo", 200 }, { "hi", 3500 }, { "tone", 0.4f }, { "level", 0.45f } } },
        { "Downlifter (2 bars)", P { { "type", 2 }, { "length", 3 }, { "lo", 150 }, { "hi", 10000 }, { "res", 0.3f }, { "movement", 0.3f }, { "level", 0.52f } } },
        { "Dark Whoosh Down (4 bars)", P { { "type", 2 }, { "length", 4 }, { "source", 2 }, { "lo", 80 }, { "hi", 3000 }, { "res", 0.2f }, { "tail", 0.5f }, { "movement", 0.25f }, { "level", 0.5f } } },
        { "Big Impact", P { { "type", 3 }, { "length", 2 }, { "lo", 45 }, { "hi", 1200 }, { "tone", 0.7f }, { "tail", 0.5f }, { "drive", 0.3f }, { "level", 0.35f } } },
        { "Sub Boom", P { { "type", 3 }, { "length", 2 }, { "lo", 38 }, { "hi", 400 }, { "tone", 0.2f }, { "tail", 0.2f }, { "level", 0.72f } } },
        { "Sub Drop (1 bar)", P { { "type", 4 }, { "length", 2 }, { "lo", 30 }, { "hi", 180 }, { "drive", 0.3f }, { "level", 0.46f } } },
        { "Laser Zap", P { { "type", 5 }, { "length", 1 }, { "lo", 120 }, { "hi", 6000 }, { "res", 0.6f }, { "tail", 0.35f }, { "level", 0.48f } } },
        { "Reverse Crash (1 bar)", P { { "type", 6 }, { "length", 2 }, { "lo", 800 }, { "hi", 12000 }, { "tail", 0.4f }, { "air", 0.3f }, { "level", 0.66f } } },
        { "Snare Roll Build (4 bars)", P { { "type", 7 }, { "length", 4 }, { "rollMode", 1 }, { "gap", 1 }, { "lo", 2000 }, { "hi", 9000 }, { "drive", 0.2f }, { "movement", 0.3f }, { "level", 0.45f } } },
    };
    return t;
}

// Defaults of every parameter id (the plugin's makeDefs must use the same numbers).
inline float defaultOf(const std::string& id) {
    static const std::vector<std::pair<std::string, float>> d = {
        { "type", 0 }, { "length", 4 }, { "fit", 1 }, { "noteType", 0 }, { "lo", 200 }, { "hi", 9000 }, { "res", 0.2f }, { "tone", 0.5f }, { "drive", 0.1f }, { "width", 0.7f },
        { "gap", 0 }, { "source", 0 }, { "lowCut", 100 }, { "widthMove", 0 }, { "rollMode", 0 }, { "tail", 0.3f }, { "level", 0.55f },
        { "movement", 0.35f }, { "air", 0.25f }, { "tonal", 0.3f }, { "root", 5 }, { "keySnap", 1 }, { "seed", 1 } };
    for (auto& x : d) if (x.first == id) return x.second;
    return 0.0f;
}

// One mapping from "parameter id -> value" to the engine parameters. The plugin passes its own getter, the tests pass defaults + preset values.
inline Params paramsFrom(const std::function<float(const char*)>& get, int typeOverride, double lengthSec, double bpm) {
    static const float gb[6] = { 0.0f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
    Params p;
    p.type = typeOverride >= 0 ? typeOverride : (int) get("type"); p.lengthSec = lengthSec; p.bpm = bpm;
    p.loHz = get("lo"); p.hiHz = std::max(get("hi"), p.loHz * 1.2f);
    p.res = get("res"); p.tone = get("tone"); p.drive = get("drive"); p.width = get("width"); p.tail = get("tail"); p.level = get("level");
    p.gapBeats = gb[std::max(0, std::min(5, (int) get("gap")))];
    p.source = (int) get("source"); p.lowCutHz = get("lowCut"); p.widthMotion = get("widthMove"); p.rollSteps = (int) get("rollMode") == 1;
    p.movement = get("movement"); p.air = get("air"); p.tonal = get("tonal"); p.root = (int) get("root"); p.keySnap = get("keySnap") > 0.5f; p.seed = (uint32_t) std::max(1.0f, get("seed"));
    return p;
}
inline Params paramsFromPreset(const PresetDef& pd, double bpm) {
    auto get = [&](const char* id) { for (auto& x : pd.v) if (std::string(x.first) == id) return x.second; return defaultOf(id); };
    const double len = kQuarters[std::max(0, std::min(7, (int) get("length")))] * 60.0 / bpm;
    return paramsFrom(get, -1, len, bpm);
}

} // namespace riser
