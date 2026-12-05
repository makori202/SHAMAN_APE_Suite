#include <juce_audio_formats/juce_audio_formats.h>
#include "SaEditor.h"
#include "RiserCore.h"

namespace {
const double kQuarters[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
const char* kTypeNames[riser::kNumTypes] = { "Noise Riser", "Pitch Riser", "Downlifter", "Impact", "Sub Drop", "Laser Zap", "Reverse Crash", "Snare Roll" };

std::vector<pt::Def> makeDefs() {
    return {
        pt::ch("type", "Type", { kTypeNames[0], kTypeNames[1], kTypeNames[2], kTypeNames[3], kTypeNames[4], kTypeNames[5], kTypeNames[6], kTypeNames[7] }, 0),
        pt::ch("length", "Length", { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars" }, 4),
        pt::bo("fit", "Fit to grid", true),
        pt::bo("noteType", "Note picks type", false),
        pt::fl("lo", "Start / Low", 20.0f, 2000.0f, 200.0f, pt::Hz, 200.0f),
        pt::fl("hi", "End / High", 100.0f, 16000.0f, 9000.0f, pt::Hz, 2000.0f),
        pt::fl("res", "Resonance", 0.0f, 1.0f, 0.2f, pt::Pct),
        pt::fl("tone", "Tone", 0.0f, 1.0f, 0.5f, pt::Pct),
        pt::fl("drive", "Drive", 0.0f, 1.0f, 0.1f, pt::Pct),
        pt::fl("width", "Width", 0.0f, 1.0f, 0.7f, pt::Pct),
        pt::ch("gap", "Drop Gap", { "Off", "1/16", "1/8", "1/4", "1/2 bar", "1 bar" }, 0),
        pt::ch("source", "Sound", { "Bright", "Warm", "Dark" }, 0),
        pt::fl("lowCut", "Low Cut", 0.0f, 250.0f, 100.0f, pt::Hz, 100.0f),
        pt::fl("widthMove", "Width Motion", 0.0f, 1.0f, 0.0f, pt::Pct),
        pt::ch("rollMode", "Snare Roll Speed", { "Smooth", "Steps" }, 0),
        pt::fl("tail", "Reverb Tail", 0.0f, 1.0f, 0.3f, pt::Pct),
        pt::fl("level", "Level", 0.0f, 1.0f, 0.55f, pt::Pct),
    };
}
std::vector<pt::Preset> makePresets() {
    using P = std::vector<std::pair<const char*, float>>;
    return {
        { "Init", {} },
        { "Classic Noise Riser (8 bars)", P { { "gap", 2 }, { "type", 0 }, { "length", 5 }, { "lo", 300 }, { "hi", 14000 }, { "res", 0.35f }, { "drive", 0.2f } } },
        { "Tension Riser (4 bars, resonant)", P { { "gap", 2 }, { "type", 0 }, { "length", 4 }, { "lo", 200 }, { "hi", 9000 }, { "res", 0.65f }, { "drive", 0.3f } } },
        { "Psy Pitch Climb", P { { "type", 1 }, { "length", 4 }, { "lo", 110 }, { "hi", 2400 }, { "tone", 0.6f }, { "drive", 0.3f } } },
        { "Goa Siren Rise", P { { "type", 1 }, { "length", 5 }, { "lo", 220 }, { "hi", 3520 }, { "tone", 0.4f }, { "tail", 0.4f } } },
        { "Downlifter (2 bars)", P { { "type", 2 }, { "length", 3 }, { "lo", 150 }, { "hi", 10000 }, { "res", 0.3f } } },
        { "Dark Whoosh Down", P { { "type", 2 }, { "length", 4 }, { "lo", 80 }, { "hi", 3000 }, { "res", 0.2f }, { "tail", 0.5f } } },
        { "Big Impact", P { { "type", 3 }, { "length", 2 }, { "lo", 45 }, { "hi", 1200 }, { "tone", 0.7f }, { "tail", 0.5f }, { "drive", 0.3f } } },
        { "Sub Boom", P { { "type", 3 }, { "length", 2 }, { "lo", 38 }, { "hi", 400 }, { "tone", 0.2f }, { "tail", 0.2f } } },
        { "Sub Drop (1 bar)", P { { "type", 4 }, { "length", 2 }, { "lo", 30 }, { "hi", 180 }, { "drive", 0.3f } } },
        { "Laser Zap", P { { "type", 5 }, { "length", 1 }, { "lo", 120 }, { "hi", 6000 }, { "res", 0.6f }, { "tail", 0.35f } } },
        { "Reverse Crash (1 bar)", P { { "type", 6 }, { "length", 2 }, { "lo", 800 }, { "hi", 12000 }, { "tail", 0.4f } } },
        { "Snare Roll Build (4 bars)", P { { "rollMode", 1 }, { "gap", 1 }, { "type", 7 }, { "length", 4 }, { "lo", 2000 }, { "hi", 9000 }, { "drive", 0.2f } } },
        { "Quick Lift (1 bar)", P { { "type", 0 }, { "length", 2 }, { "lo", 300 }, { "hi", 11000 }, { "res", 0.3f }, { "drive", 0.15f } } },
        { "Slow Dark Build (16 bars)", P { { "type", 0 }, { "length", 6 }, { "source", 2 }, { "lo", 60 }, { "hi", 3500 }, { "lowCut", 120 }, { "widthMove", 0.8f }, { "tail", 0.45f }, { "res", 0.3f } } },
        { "Warm Siren (4 bars)", P { { "type", 1 }, { "length", 4 }, { "source", 1 }, { "lo", 200 }, { "hi", 3500 }, { "tone", 0.4f }, { "tail", 0.3f } } },
        { "Down Rush (1 bar)", P { { "type", 2 }, { "length", 2 }, { "lo", 400 }, { "hi", 14000 }, { "res", 0.25f } } },
        { "Build With Drop Gap (8 bars)", P { { "type", 0 }, { "length", 5 }, { "gap", 3 }, { "lo", 250 }, { "hi", 13000 }, { "res", 0.4f }, { "drive", 0.25f }, { "lowCut", 100 } } },
    };
}
}

class PsyRiserProcessor : public SaProcessor {
public:
    PsyRiserProcessor() : SaProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true), { "PsyRiser", true, false }, makeDefs(), makePresets()) {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void prepareToPlay(double sr, int) override { engine.prepare(sr); }

    riser::Params makeParams(int type, double lengthSec, double bpm) const {
        riser::Params p;
        p.type = type; p.lengthSec = lengthSec; p.loHz = get("lo"); p.hiHz = std::max(get("hi"), p.loHz * 1.2f);
        p.res = get("res"); p.tone = get("tone"); p.drive = get("drive"); p.width = get("width"); p.tail = get("tail"); { static const float gb[6] = { 0.0f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f }; p.gapBeats = gb[juce::jlimit(0, 5, geti("gap"))]; }
        p.source = geti("source"); p.lowCutHz = get("lowCut"); p.widthMotion = get("widthMove"); p.rollSteps = geti("rollMode") == 1; p.level = get("level"); p.bpm = bpm;
        return p;
    }
    double nominalLength(double bpm) const { return kQuarters[juce::jlimit(0, 7, geti("length"))] * 60.0 / bpm; }
    double hostOrDefaultBpm() const { const double h = hostBpmAtomic.load(); return h > 20.0 ? h : 140.0; }

    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        b.clear();
        if (b.getNumChannels() < 2 || n == 0) return;
        float* L = b.getWritePointer(0); float* R = b.getWritePointer(1);
        const auto h = readHost();
        hostBpmAtomic.store(h.bpm);
        const double spq = getSampleRate() * 60.0 / h.bpm;
        int pos = 0;
        auto fire = [&](int type, int sample, float vel) {
            double len = nominalLength(h.bpm);
            if (get("fit") > 0.5f && h.valid && h.playing) {
                const double ppqNote = h.ppq + (double) sample / spq;
                len = riser::fitLengthSec(ppqNote, h.bpm, kQuarters[juce::jlimit(0, 7, geti("length"))] / 4.0);
            }
            engine.trigger(makeParams(type, len, h.bpm), vel);
        };
        if (audition.exchange(false)) fire(geti("type"), 0, 1.0f);
        for (const auto meta : midi) {
            const auto m = meta.getMessage();
            if (!m.isNoteOn()) continue;
            const int at = juce::jlimit(0, n - 1, meta.samplePosition);
            if (at > pos) { engine.process(L + pos, R + pos, at - pos); pos = at; }
            const int type = get("noteType") > 0.5f ? m.getNoteNumber() % riser::kNumTypes : geti("type");
            fire(type, at, m.getFloatVelocity());
        }
        if (pos < n) engine.process(L + pos, R + pos, n - pos);
        activeNow.store(engine.activeVoices() > 0);
    }

    // ---- offline render for DRAG WAV / SAVE WAV (message thread) ----
    bool renderWav(const juce::File& f) const {
        const double bpm = hostOrDefaultBpm();
        const auto p = makeParams(geti("type"), nominalLength(bpm), bpm);
        std::vector<float> L, R; riser::render(p, 44100.0, 1.0 + 3.0 * p.tail, L, R);
        juce::AudioBuffer<float> buf(2, (int) L.size());
        buf.copyFrom(0, 0, L.data(), (int) L.size()); buf.copyFrom(1, 0, R.data(), (int) R.size());
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os(f.createOutputStream());
        if (os == nullptr) return false;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), 44100.0, 2, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();                                                   // the writer owns the stream now
        return w->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
    }
    juce::String suggestedName() const {
        const double bpm = hostOrDefaultBpm();
        return "SHAMAN_APE_" + juce::String(kTypeNames[juce::jlimit(0, 7, geti("type"))]).replaceCharacter(' ', '_') + "_"
             + juce::String(juce::String((int) std::lround(kQuarters[juce::jlimit(0, 7, geti("length"))] / 4.0 * 100.0) / 100.0)) + "bars_" + juce::String((int) std::lround(bpm)) + "bpm.wav";
    }
    juce::File tempWav() const {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ShamanApe_PsyRiser"); dir.createDirectory();
        return dir.getChildFile(suggestedName());
    }
    double lengthSecondsNow() const { return nominalLength(hostOrDefaultBpm()); }

    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<bool> audition { false }, activeNow { false };
    std::atomic<double> hostBpmAtomic { 0.0 };
private:
    riser::Engine engine;
};

//==============================================================================
class RiserView : public juce::Component {
public:
    explicit RiserView(PsyRiserProcessor& p) : proc(p) {
        for (auto* b : { &trig, &save }) { b->setLookAndFeel(nullptr); addAndMakeVisible(*b); }
        trig.setButtonText("TRIGGER"); save.setButtonText("SAVE WAV");
        trig.onClick = [this] { proc.audition.store(true); };
        save.onClick = [this] {
            chooser = std::make_unique<juce::FileChooser>("Save riser as WAV", juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile(proc.suggestedName()), "*.wav");
            chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [this](const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) proc.renderWav(f.withFileExtension("wav")); });
        };
        addAndMakeVisible(dragZone);
        dragZone.proc = &proc;
    }
    void resized() override {
        auto r = getLocalBounds().reduced(12);
        auto col = r.removeFromRight(300);
        trig.setBounds(col.removeFromTop(48)); col.removeFromTop(8);
        dragZone.setBounds(col.removeFromTop(64)); col.removeFromTop(8);
        save.setBounds(col.removeFromTop(40));
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        auto area = r.reduced(14.0f).withTrimmedRight(318.0f).withTrimmedTop(18.0f).withTrimmedBottom(18.0f);
        const int type = proc.geti("type"); const float lo = proc.get("lo"), hi = std::max(proc.get("hi"), proc.get("lo") * 1.2f);
        g.setColour(ui::panel()); g.fillRoundedRectangle(area, 8.0f);
        for (int i = 1; i < 8; ++i) { g.setColour(ui::line().withAlpha(0.6f)); g.drawVerticalLine((int) (area.getX() + area.getWidth() * (float) i / 8.0f), area.getY(), area.getBottom()); }
        juce::Path pa, pf;
        const float lmin = std::log(20.0f), lmax = std::log(20000.0f);
        for (int i = 0; i <= 160; ++i) {
            const float u = (float) i / 160.0f; float f, a; riser::shape(type, u, lo, hi, f, a);
            const float x = area.getX() + area.getWidth() * u;
            const float ya = area.getBottom() - area.getHeight() * juce::jlimit(0.0f, 1.0f, a);
            const float yf = area.getBottom() - area.getHeight() * juce::jlimit(0.0f, 1.0f, (std::log(std::max(20.0f, f)) - lmin) / (lmax - lmin));
            if (i == 0) { pa.startNewSubPath(x, ya); pf.startNewSubPath(x, yf); } else { pa.lineTo(x, ya); pf.lineTo(x, yf); }
        }
        g.setColour(ui::violetBright()); g.strokePath(pf, juce::PathStrokeType(2.0f));
        g.setColour(ui::gold()); g.strokePath(pa, juce::PathStrokeType(3.0f));
        g.setColour(ui::textDim()); g.setFont(11.5f);
        g.drawText("gold = loudness     violet = pitch / filter sweep", area.toNearestInt().removeFromTop(16).reduced(8, 0), juce::Justification::centredLeft);
        const double sec = proc.lengthSecondsNow();
        g.setColour(ui::lavender()); g.setFont(12.5f);
        g.drawText(juce::String(kTypeNames[juce::jlimit(0, 7, type)]) + "  |  " + juce::String(sec, 2) + " s at " + juce::String((int) std::lround(proc.hostOrDefaultBpm())) + " BPM"
                   + (proc.get("fit") > 0.5f ? "  |  FIT: ends on the next grid line while Ableton plays" : ""),
                   area.toNearestInt().removeFromBottom(18).reduced(8, 0).translated(0, 20), juce::Justification::centredLeft);
    }
private:
    struct DragZone : public juce::Component {
        PsyRiserProcessor* proc = nullptr; bool busy = false;
        void paint(juce::Graphics& g) override {
            auto r = getLocalBounds().toFloat().reduced(1.5f);
            g.setGradientFill(ui::goldGradient(r)); g.fillRoundedRectangle(r, 10.0f); g.setColour(ui::bg());
            g.setFont(juce::FontOptions(17.0f, juce::Font::bold)); g.drawText("DRAG WAV", r.withTrimmedBottom(r.getHeight() * 0.4f).toNearestInt(), juce::Justification::centred);
            g.setFont(juce::FontOptions(11.0f)); g.drawText("drag onto an Ableton audio track", r.withTrimmedTop(r.getHeight() * 0.6f).toNearestInt(), juce::Justification::centred);
        }
        void mouseEnter(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
        void mouseDrag(const juce::MouseEvent& e) override {
            if (busy || proc == nullptr || e.getDistanceFromDragStart() < 6) return;
            auto f = proc->tempWav(); if (!proc->renderWav(f)) return;
            busy = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles(juce::StringArray { f.getFullPathName() }, false, this, [this] { busy = false; });
        }
        void mouseUp(const juce::MouseEvent&) override { busy = false; }
    };
    PsyRiserProcessor& proc;
    juce::TextButton trig, save; DragZone dragZone; std::unique_ptr<juce::FileChooser> chooser;
};

juce::AudioProcessorEditor* PsyRiserProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyRiser"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 230;
    s.defaultHint = "PsyRiser makes risers, impacts and drops in time with your tempo. Play a MIDI note to trigger it, or drag a ready WAV into Ableton.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new RiserView(static_cast<PsyRiserProcessor&>(pr)); };
    s.panels = {
        { "1  SOUND", "what and how long", 0, {
            { "type", "Type", "TYPE: Noise Riser, Pitch Riser, Downlifter, Impact, Sub Drop, Laser Zap, Reverse Crash, Snare Roll (speeds up like a build)." },
            { "length", "Length", "LENGTH: how long it lasts, locked to the song tempo. 4 or 8 bars is typical for a riser into the drop." },
            { "fit", "Fit to grid", "FIT TO GRID: while Ableton plays, the riser ends exactly on the next bar line (grid = the Length). Put the MIDI note anywhere before the drop." },
            { "noteType", "Note = type", "NOTE PICKS TYPE: each MIDI note plays a different type (C = Noise Riser, C# = Pitch, D = Downlifter...). Handy for one MIDI clip with many effects." },
            { "source", "Sound", "SOUND: changes the raw material. Noise types: Bright = white noise, Warm = pink, Dark = brown. Pitch Riser: Bright = saw, Warm = pulse, Dark = triangle." },
            { "rollMode", "Snare Roll Speed", "SNARE ROLL SPEED: Smooth glides faster. Steps doubles the speed four times (1/4, 1/8, 1/16, 1/32), like a classic build-up." } } },
        { "2  SWEEP", "where it starts and ends", 0, {
            { "lo", "Start / Low", "START / LOW: the low end of the sweep (Hz). For Impact and Sub Drop this is the deep sub note." },
            { "hi", "End / High", "END / HIGH: the top of the sweep. Lower it for a darker riser." },
            { "res", "Resonance", "RESONANCE: makes the sweep whistle. High values give a tense, vocal-like riser." },
            { "tone", "Tone", "TONE: brightness. For Impact it adds click and snap, for Pitch Riser it opens the filter." },
            { "lowCut", "Low Cut", "LOW CUT: removes the low end from the riser (not from Impact or Sub Drop) so the sub is free for the drop to fill. 100 Hz is a good start; 0 = off." } } },
        { "3  CHARACTER", "level and space", 0, {
            { "drive", "Drive", "DRIVE: saturation. Adds grit and loudness." },
            { "width", "Width", "WIDTH: 0% = mono, 100% = wide stereo noise." },
            { "gap", "Drop Gap", "DROP GAP: cuts the riser to silence just before it ends so the drop hits harder. Short (1/16 to 1/4) is a cut, 1/2 bar to 1 bar is a breath. The Reverb Tail keeps ringing inside the gap, which avoids a dead hole." },
            { "widthMove", "Width Motion", "WIDTH MOTION: the riser starts narrow (mono-ish) and opens to your Width by the end, so the drop feels wider by contrast." },
            { "tail", "Reverb Tail", "REVERB TAIL: space after the sound. Impacts love a long tail." },
            { "level", "Level", "LEVEL: output level. Leave headroom, risers are loud near the end." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyRiserProcessor(); }
