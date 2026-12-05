#include "PluginEditor.h"

namespace
{
    const char* styleHints[] = {
        "FULL-ON KBBB: the classic full-on bass. Three short 16ths after every kick, locked on the root.",
        "FULL-ON JUMP: like KBBB, with octave jumps. The bouncy full-on bass.",
        "PROG K_BB: progressive, more air. Kick, rest, two notes.",
        "PROG KB_B: progressive with a different groove. Kick, note, rest, note.",
        "OFFBEAT: an 8th note between the kicks. Offbeat psy and progressive trance.",
        "TRIPLET: triplet bass for a drop with a different swing.",
        "GOA ROLL: legato 16ths on root, octave and fifth with slides. The default PsyRoll sound.",
        "GOA OCTAVE: legato 16ths bouncing between root and octave. The classic flowing goa bass.",
        "GOA SYNC: syncopated, with rests and long notes. Leaves room for an arp.",
        "GOA MELODIC: small two-hit hooks and a rise in the 4th bar. The most melodic style.",
        "GOA SQUELCH: the Goa Roll pattern with a resonant, liquid filter."
    };
    const char* scaleHints[] = {
        "MINOR: safe and emotional.",
        "PHRYGIAN: the b2 right above the root. Dark and aggressive, the full-on sound.",
        "HARMONIC MINOR: minor with a raised 7th, a strong pull to the root.",
        "DORIAN: minor with a bright 6th. Warm and groovy."
    };
}

PsyRollEditor::PsyRollEditor (PsyRollProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p),
      rStyle (p.apvts, "style", "STYLE", [] (int i) { return juce::String (styleHints[juce::jlimit (0, 10, i)]); },
              [this] (const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText (t); }),
      rKey (p.apvts, "key", "KEY  (used in Always mode)", [] (int) { return juce::String ("KEY: the root note of the bass when Play Mode is Always. In Hold mode the note you play decides. Psytrance often sits low: E, F or G."); },
            [this] (const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText (t); }),
      rScale (p.apvts, "scale", "SCALE", [] (int i) { return juce::String (scaleHints[juce::jlimit (0, 3, i)]); },
              [this] (const juce::String& t) { if (t.isEmpty()) showDefaultHint(); else help.setText (t); }),
      kVar (p.apvts, "variation", "Variation"), kSeed (p.apvts, "seed", "Seed"), kFirst (p.apvts, "firstvel", "First Note"), kOct (p.apvts, "octave", "Octave"),
      cMode (p.apvts, "playmode", "Play Mode"), tAuto (p.apvts, "autosound", "AUTO SOUND"),
      cWave (p.apvts, "wave", "Wave"), kCutoff (p.apvts, "cutoff", "Cutoff"), kReso (p.apvts, "reso", "Resonance"),
      kEnvAmt (p.apvts, "envamt", "Env Amount"), kFDecay (p.apvts, "fdecay", "Filter Decay"), kKeyTrack (p.apvts, "keytrack", "Key Track"),
      kSub (p.apvts, "sub", "Sub"), kDrive (p.apvts, "drive", "Drive"), kAnalog (p.apvts, "analog", "Analog"), kGain (p.apvts, "gain", "Output"),
      tRetrig (p.apvts, "retrig", "PHASE RETRIG"),
      kAttack (p.apvts, "attack", "Attack"), kADecay (p.apvts, "adecay", "Amp Decay"), kLength (p.apvts, "length", "Note Length"),
      kRelease (p.apvts, "release", "Release"), kAccent (p.apvts, "accent", "Accent"), kGlide (p.apvts, "glide", "Glide")
{
    setLookAndFeel (&look);

    for (auto* b : { &prevButton, &nextButton, &saveButton, &deleteButton })
        addAndMakeVisible (*b);
    prevButton.onClick   = [this] { stepPreset (-1); };
    nextButton.onClick   = [this] { stepPreset (+1); };
    saveButton.onClick   = [this] { savePreset(); };
    deleteButton.onClick = [this] { deletePreset(); };

    presetBox.onChange = [this] { presetChosen(); };
    addAndMakeVisible (presetBox);

    nameEditor.setTextToShowWhenEmpty ("Preset name...", ui::textDim());
    nameEditor.setColour (juce::TextEditor::backgroundColourId, ui::abyss());
    nameEditor.setColour (juce::TextEditor::textColourId, ui::textHi());
    nameEditor.setColour (juce::TextEditor::outlineColourId, ui::line());
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, ui::gold());
    nameEditor.setIndents (8, 6);
    addAndMakeVisible (nameEditor);

    for (auto* c : std::initializer_list<juce::Component*> { &rStyle, &rKey, &rScale, &pPattern, &pFilter, &pOut, &pEnv, &help })
        addAndMakeVisible (c);
    addChildComponent (about);

    pPattern.addCell (kVar); pPattern.addCell (kSeed); pPattern.addCell (kFirst); pPattern.addCell (kOct); pPattern.addCell (cMode, 1.3f); pPattern.addCell (tAuto, 1.2f);
    pFilter.addCell (cWave); pFilter.addCell (kCutoff); pFilter.addCell (kReso); pFilter.addCell (kEnvAmt); pFilter.addCell (kFDecay); pFilter.addCell (kKeyTrack);
    pOut.addCell (kSub); pOut.addCell (kDrive); pOut.addCell (kAnalog); pOut.addCell (kGain); pOut.addCell (tRetrig, 1.2f);
    pEnv.addCell (kAttack); pEnv.addCell (kADecay); pEnv.addCell (kLength); pEnv.addCell (kRelease); pEnv.addCell (kAccent); pEnv.addCell (kGlide);

    hint (prevButton, "Previous preset.");
    hint (nextButton, "Next preset. Handy while the project plays.");
    hint (presetBox, "Presets. Factory presets on top, yours below. A preset does not change Play Mode, Key, Octave or Auto Sound.");
    hint (nameEditor, "Type a name, set up the sound, then press SAVE to keep it as your own preset.");
    hint (saveButton, "Save the current sound as your own preset. Files go to AppData / Roaming / SHAMAN APE / PsyRoll / Presets, so you can back them up or send them to a friend.");
    hint (deleteButton, "Delete the selected preset of yours. Factory presets cannot be deleted.");
    hint (kVar, "VARIATION: how much the pattern changes. 0 = locked. In the goa styles it also adds melody.");
    hint (kSeed, "PATTERN SEED: another version of the variations. Same seed = same pattern every time.");
    hint (kFirst, "FIRST NOTE: the level of the first note after the kick. Lower = the kick speaks, the bass rolls more. Start at 80%.");
    hint (kOct, "OCTAVE: moves the whole bass up or down.");
    hint (cMode, "PLAY MODE: Hold = plays while a MIDI note is held (the note sets the pitch). Always = plays whenever the host runs, on the Key you chose.");
    hint (tAuto, "AUTO SOUND: switching style moves the sound controls to a fitting starting point. Fine-tune by ear afterwards.");
    hint (cWave, "WAVE: Saw is the psytrance standard, Square is hollower.");
    hint (kCutoff, "CUTOFF: how open the filter is at the base. Low = deep.");
    hint (kReso, "RESONANCE: the filter's emphasis. A little goes a long way.");
    hint (kEnvAmt, "FILTER ENV AMOUNT: how far the filter opens at the start of each note (the click or pluck).");
    hint (kFDecay, "FILTER DECAY: short (30-60 ms) = full-on, long (100-200 ms) = goa.");
    hint (kKeyTrack, "KEY TRACK: higher notes open the filter a little, so octave notes do not sound dull. 50% is a good start.");
    hint (kSub, "SUB: a sine one octave below. Progressive wants more, full-on little or none. The bass is mono, so the sub is always mono.");
    hint (kDrive, "DRIVE: saturation. Adds presence on small speakers.");
    hint (kAnalog, "ANALOG: tiny note-to-note differences, like an analog synth. 0 = exact digital.");
    hint (kGain, "OUTPUT: the level. The default of -6 dB leaves headroom.");
    hint (tRetrig, "PHASE RETRIG: every note starts at the same point of the wave, so the bass is strong and even. Leave it on.");
    hint (kAttack, "ATTACK: how fast a note comes in. A little more for goa.");
    hint (kADecay, "AMP DECAY: how fast the volume falls inside a note.");
    hint (kLength, "NOTE LENGTH: the most important groove control. Short = dry. Above 100% a note runs straight into the next (legato), like goa.");
    hint (kRelease, "RELEASE: how long a note fades after it ends. Short (4-5 ms) = tight full-on, long (40-80 ms) = soft goa.");
    hint (kAccent, "ACCENT: how much the volume differs between notes.");
    hint (kGlide, "GLIDE: slide between notes. Mostly for goa.");
    showDefaultHint();

    refreshPresetList();
    addMouseListener (this, true);
    setSize (1100, 738);          // LAST: resized() must run when every child already exists
}

PsyRollEditor::~PsyRollEditor() { setLookAndFeel (nullptr); }

void PsyRollEditor::showDefaultHint()
{
    help.setText ("PsyRoll plays a rolling bass in sync with your DAW. Hold one MIDI note (or choose Always mode and a Key). Pick a style, then shape the sound. Hover over any control to see what it does.");
}

void PsyRollEditor::refreshPresetList()
{
    factoryNames = proc.getFactoryPresetNames();
    userNames = proc.getUserPresetNames();

    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    for (int i = 0; i < factoryNames.size(); ++i) presetBox.addItem (factoryNames[i], i + 1);
    if (! userNames.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("My presets");
        for (int i = 0; i < userNames.size(); ++i) presetBox.addItem (userNames[i], userIdBase + i);
    }

    const auto current = proc.getCurrentPresetName();
    int id = 0;
    if (userNames.contains (current)) id = userIdBase + userNames.indexOf (current);
    else if (factoryNames.contains (current)) id = factoryNames.indexOf (current) + 1;
    if (id != 0) presetBox.setSelectedId (id, juce::dontSendNotification);
    else presetBox.setText (current, juce::dontSendNotification);
    nameEditor.setText (current, juce::dontSendNotification);
}

void PsyRollEditor::presetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id <= 0) return;
    if (id >= userIdBase)
    {
        const auto name = userNames[id - userIdBase];
        if (proc.loadUserPreset (name)) nameEditor.setText (name, juce::dontSendNotification);
    }
    else
    {
        proc.loadFactoryPreset (id - 1);
        nameEditor.setText (factoryNames[id - 1], juce::dontSendNotification);
    }
}

void PsyRollEditor::stepPreset (int delta)
{
    juce::Array<int> ids;
    for (int i = 0; i < factoryNames.size(); ++i) ids.add (i + 1);
    for (int i = 0; i < userNames.size(); ++i) ids.add (userIdBase + i);
    if (ids.isEmpty()) return;
    int pos = ids.indexOf (presetBox.getSelectedId());
    pos = (pos < 0) ? 0 : (pos + delta + ids.size()) % ids.size();
    presetBox.setSelectedId (ids[pos], juce::sendNotificationSync);
}

void PsyRollEditor::savePreset()
{
    auto name = nameEditor.getText().trim();
    if (name.isEmpty()) name = "My Preset";
    if (factoryNames.contains (name)) name << " (mine)";     // never shadow a factory preset
    if (proc.saveUserPreset (name))
        refreshPresetList();
    else
        nameEditor.setText ("Could not save - check the name", juce::dontSendNotification);
}

void PsyRollEditor::deletePreset()
{
    const int id = presetBox.getSelectedId();
    if (id < userIdBase) return;                               // factory presets can't be deleted
    proc.deleteUserPreset (userNames[id - userIdBase]);
    refreshPresetList();
}

void PsyRollEditor::paint (juce::Graphics& g)
{
    ui::paintBackground (g, getLocalBounds());
    emblemRect = ui::paintHeader (g, { 20, 10, 300, 56 }, "PsyRoll");
    g.setColour (ui::gold());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)).withExtraKerningFactor (0.14f));
    g.drawText ("PRESET", presetBox.getX() + 2, 8, 120, 14, juce::Justification::left);
}

void PsyRollEditor::resized()
{
    about.setBounds (getLocalBounds());
    const int m = 20, W = getWidth() - 2 * m;

    // header: preset bar on the right
    int x = 360;
    const int barY = 26, barH = 32;
    prevButton.setBounds (x, barY, 32, barH); x += 36;
    presetBox.setBounds (x, barY, 270, barH); x += 274;
    nextButton.setBounds (x, barY, 32, barH); x += 46;
    deleteButton.setBounds (getWidth() - m - 78, barY, 78, barH);
    saveButton.setBounds (deleteButton.getX() - 6 - 70, barY, 70, barH);
    nameEditor.setBounds (x, barY, saveButton.getX() - 8 - x, barH);

    int y = 76;
    rStyle.setBounds (m, y, W, 52); y += 56;
    rKey.setBounds (m, y, 740, 52); rScale.setBounds (m + 760, y, W - 760, 52); y += 60;
    pPattern.setBounds (m, y, W, 150); y += 158;
    pFilter.setBounds (m, y, 720, 150); pOut.setBounds (m + 730, y, W - 730, 150); y += 158;
    pEnv.setBounds (m, y, W, 150); y += 158;
    help.setBounds (m, y, W, 48);
}

void PsyRollEditor::mouseUp (const juce::MouseEvent& e)
{
    if (emblemRect.contains (e.getEventRelativeTo (this).getPosition())) { about.setVisible (true); about.toFront (true); }
}

void PsyRollEditor::mouseMove (const juce::MouseEvent& e)
{
    juce::String t;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        auto it = hints.find (c);
        if (it != hints.end()) { t = it->second; break; }
    }
    if (t.isNotEmpty()) help.setText (t);
    else if (lastHint.isNotEmpty() && dynamic_cast<ui::ChipRow*> (e.eventComponent) == nullptr) showDefaultHint();
    lastHint = t;
}

void PsyRollEditor::mouseExit (const juce::MouseEvent& e) { if (e.eventComponent == this) lastHint = {}; }
