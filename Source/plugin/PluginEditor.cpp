#include "PluginEditor.h"

#include <map>

using namespace juce;

namespace ccp
{
namespace
{
String ccName (int cc)
{
    switch (cc)
    {
        case 1: return "Mod Wheel";   case 2: return "Breath";     case 5: return "Portamento";
        case 7: return "Volume";      case 10: return "Pan";       case 11: return "Expression";
        case 71: return "Resonance";  case 72: return "Release";   case 73: return "Attack";
        case 74: return "Cutoff";     case 75: return "Decay";     case 76: return "Vib Rate";
        case 77: return "Vib Depth";  case 91: return "Reverb";    case 93: return "Chorus";
        case 94: return "Detune";     default: return {};
    }
}

// Combo box for an int parameter whose item id is value + offset (CC 0..127 -> id 1..128, channel 1..16 -> id 1..16).
struct IntComboLink
{
    IntComboLink (RangedAudioParameter& p, ComboBox& b, int off)
        : box (b), offset (off),
          att (p, [this] (float v) { box.setSelectedId (roundToInt (v) + offset, dontSendNotification); }, nullptr)
    {
        box.onChange = [this] { if (box.getSelectedId() > 0) att.setValueAsCompleteGesture ((float) (box.getSelectedId() - offset)); };
        att.sendInitialUpdate();
    }
    ComboBox& box;
    int offset;
    ParameterAttachment att;
};
} // namespace

// ================================================================================================
// LaneView

LaneView::LaneView (CCPainterProcessor& p, PainterContent& o, int l) : proc (p), owner (o), lane (l)
{
    setTooltip ("Draw mode: drag to paint the curve. Steps: drag to set step heights. Random: click for a new seed. Right-click for shapes.");
}

void LaneView::paint (Graphics& g)
{
    const auto& t = owner.theme();
    const auto b = getLocalBounds().toFloat();
    const auto ls = proc.laneSettings (lane);
    const auto shape = dragging ? editing : proc.getShape (lane);
    const bool on = ls.on;

    g.setColour (t.laneBg);
    g.fillRoundedRectangle (b, t.corner * 0.6f);
    auto r = b.reduced (6, 6);

    // grid: quarter lines, plus step lines in step and random modes
    g.setColour (t.grid);
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / 4), r.getX(), r.getRight());
    const int steps = jlimit (1, MaxSteps, ls.steps);
    const int vlines = ls.mode == Mode::Draw ? 16 : steps;
    for (int i = 1; i < vlines; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / (float) vlines), r.getY(), r.getBottom());

    // output window: min/max of the range scaled by depth and Build
    const float depth = ls.depth * (ls.followBuild ? proc.param ("build") : 1.0f);
    auto yFor = [&] (float v) { return r.getBottom() - r.getHeight() * ((float) scaleToCC (v, depth, ls.lo, ls.hi) / 127.0f); };
    g.setColour (t.textDim.withAlpha (0.5f));
    const float yLo = r.getBottom() - r.getHeight() * (float) ls.lo / 127.0f, yHi = r.getBottom() - r.getHeight() * (float) ls.hi / 127.0f;
    g.drawDashedLine ({ r.getX(), yLo, r.getRight(), yLo }, std::array<float, 2> { 4.0f, 4.0f }.data(), 2, 1.0f);
    g.drawDashedLine ({ r.getX(), yHi, r.getRight(), yHi }, std::array<float, 2> { 4.0f, 4.0f }.data(), 2, 1.0f);

    const auto curveCol = on ? t.curve : t.textDim;
    if (ls.mode == Mode::Draw)
    {
        Path p;
        const int n = (int) r.getWidth();
        for (int x = 0; x <= n; ++x)
        {
            const float y = yFor (drawValue (shape, (double) x / n));
            if (x == 0) p.startNewSubPath (r.getX(), y); else p.lineTo (r.getX() + (float) x, y);
        }
        switch (t.curveStyle)
        {
            case 0:
                g.setColour (curveCol.withAlpha (0.25f)); g.strokePath (p, PathStrokeType (6.0f));
                g.setColour (curveCol); g.strokePath (p, PathStrokeType (2.0f));
                break;
            case 1:
            {
                Path f (p); f.lineTo (r.getRight(), r.getBottom()); f.lineTo (r.getX(), r.getBottom()); f.closeSubPath();
                g.setColour (on ? t.curveFill : t.track); g.fillPath (f);
                g.setColour (curveCol); g.strokePath (p, PathStrokeType (2.5f));
                break;
            }
            case 2:
                g.setColour (curveCol);
                for (int x = 0; x <= n; x += 6)
                {
                    const float y = yFor (drawValue (shape, (double) x / n));
                    g.fillRect (r.getX() + (float) x - 1.5f, y - 1.5f, 3.0f, 3.0f);
                }
                break;
            default:
                g.setColour (curveCol.withAlpha (0.18f)); g.strokePath (p, PathStrokeType (9.0f));
                g.setColour (t.playhead.withAlpha (0.5f)); g.strokePath (p, PathStrokeType (3.5f));
                g.setColour (curveCol); g.strokePath (p, PathStrokeType (1.5f));
                break;
        }
    }
    else
    {
        const float w = r.getWidth() / (float) steps;
        for (int i = 0; i < steps; ++i)
        {
            const float v = ls.mode == Mode::Steps ? shape.steps[(size_t) i] : randomValue (shape.seed, 0, i);
            const float y = yFor (v);
            auto bar = Rectangle<float> (r.getX() + (float) i * w + 1.5f, y, w - 3.0f, jmax (2.0f, r.getBottom() - y));
            if (t.curveStyle == 2)
            {
                g.setColour (curveCol);
                for (float yy = r.getBottom() - 4; yy >= y; yy -= 5) g.fillRect (bar.getX(), yy, bar.getWidth(), 3.0f);
            }
            else
            {
                g.setColour (ls.mode == Mode::Random ? curveCol.withAlpha (0.55f) : (t.curveStyle == 1 ? t.curveFill : curveCol.withAlpha (0.8f)));
                g.fillRect (bar);
                g.setColour (curveCol); g.fillRect (bar.withHeight (2.0f));
            }
        }
        if (ls.mode == Mode::Random)
        {
            g.setColour (t.text.withAlpha (0.8f));
            g.setFont (FontOptions (11.0f));
            g.drawText ("RANDOM  seed " + String (shape.seed) + "  (preview of cycle 1; click for a new seed)", r.reduced (4), Justification::topLeft);
        }
    }

    // playhead and the value being sent
    if (proc.getEngine().laneRunning (lane) && on)
    {
        const float x = r.getX() + r.getWidth() * proc.getEngine().lanePosition (lane);
        g.setColour (t.playhead.withAlpha (0.8f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const int v = proc.getEngine().laneValue (lane);
        if (v >= 0)
        {
            const float y = r.getBottom() - r.getHeight() * (float) v / 127.0f;
            g.setColour (t.playhead);
            g.fillEllipse (x - 4, y - 4, 8, 8);
        }
    }
    if (ls.retrig != Retrig::Off)
    {
        g.setColour (t.accent2);
        g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (ls.retrig == Retrig::Loop ? "NOTE LOOP" : "NOTE ONE-SHOT", r.reduced (4), Justification::topRight);
    }
}

void LaneView::paintAt (Point<float> pt, bool first)
{
    const auto r = getLocalBounds().toFloat().reduced (6, 6);
    const auto ls = proc.laneSettings (lane);
    auto valueAt = [&] (float y) { return jlimit (0.0f, 1.0f, (r.getBottom() - y) / r.getHeight()); };
    // undo the min/max/depth mapping so the curve lands under the pointer when possible
    auto toShape = [&] (float y)
    {
        const float target = valueAt (y) * 127.0f;
        const float depth = ls.depth * (ls.followBuild ? proc.param ("build") : 1.0f);
        const float span = (float) (ls.hi - ls.lo) * jlimit (0.0f, 1.0f, depth);
        return std::abs (span) < 1.0f ? valueAt (y) : jlimit (0.0f, 1.0f, (target - (float) ls.lo) / span);
    };

    if (ls.mode == Mode::Draw)
    {
        auto idxAt = [&] (float x) { return jlimit (0, DrawPoints - 1, roundToInt ((x - r.getX()) / r.getWidth() * (DrawPoints - 1))); };
        const auto from = first ? pt : lastPoint;
        const int i0 = idxAt (from.x), i1 = idxAt (pt.x);
        const float v0 = toShape (from.y), v1 = toShape (pt.y);
        const int lo = jmin (i0, i1), hi = jmax (i0, i1);
        for (int i = lo; i <= hi; ++i)
        {
            const float f = hi == lo ? 1.0f : (float) (i - i0) / (float) (i1 - i0);
            editing.draw[(size_t) i] = v0 + (v1 - v0) * jlimit (0.0f, 1.0f, f);
        }
    }
    else if (ls.mode == Mode::Steps)
    {
        const int steps = jlimit (1, MaxSteps, ls.steps);
        const int s = jlimit (0, steps - 1, (int) ((pt.x - r.getX()) / r.getWidth() * (float) steps));
        editing.steps[(size_t) s] = toShape (pt.y);
    }
    lastPoint = pt;
    proc.setShape (lane, editing);
    repaint();
}

void LaneView::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (auto* row = findParentComponentOfClass<LaneRow>()) row->showShapeMenu();
        return;
    }
    editing = proc.getShape (lane);
    const auto ls = proc.laneSettings (lane);
    if (ls.mode == Mode::Random)
    {
        editing.seed = (uint32_t) Random::getSystemRandom().nextInt (999999) + 1u;
        proc.setShape (lane, editing);
        repaint();
        return;
    }
    dragging = true;
    paintAt (e.position, true);
}

void LaneView::mouseDrag (const MouseEvent& e)
{
    if (dragging) paintAt (e.position, false);
}

void LaneView::mouseUp (const MouseEvent&) { dragging = false; }

bool LaneView::tick()
{
    const float pos = proc.getEngine().laneRunning (lane) ? proc.getEngine().lanePosition (lane) : -1.0f;
    const int value = proc.getEngine().laneValue (lane), version = proc.shapeVersion.load();
    if (std::abs (pos - shownPos) > 0.0005f || value != shownValue || version != shownVersion)
    {
        shownPos = pos; shownValue = value; shownVersion = version;
        return true;
    }
    return false;
}

// ================================================================================================
// LaneRow

namespace
{
std::map<const LaneRow*, std::vector<std::unique_ptr<IntComboLink>>> rowLinks;
}

LaneRow::LaneRow (CCPainterProcessor& p, PainterContent& o, int l) : proc (p), owner (o), lane (l), view (p, o, l)
{
    onButton.setButtonText ("LANE " + String (lane + 1));
    onButton.setTooltip ("Turn this lane on or off");
    addAndMakeVisible (onButton);
    onAtt = std::make_unique<ButtonAttachment> (proc.apvts, CCPainterProcessor::pid (lane, "on"), onButton);
    buildButton.setTooltip ("This lane's depth follows the Build fader");
    addAndMakeVisible (buildButton);
    buildAtt = std::make_unique<ButtonAttachment> (proc.apvts, CCPainterProcessor::pid (lane, "build"), buildButton);

    for (int c = 0; c < 128; ++c)
    {
        const auto n = ccName (c);
        ccBox.addItem ("CC " + String (c) + (n.isNotEmpty() ? "  " + n : String()), c + 1);
    }
    for (int c = 1; c <= 16; ++c) chanBox.addItem ("Ch " + String (c), c);
    ccBox.setTooltip ("The CC number this lane sends (the target control on your synth)");
    chanBox.setTooltip ("MIDI channel this lane sends on");
    addAndMakeVisible (ccBox);
    addAndMakeVisible (chanBox);
    auto& links = rowLinks[this];
    links.push_back (std::make_unique<IntComboLink> (*proc.apvts.getParameter (CCPainterProcessor::pid (lane, "cc")), ccBox, 1));
    links.push_back (std::make_unique<IntComboLink> (*proc.apvts.getParameter (CCPainterProcessor::pid (lane, "chan")), chanBox, 0));

    modeBox.addItemList ({ "Draw", "Steps", "Random" }, 1);
    for (int i = 0; i < NumLengths; ++i) lenBox.addItem (lengthName (i), i + 1);
    retrigBox.addItemList ({ "Free", "Note: loop", "Note: one-shot" }, 1);
    addBox (modeBox, "mode", modeAtt, "Draw a curve, set steps, or seeded random steps");
    addBox (lenBox, "len", lenAtt, "How long one cycle of this lane lasts (1/16 to 32 bars)");
    addBox (retrigBox, "retrig", retrigAtt, "Free: follows the song. Note: restarts on every note (one-shot = per-note envelope)");

    learnButton.setTooltip ("MIDI learn: move a control on your keyboard or synth and this lane takes its CC and channel");
    learnButton.setClickingTogglesState (false);
    learnButton.onClick = [this] { proc.armLearn (proc.armedLane() == lane ? -1 : lane); };
    addAndMakeVisible (learnButton);
    shapeButton.setTooltip ("Load a shape, new random seed, invert, reverse, copy and paste");
    shapeButton.onClick = [this] { showShapeMenu(); };
    addAndMakeVisible (shapeButton);

    addKnob ("DEPTH", "depth", "How much of the range this lane sweeps");
    addKnob ("PHASE", "phase", "Shifts the cycle start");
    addKnob ("SMOOTH", "smooth", "Glides between values (0 to about a second)");
    addKnob ("MIN", "min", "Lowest CC value (set above Max to invert)");
    addKnob ("MAX", "max", "Highest CC value");
    addKnob ("STEPS", "steps", "Number of steps in Steps and Random modes");

    valueLabel.setJustificationType (Justification::centred);
    valueLabel.setFont (FontOptions (20.0f, Font::bold));
    addAndMakeVisible (valueLabel);
    addAndMakeVisible (view);
}

LaneRow::Knob& LaneRow::addKnob (const String& label, const char* key, const String& tip)
{
    auto k = std::make_unique<Knob>();
    k->label = label;
    k->slider.setTooltip (tip);
    k->slider.setPopupDisplayEnabled (true, true, nullptr);
    addAndMakeVisible (k->slider);
    k->attach = std::make_unique<SliderAttachment> (proc.apvts, CCPainterProcessor::pid (lane, key), k->slider);
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void LaneRow::addBox (ComboBox& box, const char* key, std::unique_ptr<ComboAttachment>& att, const String& tip)
{
    box.setTooltip (tip);
    addAndMakeVisible (box);
    att = std::make_unique<ComboAttachment> (proc.apvts, CCPainterProcessor::pid (lane, key), box);
}

void LaneRow::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto left = r.removeFromLeft (196);
    auto row = [&] { auto x = left.removeFromTop (24); left.removeFromTop (6); return x; };
    auto r1 = row(); onButton.setBounds (r1.removeFromLeft (90)); r1.removeFromLeft (6); learnButton.setBounds (r1);
    auto r2 = row(); ccBox.setBounds (r2.removeFromLeft (128)); r2.removeFromLeft (6); chanBox.setBounds (r2);
    auto r3 = row(); modeBox.setBounds (r3.removeFromLeft (95)); r3.removeFromLeft (6); lenBox.setBounds (r3);
    auto r4 = row(); retrigBox.setBounds (r4.removeFromLeft (128)); r4.removeFromLeft (6); shapeButton.setBounds (r4);

    auto right = r.removeFromRight (360);
    r.removeFromRight (10); r.removeFromLeft (10);
    view.setBounds (r);

    auto side = right.removeFromRight (64);
    valueLabel.setBounds (side.removeFromTop (side.getHeight() - 30));
    buildButton.setBounds (side);
    const int kw = right.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto c = right.removeFromLeft (kw);
        c.removeFromBottom (18);
        k->slider.setBounds (c.withSizeKeepingCentre (jmin (c.getWidth(), c.getHeight()), jmin (c.getWidth(), c.getHeight())));
    }
}

void LaneRow::paint (Graphics& g)
{
    const auto& t = owner.theme();
    if (auto* lf = dynamic_cast<PainterLookAndFeel*> (&getLookAndFeel())) lf->paintPanel (g, getLocalBounds().toFloat().reduced (1));
    g.setColour (t.textDim);
    g.setFont (FontOptions (10.5f, Font::bold));
    for (auto& k : knobs)
        g.drawText (k->label, k->slider.getBounds().withY (k->slider.getBottom()).withHeight (16).expanded (8, 0), Justification::centred);
    g.drawText ("SENDING", valueLabel.getBounds().removeFromTop (16), Justification::centred);
}

void LaneRow::tick()
{
    const bool armed = proc.armedLane() == lane;
    if (learnButton.getToggleState() != armed) learnButton.setToggleState (armed, dontSendNotification);
    learnButton.setButtonText (armed ? "MOVE A KNOB" : "LEARN");
    const int v = proc.getEngine().laneRunning (lane) ? proc.getEngine().laneValue (lane) : -1;
    if (v != shownValue) { shownValue = v; valueLabel.setText (v >= 0 ? String (v) : "--", dontSendNotification); }
    valueLabel.setColour (Label::textColourId, owner.theme().accent);
    if (view.tick()) view.repaint();
}

void LaneRow::showShapeMenu()
{
    PopupMenu m, draws, stepsMenu;
    for (int k = 0; k < (int) ShapeKind::NumKinds; ++k) draws.addItem (100 + k, shapeName ((ShapeKind) k));
    for (int k = 0; k < (int) StepKind::NumKinds; ++k) stepsMenu.addItem (200 + k, stepKindName ((StepKind) k));
    m.addSubMenu ("Curve", draws);
    m.addSubMenu ("Steps", stepsMenu);
    m.addItem (1, "New random seed");
    m.addSeparator();
    m.addItem (2, "Invert");
    m.addItem (3, "Reverse");
    m.addSeparator();
    m.addItem (4, "Copy lane");
    m.addItem (5, "Paste lane", owner.hasClip);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&shapeButton), [this] (int id)
    {
        if (id == 0) return;
        auto s = proc.getShape (lane);
        if (id >= 100 && id < 200)
        {
            fillDraw (s, (ShapeKind) (id - 100));
            proc.setParam (CCPainterProcessor::pid (lane, "mode"), 0.0f);
        }
        else if (id >= 200)
        {
            fillSteps (s, (StepKind) (id - 200), (uint32_t) Random::getSystemRandom().nextInt (99999) + 1u);
            proc.setParam (CCPainterProcessor::pid (lane, "mode"), 1.0f);
        }
        else if (id == 1) s.seed = (uint32_t) Random::getSystemRandom().nextInt (999999) + 1u;
        else if (id == 2) { for (auto& v : s.draw) v = 1.0f - v; for (auto& v : s.steps) v = 1.0f - v; }
        else if (id == 3)
        {
            std::reverse (s.draw.begin(), s.draw.end());
            const int n = jlimit (1, MaxSteps, (int) proc.param (CCPainterProcessor::pid (lane, "steps")));
            std::reverse (s.steps.begin(), s.steps.begin() + n);
        }
        else if (id == 4)
        {
            owner.clipShape = s;
            owner.clipParams = ValueTree ("lane");
            for (auto* key : { "mode", "len", "phase", "smooth", "depth", "min", "max", "retrig", "steps", "build" })
                owner.clipParams.setProperty (key, proc.param (CCPainterProcessor::pid (lane, key)), nullptr);
            owner.hasClip = true;
            return;
        }
        else if (id == 5 && owner.hasClip)
        {
            s = owner.clipShape;
            for (int i = 0; i < owner.clipParams.getNumProperties(); ++i)
            {
                const auto key = owner.clipParams.getPropertyName (i);
                proc.setParam (CCPainterProcessor::pid (lane, key.toString().toRawUTF8()), (float) owner.clipParams[key]);
            }
        }
        proc.setShape (lane, s);
        view.repaint();
    });
}

// ================================================================================================
// PainterContent

PainterContent::PainterContent (CCPainterProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    for (int i = 0; i < NumLanes; ++i)
    {
        rows.push_back (std::make_unique<LaneRow> (proc, *this, i));
        addAndMakeVisible (*rows.back());
    }

    buildFader.setTooltip ("Build: scales the depth of every lane marked Build. Ride it up for risers.");
    buildFader.setPopupDisplayEnabled (true, true, nullptr);
    addAndMakeVisible (buildFader);
    buildAtt = std::make_unique<SliderAttachment> (proc.apvts, "build", buildFader);
    buildValue.setJustificationType (Justification::centred);
    buildValue.setFont (FontOptions (18.0f, Font::bold));
    addAndMakeVisible (buildValue);

    auto toggle = [this] (ToggleButton& b, const char* id, std::unique_ptr<ButtonAttachment>& a, const String& tip)
    {
        b.setTooltip (tip);
        addAndMakeVisible (b);
        a = std::make_unique<ButtonAttachment> (proc.apvts, id, b);
    };
    toggle (freerunToggle, "freerun", freerunAtt, "Keep the lanes moving when the host is stopped (uses the host tempo, or Tempo below)");
    toggle (hwToggle, "hwrate", hwAtt, "Hardware rate: at most one message per lane every 4 ms so 5-pin MIDI never clogs");
    toggle (blockToggle, "blockin", blockAtt, "Drop incoming CCs that a lane is already painting, so they don't fight");
    toggle (pcToggle, "pcrecall", pcAtt, "Program change 1 to 4 on the input recalls snapshots 1 to 4");
    toggle (previewToggle, "preview", previewAtt, "Built-in saw synth that follows CC 74 cutoff, 71 resonance, 10 pan, 7 volume");

    tempoKnob.setTooltip ("Tempo used when there is no host tempo (standalone app)");
    tempoKnob.setTextBoxStyle (Slider::TextBoxRight, false, 64, 20);
    tempoKnob.setNumDecimalPlacesToDisplay (1);
    addAndMakeVisible (tempoKnob);
    tempoAtt = std::make_unique<SliderAttachment> (proc.apvts, "tempo", tempoKnob);
    previewLevel.setTooltip ("Preview synth level");
    addAndMakeVisible (previewLevel);
    previewLevelAtt = std::make_unique<SliderAttachment> (proc.apvts, "previewLevel", previewLevel);

    for (int s = 0; s < NumSnapshots; ++s)
    {
        auto& b = snapButtons[(size_t) s];
        b.setButtonText (String (s + 1));
        b.setTooltip ("Snapshot " + String (s + 1) + ": click to recall, or press STORE then click to save the whole painter here");
        b.onClick = [this, s]
        {
            if (storeButton.getToggleState()) { proc.storeSnapshot (s); storeButton.setToggleState (false, dontSendNotification); }
            else proc.recallSnapshot (s);
            refreshNow();
        };
        addAndMakeVisible (b);
    }
    storeButton.setClickingTogglesState (true);
    storeButton.setTooltip ("Arm, then click a snapshot slot to store the current painter there");
    addAndMakeVisible (storeButton);

    themeBox.setTooltip ("Theme");
    for (int i = 0; i < (int) themes().size(); ++i) themeBox.addItem (themes()[(size_t) i].name, i + 1);
    themeBox.onChange = [this] { applyTheme (themeBox.getSelectedId() - 1); };
    addAndMakeVisible (themeBox);
    sizeBox.setTooltip ("Window size");
    sizeBox.addItemList ({ "75%", "100%", "125%", "150%" }, 1);
    sizeBox.onChange = [this]
    {
        const float s = 0.75f + 0.25f * (float) (sizeBox.getSelectedId() - 1);
        if (onScaleChange) onScaleChange (s);
    };
    addAndMakeVisible (sizeBox);
    sizeBox.setSelectedId (jlimit (1, 4, roundToInt ((proc.uiScale - 0.75f) / 0.25f) + 1), dontSendNotification);

    presetButton.setTooltip ("Presets");
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { proc.stepPreset (-1); refreshNow(); };
    nextButton.onClick = [this] { proc.stepPreset (1); refreshNow(); };
    saveButton.onClick = [this] { savePresetDialog(); };
    for (auto* b : { &presetButton, &prevButton, &nextButton, &saveButton }) addAndMakeVisible (b);

    themeBox.setSelectedId (proc.themeIndex + 1, dontSendNotification);
    applyTheme (proc.themeIndex);
    setSize (W, H);
    startTimerHz (30);
}

PainterContent::~PainterContent()
{
    stopTimer();
    for (auto& r : rows) rowLinks.erase (r.get());
    setLookAndFeel (nullptr);
}

void PainterContent::applyTheme (int index)
{
    index = jlimit (0, (int) themes().size() - 1, index);
    proc.themeIndex = index;
    lnf.setTheme (themes()[(size_t) index]);
    background = Image (Image::ARGB, W, H, true);
    Graphics g (background);
    lnf.paintBackdrop (g, W, H);
    sendLookAndFeelChange();
    repaint();
}

void PainterContent::paint (Graphics& g)
{
    const auto& t = theme();
    g.drawImageAt (background, 0, 0);

    // title
    g.setColour (t.accent);
    g.setFont (FontOptions (30.0f, Font::bold));
    g.drawText ("CC PAINTER", 18, 12, 260, 36, Justification::centredLeft);
    g.setColour (t.textDim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("tempo-synced CC sweeps", 210, 22, 200, 20, Justification::centredLeft);

    // activity LED
    const auto led = Rectangle<float> ((float) W - 34, 24, 12, 12);
    g.setColour (ledFrames > 0 ? t.accent : t.track);
    g.fillEllipse (led);
    g.setColour (t.textDim);
    g.setFont (FontOptions (10.0f));
    g.drawText ("OUT", (int) led.getX() - 30, 24, 28, 12, Justification::centredRight);

    // build panel
    auto bp = Rectangle<float> ((float) W - 124, 66, 112, 4 * 140 - 8);
    lnf.paintPanel (g, bp);
    g.setColour (t.text);
    g.setFont (FontOptions (16.0f, Font::bold));
    g.drawText ("BUILD", bp.removeFromTop (30).toNearestInt(), Justification::centred);

    // bottom bar
    const auto bottom = Rectangle<float> (12, (float) H - 86, (float) W - 24, 74);
    lnf.paintPanel (g, bottom);
    g.setColour (t.textDim);
    g.setFont (FontOptions (10.5f, Font::bold));
    g.drawText ("SNAPSHOTS", 26, H - 82, 200, 14, Justification::centredLeft);
    g.drawText ("TEMPO (NO HOST)", 676, H - 82, 140, 14, Justification::centredLeft);
    g.drawText ("PREVIEW", 880, H - 82, 140, 14, Justification::centredLeft);
}

void PainterContent::resized()
{
    auto top = Rectangle<int> (420, 14, W - 480, 32);
    sizeBox.setBounds (top.removeFromRight (80)); top.removeFromRight (8);
    themeBox.setBounds (top.removeFromRight (140)); top.removeFromRight (16);
    saveButton.setBounds (top.removeFromRight (56)); top.removeFromRight (4);
    nextButton.setBounds (top.removeFromRight (30)); top.removeFromRight (4);
    presetButton.setBounds (top.removeFromRight (190)); top.removeFromRight (4);
    prevButton.setBounds (top.removeFromRight (30));

    for (int i = 0; i < NumLanes; ++i)
        rows[(size_t) i]->setBounds (12, 66 + i * 140, W - 148, 132);

    auto bp = Rectangle<int> (W - 124, 66, 112, 4 * 140 - 8);
    bp.removeFromTop (30);
    buildValue.setBounds (bp.removeFromBottom (34));
    buildFader.setBounds (bp.reduced (30, 8));

    auto bottom = Rectangle<int> (24, H - 66, W - 48, 50);
    auto snaps = bottom.removeFromLeft (300);
    for (auto& b : snapButtons) { b.setBounds (snaps.removeFromLeft (48).withSizeKeepingCentre (42, 34)); snaps.removeFromLeft (4); }
    storeButton.setBounds (snaps.removeFromLeft (80).withSizeKeepingCentre (72, 34));
    bottom.removeFromLeft (10);
    auto toggles = bottom.removeFromLeft (330);
    auto tr1 = toggles.removeFromTop (25), tr2 = toggles;
    freerunToggle.setBounds (tr1.removeFromLeft (150)); hwToggle.setBounds (tr1);
    blockToggle.setBounds (tr2.removeFromLeft (150)); pcToggle.setBounds (tr2);
    bottom.removeFromLeft (10);
    tempoKnob.setBounds (bottom.removeFromLeft (190).withTrimmedTop (10));
    previewToggle.setBounds (bottom.removeFromLeft (120).withTrimmedTop (14).withHeight (28));
    previewLevel.setBounds (bottom.removeFromLeft (46).withTrimmedTop (6));
}

void PainterContent::timerCallback()
{
    for (auto& r : rows) r->tick();

    const int act = proc.outputActivity.load();
    if (act != shownActivity) { shownActivity = act; if (ledFrames == 0) repaint ((int) W - 40, 20, 30, 20); ledFrames = 4; }
    else if (ledFrames > 0 && --ledFrames == 0) repaint ((int) W - 40, 20, 30, 20);

    buildValue.setText (String (roundToInt (proc.param ("build") * 100.0f)) + "%", dontSendNotification);
    buildValue.setColour (Label::textColourId, theme().accent);

    const int recalled = proc.lastRecalled.load();
    for (int s = 0; s < NumSnapshots; ++s)
    {
        auto& b = snapButtons[(size_t) s];
        b.setToggleState (s == recalled, dontSendNotification);
        b.setAlpha (proc.hasSnapshot (s) ? 1.0f : 0.5f);
    }
    if (recalled != shownRecall) { shownRecall = recalled; for (auto& r : rows) r->repaint(); }

    if (proc.getPresetName() != shownPreset)
    {
        shownPreset = proc.getPresetName();
        presetButton.setButtonText (shownPreset);
        for (auto& r : rows) r->repaint();
    }
}

void PainterContent::showPresetMenu()
{
    PopupMenu m, user;
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i) m.addItem (1 + i, f[(size_t) i].name, true, proc.getPresetName() == f[(size_t) i].name);
    const auto files = proc.userPresets();
    for (int i = 0; i < files.size(); ++i) user.addItem (1000 + i, files[i].getFileNameWithoutExtension());
    m.addSeparator();
    m.addSubMenu ("User", user, files.size() > 0);
    m.addItem (999, "Open preset folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetButton), [this, files] (int id)
    {
        if (id >= 1 && id < 999) proc.loadFactoryPreset (id - 1);
        else if (id == 999) { CCPainterProcessor::userPresetFolder().createDirectory(); CCPainterProcessor::userPresetFolder().startAsProcess(); }
        else if (id >= 1000 && id - 1000 < files.size()) proc.loadUserPreset (files[id - 1000]);
        refreshNow();
        for (auto& r : rows) r->repaint();
    });
}

void PainterContent::savePresetDialog()
{
    saveWindow = std::make_unique<AlertWindow> ("Save preset", "Name for this painter:", MessageBoxIconType::NoIcon, this);
    saveWindow->setLookAndFeel (&lnf);
    saveWindow->addTextEditor ("name", proc.getPresetName());
    saveWindow->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    saveWindow->enterModalState (true, ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveWindow != nullptr) proc.saveUserPreset (saveWindow->getTextEditorContents ("name"));
        saveWindow.reset();
        refreshNow();
    }));
}

// ================================================================================================
// Editor

CCPainterEditor::CCPainterEditor (CCPainterProcessor& p) : AudioProcessorEditor (p), proc (p), content (p)
{
    addAndMakeVisible (content);
    content.onScaleChange = [this] (float s) { setScale (s); };
    setResizable (true, true);
    const float ratio = (float) PainterContent::W / (float) PainterContent::H;
    getConstrainer()->setFixedAspectRatio (ratio);
    setResizeLimits ((int) (PainterContent::W * 0.6f), (int) (PainterContent::H * 0.6f), (int) (PainterContent::W * 2.0f), (int) (PainterContent::H * 2.0f));
    setScale (proc.uiScale);
}

void CCPainterEditor::setScale (float s)
{
    proc.uiScale = jlimit (0.6f, 2.0f, s);
    setSize (roundToInt (PainterContent::W * proc.uiScale), roundToInt (PainterContent::H * proc.uiScale));
}

void CCPainterEditor::resized()
{
    const float s = (float) getWidth() / (float) PainterContent::W;
    proc.uiScale = s;
    content.setTransform (AffineTransform::scale (s));
    content.setBounds (0, 0, PainterContent::W, PainterContent::H);
}
} // namespace ccp
