#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Themes.h"

namespace ccp
{
class PainterContent;
using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

// The canvas for one lane: draw the curve freehand, set step heights, or click for a new random
// seed. Shows the min/max window, the playhead and the value being sent.
class LaneView : public juce::Component, public juce::SettableTooltipClient
{
public:
    LaneView (CCPainterProcessor&, PainterContent&, int lane);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool tick();   // true when it needs a repaint

private:
    void paintAt (juce::Point<float>, bool first);
    CCPainterProcessor& proc;
    PainterContent& owner;
    const int lane;
    juce::Point<float> lastPoint;
    LaneShape editing;
    bool dragging = false;
    float shownPos = -1.0f;
    int shownValue = -2, shownVersion = -1;
};

// One lane row: its controls, knobs and canvas.
class LaneRow : public juce::Component
{
public:
    LaneRow (CCPainterProcessor&, PainterContent&, int lane);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick();
    void showShapeMenu();

private:
    struct Knob
    {
        juce::String label;
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<SliderAttachment> attach;
    };
    Knob& addKnob (const juce::String& label, const char* key, const juce::String& tip);
    void addBox (juce::ComboBox&, const char* key, std::unique_ptr<ComboAttachment>&, const juce::String& tip);

    CCPainterProcessor& proc;
    PainterContent& owner;
    const int lane;
    juce::ToggleButton onButton, buildButton { "Build" };
    std::unique_ptr<ButtonAttachment> onAtt, buildAtt;
    juce::ComboBox ccBox, chanBox, modeBox, lenBox, retrigBox;
    std::unique_ptr<ComboAttachment> ccAtt, chanAtt, modeAtt, lenAtt, retrigAtt;
    juce::TextButton learnButton { "LEARN" }, shapeButton { "SHAPE" };
    juce::Label valueLabel;
    std::vector<std::unique_ptr<Knob>> knobs;
    LaneView view;
    int shownValue = -3;
};

class PainterContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1060, H = 720;

    explicit PainterContent (CCPainterProcessor&);
    ~PainterContent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    const Theme& theme() const { return lnf.theme(); }
    void refreshNow() { timerCallback(); }
    std::function<void (float)> onScaleChange;

    // lane clipboard for the shape menu
    bool hasClip = false;
    LaneShape clipShape;
    juce::ValueTree clipParams;

private:
    void applyTheme (int index);
    void showPresetMenu();
    void savePresetDialog();
    void timerCallback() override;

    CCPainterProcessor& proc;
    PainterLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    std::vector<std::unique_ptr<LaneRow>> rows;

    juce::Slider buildFader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    std::unique_ptr<SliderAttachment> buildAtt;
    juce::Label buildValue;

    juce::ToggleButton freerunToggle { "Run when stopped" }, hwToggle { "Hardware rate" }, blockToggle { "Block input CC" },
                       pcToggle { "Program change recall" }, previewToggle { "Preview synth" };
    std::unique_ptr<ButtonAttachment> freerunAtt, hwAtt, blockAtt, pcAtt, previewAtt;
    juce::Slider tempoKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxRight },
                 previewLevel { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    std::unique_ptr<SliderAttachment> tempoAtt, previewLevelAtt;

    std::array<juce::TextButton, NumSnapshots> snapButtons;
    juce::TextButton storeButton { "STORE" };

    juce::ComboBox themeBox, sizeBox;
    juce::TextButton presetButton, prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" };

    juce::Image background;
    juce::String shownPreset;
    int shownActivity = 0, ledFrames = 0, shownRecall = -2;
    std::unique_ptr<juce::AlertWindow> saveWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PainterContent)
};

class CCPainterEditor : public juce::AudioProcessorEditor
{
public:
    explicit CCPainterEditor (CCPainterProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    PainterContent& getContent() { return content; }
    void setScale (float s);

private:
    CCPainterProcessor& proc;
    PainterContent content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CCPainterEditor)
};
} // namespace ccp
