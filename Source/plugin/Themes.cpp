#include "Themes.h"

using namespace juce;

namespace ccp
{
const std::vector<Theme>& themes()
{
    static const std::vector<Theme> list = []
    {
        std::vector<Theme> v;
        Theme t;

        // Warehouse: black room, laser green, CRT scanlines
        t = {};
        t.name = "Warehouse";
        t.bgTop = Colour (0xff07090a); t.bgBottom = Colour (0xff101614);
        t.panel = Colour (0xe0101815); t.panelEdge = Colour (0xff2bff88).withAlpha (0.35f);
        t.text = Colour (0xffd8ffe8); t.textDim = Colour (0xff6f9a83);
        t.accent = Colour (0xff2bff88); t.accent2 = Colour (0xffff2b6d);
        t.knobFace = Colour (0xff141c19); t.knobRim = Colour (0xff2bff88); t.track = Colour (0xff1e2a25);
        t.laneBg = Colour (0xff040706); t.curve = Colour (0xff2bff88); t.curveFill = Colour (0x332bff88);
        t.playhead = Colour (0xffff2b6d); t.grid = Colour (0xff15231d);
        t.knobStyle = 0; t.texture = 0; t.curveStyle = 0; t.corner = 4.0f;
        v.push_back (t);

        // Smiley: acid yellow boards, black ink, halftone print
        t = {};
        t.name = "Smiley";
        t.bgTop = Colour (0xffffe03a); t.bgBottom = Colour (0xfff5c400);
        t.panel = Colour (0xf5fff6c8); t.panelEdge = Colour (0xff111111);
        t.text = Colour (0xff111111); t.textDim = Colour (0xff5a4c10);
        t.accent = Colour (0xff111111); t.accent2 = Colour (0xffe8301c);
        t.knobFace = Colour (0xffffd200); t.knobRim = Colour (0xff111111); t.track = Colour (0x33000000);
        t.laneBg = Colour (0xfffffbe6); t.curve = Colour (0xff111111); t.curveFill = Colour (0xffffd200);
        t.playhead = Colour (0xffe8301c); t.grid = Colour (0x22000000);
        t.knobStyle = 1; t.texture = 1; t.curveStyle = 1; t.corner = 16.0f;
        v.push_back (t);

        // Pirate Tower: council-block concrete, orange LED readouts
        t = {};
        t.name = "Pirate Tower";
        t.bgTop = Colour (0xff6d6f71); t.bgBottom = Colour (0xff47494b);
        t.panel = Colour (0xf02a2b2c); t.panelEdge = Colour (0xff8a8c8e);
        t.text = Colour (0xffe9e6df); t.textDim = Colour (0xff9e9a92);
        t.accent = Colour (0xffff8a1c); t.accent2 = Colour (0xff4fd1ff);
        t.knobFace = Colour (0xff1b1b1c); t.knobRim = Colour (0xff5a5c5e); t.track = Colour (0xff3a2614);
        t.laneBg = Colour (0xff120c07); t.curve = Colour (0xffff8a1c); t.curveFill = Colour (0x40ff8a1c);
        t.playhead = Colour (0xff4fd1ff); t.grid = Colour (0xff2a1d10);
        t.knobStyle = 2; t.texture = 2; t.curveStyle = 2; t.corner = 2.0f;
        v.push_back (t);

        // Chrome Electro: black lacquer, chrome caps, magenta grid horizon
        t = {};
        t.name = "Chrome Electro";
        t.bgTop = Colour (0xff050310); t.bgBottom = Colour (0xff1c0630);
        t.panel = Colour (0xd0120a20); t.panelEdge = Colour (0xffc8d0da).withAlpha (0.5f);
        t.text = Colour (0xfff2f4f8); t.textDim = Colour (0xffa99cc0);
        t.accent = Colour (0xffff2bd6); t.accent2 = Colour (0xff35e8ff);
        t.knobFace = Colour (0xffd5dbe3); t.knobRim = Colour (0xff6b7380); t.track = Colour (0xff2a1840);
        t.laneBg = Colour (0xff07020f); t.curve = Colour (0xff35e8ff); t.curveFill = Colour (0x2035e8ff);
        t.playhead = Colour (0xffff2bd6); t.grid = Colour (0x55ff2bd6);
        t.knobStyle = 3; t.texture = 3; t.curveStyle = 3; t.corner = 8.0f;
        v.push_back (t);
        return v;
    }();
    return list;
}

PainterLookAndFeel::PainterLookAndFeel() { setTheme (themes().front()); }

void PainterLookAndFeel::setTheme (const Theme& th)
{
    t = th;
    setColour (Label::textColourId, t.text);
    setColour (Slider::textBoxTextColourId, t.text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (ComboBox::textColourId, t.text);
    setColour (ComboBox::arrowColourId, t.accent);
    setColour (PopupMenu::backgroundColourId, t.panel.withAlpha (1.0f));
    setColour (PopupMenu::textColourId, t.text);
    setColour (PopupMenu::highlightedBackgroundColourId, t.accent);
    setColour (PopupMenu::highlightedTextColourId, t.panel.withAlpha (1.0f));
    setColour (TextButton::textColourOffId, t.text);
    setColour (TextButton::textColourOnId, t.panel.withAlpha (1.0f));
    setColour (ToggleButton::textColourId, t.text);
    setColour (TooltipWindow::backgroundColourId, t.panel.withAlpha (1.0f));
    setColour (TooltipWindow::textColourId, t.text);
    setColour (TooltipWindow::outlineColourId, t.panelEdge);
    setColour (AlertWindow::backgroundColourId, t.panel.withAlpha (1.0f));
    setColour (AlertWindow::textColourId, t.text);
    setColour (TextEditor::backgroundColourId, t.laneBg);
    setColour (TextEditor::textColourId, t.text);
}

void PainterLookAndFeel::paintBackdrop (Graphics& g, int w, int h) const
{
    g.setGradientFill (ColourGradient (t.bgTop, 0, 0, t.bgBottom, 0, (float) h, false));
    g.fillAll();
    Random r (42);
    switch (t.texture)
    {
        case 0:   // scanlines
            g.setColour (Colours::black.withAlpha (0.25f));
            for (int y = 0; y < h; y += 3) g.fillRect (0, y, w, 1);
            break;
        case 1:   // halftone dots, bigger toward the bottom
            g.setColour (Colours::black.withAlpha (0.07f));
            for (int y = 6; y < h; y += 12)
                for (int x = 6 + ((y / 12) % 2) * 6; x < w; x += 12)
                {
                    const float d = 1.5f + 4.0f * (float) y / (float) h;
                    g.fillEllipse ((float) x - d / 2, (float) y - d / 2, d, d);
                }
            break;
        case 2:   // concrete speckle and shuttering lines
            for (int i = 0; i < w * h / 60; ++i)
            {
                g.setColour ((r.nextBool() ? Colours::black : Colours::white).withAlpha (0.04f + 0.06f * r.nextFloat()));
                g.fillRect (r.nextInt (w), r.nextInt (h), 1 + r.nextInt (2), 1 + r.nextInt (2));
            }
            g.setColour (Colours::black.withAlpha (0.18f));
            for (int y = 120; y < h; y += 120) g.fillRect (0, y, w, 1);
            break;
        case 3:   // perspective grid floor under a horizon
        default:
        {
            const float horizon = (float) h * 0.55f;
            g.setColour (t.grid);
            for (int i = -20; i <= 20; ++i)
                g.drawLine ((float) w / 2, horizon, (float) w / 2 + (float) i * (float) w / 8, (float) h, 1.0f);
            for (int k = 1; k < 14; ++k)
            {
                const float y = horizon + (float) (h - horizon) * std::pow ((float) k / 13.0f, 2.0f);
                g.drawHorizontalLine ((int) y, 0, (float) w);
            }
            g.setGradientFill (ColourGradient (t.accent.withAlpha (0.25f), (float) w / 2, horizon, Colours::transparentBlack, (float) w / 2, horizon - 160, false));
            g.fillRect (0.0f, horizon - 160, (float) w, 160.0f);
            break;
        }
    }
}

void PainterLookAndFeel::paintPanel (Graphics& g, Rectangle<float> r) const
{
    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (0, 2), t.corner);
    g.setColour (t.panel);
    g.fillRoundedRectangle (r, t.corner);
    g.setColour (t.panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), t.corner, t.knobStyle == 1 ? 2.0f : 1.0f);
}

void PainterLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3);
    const float rad = jmin (b.getWidth(), b.getHeight()) / 2;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    const bool on = s.isEnabled();
    Path track, value;
    track.addCentredArc (c.x, c.y, rad, rad, 0, start, end, true);
    value.addCentredArc (c.x, c.y, rad, rad, 0, start, ang, true);

    switch (t.knobStyle)
    {
        case 0:   // laser ring: thin track, glowing arc, small dark cap
            g.setColour (t.track); g.strokePath (track, PathStrokeType (3.0f));
            g.setColour (t.accent.withAlpha (0.25f)); g.strokePath (value, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (on ? t.accent : t.textDim); g.strokePath (value, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (t.knobFace); g.fillEllipse (c.x - rad * 0.62f, c.y - rad * 0.62f, rad * 1.24f, rad * 1.24f);
            g.setColour (t.accent);
            g.drawLine (Line<float> (c.getPointOnCircumference (rad * 0.2f, ang), c.getPointOnCircumference (rad * 0.58f, ang)), 2.0f);
            break;
        case 1:   // smiley dome: thick black outline, yellow face, a smile that rotates
        {
            g.setColour (t.track); g.strokePath (track, PathStrokeType (4.0f));
            g.setColour (t.accent2); g.strokePath (value, PathStrokeType (4.0f));
            const float r2 = rad * 0.72f;
            g.setColour (t.knobFace); g.fillEllipse (c.x - r2, c.y - r2, r2 * 2, r2 * 2);
            g.setColour (t.knobRim); g.drawEllipse (c.x - r2, c.y - r2, r2 * 2, r2 * 2, 2.0f);
            Path smile; smile.addCentredArc (c.x, c.y, r2 * 0.55f, r2 * 0.55f, ang + MathConstants<float>::pi, -0.9f, 0.9f, true);
            g.strokePath (smile, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
            for (float side : { -0.45f, 0.45f })
            {
                const auto e = c.getPointOnCircumference (r2 * 0.4f, ang + side);
                g.fillEllipse (e.x - 1.6f, e.y - 1.6f, 3.2f, 3.2f);
            }
            break;
        }
        case 2:   // LED segment ring
        {
            const int segs = 15;
            for (int i = 0; i < segs; ++i)
            {
                const float a = start + (end - start) * ((float) i + 0.5f) / (float) segs;
                const bool lit = (float) i < pos * segs + 0.01f;
                g.setColour (lit && on ? t.accent : t.track);
                g.drawLine (Line<float> (c.getPointOnCircumference (rad * 0.78f, a), c.getPointOnCircumference (rad, a)), 3.0f);
            }
            g.setColour (t.knobFace); g.fillEllipse (c.x - rad * 0.6f, c.y - rad * 0.6f, rad * 1.2f, rad * 1.2f);
            g.setColour (t.knobRim); g.drawEllipse (c.x - rad * 0.6f, c.y - rad * 0.6f, rad * 1.2f, rad * 1.2f, 1.0f);
            g.setColour (t.text);
            g.drawLine (Line<float> (c.getPointOnCircumference (rad * 0.15f, ang), c.getPointOnCircumference (rad * 0.5f, ang)), 2.0f);
            break;
        }
        case 3:   // chrome cap with a neon value arc
        default:
        {
            g.setColour (t.track); g.strokePath (track, PathStrokeType (3.0f));
            g.setColour (on ? t.accent : t.textDim); g.strokePath (value, PathStrokeType (3.0f));
            const float r2 = rad * 0.74f;
            g.setGradientFill (ColourGradient (Colours::white, c.x, c.y - r2, t.knobRim, c.x, c.y + r2, false));
            g.fillEllipse (c.x - r2, c.y - r2, r2 * 2, r2 * 2);
            g.setGradientFill (ColourGradient (t.knobRim, c.x, c.y - r2 * 0.7f, Colours::white, c.x, c.y + r2 * 0.7f, false));
            g.fillEllipse (c.x - r2 * 0.7f, c.y - r2 * 0.7f, r2 * 1.4f, r2 * 1.4f);
            g.setColour (t.accent2);
            g.drawLine (Line<float> (c.getPointOnCircumference (r2 * 0.25f, ang), c.getPointOnCircumference (r2 * 0.68f, ang)), 2.2f);
            break;
        }
    }
}

void PainterLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s); return; }
    // the Build fader: a tall track that fills from the bottom
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto trackR = b.withSizeKeepingCentre (jmin (18.0f, b.getWidth()), b.getHeight());
    g.setColour (t.track); g.fillRoundedRectangle (trackR, t.corner * 0.5f);
    const auto fill = trackR.withTop (pos);
    g.setGradientFill (ColourGradient (t.accent2, 0, trackR.getBottom(), t.accent, 0, trackR.getY(), false));
    g.fillRoundedRectangle (fill, t.corner * 0.5f);
    g.setColour (t.text);
    g.fillRoundedRectangle (Rectangle<float> (trackR.getX() - 6, pos - 3, trackR.getWidth() + 12, 6), 2.0f);
}

void PainterLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const float d = jmin (14.0f, r.getHeight() - 4);
    const auto box = Rectangle<float> (r.getX() + 2, r.getCentreY() - d / 2, d, d);
    g.setColour (t.track); g.fillRoundedRectangle (box, t.knobStyle == 1 ? d / 2 : 3.0f);
    if (b.getToggleState())
    {
        g.setColour (t.accent); g.fillRoundedRectangle (box.reduced (3), t.knobStyle == 1 ? d / 2 : 2.0f);
    }
    g.setColour (highlighted ? t.accent : t.panelEdge); g.drawRoundedRectangle (box, t.knobStyle == 1 ? d / 2 : 3.0f, 1.0f);
    g.setColour (t.text);
    g.setFont (FontOptions (13.0f));
    g.drawText (b.getButtonText(), r.withLeft (box.getRight() + 5), Justification::centredLeft, true);
}

void PainterLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? t.accent : (down ? t.track.brighter (0.2f) : t.track));
    g.fillRoundedRectangle (r, t.corner * 0.6f);
    g.setColour (highlighted ? t.accent : t.panelEdge);
    g.drawRoundedRectangle (r, t.corner * 0.6f, 1.0f);
}

void PainterLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (t.track); g.fillRoundedRectangle (r, t.corner * 0.6f);
    g.setColour (box.hasKeyboardFocus (false) ? t.accent : t.panelEdge); g.drawRoundedRectangle (r, t.corner * 0.6f, 1.0f);
    Path arrow;
    const float ax = (float) w - 12, ay = (float) h / 2;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (t.accent); g.fillPath (arrow);
}

Font PainterLookAndFeel::getComboBoxFont (ComboBox&) { return FontOptions (13.0f); }
Font PainterLookAndFeel::getTextButtonFont (TextButton&, int h) { return FontOptions (jmin (13.0f, (float) h * 0.6f), Font::bold); }
Font PainterLookAndFeel::getPopupMenuFont() { return FontOptions (14.0f); }
Font PainterLookAndFeel::getLabelFont (Label& l) { return FontOptions ((float) jmin (13, jmax (9, l.getHeight() - 4))); }
} // namespace ccp
