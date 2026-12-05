// SHAMAN APE generic editor: header (emblem, title, preset box, A/B), optional custom view, numbered panels of controls, hint bar.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include "SaProcessor.h"
#include "SaUi.h"

struct CellSpec { const char* id; const char* label; const char* hint = ""; float weight = 1.0f; };
struct PanelSpec { const char* title; const char* subtitle; int row; std::vector<CellSpec> cells; };
struct EditorSpec {
    const char* product; const char* version = "v1.0.0";
    int width = 1100, rowHeight = 150, viewHeight = 0;
    std::vector<PanelSpec> panels;
    const char* defaultHint = "";
    std::function<juce::Component*(SaProcessor&, std::function<void(const juce::String&)>)> makeView;   // editor owns the result
};

class SaEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    SaEditor(SaProcessor& p, EditorSpec s) : juce::AudioProcessorEditor(&p), proc(p), spec(std::move(s)),
        ab([&p] { return p.activeSlot(); }, [&p](int i) { p.selectSlot(i); }),
        about(spec.product, spec.version) {
        setLookAndFeel(&look);
        for (auto& ps : spec.panels) {
            auto panel = std::make_unique<ui::Panel>(ps.title, ps.subtitle);
            for (auto& c : ps.cells) {
                std::unique_ptr<juce::Component> cell;
                auto* prm = proc.apvts.getParameter(c.id);
                jassert(prm != nullptr);
                if (dynamic_cast<juce::AudioParameterBool*>(prm) != nullptr) cell = std::make_unique<ui::ToggleCell>(proc.apvts, c.id, c.label);
                else if (dynamic_cast<juce::AudioParameterChoice*>(prm) != nullptr) cell = std::make_unique<ui::ComboCell>(proc.apvts, c.id, c.label);
                else cell = std::make_unique<ui::KnobCell>(proc.apvts, c.id, c.label);
                if (c.hint[0] != 0) hints[cell.get()] = c.hint;
                panel->addCell(*cell, c.weight);
                cells.push_back(std::move(cell));
            }
            addAndMakeVisible(*panel);
            panels.push_back(std::move(panel));
        }
        if (spec.makeView) {
            view.reset(spec.makeView(proc, [this](const juce::String& t) { if (t.isEmpty()) help.setText(spec.defaultHint); else help.setText(t); }));
            if (view) addAndMakeVisible(*view);
        }
        for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem(proc.getProgramName(i), i + 1);
        presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this] { proc.setCurrentProgram(presetBox.getSelectedId() - 1); };
        hints[&presetBox] = "PRESETS: factory starting points. Pick one, then tweak.";
        hints[&ab] = "A / B: two complete settings. Build a sound in A, press B, change things, then flip between them.";
        addAndMakeVisible(presetBox); addAndMakeVisible(ab); addAndMakeVisible(help); addChildComponent(about);
        help.setText(spec.defaultHint);

        // rows
        int maxRow = 0; for (auto& ps : spec.panels) maxRow = std::max(maxRow, ps.row);
        rows = maxRow + 1;
        setSize(spec.width, 78 + spec.viewHeight + (spec.viewHeight > 0 ? 8 : 0) + rows * (spec.rowHeight + 8) + 56);
        addMouseListener(this, true);
        startTimerHz(6);
    }
    ~SaEditor() override { setLookAndFeel(nullptr); }

    void addHeaderItem(juce::Component& c, int width, const juce::String& hint) {
        addAndMakeVisible(c); headerItems.push_back({ &c, width }); hints[&c] = hint; resized();
    }

    void paint(juce::Graphics& g) override {
        ui::paintBackground(g, getLocalBounds());
        emblemRect = ui::paintHeader(g, { 20, 10, 400, 56 }, spec.product);
    }
    void resized() override {
        about.setBounds(getLocalBounds());
        const int m = 16, W = getWidth() - 2 * m;
        int x = getWidth() - m;
        ab.setBounds(x - 110, 14, 110, 44); x -= 120;
        for (auto it = headerItems.rbegin(); it != headerItems.rend(); ++it) { it->first->setBounds(x - it->second, 20, it->second, 32); x -= it->second + 8; }
        presetBox.setBounds(std::max(300, x - 230), 20, std::min(230, x - 300), 32);
        int y = 78;
        if (view) { view->setBounds(m, y, W, spec.viewHeight); y += spec.viewHeight + 8; }
        for (int r = 0; r < rows; ++r) {
            float total = 0.0f;
            for (size_t i = 0; i < panels.size(); ++i) if (spec.panels[i].row == r) total += panelWeight(i);
            int px = m;
            int seen = 0, count = 0;
            for (size_t i = 0; i < panels.size(); ++i) if (spec.panels[i].row == r) ++count;
            for (size_t i = 0; i < panels.size(); ++i) {
                if (spec.panels[i].row != r) continue;
                ++seen;
                const int pw = (seen == count) ? (m + W - px) : (int) std::round((W - (count - 1) * 8) * panelWeight(i) / total);
                panels[i]->setBounds(px, y, pw, spec.rowHeight);
                px += pw + 8;
            }
            y += spec.rowHeight + 8;
        }
        help.setBounds(m, y, W, 48);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (emblemRect.contains(e.getEventRelativeTo(this).getPosition())) { about.setVisible(true); about.toFront(true); }
    }
    void mouseMove(const juce::MouseEvent& e) override {
        for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent()) {
            auto it = hints.find(c);
            if (it != hints.end()) { help.setText(it->second); lastHinted = true; return; }
        }
        if (lastHinted && dynamic_cast<juce::Slider*>(e.eventComponent) == nullptr) { help.setText(spec.defaultHint); lastHinted = false; }
    }

private:
    float panelWeight(size_t i) const { float w = 0.5f; for (auto& c : spec.panels[i].cells) w += c.weight; return w; }
    void timerCallback() override {
        if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
        ab.repaint();
    }

    SaProcessor& proc;
    EditorSpec spec;
    ui::PsyLook look;
    ui::HelpBar help;
    ui::SlotSwitch ab;
    juce::ComboBox presetBox;
    std::vector<std::unique_ptr<ui::Panel>> panels;
    std::vector<std::unique_ptr<juce::Component>> cells;
    std::unique_ptr<juce::Component> view;
    std::vector<std::pair<juce::Component*, int>> headerItems;
    std::map<juce::Component*, juce::String> hints;
    juce::Rectangle<int> emblemRect;
    ui::AboutOverlay about;
    int rows = 1; bool lastHinted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SaEditor)
};
