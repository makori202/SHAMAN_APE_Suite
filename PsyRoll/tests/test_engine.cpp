// Unit tests for the PsyRoll core DSP. Build: g++ -std=c++17 -O2 -I../Source tests/test_engine.cpp
// Run with argument "--wav <dir>" to also render demo WAV files.
#include "dsp/PsyRollEngine.h"
#include "dsp/PsyRollPresets.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <set>

using namespace psyroll;

static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

static std::string patternString (const BarPattern& bp)
{
    std::string s;
    for (size_t i = 0; i < bp.steps.size(); ++i) s += bp.steps[i].on ? 'B' : '_';
    return s;
}

static void testPatterns()
{
    PatternParams p; p.variation = 0.0f;
    p.style = Style::FullOn;   CHECK (patternString (generateBar (p, 0)) == "_BBB_BBB_BBB_BBB", "FullOn is KBBB");
    p.style = Style::ProgKxBB; CHECK (patternString (generateBar (p, 0)) == "__BB__BB__BB__BB", "Prog K_BB");
    p.style = Style::ProgKBxB; CHECK (patternString (generateBar (p, 0)) == "_B_B_B_B_B_B_B_B", "Prog KB_B");
    p.style = Style::Offbeat;  CHECK (patternString (generateBar (p, 0)) == "_B_B_B_B", "Offbeat on 8th offbeats");
    p.style = Style::Triplet;  CHECK (patternString (generateBar (p, 0)) == "_BB_BB_BB_BB", "Triplet K b b");

    // No note on the kick for every non-Goa style, at any variation, any bar.
    for (int st = 0; st < (int) Style::Count; ++st)
    {
        if (st >= (int) Style::Goa) continue;   // the Goa family may touch the kick on purpose
        for (float v : { 0.0f, 0.5f, 1.0f })
            for (int bar = 0; bar < 8; ++bar)
            {
                p.style = (Style) st; p.variation = v;
                auto bp = generateBar (p, bar);
                for (size_t i = 0; i < bp.steps.size(); i += (size_t) bp.subdiv)
                    CHECK (! bp.steps[i].on, "no bass note on kick position");
            }
    }

    // First note after kick uses firstNoteVel.
    p.style = Style::FullOn; p.variation = 0; p.firstNoteVel = 0.7f;
    auto bp = generateBar (p, 0);
    CHECK (std::abs (bp.steps[1].velocity - 0.7f) < 1e-6 && bp.steps[2].velocity == 1.0f, "first-note velocity");

    // Deterministic + 4-bar cycle.
    p.style = Style::Goa; p.variation = 0.8f; p.seed = 42;
    auto a = generateBar (p, 1), b = generateBar (p, 5);
    bool same = true;
    for (size_t i = 0; i < a.steps.size(); ++i)
        same &= a.steps[i].on == b.steps[i].on && a.steps[i].degree == b.steps[i].degree;
    CHECK (same, "pattern repeats every 4 bars");

    // Variation 0 on FullOn = pure root.
    p.style = Style::FullOn; p.variation = 0;
    for (int bar = 0; bar < 4; ++bar)
        for (auto& s : generateBar (p, bar).steps)
            CHECK (s.degree == 0 && s.octave == 0, "FullOn var 0 is root only");

    // Goa: variation > 0 creates melodic movement somewhere in the cycle for some seed.
    p.style = Style::Goa; p.variation = 1.0f; p.seed = 7;
    std::set<int> degs;
    for (int bar = 0; bar < 4; ++bar) for (auto& s : generateBar (p, bar).steps) if (s.on) degs.insert (s.degree);
    CHECK (degs.size() >= 2, "Goa has melodic movement at high variation");
}

static void testScale()
{
    for (int sc = 0; sc < (int) ScaleType::Count; ++sc)
        for (int d = -7; d <= 14; ++d)
        {
            int semis = degreeToSemis ((ScaleType) sc, d);
            int pc = ((semis % 12) + 12) % 12;
            bool in = false;
            for (int x : scaleIntervals ((ScaleType) sc)) in |= x == pc;
            CHECK (in, "degree maps into scale");
        }
    CHECK (degreeToSemis (ScaleType::Minor, 7) == 12, "degree 7 = octave");
    CHECK (degreeToSemis (ScaleType::Minor, -1) == -2, "degree -1 = b7 below");
    CHECK (degreeToSemis (ScaleType::Phrygian, 1) == 1, "phrygian b2");
}

// Render with arbitrary block sizes and check note timing is sample-accurate.
static void testTiming()
{
    const double sr = 48000, bpm = 140;
    Engine e; e.prepare (sr); e.pattern.style = Style::FullOn; e.synth = presetFor (Style::FullOn);
    e.synth.drive = 0; e.synth.attackMs = 0.1f; e.synth.length = 0.5f;
    const int total = (int) (sr * 60.0 / bpm * 8);   // 2 bars
    std::vector<float> out ((size_t) total);
    int pos = 0, blk = 0;
    const int sizes[] = { 512, 37, 1024, 128, 999, 64 };
    while (pos < total)
    {
        int n = std::min (sizes[blk++ % 6], total - pos);
        double ppq = pos / (sr * 60.0 / bpm);
        e.render (out.data() + pos, n, ppq, bpm, true);
        pos += n;
    }
    // Find onsets: first sample after silence.
    std::vector<int> onsets;
    int silentRun = 1000;
    for (int i = 0; i < total; ++i)
    {
        bool s = std::abs (out[(size_t) i]) < 1e-6f;
        if (! s && silentRun >= 200) onsets.push_back (i);   // note start after >= 200 silent samples
        silentRun = s ? silentRun + 1 : 0;
    }
    const double stepSamples = sr * 60.0 / bpm / 4;
    CHECK (onsets.size() == 24, "24 notes in 2 bars of KBBB");
    bool ok = true;
    for (size_t j = 0; j < onsets.size(); ++j)
    {
        int beat = (int) j / 3, pos16 = (int) j % 3 + 1;
        double expected = (beat * 4 + pos16) * stepSamples;
        if (std::abs (onsets[j] - expected) > 2.0) { ok = false; std::printf ("  onset %zu at %d expected %.1f\n", j, onsets[j], expected); }
    }
    CHECK (ok, "onsets within 2 samples of the 16th grid across odd block sizes");
}

static void testOutputSane()
{
    for (int st = 0; st < (int) Style::Count; ++st)
        for (int sr : { 44100, 48000, 96000 })
        {
            Engine e; e.prepare (sr); e.pattern.style = (Style) st; e.pattern.variation = 0.7f;
            e.synth = presetFor ((Style) st); e.synth.resonance = 0.95f; e.synth.drive = 1.0f; e.synth.subLevel = 1.0f;
            e.synth.gainDb = 0;
            std::vector<float> out (512);
            double ppq = 0; bool finite = true; float peak = 0;
            for (int b = 0; b < 400; ++b)
            {
                e.render (out.data(), 512, ppq, 145, true);
                ppq += 512 / (sr * 60.0 / 145);
                for (float x : out) { finite &= std::isfinite (x); peak = std::max (peak, std::abs (x)); }
            }
            CHECK (finite, "output finite");
            CHECK (peak <= 1.0001f, "with drive, output stays within +-1");
            CHECK (peak > 0.05f, "output not silent");
        }
}

static void testStopReleases()
{
    Engine e; e.prepare (48000); e.synth = presetFor (Style::FullOn);
    std::vector<float> out (4800);
    e.render (out.data(), 4800, 0.25, 140, true);     // a note starts
    e.render (out.data(), 4800, 0.0, 140, false);     // transport stopped
    std::vector<float> tail (4800);
    e.render (tail.data(), 4800, 0.0, 140, false);
    float peak = 0; for (float x : tail) peak = std::max (peak, std::abs (x));
    CHECK (peak < 1e-4f, "stopping silences the voice within ~100 ms");
}

static void testLoopJump()
{
    // Jump back to ppq 0 (Ableton loop) must re-trigger notes.
    Engine e; e.prepare (48000); e.pattern.style = Style::Offbeat;
    std::vector<float> out (24000);
    e.render (out.data(), 24000, 0.0, 120, true);    // 0..1 beat
    e.render (out.data(), 24000, 0.0, 120, true);    // looped back
    float peak = 0; for (float x : out) peak = std::max (peak, std::abs (x));
    CHECK (peak > 0.05f, "notes retrigger after loop jump");
}

static void testPitch()
{
    // Root E1 (MIDI 28, 41.2 Hz): measure zero crossings of a sustained square through an open filter.
    const double sr = 48000;
    Engine e; e.prepare (sr); e.pattern.style = Style::Offbeat;
    e.synth.wave = 0; e.synth.cutoffHz = 20000; e.synth.envOctaves = 0; e.synth.length = 1.0f;
    e.synth.ampDecayMs = 100000; e.synth.drive = 0; e.synth.subLevel = 0; e.synth.gainDb = 0;
    e.rootMidi = 40; // E2 82.4 Hz for easier measurement
    std::vector<float> out (48000);
    e.render (out.data(), 48000, 0.0, 60, true); // offbeat at 0.5 ppq = 0.5 s
    // count saw resets (large negative jumps) in 0.55..0.95 s
    int resets = 0;
    for (int i = (int) (0.55 * sr); i < (int) (0.95 * sr); ++i) if (out[(size_t) i] - out[(size_t) i - 1] < -0.5f && out[(size_t) i - 1] - out[(size_t) i - 2] >= -0.5f) ++resets;
    double hz = resets / 0.4;
    std::printf ("  measured pitch %.2f Hz\n", hz);
    CHECK (std::abs (hz - 82.4) < 3.0, "pitch of MIDI 40 is ~82.4 Hz");
}

static void testGoaSmooth()
{
    // v0.2 regression: Goa notes must flow (few silent gaps) and not click (no big sample jumps).
  for (int st = (int) Style::Goa; st < (int) Style::Count; ++st)
  for (uint32_t seed : { 1u, 3u, 7u, 12u })
  {
    const double sr = 48000, bpm = 145;
    Engine e; e.prepare (sr); e.pattern.style = (Style) st; e.pattern.variation = 0.5f; e.pattern.seed = seed;
    e.synth = presetFor ((Style) st); e.rootMidi = 30;
    const int total = (int) (sr * 60.0 / bpm * 16);
    std::vector<float> out ((size_t) total);
    for (int pos = 0; pos < total; pos += 256) e.render (out.data() + pos, std::min (256, total - pos), pos / (sr * 60.0 / bpm), bpm, true);
    float maxJump = 0; int quiet = 0;
    for (int i = 1; i < total; ++i) { maxJump = std::max (maxJump, std::abs (out[(size_t) i] - out[(size_t) i - 1])); }
    const int start = (int) (sr * 60.0 / bpm / 4);   // after the first (empty) kick step
    for (int i = start; i < total; ++i) quiet += std::abs (out[(size_t) i]) < 0.002f;
    std::printf ("  style %d seed %2u: max sample jump %.4f, quiet %.1f%%\n", st, seed, maxJump, 100.0 * quiet / (total - start));
    // The saw edge itself through the open filter moves ~0.1-0.15 per sample at -6 dB; v0.1 clicks were ~0.53.
    CHECK (maxJump < 0.2f, "Goa family has no clicks (max sample-to-sample jump < 0.2)");
    const double maxQuiet = ((Style) st == Style::GoaSync) ? 0.25 : 0.05;   // Sync has real rests
    CHECK (quiet < maxQuiet * (total - start), "Goa notes flow");
  }
}

// Click detector: peak of the signal above 8 kHz (4th-order high-pass).
// A bright saw through the 24 dB low-pass has almost nothing up there; a click is broadband.
// (v0.1 Goa measured as 908 samples above 0.02 here; v0.2 as 0.)
static float hfPeak (const std::vector<float>& x, double sr)
{
    Svf a, b; const double g = std::tan (kPi * 8000.0 / sr);
    float peak = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        double y = b.processHP (a.processHP (x[i], g, 1.41421356), g, 1.41421356);
        if (i > 64) peak = std::max (peak, (float) std::abs (y));
    }
    return peak;
}

static double tempoFor (Style s)
{
    switch (s) { case Style::ProgKxBB: case Style::ProgKBxB: return 138; case Style::Offbeat: return 136; case Style::Triplet: return 140; default: return 145; }
}

static std::vector<float> renderPreset (const Preset& p, int sr, int bars, int rootMidi = 30)
{
    Engine e; e.prepare (sr);
    e.pattern.style = p.style; e.pattern.variation = p.variation; e.pattern.seed = p.seed; e.pattern.firstNoteVel = p.firstNoteVel;
    e.scale = p.scale; e.synth = p.synth; e.rootMidi = rootMidi;
    const double bpm = tempoFor (p.style), spb = sr * 60.0 / bpm;
    const int total = (int) (spb * 4 * bars);
    std::vector<float> out ((size_t) total);
    for (int pos = 0; pos < total; pos += 256) e.render (out.data() + pos, std::min (256, total - pos), pos / spb, bpm, true);
    return out;
}

static void testPresets()
{
    const auto& bank = factoryPresets();
    CHECK (bank.size() >= 15, "factory bank has presets");
    std::set<std::string> names;
    for (auto& p : bank)
    {
        CHECK (names.insert (p.name).second, "preset names are unique");
        for (int root : { 28, 33 })   // E and A, the usual psy range
        {
            auto x = renderPreset (p, 48000, 4, root);
            float peak = 0, maxJump = 0; bool finite = true;
            for (size_t i = 0; i < x.size(); ++i)
            {
                finite &= std::isfinite (x[i]);
                peak = std::max (peak, std::abs (x[i]));
                if (i) maxJump = std::max (maxJump, std::abs (x[i] - x[i - 1]));
            }
            CHECK (finite, "preset output finite");
            CHECK (peak <= 1.0001f, "preset output within +-1");
            CHECK (peak > 0.05f, "preset not silent");
            const float hf = hfPeak (x, 48000);
            if (hf >= 0.02f) std::printf ("  %s root %d: HF peak %.4f (max jump %.3f)\n", p.name.c_str(), root, hf, maxJump);
            if (p.style >= Style::Goa) CHECK (hf < 0.02f, "Goa preset has no clicks (HF > 8 kHz below 0.02)");
        }
    }
}

// ------------------------------------------------------------ demo WAVs
static void writeWav (const std::string& path, const std::vector<float>& x, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    uint32_t data = (uint32_t) x.size() * 2;
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (1); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 2); w16 (2); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (data);
    for (float s : x) { int v = (int) std::lround (std::clamp (s, -1.0f, 1.0f) * 32767.0f); w16 ((uint16_t) (int16_t) v); }
    std::fclose (f);
}

static void renderDemos (const std::string& dir)
{
    const int sr = 48000;
    struct D { Style s; const char* name; double bpm; };
    const D demos[] = {
        { Style::FullOn, "1_FullOn_KBBB", 145 }, { Style::FullOnJump, "2_FullOn_Jump", 145 },
        { Style::ProgKxBB, "3_Prog_K_BB", 138 }, { Style::ProgKBxB, "4_Prog_KB_B", 138 },
        { Style::Offbeat, "5_Offbeat", 136 }, { Style::Triplet, "6_Triplet", 140 }, { Style::Goa, "7_Goa_Roll_A", 145 },
        { Style::GoaOctave, "8_Goa_Octave", 145 }, { Style::GoaSync, "9_Goa_Sync", 145 },
        { Style::GoaMelodic, "10_Goa_Melodic", 145 }, { Style::GoaSquelch, "11_Goa_Squelch", 145 } };
    for (auto& d : demos)
    {
        Engine e; e.prepare (sr); e.pattern.style = d.s; e.pattern.variation = 0.5f; e.pattern.seed = 3;
        e.synth = presetFor (d.s); e.rootMidi = 30; // F#
        const double spb = sr * 60.0 / d.bpm;
        const int total = (int) (spb * 16);           // 4 bars
        std::vector<float> bass ((size_t) total), mix ((size_t) total);
        for (int pos = 0; pos < total; pos += 256)
        {
            int n = std::min (256, total - pos);
            e.render (bass.data() + pos, n, pos / spb, d.bpm, true);
        }
        // simple test kick: pitch sweep 200->48 Hz, 250 ms
        for (int beat = 0; beat < 16; ++beat)
        {
            int st = (int) (beat * spb); double ph = 0;
            for (int i = 0; i < (int) (0.25 * sr) && st + i < total; ++i)
            {
                double t = i / (double) sr;
                double f = 48 + 152 * std::exp (-t * 40);
                ph += f / sr;
                mix[(size_t) (st + i)] += (float) (0.7 * std::sin (2 * kPi * ph) * std::exp (-t * 9));
            }
        }
        for (int i = 0; i < total; ++i) mix[(size_t) i] = std::tanh (mix[(size_t) i] + 0.8f * bass[(size_t) i]) * 0.89f;
        writeWav (dir + "/" + d.name + "_bass_only.wav", bass, sr);
        writeWav (dir + "/" + d.name + "_with_test_kick.wav", mix, sr);
    }
}

static void renderPresetTour (const std::string& dir)
{
    const int sr = 48000;
    std::vector<float> tour;
    for (auto& p : factoryPresets())
    {
        auto bass = renderPreset (p, sr, 2);
        const double spb = sr * 60.0 / tempoFor (p.style);
        std::vector<float> mix (bass.size());
        for (int beat = 0; beat < 8; ++beat)
        {
            int st = (int) (beat * spb); double ph = 0;
            for (int i = 0; i < (int) (0.25 * sr) && st + i < (int) mix.size(); ++i)
            {
                double t = i / (double) sr; ph += (48 + 152 * std::exp (-t * 40)) / sr;
                mix[(size_t) (st + i)] += (float) (0.7 * std::sin (2 * kPi * ph) * std::exp (-t * 9));
            }
        }
        std::printf ("  %5.1fs  %s\n", tour.size() / (double) sr, p.name.c_str());
        for (size_t i = 0; i < mix.size(); ++i) tour.push_back (std::tanh (mix[i] + 0.8f * bass[i]) * 0.89f);
        for (int i = 0; i < sr / 2; ++i) tour.push_back (0.0f);    // half a second of silence between presets
    }
    writeWav (dir + "/PsyRoll_preset_tour.wav", tour, sr);
}

int main (int argc, char** argv)
{
    testPatterns(); testScale(); testTiming(); testOutputSane(); testStopReleases(); testLoopJump(); testPitch(); testGoaSmooth(); testPresets();
    std::printf ("%d checks, %d failures\n", checks, failures);
    if (argc > 2 && std::strcmp (argv[1], "--wav") == 0) { renderDemos (argv[2]); renderPresetTour (argv[2]); }
    return failures == 0 ? 0 : 1;
}
