#include "PluginEditor.h"

PsyBassEditor::PsyBassEditor(PsyBassProcessor& p)
    : AudioProcessorEditor(&p), proc(p), scope(p.engine),
      ab(p.apvts, "lockOn", false, "NO KICK LOCK", "KICK LOCK ON"),
      kSubLevel(p.apvts, "subLevel", "Level"), kSubDrive(p.apvts, "subDrive", "Warmth"), kSplit(p.apvts, "split", "Split"),
      cSubShape(p.apvts, "subShape", "Shape"), cSubOct(p.apvts, "subOct", "Octave"),
      cWave(p.apvts, "wave", "Wave"),
      kMidLevel(p.apvts, "midLevel", "Level"), kUnison(p.apvts, "unison", "Voices"), kDetune(p.apvts, "detune", "Detune"),
      kWidth(p.apvts, "width", "Width"), kPw(p.apvts, "pw", "Pulse Width"), kFmAmt(p.apvts, "fmAmt", "FM Amount"),
      kFmRatio(p.apvts, "fmRatio", "FM Ratio"),
      cFilter(p.apvts, "filterMode", "Type"),
      kCutoff(p.apvts, "cutoff", "Cutoff"), kRes(p.apvts, "res", "Resonance"), kVowel(p.apvts, "vowel", "Vowel"),
      kEnvAmt(p.apvts, "envAmt", "Env Amount"), kEnvDecay(p.apvts, "envDecay", "Env Decay"),
      kDrive(p.apvts, "drive", "Drive"), kClick(p.apvts, "click", "Click"),
      kGlide(p.apvts, "glide", "Glide"), kAttack(p.apvts, "attack", "Attack"), kRelease(p.apvts, "release", "Release"),
      kStartPhase(p.apvts, "startPhase", "Start Phase"), kFine(p.apvts, "fine", "Fine Tune"), kOut(p.apvts, "out", "Output"),
      tPhaseReset(p.apvts, "phaseReset", "PHASE LOCK"),
      cRoll(p.apvts, "roll", "Pattern"), cRollOct(p.apvts, "rollOct", "Octave"),
      kRollGate(p.apvts, "rollGate", "Gate"), kRollAccent(p.apvts, "rollAccent", "Accent"), kRollOffset(p.apvts, "rollOffset", "Offset"),
      cMode(p.apvts, "duckMode", "Source"), cGrid(p.apvts, "gridDiv", "Grid"),
      kKickNote(p.apvts, "kickNote", "Kick Note"), kGridOffset(p.apvts, "gridOffset", "Offset"),
      kThresh(p.apvts, "thresh", "Threshold"), kScFilter(p.apvts, "scFilter", "SC Filter"),
      kSubDepth(p.apvts, "subDepth", "Sub Duck"), kMidDepth(p.apvts, "midDepth", "Mid Duck"),
      kDuckAttack(p.apvts, "duckAttack", "Attack"), kHold(p.apvts, "hold", "Hold"),
      kDuckRelease(p.apvts, "duckRelease", "Release"), kShape(p.apvts, "shape", "Shape"),
      autoCell([this] { proc.autoTiming(); }, "AUTO TIMING")
{
    setLookAndFeel(&look);
    addChildComponent(about);
    addAndMakeVisible(scope);
    addAndMakeVisible(meters);
    addAndMakeVisible(ab);
    addAndMakeVisible(help);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem(proc.getProgramName(i), i + 1);
    presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram(presetBox.getSelectedId() - 1); };
    addAndMakeVisible(presetBox);
    bPlay.onStateChange = [this] { proc.audition(bPlay.isDown()); };
    addAndMakeVisible(bPlay);

    pSub.addCell(kSubLevel); pSub.addCell(cSubShape, 1.1f); pSub.addCell(kSubDrive); pSub.addCell(cSubOct, 0.9f); pSub.addCell(kSplit);
    pOsc.addCell(cWave, 1.2f); pOsc.addCell(kMidLevel); pOsc.addCell(kUnison); pOsc.addCell(kDetune); pOsc.addCell(kWidth);
    pOsc.addCell(kPw); pOsc.addCell(kFmAmt); pOsc.addCell(kFmRatio);
    pFilter.addCell(cFilter, 1.2f); pFilter.addCell(kCutoff); pFilter.addCell(kRes); pFilter.addCell(kVowel);
    pFilter.addCell(kEnvAmt); pFilter.addCell(kEnvDecay); pFilter.addCell(kDrive); pFilter.addCell(kClick);
    pPlay.addCell(kGlide); pPlay.addCell(kAttack); pPlay.addCell(kRelease); pPlay.addCell(tPhaseReset, 1.1f);
    pPlay.addCell(kStartPhase); pPlay.addCell(kFine); pPlay.addCell(kOut);
    pRoll.addCell(cRoll, 1.3f); pRoll.addCell(kRollGate); pRoll.addCell(cRollOct, 1.2f); pRoll.addCell(kRollAccent); pRoll.addCell(kRollOffset);
    pKick.addCell(cMode, 1.25f); pKick.addCell(kKickNote); pKick.addCell(cGrid, 0.9f); pKick.addCell(kGridOffset);
    pKick.addCell(kThresh); pKick.addCell(kScFilter); pKick.addCell(kSubDepth); pKick.addCell(kMidDepth);
    pKick.addCell(kDuckAttack); pKick.addCell(kHold); pKick.addCell(kDuckRelease); pKick.addCell(kShape);
    pKick.addCell(autoCell, 2.4f);

    for (auto* c : std::initializer_list<juce::Component*> { &pSub, &pOsc, &pFilter, &pPlay, &pRoll, &pKick })
        addAndMakeVisible(*c);

    // ---- plain-language hints ----
    hint(ab, "A = the bass WITHOUT ducking, B = WITH Kick Lock. Click back and forth while the track plays to hear exactly what the lock does.");
    hint(bPlay, "HOLD TO PLAY: hold the mouse down to hear a test note (F1) with no MIDI. With an Auto-Roll preset, press play in Ableton first.");
    hint(presetBox, "27 starting sounds. Names starting with 'Auto-Roll' play the rolling line for you: just hold ONE note.");
    hint(kSubLevel, "Volume of the pure sine sub. This is the low end that carries the club.");
    hint(cSubShape, "Sine = cleanest. Warm adds a little 2nd harmonic. Triangle is easier to hear on small speakers.");
    hint(kSubDrive, "Gentle saturation on the sub so it still shows up on laptop and phone speakers.");
    hint(cSubOct, "0 = plays the note. -1 = the sub plays one octave lower than the mid layer.");
    hint(kSplit, "Where the sub ends and the mid layer starts. The mid layer never goes below this, so they never fight.");
    hint(cWave, "Saw = classic. Pulse = hollow, nasal (Zenon-style). FM Growl = metallic, aggressive.");
    hint(kMidLevel, "Volume of the mid layer (everything above the sub).");
    hint(kUnison, "How many detuned copies are stacked. 1 = thin and mono, 7 = thick and wide.");
    hint(kDetune, "How far apart the stacked voices are. Small = tight, large = wide and swirly.");
    hint(kWidth, "Stereo spread of the mid layer. The sub always stays mono.");
    hint(kPw, "Pulse wave only: 50% = square, lower = thinner and more nasal.");
    hint(kFmAmt, "FM Growl only: how much metallic edge is added.");
    hint(kFmRatio, "FM Growl only: whole numbers sound musical, in-between values sound metallic.");
    hint(cFilter, "Low-pass = classic bass. Formant = vowel sounds ('yoi', 'wow'). Band-pass = thin zappy sound.");
    hint(kCutoff, "Brightness. In Formant mode it shifts the whole vowel up or down.");
    hint(kRes, "Resonance: adds a whistle at the cutoff. More = more squelchy.");
    hint(kVowel, "Formant only: A, E, I, O, U from left to right. The envelope sweeps it on every note.");
    hint(kEnvAmt, "How much the filter opens at the start of each note, then closes again. This is the 'pluck'.");
    hint(kEnvDecay, "How fast the filter closes after the pluck.");
    hint(kDrive, "Distortion on the mid layer. More = more aggressive and louder harmonics.");
    hint(kClick, "A short bright tick at the start of each note so the bass cuts through the mix.");
    hint(kGlide, "Slides between notes. 0 = off.");
    hint(kAttack, "How fast each note fades in. Keep it tiny for tight rolling bass.");
    hint(kRelease, "How long the note rings after you let go. Short = tight.");
    hint(tPhaseReset, "Every note starts the sub at the same point of its wave. Keeps the kick and bass hitting the same way every time.");
    hint(kStartPhase, "Where in its wave the sub starts. Use it to line up with the kick.");
    hint(kFine, "Fine tuning in cents. Useful to match a sample or another synth.");
    hint(kOut, "Master volume of PsyBass. Default -6 dB leaves headroom.");
    hint(cRoll, "Auto Roll plays a rolling 16th-note bass for you from ONE held note. Needs the DAW playing. Rolling 3 leaves the beat free for the kick.");
    hint(kRollGate, "How long each rolled note is. Short = staccato, long = connected.");
    hint(cRollOct, "Last of beat = the 4th 16th jumps an octave. Bounce = every second note jumps an octave.");
    hint(kRollOffset, "Starts every rolled note a few ms AFTER the grid so the tail of the kick breathes. 5-12 ms is the usual psytrance range. 0 = exactly on the grid.");
    hint(kRollAccent, "Makes the first note after the kick a bit louder.");
    hint(cMode, "Auto = sidechain if routed, otherwise BPM grid. MIDI Kick = no audio routing: send the kick's MIDI note here.");
    hint(kKickNote, "MIDI Kick mode: which note means 'kick'. That note ducks the bass and makes no sound.");
    hint(cGrid, "BPM Grid: 1/4 = duck on every beat, like a normal kick.");
    hint(kGridOffset, "BPM Grid: shift the duck earlier (-) or later (+) in ms.");
    hint(kThresh, "Sidechain: how loud the kick must be to trigger. Too low = the bass triggers itself.");
    hint(kScFilter, "Sidechain: listen only to the low part of the kick.");
    hint(kSubDepth, "How much the sub drops when the kick hits. 100% = fully out of the way.");
    hint(kMidDepth, "How much the mid layer drops. Keep it lower than Sub Depth so the bass keeps its character.");
    hint(kDuckAttack, "How fast the ducking starts. Short = tight.");
    hint(kHold, "How long the bass stays ducked after the kick starts.");
    hint(kDuckRelease, "How fast the bass comes back. Short = rolling, long = pumping.");
    hint(kShape, "Curve of the comeback. Higher = stays low longer, then snaps back.");
    hint(autoCell, "AUTO TIMING: reads the tempo from your DAW and sets hold, release and grid. Press play first.");

    addMouseListener(this, true);
    setResizable(true, true);
    setResizeLimits(1040, 720, 1800, 1200);
    setSize(1260, 840);
    startTimerHz(30);
}

PsyBassEditor::~PsyBassEditor() { stopTimer(); setLookAndFeel(nullptr); }

void PsyBassEditor::paint(juce::Graphics& g) {
    ui::paintBackground(g, getLocalBounds());
    emblemRect = ui::paintHeader(g, getLocalBounds().reduced(12).removeFromTop(56), "PSYBASS");
}

void PsyBassEditor::mouseUp(const juce::MouseEvent& e) {
    if (emblemRect.contains(e.getEventRelativeTo(this).getPosition())) { about.setVisible(true); about.toFront(false); }
}

void PsyBassEditor::mouseMove(const juce::MouseEvent& e) {
    juce::String t;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent()) {
        auto it = hints.find(c);
        if (it != hints.end()) { t = it->second; break; }
    }
    lastHintShown = t;
    if (t.isNotEmpty()) help.setText(t);
}

void PsyBassEditor::mouseExit(const juce::MouseEvent& e) { if (e.eventComponent == this) lastHintShown = {}; }

void PsyBassEditor::resized() {
    about.setBounds(getLocalBounds());
    auto r = getLocalBounds().reduced(12);
    auto header = r.removeFromTop(56);
    ab.setBounds(header.removeFromRight(240).withSizeKeepingCentre(236, 50));
    header.removeFromRight(10);
    presetBox.setBounds(header.removeFromRight(250).withSizeKeepingCentre(244, 28));
    header.removeFromRight(10);
    bPlay.setBounds(header.removeFromRight(130).withSizeKeepingCentre(124, 28));
    r.removeFromTop(4);

    help.setBounds(r.removeFromBottom(38));
    r.removeFromBottom(6);

    auto top = r.removeFromTop((int) (r.getHeight() * 0.21f));
    meters.setBounds(top.removeFromRight(juce::jmin(220, top.getWidth() / 3)));
    top.removeFromRight(8);
    scope.setBounds(top);
    r.removeFromTop(8);

    const int rowH = (r.getHeight() - 24) / 3;
    auto rowA = r.removeFromTop(rowH); r.removeFromTop(8);
    auto rowB = r.removeFromTop(rowH); r.removeFromTop(8);
    auto rowC = r;

    pSub.setBounds(rowA.removeFromLeft((int) (rowA.getWidth() * 5.2f / 13.6f)));
    rowA.removeFromLeft(8);
    pOsc.setBounds(rowA);
    pFilter.setBounds(rowB.removeFromLeft((int) (rowB.getWidth() * 8.2f / 15.4f)));
    rowB.removeFromLeft(8);
    pPlay.setBounds(rowB);
    pRoll.setBounds(rowC.removeFromLeft((int) (rowC.getWidth() * 5.5f / 19.7f)));
    rowC.removeFromLeft(8);
    pKick.setBounds(rowC);
}

void PsyBassEditor::timerCallback() {
    auto& e = proc.engine;
    meters.setValues(e.grSubDb.load(), e.grMidDb.load());
    scope.repaint();

    const int wave = (int) raw("wave"), filt = (int) raw("filterMode"), mode = (int) raw("duckMode");
    enable(kPw, wave == 1);
    enable(kFmAmt, wave == 2); enable(kFmRatio, wave == 2);
    enable(kVowel, filt == 1);
    const bool uni = raw("unison") > 1.5f;
    enable(kDetune, uni); enable(kWidth, uni);
    enable(kKickNote, mode == 4);
    enable(cGrid, mode == 1 || mode == 3); enable(kGridOffset, mode == 1 || mode == 3);
    enable(kThresh, mode == 1 || mode == 2); enable(kScFilter, mode == 1 || mode == 2);
    const bool rollOn = (int) raw("roll") > 0;
    enable(kRollGate, rollOn); enable(cRollOct, rollOn); enable(kRollAccent, rollOn); enable(kRollOffset, rollOn);

    juce::String st = e.scActive.load() ? "SIDECHAIN: connected" : "SIDECHAIN: none (BPM Grid / MIDI Kick work without it)";
    if (rollOn && !proc.hostPlaying()) st += "  |  Auto Roll waits for play";
    autoCell.setStatus(st, false);
    if (lastHintShown.isEmpty()) help.setText(proc.getStatus());

    const int sel = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != sel) presetBox.setSelectedId(sel, juce::dontSendNotification);
}
