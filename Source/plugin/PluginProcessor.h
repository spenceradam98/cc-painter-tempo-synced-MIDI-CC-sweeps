#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"
#include "PreviewSynth.h"

namespace ccp
{
// CC Painter: four tempo-synced CC lanes. The engine is plain C++; this wrapper maps lane
// settings to an APVTS, keeps the drawn shapes, step values and seeds (not automatable) in
// a locked copy the audio thread picks up, and stores four snapshots, presets and UI state.
class CCPainterProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    CCPainterProcessor();
    ~CCPainterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CC Painter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- parameters
    static juce::String pid (int lane, const char* key) { return "l" + juce::String (lane + 1) + "_" + key; }
    float param (const juce::String& id) const;
    void setParam (const juce::String& id, float plainValue);
    LaneSettings laneSettings (int lane) const;
    GlobalSettings globalSettings() const;

    // ---- shapes (message thread)
    LaneShape getShape (int lane) const;
    void setShape (int lane, const LaneShape&);
    std::atomic<int> shapeVersion { 0 };

    // ---- snapshots: whole painter state (lane params + shapes + Build)
    struct Snapshot { bool used = false; juce::ValueTree tree; };
    void storeSnapshot (int slot);
    void recallSnapshot (int slot);
    bool hasSnapshot (int slot) const { return snapshots[(size_t) slot].used; }
    std::atomic<int> lastRecalled { -1 };

    // ---- presets
    void loadFactoryPreset (int index);
    void applyPreset (const Preset&);
    bool loadUserPreset (const juce::File&);
    bool saveUserPreset (const juce::String& name);
    juce::Array<juce::File> userPresets() const;
    static juce::File userPresetFolder();
    juce::String getPresetName() const { return presetName; }
    void stepPreset (int delta);

    // ---- learn and UI feedback
    void armLearn (int lane) { engine.armLearn (lane); }
    int armedLane() const { return engine.armedLane(); }
    const Engine& getEngine() const { return engine; }
    std::atomic<int> outputActivity { 0 };

    int themeIndex = 0;
    float uiScale = 1.0f;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static BusesProperties makeBuses();
    void handleAsyncUpdate() override;
    juce::ValueTree painterTree (const juce::String& name) const;   // params + shapes
    void applyPainterTree (const juce::ValueTree&);

    Engine engine;
    PreviewSynth preview;

    mutable juce::SpinLock shapeLock;
    std::array<LaneShape, NumLanes> shapes {};
    int engineShapeVersion = -1;

    std::array<Snapshot, NumSnapshots> snapshots {};
    std::array<std::atomic<int>, NumLanes> learnedCC {}, learnedChannel {};
    std::atomic<int> pendingRecall { -1 };

    std::vector<MidiMsg> midiIn, midiOut;
    int currentProgram = 0;
    juce::String presetName { "Init" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CCPainterProcessor)
};
} // namespace ccp
