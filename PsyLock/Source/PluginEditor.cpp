#include "PluginEditor.h"

PsyLockEditor::PsyLockEditor(PsyLockProcessor& p)
    : AudioProcessorEditor(&p), proc(p), scope(p.engine), lookView(p.engine, p.apvts),
      ab(p.apvts, "bypass", true),
      cMode(p.apvts, "mode", "Mode"), cGrid(p.apvts, "gridDiv", "Grid"),
      kThresh(p.apvts, "thresh", "Threshold"), kScFilter(p.apvts, "scFilter", "SC Filter"),
      kGridOffset(p.apvts, "gridOffset", "Grid Offset"),
      kSubDepth(p.apvts, "subDepth", "Sub Depth"), kTopDepth(p.apvts, "topDepth", "Top Depth"),
      kAttack(p.apvts, "attack", "Attack"), kHold(p.apvts, "hold", "Hold"),
      kRelease(p.apvts, "release", "Release"), kShape(p.apvts, "shape", "Shape"),
      kLook(p.apvts, "lookahead", "Lookahead"),
      kXover(p.apvts, "xover", "Crossover"), kMono(p.apvts, "monoBelow", "Mono Below"),
      kTrim(p.apvts, "trim", "Bass Trim"),
      tPolarity(p.apvts, "polarity", "POLARITY"),
      kPhase(p.apvts, "phase", "Phase"), kPhaseHz(p.apvts, "phaseHz", "Phase @"),
      kSubDelay(p.apvts, "subDelay", "Sub Delay"),
      alignCell([this] { proc.startAutoAlign(); }),
      kMix(p.apvts, "mix", "Mix"), kOut(p.apvts, "out", "Output"),
      tListen(p.apvts, "listen", "LISTEN SC")
{
    setLookAndFeel(&look);
    addChildComponent(about);

    addAndMakeVisible(scope);
    addChildComponent(lookView);
    addAndMakeVisible(meters);
    addAndMakeVisible(ab);
    addAndMakeVisible(help);

    tabScope.setButtonText("ENERGY SCOPE"); tabLook.setButtonText("LOOK  (zoom on the phase)");
    for (auto* t : { &tabScope, &tabLook }) { t->setRadioGroupId(71); t->setClickingTogglesState(true); addAndMakeVisible(*t); }
    tabScope.setToggleState(true, juce::dontSendNotification);
    tabScope.onClick = [this] { showView(false); };
    tabLook.onClick = [this] { showView(true); };

    autoSetupBtn.setButtonText("AUTO SETUP");
    autoSetupBtn.onClick = [this] { proc.startAutoSetup(); };
    addAndMakeVisible(autoSetupBtn);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem(proc.getProgramName(i), i + 1);
    presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram(presetBox.getSelectedId() - 1); };
    addAndMakeVisible(presetBox);

    pTrigger.addCell(cMode, 1.25f); pTrigger.addCell(kThresh); pTrigger.addCell(kScFilter);
    pTrigger.addCell(cGrid, 1.0f); pTrigger.addCell(kGridOffset);
    pDuck.addCell(kSubDepth); pDuck.addCell(kTopDepth); pDuck.addCell(kAttack); pDuck.addCell(kHold);
    pDuck.addCell(kRelease); pDuck.addCell(kShape); pDuck.addCell(kLook);
    pBass.addCell(kXover); pBass.addCell(kMono); pBass.addCell(kTrim);
    pAlign.addCell(tPolarity, 0.9f); pAlign.addCell(kPhase); pAlign.addCell(kPhaseHz);
    pAlign.addCell(kSubDelay); pAlign.addCell(alignCell, 2.6f);
    pOut.addCell(kMix); pOut.addCell(kOut); pOut.addCell(tListen, 1.1f);

    addAndMakeVisible(pTrigger); addAndMakeVisible(pDuck); addAndMakeVisible(pBass);
    addAndMakeVisible(pAlign); addAndMakeVisible(pOut);

    setResizable(true, true);
    // ---- plain-language hints (shown in the bar at the bottom while hovering) ----
    hint(ab, "A = your sound WITHOUT the plugin, B = WITH it. Click back and forth while the track plays to hear exactly what PsyLock changes. Nothing stops or clicks.");
    hint(autoSetupBtn, "Play kick + bass together for a few seconds, then press this. It sets threshold, release, hold, depth and phase for you. You can still change everything after.");
    hint(presetBox, "Starting points for different styles. Pick one, then fine-tune.");
    hint(tabScope, "Shows kick, bass and how much the bass is ducked, over the last second.");
    hint(tabLook, "Microscope: the kick wave and the bass wave, zoomed. Nudge Delay and Phase until the peaks line up and the SUM gets taller.");
    hint(lookView, "LOOK: violet = kick, gold = your bass with the current settings, white = what you hear together. Taller white = more punch. FREEZE to hold a picture while you tweak.");
    hint(cMode, "Auto: uses the sidechain if the kick is routed in, otherwise the BPM grid. Sidechain: kick audio. BPM Grid: no routing needed, ducks on the beat.");
    hint(kThresh, "How loud the kick must be to trigger ducking. If it never ducks, lower it. If it ducks on the bass itself, raise it.");
    hint(kScFilter, "Listens only to the low part of the kick so hi-hats and snares don't trigger ducking.");
    hint(cGrid, "BPM Grid mode: how often to duck. 1/4 = every beat (a normal kick).");
    hint(kGridOffset, "BPM Grid mode: moves the duck earlier (-) or later (+) in milliseconds to match your kick.");
    hint(kSubDepth, "How far the sub bass (below the crossover) drops when the kick hits. 100% = fully out of the way.");
    hint(kTopDepth, "How far the upper part of the bass drops. Keep it lower than Sub Depth so the bass keeps its character.");
    hint(kAttack, "How fast the ducking starts. Short = tight punch.");
    hint(kHold, "How long the bass stays ducked after the kick hits, before it comes back.");
    hint(kRelease, "How fast the bass comes back. Short = rolling and tight, long = pumping.");
    hint(kShape, "Curve of the comeback. 1 = straight, higher = stays low longer, then snaps back.");
    hint(kLook, "Lets the ducking start a touch BEFORE the kick so there is no overlap. Leave at 1 ms.");
    hint(kXover, "Where the bass is split. Below = sub (gets phase and ducking), above = top.");
    hint(kMono, "Everything below this frequency is made mono. Keeps the sub solid on club systems.");
    hint(kTrim, "Level of the bass after processing.");
    hint(tPolarity, "Flips the sub upside down. If kick and bass cancel each other, this is the fastest fix.");
    hint(kPhase, "Rotates the sub's phase around the 'Phase @' frequency. Use LOOK to see what it does.");
    hint(kPhaseHz, "The frequency the phase turn is centred on. Set it to your kick's low note. AUTO SETUP measures it for you.");
    hint(kSubDelay, "Delays the sub by tiny steps (milliseconds). Use LOOK to line peaks up.");
    hint(alignCell, "AUTO ALIGN: finds polarity, phase and delay by itself from the last seconds of audio.");
    hint(kMix, "Blend between the original bass (0%) and the processed bass (100%).");
    hint(kOut, "Final output level.");
    hint(tListen, "Plays only the detected kick signal, so you can hear what the plugin is triggering on.");

    addMouseListener(this, true);
    setResizeLimits(900, 640, 1700, 1100);
    setSize(1060, 740);
    startTimerHz(30);
}

PsyLockEditor::~PsyLockEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void PsyLockEditor::paint(juce::Graphics& g) {
    ui::paintBackground(g, getLocalBounds());
    emblemRect = ui::paintHeader(g, getLocalBounds().reduced(12).removeFromTop(56), "PSYLOCK");
}

void PsyLockEditor::mouseUp(const juce::MouseEvent& e) {
    if (emblemRect.contains(e.getEventRelativeTo(this).getPosition())) { about.setVisible(true); about.toFront(false); }
}

void PsyLockEditor::mouseMove(const juce::MouseEvent& e) {
    juce::String t;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent()) {
        auto it = hints.find(c);
        if (it != hints.end()) { t = it->second; break; }
    }
    lastHintShown = t;
    if (t.isNotEmpty()) help.setText(t);
}

void PsyLockEditor::mouseExit(const juce::MouseEvent& e) { if (e.eventComponent == this) lastHintShown = {}; }

void PsyLockEditor::showView(bool lookOn) {
    scope.setVisible(!lookOn);
    lookView.setVisible(lookOn);
}

void PsyLockEditor::resized() {
    about.setBounds(getLocalBounds());
    auto r = getLocalBounds().reduced(12);
    auto header = r.removeFromTop(56);
    ab.setBounds(header.removeFromRight(210).withSizeKeepingCentre(206, 50));
    header.removeFromRight(10);
    autoSetupBtn.setBounds(header.removeFromRight(120).withSizeKeepingCentre(116, 34));
    header.removeFromRight(10);
    presetBox.setBounds(header.removeFromRight(210).withSizeKeepingCentre(204, 28));
    r.removeFromTop(4);

    help.setBounds(r.removeFromBottom(38));
    r.removeFromBottom(6);

    auto tabs = r.removeFromTop(26);
    tabScope.setBounds(tabs.removeFromLeft(130));
    tabs.removeFromLeft(6);
    tabLook.setBounds(tabs.removeFromLeft(190));
    r.removeFromTop(4);

    auto top = r.removeFromTop((int) (r.getHeight() * 0.40f));
    meters.setBounds(top.removeFromRight(juce::jmin(240, top.getWidth() / 3)));
    top.removeFromRight(8);
    scope.setBounds(top);
    lookView.setBounds(top);
    r.removeFromTop(8);

    auto rowA = r.removeFromTop((r.getHeight() - 8) / 2);
    r.removeFromTop(8);
    auto rowB = r;

    const int wA = rowA.getWidth();
    pTrigger.setBounds(rowA.removeFromLeft((int) (wA * 5.25f / 12.25f)));
    rowA.removeFromLeft(8);
    pDuck.setBounds(rowA);

    const int wB = rowB.getWidth();
    pBass.setBounds(rowB.removeFromLeft((int) (wB * 3.0f / 12.0f)));
    rowB.removeFromLeft(8);
    pOut.setBounds(rowB.removeFromRight((int) (wB * 3.4f / 12.0f)));
    rowB.removeFromRight(8);
    pAlign.setBounds(rowB);
}

void PsyLockEditor::timerCallback() {
    auto& e = proc.engine;
    meters.setValues(e.grSubDb.load(), e.grTopDb.load(), e.corr.load(), e.corrValid.load());
    if (scope.isVisible()) scope.repaint();
    if (lookView.isVisible()) lookView.tick();
    if (lastHintShown.isEmpty()) help.setText(proc.getAlignStatus());
    alignCell.setStatus(proc.getAlignStatus(), proc.isAligning());
    const int sel = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != sel) presetBox.setSelectedId(sel, juce::dontSendNotification);
}
