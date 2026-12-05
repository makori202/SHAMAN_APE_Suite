// PsyRoll factory presets. No JUCE dependency, so they can be rendered and tested anywhere.
#pragma once

#include "PsyRollEngine.h"
#include <string>
#include <vector>

namespace psyroll {

struct Preset
{
    std::string name;
    Style       style        = Style::Goa;
    float       variation    = 0.5f;
    uint32_t    seed         = 3;
    float       firstNoteVel = 0.8f;
    ScaleType   scale        = ScaleType::Minor;
    SynthParams synth;
};

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> bank = []
    {
        std::vector<Preset> b;
        auto add = [&b] (const char* name, Style st, float var, uint32_t seed, auto tweak, ScaleType sc = ScaleType::Minor)
        {
            Preset p; p.name = name; p.style = st; p.variation = var; p.seed = seed; p.scale = sc;
            p.synth = presetFor (st);
            tweak (p.synth);
            b.push_back (p);
        };
        auto none = [] (SynthParams&) {};

        // ---- Goa (the direction we chose; "Goa Roll A" is the sound you picked)
        add ("Goa Roll A", Style::Goa, 0.5f, 3, none);
        add ("Goa Roll Deep", Style::Goa, 0.4f, 3, [] (SynthParams& s) {
            s.cutoffHz = 85; s.envOctaves = 3.2f; s.subLevel = 0.35f; s.drive = 0.1f; s.filterDecayMs = 100; });
        add ("Goa Roll Bite", Style::Goa, 0.5f, 3, [] (SynthParams& s) {
            s.cutoffHz = 108; s.envOctaves = 4.0f; s.filterDecayMs = 125; s.drive = 0.16f; });
        add ("Goa Roll Square", Style::Goa, 0.5f, 5, [] (SynthParams& s) {
            s.wave = 1; s.cutoffHz = 90; s.envOctaves = 3.4f; s.subLevel = 0.2f; s.drive = 0.1f; });
        add ("Goa Octave Flow", Style::GoaOctave, 0.4f, 3, none);
        add ("Goa Octave Tight", Style::GoaOctave, 0.3f, 3, [] (SynthParams& s) {
            s.length = 1.1f; s.releaseMs = 25; s.glideMs = 15; s.filterDecayMs = 80; });
        add ("Goa Sync Groove", Style::GoaSync, 0.5f, 3, none);
        add ("Goa Sync Long", Style::GoaSync, 0.5f, 8, [] (SynthParams& s) {
            s.length = 1.3f; s.glideMs = 60; s.ampDecayMs = 1200; });
        add ("Goa Melodic Hook", Style::GoaMelodic, 0.4f, 3, none);
        add ("Goa Melodic Slide", Style::GoaMelodic, 0.5f, 11, [] (SynthParams& s) {
            s.glideMs = 80; s.analog = 0.4f; });
        add ("Goa Squelch", Style::GoaSquelch, 0.5f, 3, none);
        add ("Goa Squelch Acid", Style::GoaSquelch, 0.6f, 3, [] (SynthParams& s) {
            s.resonance = 0.65f; s.filterDecayMs = 220; s.envOctaves = 3.0f; s.drive = 0.15f; });

        // ---- Full-on
        add ("Full-on Classic", Style::FullOn, 0.2f, 1, none);
        add ("Full-on Dark", Style::FullOn, 0.3f, 1, [] (SynthParams& s) {
            s.cutoffHz = 80; s.envOctaves = 5.5f; s.filterDecayMs = 35; s.drive = 0.3f; }, ScaleType::Phrygian);
        add ("Full-on Jump", Style::FullOnJump, 0.4f, 2, none);

        // ---- Progressive / offbeat / triplet
        add ("Prog Deep", Style::ProgKxBB, 0.2f, 1, [] (SynthParams& s) {
            s.cutoffHz = 110; s.subLevel = 0.45f; s.envOctaves = 4.2f; });
        add ("Prog Bouncy", Style::ProgKBxB, 0.3f, 1, none);
        add ("Offbeat Prog", Style::Offbeat, 0.3f, 1, none);
        add ("Triplet Drop", Style::Triplet, 0.3f, 1, none);
        return b;
    }();
    return bank;
}

} // namespace psyroll
