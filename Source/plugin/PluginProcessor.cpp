#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Themes.h"

using namespace juce;

namespace ccp
{
namespace
{
const Identifier idState ("CCPainter"), idPainter ("CCPainterPreset"), idTheme ("theme"), idScale ("scale"),
                 idPreset ("preset"), idProgram ("program"), idSnapshots ("Snapshots"), idSlot ("slot");
const char* const kLaneDefaults[NumLanes] = { "74", "71", "10", "1" };
constexpr int kDefaultCC[NumLanes] = { 74, 71, 10, 1 };
const char* const kPresetExt = "*.ccpaint";

String shapeKey (int lane) { return "shape" + String (lane + 1); }
} // namespace

AudioProcessorValueTreeState::ParameterLayout CCPainterProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
    StringArray lengths;
    for (int i = 0; i < NumLengths; ++i) lengths.add (lengthName (i));

    for (int i = 0; i < NumLanes; ++i)
    {
        const String n = "Lane " + String (i + 1) + " ";
        auto id = [i] (const char* k) { return ParameterID { pid (i, k), 1 }; };
        l.add (std::make_unique<AudioParameterBool> (id ("on"), n + "On", i == 0));
        l.add (std::make_unique<AudioParameterInt> (id ("cc"), n + "CC", 0, 127, kDefaultCC[i]));
        l.add (std::make_unique<AudioParameterInt> (id ("chan"), n + "Channel", 1, 16, 1));
        l.add (std::make_unique<AudioParameterChoice> (id ("mode"), n + "Mode", StringArray { "Draw", "Steps", "Random" }, 0));
        l.add (std::make_unique<AudioParameterChoice> (id ("len"), n + "Length", lengths, 4));
        l.add (std::make_unique<AudioParameterFloat> (id ("phase"), n + "Phase", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (id ("smooth"), n + "Smoothing", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (id ("depth"), n + "Depth", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
        l.add (std::make_unique<AudioParameterInt> (id ("min"), n + "Min", 0, 127, 0));
        l.add (std::make_unique<AudioParameterInt> (id ("max"), n + "Max", 0, 127, 127));
        l.add (std::make_unique<AudioParameterChoice> (id ("retrig"), n + "Retrigger", StringArray { "Off", "Loop", "One-shot" }, 0));
        l.add (std::make_unique<AudioParameterInt> (id ("steps"), n + "Steps", 1, MaxSteps, 16));
        l.add (std::make_unique<AudioParameterBool> (id ("build"), n + "Follows Build", true));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "build", 1 }, "Build", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "freerun", 1 }, "Run When Stopped", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hwrate", 1 }, "Hardware Rate", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "blockin", 1 }, "Block Input CC", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "pcrecall", 1 }, "Program Change Recall", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "Tempo (no host)", NormalisableRange<float> (60.0f, 200.0f, 0.1f), 128.0f,
                                                  AudioParameterFloatAttributes().withLabel ("bpm")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "preview", 1 }, "Preview Synth", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "previewLevel", 1 }, "Preview Level", NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));
    ignoreUnused (kLaneDefaults);
    return l;
}

AudioProcessor::BusesProperties CCPainterProcessor::makeBuses()
{
#if JucePlugin_IsMidiEffect
    return BusesProperties();
#else
    return BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true);
#endif
}

CCPainterProcessor::CCPainterProcessor()
    : AudioProcessor (makeBuses()), apvts (*this, nullptr, "Params", createLayout())
{
    for (auto& a : learnedCC) a.store (-1);
    for (auto& a : learnedChannel) a.store (-1);
    midiIn.reserve (1024);
    midiOut.reserve (4096);
    applyPreset (initPreset());
    presetName = "Init";
    if (wrapperType == wrapperType_Standalone)
        setParam ("preview", 1.0f);   // standalone: audible out of the box
}

CCPainterProcessor::~CCPainterProcessor() { cancelPendingUpdate(); }

bool CCPainterProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

bool CCPainterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    ignoreUnused (layouts);
    return true;
#else
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::disabled() || out == AudioChannelSet::mono() || out == AudioChannelSet::stereo();
#endif
}

float CCPainterProcessor::param (const String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

void CCPainterProcessor::setParam (const String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

LaneSettings CCPainterProcessor::laneSettings (int i) const
{
    LaneSettings l;
    l.on = param (pid (i, "on")) > 0.5f;
    l.cc = learnedCC[(size_t) i].load() >= 0 ? learnedCC[(size_t) i].load() : (int) param (pid (i, "cc"));
    l.channel = learnedChannel[(size_t) i].load() >= 1 ? learnedChannel[(size_t) i].load() : (int) param (pid (i, "chan"));
    l.mode = (Mode) (int) param (pid (i, "mode"));
    l.length = (int) param (pid (i, "len"));
    l.phase = param (pid (i, "phase"));
    l.smooth = param (pid (i, "smooth"));
    l.depth = param (pid (i, "depth"));
    l.lo = (int) param (pid (i, "min"));
    l.hi = (int) param (pid (i, "max"));
    l.retrig = (Retrig) (int) param (pid (i, "retrig"));
    l.steps = (int) param (pid (i, "steps"));
    l.followBuild = param (pid (i, "build")) > 0.5f;
    return l;
}

GlobalSettings CCPainterProcessor::globalSettings() const
{
    GlobalSettings g;
    g.build = param ("build");
    g.runWhenStopped = param ("freerun") > 0.5f;
    g.hardwareRate = param ("hwrate") > 0.5f;
    g.blockInputCC = param ("blockin") > 0.5f;
    g.pcRecall = param ("pcrecall") > 0.5f;
    g.fallbackBpm = param ("tempo");
    return g;
}

void CCPainterProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    preview.prepare (sampleRate);
    engineShapeVersion = -1;
}

void CCPainterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;

    for (int i = 0; i < NumLanes; ++i) engine.setLane (i, laneSettings (i));
    engine.setGlobal (globalSettings());
    {
        const int v = shapeVersion.load();
        if (v != engineShapeVersion)
        {
            const SpinLock::ScopedTryLockType lock (shapeLock);
            if (lock.isLocked())
            {
                for (int i = 0; i < NumLanes; ++i) engine.setShape (i, shapes[(size_t) i]);
                engineShapeVersion = v;
            }
        }
    }

    Transport tp;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            tp.hasTempo = pos->getBpm().hasValue();
            tp.bpm = pos->getBpm().orFallback (120.0);
            tp.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            tp.ppq = pos->getPpqPosition().orFallback (0.0);
        }
    if (wrapperType == wrapperType_Standalone) { tp.hasTempo = false; tp.playing = false; }

    midiIn.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const auto* raw = m.getRawData();
        const int size = m.getRawDataSize();
        if (size < 1 || size > 3 || raw[0] < 0x80 || raw[0] >= 0xF0) continue;   // channel messages only; sysex etc. dropped
        MidiMsg e;
        e.offset = jlimit (0, n - 1, meta.samplePosition);
        e.status = raw[0];
        e.d1 = size > 1 ? raw[1] : 0;
        e.d2 = size > 2 ? raw[2] : 0;
        e.size = size;
        if (midiIn.size() < midiIn.capacity()) midiIn.push_back (e);
    }

    engine.process (n, tp, midiIn.data(), (int) midiIn.size(), midiOut);

    int lane, cc, ch;
    if (engine.takeLearned (lane, cc, ch))
    {
        learnedCC[(size_t) lane].store (cc);
        learnedChannel[(size_t) lane].store (ch);
        triggerAsyncUpdate();
    }
    const int recall = engine.takeRecall();
    if (recall >= 0) { pendingRecall.store (recall); triggerAsyncUpdate(); }

    midi.clear();
    const bool usePreview = param ("preview") > 0.5f && buffer.getNumChannels() > 0;
    float* left = usePreview ? buffer.getWritePointer (0) : nullptr;
    float* right = usePreview && buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const float level = param ("previewLevel");
    int rendered = 0, ccCount = 0;
    if (usePreview) preview.setDrone (true);
    for (const auto& e : midiOut)
    {
        const uint8 bytes[3] = { e.status, e.d1, e.d2 };
        midi.addEvent (bytes, e.size, e.offset);
        const int type = e.status & 0xF0;
        if (type == 0xB0) ++ccCount;
        if (! usePreview) continue;
        if (e.offset > rendered) { preview.render (left, right, rendered, e.offset - rendered, level); rendered = e.offset; }
        if (type == 0xB0) preview.controller (e.d1, e.d2);
        else if (type == 0x90 && e.d2 > 0) preview.noteOn (e.d1, e.d2);
        else if (type == 0x80 || type == 0x90) preview.noteOff (e.d1);
    }
    if (usePreview)
    {
        preview.setDrone (! preview.anyHeld());
        if (n > rendered) preview.render (left, right, rendered, n - rendered, level);
        if (right == nullptr) {}
    }
    else
        preview.allOff();
    if (ccCount > 0) outputActivity.fetch_add (ccCount);
}

void CCPainterProcessor::handleAsyncUpdate()
{
    for (int i = 0; i < NumLanes; ++i)
    {
        const int cc = learnedCC[(size_t) i].load(), ch = learnedChannel[(size_t) i].load();
        if (cc < 0) continue;
        setParam (pid (i, "cc"), (float) cc);
        if (ch >= 1) setParam (pid (i, "chan"), (float) ch);
        learnedCC[(size_t) i].store (-1);
        learnedChannel[(size_t) i].store (-1);
    }
    const int r = pendingRecall.exchange (-1);
    if (r >= 0) recallSnapshot (r);
}

AudioProcessorEditor* CCPainterProcessor::createEditor() { return new CCPainterEditor (*this); }

// ---- shapes ------------------------------------------------------------------------------------

LaneShape CCPainterProcessor::getShape (int lane) const
{
    const SpinLock::ScopedLockType lock (shapeLock);
    return shapes[(size_t) jlimit (0, NumLanes - 1, lane)];
}

void CCPainterProcessor::setShape (int lane, const LaneShape& s)
{
    {
        const SpinLock::ScopedLockType lock (shapeLock);
        shapes[(size_t) jlimit (0, NumLanes - 1, lane)] = s;
    }
    ++shapeVersion;
}

// ---- painter trees (presets and snapshots) -----------------------------------------------------

ValueTree CCPainterProcessor::painterTree (const String& name) const
{
    ValueTree t (idPainter);
    t.setProperty ("name", name, nullptr);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
        {
            const auto id = rp->getParameterID();
            if (id == "preview" || id == "previewLevel" || id == "tempo") continue;   // setup, not part of a painter
            t.setProperty (id, rp->convertFrom0to1 (rp->getValue()), nullptr);
        }
    for (int i = 0; i < NumLanes; ++i) t.setProperty (shapeKey (i), String (encodeShape (getShape (i))), nullptr);
    return t;
}

void CCPainterProcessor::applyPainterTree (const ValueTree& t)
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (t.hasProperty (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) t[rp->getParameterID()]));
    for (int i = 0; i < NumLanes; ++i)
    {
        LaneShape s = getShape (i);
        if (t.hasProperty (shapeKey (i)) && decodeShape (t[shapeKey (i)].toString().toStdString(), s)) setShape (i, s);
    }
}

void CCPainterProcessor::applyPreset (const Preset& p)
{
    for (int i = 0; i < NumLanes; ++i)
    {
        const auto& l = p.lanes[(size_t) i];
        setParam (pid (i, "on"), l.on ? 1.0f : 0.0f);
        setParam (pid (i, "cc"), (float) l.cc);
        setParam (pid (i, "chan"), (float) l.channel);
        setParam (pid (i, "mode"), (float) (int) l.mode);
        setParam (pid (i, "len"), (float) l.length);
        setParam (pid (i, "phase"), l.phase);
        setParam (pid (i, "smooth"), l.smooth);
        setParam (pid (i, "depth"), l.depth);
        setParam (pid (i, "min"), (float) l.lo);
        setParam (pid (i, "max"), (float) l.hi);
        setParam (pid (i, "retrig"), (float) (int) l.retrig);
        setParam (pid (i, "steps"), (float) l.steps);
        setParam (pid (i, "build"), l.followBuild ? 1.0f : 0.0f);
        setShape (i, p.shapes[(size_t) i]);
    }
    setParam ("build", p.build);
}

void CCPainterProcessor::storeSnapshot (int slot)
{
    if (! isPositiveAndBelow (slot, NumSnapshots)) return;
    snapshots[(size_t) slot].tree = painterTree ("snapshot");
    snapshots[(size_t) slot].used = true;
}

void CCPainterProcessor::recallSnapshot (int slot)
{
    if (! isPositiveAndBelow (slot, NumSnapshots) || ! snapshots[(size_t) slot].used) return;
    applyPainterTree (snapshots[(size_t) slot].tree);
    lastRecalled.store (slot);
}

// ---- presets -----------------------------------------------------------------------------------

int CCPainterProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const String CCPainterProcessor::getProgramName (int index)
{
    const auto& f = factoryPresets();
    return isPositiveAndBelow (index, (int) f.size()) ? String (f[(size_t) index].name) : String();
}

void CCPainterProcessor::loadFactoryPreset (int index)
{
    const auto& f = factoryPresets();
    if (! isPositiveAndBelow (index, (int) f.size())) return;
    applyPreset (f[(size_t) index]);
    currentProgram = index;
    presetName = f[(size_t) index].name;
}

File CCPainterProcessor::userPresetFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
#if JUCE_MAC
        .getChildFile ("Application Support")
#endif
        .getChildFile ("CC Painter").getChildFile ("Presets");
}

Array<File> CCPainterProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (File::findFiles, false, kPresetExt);
    files.sort();
    return files;
}

bool CCPainterProcessor::saveUserPreset (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto folder = userPresetFolder();
    if (! folder.createDirectory()) return false;
    auto xml = painterTree (clean).createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (clean + ".ccpaint"))) return false;
    presetName = clean; currentProgram = -1;
    return true;
}

bool CCPainterProcessor::loadUserPreset (const File& f)
{
    auto xml = parseXML (f);
    if (xml == nullptr || ! xml->hasTagName (idPainter.toString())) return false;
    applyPainterTree (ValueTree::fromXml (*xml));
    presetName = f.getFileNameWithoutExtension(); currentProgram = -1;
    return true;
}

void CCPainterProcessor::stepPreset (int delta)
{
    const int nf = getNumPrograms();
    const auto users = userPresets();
    const int total = nf + users.size();
    int cur = currentProgram;
    if (cur < 0) { cur = nf; for (int i = 0; i < users.size(); ++i) if (users[i].getFileNameWithoutExtension() == presetName) cur = nf + i; }
    const int next = ((cur + delta) % total + total) % total;
    if (next < nf) loadFactoryPreset (next);
    else loadUserPreset (users[next - nf]);
}

// ---- state -------------------------------------------------------------------------------------

void CCPainterProcessor::getStateInformation (MemoryBlock& destData)
{
    ValueTree root (idState);
    root.setProperty (idTheme, themeIndex, nullptr);
    root.setProperty (idScale, uiScale, nullptr);
    root.setProperty (idPreset, presetName, nullptr);
    root.setProperty (idProgram, currentProgram, nullptr);
    for (int i = 0; i < NumLanes; ++i) root.setProperty (shapeKey (i), String (encodeShape (getShape (i))), nullptr);
    root.addChild (apvts.copyState(), -1, nullptr);
    ValueTree snaps (idSnapshots);
    for (int s = 0; s < NumSnapshots; ++s)
        if (snapshots[(size_t) s].used)
        {
            auto c = snapshots[(size_t) s].tree.createCopy();
            c.setProperty (idSlot, s, nullptr);
            snaps.addChild (c, -1, nullptr);
        }
    root.addChild (snaps, -1, nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, destData);
}

void CCPainterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto root = ValueTree::fromXml (*xml);
    if (! root.hasType (idState)) return;
    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);
    for (int i = 0; i < NumLanes; ++i)
    {
        LaneShape s = getShape (i);
        if (decodeShape (root[shapeKey (i)].toString().toStdString(), s)) setShape (i, s);
    }
    for (auto& s : snapshots) s = {};
    auto snaps = root.getChildWithName (idSnapshots);
    for (const auto& c : snaps)
    {
        const int slot = (int) c[idSlot];
        if (isPositiveAndBelow (slot, NumSnapshots)) { snapshots[(size_t) slot].tree = c.createCopy(); snapshots[(size_t) slot].used = true; }
    }
    themeIndex = jlimit (0, (int) themes().size() - 1, (int) root.getProperty (idTheme, 0));
    uiScale = jlimit (0.75f, 1.5f, (float) root.getProperty (idScale, 1.0f));
    presetName = root.getProperty (idPreset, presetName).toString();
    currentProgram = (int) root.getProperty (idProgram, -1);
}
} // namespace ccp

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ccp::CCPainterProcessor(); }
