// PsyBass - parameter table, presets and param->engine mapping (no JUCE: shared by the plugin, the tests and the demo tool)
// (c) SHAMAN APE
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "BassSynth.h"

namespace pb {

enum class Kind { Float, Choice, Bool };
enum class Fmt { Db, Ms, Pct, Deg, Ct, Num2, Hz, Int, Note, Plain };

struct ParamDef {
    const char* id; const char* name; Kind kind;
    float lo, hi, def, interval, centre;     // centre > 0 = skew so that value sits mid-range
    Fmt fmt; const char* choices;            // '|' separated, for Kind::Choice
};

inline const std::vector<ParamDef>& paramDefs() {
    using K = Kind; using F = Fmt;
    static const std::vector<ParamDef> d = {
        // SUB
        { "subLevel", "Sub Level", K::Float, 0, 100, 90, 0.1f, 0, F::Pct, nullptr },
        { "subOct", "Sub Octave", K::Choice, 0, 1, 0, 1, 0, F::Plain, "0|-1" },
        { "subShape", "Sub Shape", K::Choice, 0, 2, 0, 1, 0, F::Plain, "Sine|Warm|Triangle" },
        { "subDrive", "Sub Drive", K::Float, 0, 100, 15, 0.1f, 0, F::Pct, nullptr },
        { "split", "Split", K::Float, 80, 250, 120, 1, 0, F::Hz, nullptr },
        // MID: oscillator
        { "midLevel", "Mid Level", K::Float, 0, 100, 50, 0.1f, 0, F::Pct, nullptr },
        { "wave", "Wave", K::Choice, 0, 2, 0, 1, 0, F::Plain, "Saw|Pulse|FM Growl" },
        { "unison", "Voices", K::Float, 1, 7, 4, 1, 0, F::Int, nullptr },
        { "detune", "Detune", K::Float, 0, 50, 12, 0.1f, 0, F::Ct, nullptr },
        { "width", "Width", K::Float, 0, 100, 60, 0.1f, 0, F::Pct, nullptr },
        { "pw", "Pulse Width", K::Float, 5, 50, 50, 0.1f, 0, F::Pct, nullptr },
        { "fmAmt", "FM Amount", K::Float, 0, 100, 40, 0.1f, 0, F::Pct, nullptr },
        { "fmRatio", "FM Ratio", K::Float, 0.5f, 6, 2, 0.01f, 0, F::Num2, nullptr },
        // MID: filter
        { "filterMode", "Filter", K::Choice, 0, 2, 0, 1, 0, F::Plain, "Low-pass|Formant|Band-pass" },
        { "cutoff", "Cutoff", K::Float, 40, 9000, 500, 1, 600, F::Hz, nullptr },
        { "res", "Resonance", K::Float, 0, 100, 20, 0.1f, 0, F::Pct, nullptr },
        { "vowel", "Vowel", K::Float, 0, 100, 15, 0.1f, 0, F::Pct, nullptr },
        { "envAmt", "Env Amount", K::Float, 0, 100, 50, 0.1f, 0, F::Pct, nullptr },
        { "envDecay", "Env Decay", K::Float, 20, 800, 180, 1, 200, F::Ms, nullptr },
        { "drive", "Drive", K::Float, 0, 100, 30, 0.1f, 0, F::Pct, nullptr },
        { "click", "Click", K::Float, 0, 100, 0, 0.1f, 0, F::Pct, nullptr },
        // PLAY
        { "glide", "Glide", K::Float, 0, 300, 0, 0.1f, 60, F::Ms, nullptr },
        { "attack", "Attack", K::Float, 0.3f, 50, 1, 0.01f, 3, F::Ms, nullptr },
        { "release", "Release", K::Float, 3, 300, 25, 0.1f, 40, F::Ms, nullptr },
        { "phaseReset", "Phase Reset", K::Bool, 0, 1, 1, 1, 0, F::Plain, nullptr },
        { "startPhase", "Start Phase", K::Float, 0, 360, 0, 1, 0, F::Deg, nullptr },
        { "fine", "Fine Tune", K::Float, -50, 50, 0, 0.1f, 0, F::Ct, nullptr },
        { "out", "Output", K::Float, -24, 6, -6, 0.1f, 0, F::Db, nullptr },
        // ROLLER
        { "roll", "Auto Roll", K::Choice, 0, 5, 0, 1, 0, F::Plain, "Off|Rolling 3|Rolling 4|Offbeat 1/8|Gallop|Syncopated" },
        { "rollGate", "Roll Gate", K::Float, 10, 100, 60, 0.1f, 0, F::Pct, nullptr },
        { "rollOct", "Roll Octave", K::Choice, 0, 2, 0, 1, 0, F::Plain, "Off|Last of beat|Bounce" },
        { "rollOffset", "Roll Offset", K::Float, 0, 20, 6, 0.1f, 0, F::Ms, nullptr },
        { "rollAccent", "Roll Accent", K::Float, 0, 100, 50, 0.1f, 0, F::Pct, nullptr },
        // KICK LOCK
        { "lockOn", "Kick Lock", K::Bool, 0, 1, 1, 1, 0, F::Plain, nullptr },
        { "duckMode", "Kick Source", K::Choice, 0, 4, 1, 1, 0, F::Plain, "Off|Auto|Sidechain|BPM Grid|MIDI Kick" },
        { "kickNote", "Kick Note", K::Float, 0, 127, 36, 1, 0, F::Note, nullptr },
        { "gridDiv", "Grid", K::Choice, 0, 3, 1, 1, 0, F::Plain, "1/2|1/4|1/8|1/16" },
        { "gridOffset", "Grid Offset", K::Float, -20, 20, 0, 0.05f, 0, F::Ms, nullptr },
        { "thresh", "Threshold", K::Float, -60, 0, -24, 0.1f, 0, F::Db, nullptr },
        { "scFilter", "SC Filter", K::Float, 40, 800, 220, 1, 200, F::Hz, nullptr },
        { "subDepth", "Sub Depth", K::Float, 0, 100, 90, 0.1f, 0, F::Pct, nullptr },
        { "midDepth", "Mid Depth", K::Float, 0, 100, 50, 0.1f, 0, F::Pct, nullptr },
        { "duckAttack", "Duck Attack", K::Float, 0.05f, 20, 0.5f, 0.01f, 1, F::Ms, nullptr },
        { "hold", "Hold", K::Float, 0, 250, 30, 0.1f, 40, F::Ms, nullptr },
        { "duckRelease", "Duck Release", K::Float, 10, 600, 110, 0.1f, 120, F::Ms, nullptr },
        { "shape", "Shape", K::Float, 0.3f, 3, 1.5f, 0.01f, 1, F::Num2, nullptr },
    };
    return d;
}

using Getter = std::function<float(const char*)>;

inline BassParams toParams(const Getter& v) {
    static const float divs[4] = { 0.5f, 1.0f, 2.0f, 4.0f };
    BassParams p;
    p.subLevel = v("subLevel") * 0.01f;
    p.subOct = ((int) v("subOct") == 1) ? -1 : 0;
    p.subShape = (int) v("subShape");
    p.subDrive = v("subDrive") * 0.01f;
    p.splitHz = v("split");
    p.midLevel = v("midLevel") * 0.01f;
    p.wave = (int) v("wave");
    p.unison = (int) std::lround(v("unison"));
    p.detuneCents = v("detune");
    p.width = v("width") * 0.01f;
    p.pulseWidth = v("pw") * 0.01f;
    p.fmAmt = v("fmAmt") * 0.01f;
    p.fmRatio = v("fmRatio");
    p.filterMode = (int) v("filterMode");
    p.cutoffHz = v("cutoff");
    p.res = v("res") * 0.01f;
    p.vowel = v("vowel") * 0.01f;
    p.envAmt = v("envAmt") * 0.01f;
    p.envDecayMs = v("envDecay");
    p.drive = v("drive") * 0.01f;
    p.click = v("click") * 0.01f;
    p.glideMs = v("glide");
    p.attackMs = v("attack");
    p.releaseMs = v("release");
    p.phaseReset = v("phaseReset") > 0.5f;
    p.startPhaseDeg = v("startPhase");
    p.fineCents = v("fine");
    p.outDb = v("out");
    p.duckMode = v("lockOn") > 0.5f ? (int) v("duckMode") : 0;
    p.gridDiv = divs[std::max(0, std::min(3, (int) v("gridDiv")))];
    p.gridOffsetMs = v("gridOffset");
    p.threshDb = v("thresh");
    p.scFilterHz = v("scFilter");
    p.subDepth = v("subDepth") * 0.01f;
    p.midDepth = v("midDepth") * 0.01f;
    p.duckAttackMs = v("duckAttack");
    p.holdMs = v("hold");
    p.duckReleaseMs = v("duckRelease");
    p.shape = v("shape");
    return p;
}

inline RollerCfg toRoller(const Getter& v) {
    RollerCfg c;
    c.pattern = (int) v("roll");
    c.gate = v("rollGate") * 0.01f;
    c.octMode = (int) v("rollOct");
    c.accent = v("rollAccent") * 0.01f;
    c.offsetMs = v("rollOffset");
    return c;
}

//==============================================================================
struct PresetDef { const char* name; std::vector<std::pair<const char*, float>> v; };

// Every preset starts from the defaults above, then applies these overrides.
inline const std::vector<PresetDef>& presets() {
    static const std::vector<PresetDef> list = {
        { "Init", {} },
        // ---- Full-On ----
        { "Full-On Rolling Saw", { { "cutoff", 520 }, { "res", 25 }, { "envAmt", 55 }, { "envDecay", 150 }, { "drive", 35 }, { "midLevel", 50 }, { "unison", 5 }, { "detune", 14 }, { "click", 12 }, { "release", 22 } } },
        { "Full-On Reese", { { "unison", 7 }, { "detune", 22 }, { "cutoff", 380 }, { "res", 30 }, { "envAmt", 40 }, { "envDecay", 260 }, { "drive", 45 }, { "width", 85 }, { "midLevel", 58 }, { "click", 8 }, { "release", 28 } } },
        { "Full-On Wide Supersaw", { { "unison", 7 }, { "detune", 30 }, { "width", 100 }, { "cutoff", 700 }, { "drive", 30 }, { "midLevel", 60 }, { "envAmt", 45 }, { "envDecay", 170 }, { "release", 24 } } },
        { "Tight Click Punch", { { "subDrive", 30 }, { "click", 60 }, { "midLevel", 35 }, { "cutoff", 450 }, { "envDecay", 70 }, { "release", 12 }, { "unison", 3 }, { "detune", 8 } } },
        // ---- Hi-Tech / metallic ----
        { "Hi-Tech Metal FM", { { "wave", 2 }, { "fmAmt", 75 }, { "fmRatio", 3.5f }, { "unison", 2 }, { "detune", 5 }, { "cutoff", 1400 }, { "res", 20 }, { "envAmt", 50 }, { "envDecay", 140 }, { "drive", 60 }, { "midLevel", 50 }, { "click", 20 }, { "release", 16 } } },
        { "Hi-Tech Bite", { { "wave", 1 }, { "pw", 22 }, { "unison", 3 }, { "detune", 10 }, { "cutoff", 1000 }, { "res", 45 }, { "envAmt", 75 }, { "envDecay", 90 }, { "drive", 55 }, { "midLevel", 55 }, { "click", 30 }, { "release", 14 } } },
        // ---- Zenon / Goa ----
        { "Zenon Pluck", { { "wave", 1 }, { "pw", 28 }, { "unison", 3 }, { "detune", 8 }, { "cutoff", 700 }, { "res", 40 }, { "envAmt", 80 }, { "envDecay", 110 }, { "drive", 30 }, { "midLevel", 55 }, { "click", 25 }, { "release", 16 } } },
        { "Goa Classic", { { "cutoff", 900 }, { "res", 45 }, { "envAmt", 70 }, { "envDecay", 120 }, { "drive", 25 }, { "midLevel", 55 }, { "width", 40 }, { "unison", 3 }, { "release", 18 } } },
        { "Goa Formant Yoi", { { "filterMode", 1 }, { "vowel", 5 }, { "res", 55 }, { "cutoff", 600 }, { "envAmt", 85 }, { "envDecay", 140 }, { "drive", 30 }, { "midLevel", 70 }, { "unison", 4 }, { "detune", 10 }, { "release", 18 } } },
        { "Goa Formant Wow", { { "filterMode", 1 }, { "vowel", 70 }, { "res", 60 }, { "cutoff", 520 }, { "envAmt", 60 }, { "envDecay", 220 }, { "drive", 35 }, { "midLevel", 70 }, { "unison", 5 }, { "detune", 12 }, { "glide", 40 }, { "release", 30 } } },
        { "Band-pass Zap", { { "filterMode", 2 }, { "cutoff", 1100 }, { "res", 65 }, { "envAmt", 70 }, { "envDecay", 100 }, { "drive", 40 }, { "midLevel", 65 }, { "unison", 3 }, { "release", 16 } } },
        { "Acid Squelch", { { "unison", 1 }, { "detune", 0 }, { "cutoff", 260 }, { "res", 70 }, { "envAmt", 85 }, { "envDecay", 90 }, { "drive", 55 }, { "midLevel", 65 }, { "glide", 45 } } },
        // ---- Dark ----
        { "Dark Forest", { { "cutoff", 330 }, { "res", 35 }, { "envAmt", 65 }, { "envDecay", 220 }, { "drive", 45 }, { "midLevel", 60 }, { "detune", 18 }, { "unison", 5 }, { "subDrive", 25 }, { "release", 28 } } },
        { "Dark Forest FM Growl", { { "wave", 2 }, { "fmAmt", 55 }, { "fmRatio", 2 }, { "unison", 3 }, { "detune", 9 }, { "cutoff", 600 }, { "res", 25 }, { "envAmt", 60 }, { "envDecay", 160 }, { "drive", 45 }, { "midLevel", 55 }, { "subDrive", 20 }, { "release", 24 } } },
        { "Dark Sub Heavy", { { "subLevel", 100 }, { "subDrive", 35 }, { "subShape", 1 }, { "midLevel", 30 }, { "cutoff", 280 }, { "envAmt", 40 }, { "drive", 30 }, { "release", 30 } } },
        // ---- Progressive / clean ----
        { "Progressive Round", { { "cutoff", 380 }, { "res", 10 }, { "envAmt", 35 }, { "envDecay", 260 }, { "drive", 15 }, { "midLevel", 40 }, { "subShape", 1 }, { "release", 60 }, { "attack", 3 } } },
        { "Progressive Deep Pulse", { { "wave", 1 }, { "pw", 40 }, { "unison", 2 }, { "detune", 6 }, { "cutoff", 300 }, { "envAmt", 30 }, { "envDecay", 300 }, { "midLevel", 35 }, { "subShape", 1 }, { "release", 50 }, { "attack", 2 } } },
        { "Long Dubby", { { "attack", 4 }, { "release", 120 }, { "envDecay", 400 }, { "cutoff", 320 }, { "res", 20 }, { "glide", 60 }, { "midLevel", 35 }, { "subShape", 1 } } },
        { "Sub Only Clean", { { "midLevel", 0 }, { "subDrive", 8 }, { "release", 30 } } },
        { "Sub Only Triangle", { { "midLevel", 0 }, { "subShape", 2 }, { "subDrive", 20 }, { "release", 30 } } },
        // ---- Auto-Roll: hold ONE note, the plugin plays the rolling line (needs the DAW to be playing) ----
        { "Auto-Roll Full-On", { { "roll", 1 }, { "rollGate", 55 }, { "cutoff", 520 }, { "res", 25 }, { "envAmt", 55 }, { "envDecay", 120 }, { "drive", 35 }, { "unison", 5 }, { "detune", 14 }, { "click", 12 }, { "release", 14 } } },
        { "Auto-Roll Goa Bounce", { { "roll", 1 }, { "rollOct", 2 }, { "rollGate", 50 }, { "cutoff", 900 }, { "res", 45 }, { "envAmt", 70 }, { "envDecay", 100 }, { "drive", 25 }, { "midLevel", 55 }, { "unison", 3 }, { "release", 12 } } },
        { "Auto-Roll Dark Pop", { { "roll", 1 }, { "rollOct", 1 }, { "rollGate", 60 }, { "cutoff", 330 }, { "res", 35 }, { "envAmt", 65 }, { "envDecay", 160 }, { "drive", 45 }, { "midLevel", 60 }, { "unison", 5 }, { "detune", 18 }, { "release", 16 } } },
        { "Auto-Roll Hi-Tech 16th", { { "roll", 2 }, { "rollGate", 45 }, { "wave", 2 }, { "fmAmt", 70 }, { "fmRatio", 3.5f }, { "unison", 2 }, { "cutoff", 1300 }, { "envAmt", 50 }, { "envDecay", 90 }, { "drive", 60 }, { "click", 20 }, { "release", 10 } } },
        { "Auto-Roll Offbeat Prog", { { "roll", 3 }, { "rollGate", 70 }, { "cutoff", 380 }, { "res", 10 }, { "envAmt", 35 }, { "envDecay", 200 }, { "drive", 15 }, { "midLevel", 40 }, { "subShape", 1 }, { "release", 40 } } },
        { "Auto-Roll Zenon Gallop", { { "roll", 4 }, { "rollGate", 50 }, { "wave", 1 }, { "pw", 28 }, { "unison", 3 }, { "detune", 8 }, { "cutoff", 700 }, { "res", 40 }, { "envAmt", 80 }, { "envDecay", 100 }, { "click", 25 }, { "release", 12 } } },
    };
    return list;
}

inline std::map<std::string, float> presetValues(int index) {
    std::map<std::string, float> m;
    for (const auto& d : paramDefs()) m[d.id] = d.def;
    if (index >= 0 && index < (int) presets().size())
        for (const auto& kv : presets()[(size_t) index].v) m[kv.first] = kv.second;
    return m;
}

} // namespace pb
