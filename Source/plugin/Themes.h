// UI themes. Each one changes the backdrop texture, the knob drawing and how the lane curves
// are drawn (glow line, filled area, LED dots, neon with a perspective grid), not only colours.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ccp
{
struct Theme
{
    juce::String name;
    juce::Colour bgTop, bgBottom, panel, panelEdge, text, textDim, accent, accent2, knobFace, knobRim, track;
    juce::Colour laneBg, curve, curveFill, playhead, grid;
    int knobStyle = 0;   // 0 laser ring, 1 smiley dome, 2 LED segment ring, 3 chrome cap
    int texture = 0;     // 0 scanlines, 1 halftone dots, 2 concrete speckle, 3 perspective grid floor
    int curveStyle = 0;  // 0 glow line, 1 filled area, 2 LED dots, 3 neon line
    float corner = 6.0f;
};

const std::vector<Theme>& themes();

class PainterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PainterLookAndFeel();
    void setTheme (const Theme&);
    const Theme& theme() const { return t; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;

    void paintBackdrop (juce::Graphics&, int w, int h) const;
    void paintPanel (juce::Graphics&, juce::Rectangle<float>) const;

private:
    Theme t;
};
} // namespace ccp
