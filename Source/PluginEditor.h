#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace ui
{
// Titanium + rusted copper palette
namespace col
{
    const juce::Colour bg        { 0xff0e1012 };
    const juce::Colour plateTop  { 0xff1d2125 };
    const juce::Colour plateBot  { 0xff131619 };
    const juce::Colour edge      { 0xff4a5157 };
    const juce::Colour titanHi   { 0xffc3c9ce };
    const juce::Colour titanMid  { 0xff7c858c };
    const juce::Colour titanLo   { 0xff32373c };
    const juce::Colour text      { 0xffcdd2d6 };
    const juce::Colour label     { 0xff7f888f };
    const juce::Colour copper    { 0xffd07a3e };
    const juce::Colour copperHi  { 0xfff0a46a };
    const juce::Colour rust      { 0xff8a3a1c };
    const juce::Colour verdigris { 0xff5fae9c };
    const juce::Colour verdiHi   { 0xff8fdcc8 };
}

juce::Font mono (float h, bool bold = false);
juce::Font sans (float h, bool bold = false);

class CortexLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CortexLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return mono (11.f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return mono (12.f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};

// knob with name above and value below
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name, bool bipolar, bool verdi = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class LabeledCombo : public juce::Component
{
public:
    LabeledCombo (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::ComboBox box;
private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class WebView : public juce::Component
{
public:
    explicit WebView (FractalCortexProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();
private:
    juce::Point<float> nodePos (int i) const;
    FractalCortexProcessor& proc;
    float flash[cortex::kCells] {};
    uint32_t lastFlash[cortex::kCells] {};
    float phase = 0.f;
};

class FunctionLanes : public juce::Component
{
public:
    explicit FunctionLanes (FractalCortexProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();
private:
    static constexpr int N = 180;
    FractalCortexProcessor& proc;
    float hist[cortex::kCells][N] {};
    int writePos = 0;
};
} // namespace ui

class FractalCortexEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FractalCortexEditor (FractalCortexProcessor&);
    ~FractalCortexEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void stepPreset (int delta);
    void savePresetDialog();
    void deletePresetDialog();

    struct Content : public juce::Component
    {
        explicit Content (FractalCortexEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
        FractalCortexEditor& ed;
    };
    void paintContent (juce::Graphics&);
    void layoutContent();
    void buildBackground();

    FractalCortexProcessor& proc;
    ui::CortexLookAndFeel lnf;
    Content content { *this };
    juce::Image background;

    // top bar
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, deleteBtn { "DELETE" }, folderBtn { "FOLDER" }, undoBtn { "UNDO" };
    std::vector<FractalCortexProcessor::PresetEntry> presets;

    // web / functions panels
    ui::WebView web { proc };
    ui::FunctionLanes lanes { proc };
    juce::TextButton freezeBtn { "FREEZE" }, randomBtn { "RANDOMIZE" }, mutateBtn { "MUTATE" };
    juce::TextButton fireBtn { "FIRE" }, resetBtn { "RESET" }, thruBtn { "THRU" }, syncBtn { "SYNC" };
    juce::Slider senseSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt, thruAtt, syncAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> senseAtt, swellAtt;
    ui::LabeledCombo modeBox, triggerBox, clockBox, sizeNoteBox, shapeBox;

    // knobs
    ui::Knob kWeb, kSize, kDecay, kDiffuse, kColor, kCouple, kSkew, kRise, kFall, kCurve, kStrength, kSpread, kSpan,
             kFocus, kBloom, kBend, kOsc, kRate, kMix, kOut;
    juce::Slider swellSlider;

    juce::String statusText;
    juce::Rectangle<int> webPanel, fnPanel, secWeb, secStereo, secFn, secTouch, secOut, topBar;
    std::unique_ptr<juce::AlertWindow> saveWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalCortexEditor)
};
