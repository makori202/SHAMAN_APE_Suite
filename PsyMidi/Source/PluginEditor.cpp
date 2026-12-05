#include "PluginEditor.h"

namespace {
const char* roleHints[] = {
    "BASS: rolling psy bass. Three short 16ths after every kick, the first one softer (the 'rolling' feel). The kick step stays empty. Prog/Uplifting use the off-beat 8th instead.",
    "ACID: 303-style line with accents and slides (outlined notes = slide). Great for Psy-Tech and Goa acid lines. Use a mono synth with glide.",
    "LEAD: a short motif that answers itself every 2nd bar and resolves to the root at the end. Goa, Prog and Uplifting get long final notes.",
    "PLUCK: short staccato melody. Good for Prog, Hi-Tech and arp-like hooks.",
    "ARP: 16th arpeggio over the chord tones (root, 3rd, 5th, octave). Goa moves to the 2nd degree every other bar.",
    "CHORDS: rhythmic stabs. Off-beat in Prog/Uplifting, sparse long hits in Dark, syncopated in Psy-Tech.",
    "PAD: one long chord per bar. Follows the style's progression (e.g. Uplifting i - VI - III - VII).",
    "ATMOS: slow drones and floating notes for atmosphere and breakdowns.",
    "FX / ZAP: fast rising or falling zaps for transitions and sweeps. Play them with a laser or noise synth.",
    "DRUMS: GM map on channel 10. Kick 36, clap 39, hats 42/46, snare 38 fills, percussion. Load a Drum Rack and map it.",
    "GUITAR: picked line, short notes. Send it to a guitar sampler / Kontakt.",
    "VIOLIN: long bowed phrases with ornaments. Use legato patches.",
    "FLUTE: airy phrases with many grace notes.",
    "SITAR / OUD: busy ornamented line with grace notes. Classic Goa colour.",
};
const char* scaleHints[] = {
    "Phrygian: the b2 right above the root is THE full-on and dark sound. Aggressive and tense.",
    "Phrygian Dominant: Middle-Eastern colour (b2 and major 3rd). The classic Goa scale.",
    "Double Harmonic: two exotic leaps (b2 to 3 and 7 to 8). Mystic, very Goa.",
    "Hungarian Minor: sharp #4 and major 7th. Dramatic, dark forest tension.",
    "Harmonic Minor: minor with a raised 7th, strong pull to the root. A trance classic.",
    "Natural Minor: safe and emotional. Prog and Uplifting.",
    "Hirajoshi: 5 notes, Japanese flavour. Open and spacious, great for plucks.",
    "Dorian #4: minor with a bright #4 and 6th. Playful, Romani flavour.",
    "Locrian: the darkest mode (b2 and b5). Sinister dark psy.",
    "Dorian: minor with a bright 6th. Warm and groovy prog.",
    "Melodic Minor: bright rising minor. Smooth uplifting leads.",
    "Persian: b2, major 3rd, b5, major 7th. Tense and exotic.",
    "Minor Pentatonic: 5 safe notes, hard to get wrong.",
};
const char* barsHint = "BARS: loop length. Psytrance changes its lead or beat about every 8 bars, so try 8 for melodies and 1-2 for bass.";
const char* gridHints[] = { "1/16: the standard psytrance grid.", "1/16T: triplets, a rolling shuffle feel.", "1/8: half speed, off-beat patterns and slow melodies.", "1/32: double speed bursts and glitch fills." };
}

PsyMidiEditor::PsyMidiEditor(PsyMidiProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p),
      rStyle(p.apvts, "style", "STYLE", 0, 0, [](int i) { return juce::String(pm::styleInfo(i).tip); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rBars(p.apvts, "bars", "BARS", 0, 0, [](int) { return juce::String(barsHint); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rGrid(p.apvts, "grid", "GRID", 0, 0, [](int i) { return juce::String(gridHints[i]); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rSynth(p.apvts, "role", "SYNTH PART", 0, 10, [](int i) { return juce::String(roleHints[i]); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rLive(p.apvts, "role", "LIVE INSTRUMENT", 10, 14, [](int i) { return juce::String(roleHints[i]); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rRoot(p.apvts, "root", "ROOT NOTE", 0, 0, [](int) { return juce::String("ROOT: the key. Psytrance often sits low: F, F#, G or E. Match this to your bass and lead synth."); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      rScale(p.apvts, "scale", "SCALE", 0, 0, [](int i) { return juce::String(scaleHints[i]); }, [this](const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText(t); }),
      roll(p),
      ab([&p] { return p.activeSlot(); }, [&p](int s) { p.selectSlot(s); }),
      drag(p),
      kOct(p.apvts, "octave", "Octave"), kDensity(p.apvts, "density", "Density"), kVar(p.apvts, "variation", "Variation"),
      kLen(p.apvts, "length", "Note Length"), kSwing(p.apvts, "swing", "Swing"), kHuman(p.apvts, "humanize", "Humanize"),
      cAccent(p.apvts, "accent", "Accent"), tHole(p.apvts, "kickHole", "KICK HOLE"), tOut(p.apvts, "out", "MIDI OUT") {
    setLookAndFeel(&look);
    for (auto* c : std::initializer_list<juce::Component*> { &rStyle, &rBars, &rGrid, &rSynth, &rLive, &rRoot, &rScale, &roll, &ab, &bUndo, &bRedo, &bGen, &bSave, &drag, &tOut, &help, &pShape, &pOut })
        addAndMakeVisible(c);
    for (auto* c : std::initializer_list<juce::Component*> { &kOct, &kDensity, &kVar, &kLen, &kSwing, &kHuman, &cAccent, &tHole })
        pShape.addCell(*c, c == &cAccent ? 1.35f : (c == &tHole ? 1.15f : 1.0f));
    addChildComponent(about);

    bGen.onClick = [this] { proc.dice(); };
    bUndo.onClick = [this] { proc.undo(); };
    bRedo.onClick = [this] { proc.redo(); };
    bSave.onClick = [this] { saveMidi(); };

    hint(ab, "A / B: two complete settings. Make a pattern in A, press B, make another, then flip between them while you listen.");
    hint(bUndo, "UNDO: go back to the previous random pattern.");
    hint(bRedo, "REDO: return to the pattern you undid.");
    hint(bGen, "GENERATE: a new random variation with the same style, scale and settings. Every pattern can be recalled with UNDO.");
    hint(roll, "The pattern. Bright notes are loud, dim notes are soft, outlined notes slide. The gold line is the host playhead.");
    hint(kOct, "OCTAVE: move the part up or down in octaves.");
    hint(kDensity, "DENSITY: how many of the possible steps are played. Lower = more space and rests.");
    hint(kVar, "VARIATION: how much the pattern changes from bar to bar (octave pops, other scale notes, fills on the last bar).");
    hint(kLen, "NOTE LENGTH: short and punchy to long and legato. Notes never overlap on mono parts.");
    hint(kSwing, "SWING: pushes every 2nd step late. Small values give a rolling, human groove.");
    hint(kHuman, "HUMANIZE: small timing and velocity changes. Notes on the kick beat stay tight.");
    hint(cAccent, "ACCENT: the first note after the kick can be softer (classic rolling feel), louder, or flat.");
    hint(tHole, "KICK HOLE: keeps the beat step empty on bass parts so the kick can speak. Turn off for bass that plays under the kick (use with PsyLock).");
    hint(tOut, "MIDI OUT: send the pattern to the next track while Ableton plays. Off = silent. Set the target track's MIDI From to this track and Monitor to In.");
    hint(drag, "DRAG MIDI: press and drag from here onto an Ableton MIDI track to drop the pattern as a clip. If your Ableton does not accept it, use SAVE .MID and drag the file from the folder.");
    hint(bSave, "SAVE .MID: saves the pattern as a MIDI file in Documents / SHAMAN APE / PsyMidi and opens that folder. From there you can drag it into Ableton.");
    showDefaultHint();
    addMouseListener(this, true);
    setSize(1180, 780);          // LAST: resized() must run after every child exists, otherwise the panel cells get no size and the export buttons stay under the panel
    startTimerHz(8);
}

PsyMidiEditor::~PsyMidiEditor() { setLookAndFeel(nullptr); }

void PsyMidiEditor::showDefaultHint() {
    help.setText(juce::String(pm::styleInfo(proc.currentParams().style).tip)
                 + "  Ableton: put PsyMidi on a MIDI track, then on a second track with your synth set MIDI From = PsyMidi, Monitor = In.");
}

void PsyMidiEditor::timerCallback() {
    bUndo.setEnabled(proc.canUndo()); bRedo.setEnabled(proc.canRedo());
    bUndo.setAlpha(proc.canUndo() ? 1.0f : 0.4f); bRedo.setAlpha(proc.canRedo() ? 1.0f : 0.4f);
    repaint(emblemRect.getRight(), 0, 520, 66);
}

void PsyMidiEditor::saveMidi() {
    // No dialog (file dialogs inside plugin windows are unreliable): save into Documents/SHAMAN APE/PsyMidi and show it in Explorer.
    auto f = proc.persistentMidiFile();
    if (proc.writeMidi(f)) f.revealToUser();
}

void PsyMidiEditor::paint(juce::Graphics& g) {
    ui::paintBackground(g, getLocalBounds());
    emblemRect = ui::paintHeader(g, { 20, 10, 400, 56 }, "PsyMidi");
    const auto gp = proc.currentParams();
    const auto& si = pm::styleInfo(gp.style);
    const double host = proc.hostBpm.load();
    g.setColour(ui::textDim());
    g.setFont(12.0f);
    g.drawText(juce::String(si.name) + " tempo " + juce::String(si.bpmLo) + "-" + juce::String(si.bpmHi) + " BPM"
               + (host > 20.0 ? "  |  host " + juce::String(host, 1) + " BPM" : juce::String()) + "  |  seed " + juce::String((int) gp.seed),
               juce::Rectangle<int>(230, 22, 340, 30), juce::Justification::centredLeft);
}

void PsyMidiEditor::resized() {
    about.setBounds(getLocalBounds());
    const int m = 20, W = getWidth() - 2 * m;
    // header controls
    bGen.setBounds(getWidth() - m - 150, 14, 150, 44);
    bRedo.setBounds(bGen.getX() - 8 - 70, 20, 70, 32);
    bUndo.setBounds(bRedo.getX() - 6 - 70, 20, 70, 32);
    ab.setBounds(bUndo.getX() - 14 - 110, 14, 110, 44);
    int y = 76;
    rStyle.setBounds(m, y, 600, 52); rBars.setBounds(m + 610, y, 270, 52); rGrid.setBounds(m + 890, y, W - 890, 52);
    y += 56;
    rSynth.setBounds(m, y, 790, 52); rLive.setBounds(m + 800, y, W - 800, 52);
    y += 56;
    rRoot.setBounds(m, y, W, 52); y += 56;
    rScale.setBounds(m, y, W, 52); y += 58;
    roll.setBounds(m, y, W, 200); y += 208;
    pShape.setBounds(m, y, 820, 150); pOut.setBounds(m + 830, y, W - 830, 150);
    {   // export panel content laid out by hand
        auto r = pOut.getLocalBounds().reduced(10, 6); r.removeFromTop(20);
        drag.setBounds(pOut.getX() + r.getX(), pOut.getY() + r.getY(), r.getWidth(), 56);
        bSave.setBounds(pOut.getX() + r.getX(), pOut.getY() + r.getY() + 64, r.getWidth() / 2 - 4, 34);
        tOut.setBounds(pOut.getX() + r.getX() + r.getWidth() / 2 + 4, pOut.getY() + r.getY() + 64, r.getWidth() / 2 - 4, 34);
    }
    y += 158;
    help.setBounds(m, y, W, 48);
    // the export controls sit on top of the panel, keep them in front
    drag.toFront(false); bSave.toFront(false); tOut.toFront(false);
}

void PsyMidiEditor::mouseUp(const juce::MouseEvent& e) {
    if (emblemRect.contains(e.getEventRelativeTo(this).getPosition())) { about.setVisible(true); about.toFront(true); }
}

void PsyMidiEditor::mouseMove(const juce::MouseEvent& e) {
    juce::String t;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent()) {
        auto it = hints.find(c);
        if (it != hints.end()) { t = it->second; break; }
    }
    if (t.isNotEmpty()) help.setText(t);
    else if (lastHint.isNotEmpty() && dynamic_cast<ui::ChipRow*>(e.eventComponent) == nullptr) showDefaultHint();
    lastHint = t;
}

void PsyMidiEditor::mouseExit(const juce::MouseEvent& e) { if (e.eventComponent == this) lastHint = {}; }
