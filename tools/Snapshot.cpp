// Renders the editor to PNGs (one per theme) for the docs, smoke-tests the processor
// (presets, CC output from the host transport, preview synth, snapshots, state round trip with
// shapes, user presets), and, if paths to built VST3 bundles are given, loads each like a host.
#include "../Source/plugin/PluginEditor.h"
#include "Presets.h"

namespace
{
struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 140.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing);
        return p;
    }
};
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    int failures = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++failures; };

    ccp::CCPainterProcessor proc;
    FakeHead head;
    proc.setPlayHead (&head);
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.loadFactoryPreset (1);   // Rave Riser 8
    check (proc.getPresetName() == "Rave Riser 8", "factory preset loads");
    proc.setParam ("preview", 1.0f);

    // run two bars with the host playing: CCs come out on the MIDI buffer, the preview sounds
    juce::AudioBuffer<float> buf (2, 512);
    int ccs = 0, lastCutoff = -1;
    double peak = 0;
    for (int b = 0; b < 400; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 10) midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        proc.processBlock (buf, midi);
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (msg.isController()) { ++ccs; if (msg.getControllerNumber() == 74) lastCutoff = msg.getControllerValue(); }
        }
        peak = juce::jmax (peak, (double) buf.getMagnitude (0, 512));
        head.ppq += 512.0 / 48000.0 * head.bpm / 60.0;
    }
    check (ccs > 100, "paints CCs from the host transport (" + juce::String (ccs) + ")");
    check (lastCutoff > 20, "cutoff lane moving (" + juce::String (lastCutoff) + ")");
    check (peak > 0.01, "preview synth sounds (peak " + juce::String (peak, 3) + ")");

    // snapshots: store, change, recall
    proc.storeSnapshot (0);
    proc.setParam ("l1_cc", 20.0f);
    proc.recallSnapshot (0);
    check ((int) proc.param ("l1_cc") == 74, "snapshot recall restores the lane");

    // program change on the input recalls a snapshot (applied on the message thread)
    proc.setParam ("l1_cc", 33.0f);
    {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::programChange (1, 0), 0);
        proc.processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    }
    check ((int) proc.param ("l1_cc") == 74, "program change 1 recalls snapshot 1");

    for (int t = 0; t < (int) ccp::themes().size(); ++t)
    {
        proc.themeIndex = t;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (auto* e = dynamic_cast<ccp::CCPainterEditor*> (ed.get())) { e->setScale (1.0f); e->getContent().refreshNow(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
        auto name = ccp::themes()[(size_t) t].name.toLowerCase().replaceCharacter (' ', '-');
        juce::FileOutputStream os (outDir.getChildFile ("theme-" + name + ".png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    // state round trip keeps parameters, shapes, snapshots and UI settings
    {
        auto s = proc.getShape (2);
        ccp::fillDraw (s, ccp::ShapeKind::Wobble); s.seed = 4242;
        proc.setShape (2, s);
        proc.themeIndex = 2; proc.uiScale = 1.25f;
        proc.setParam ("l3_depth", 0.37f);
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        ccp::CCPainterProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        check (p2.getShape (2).seed == 4242 && std::abs (p2.getShape (2).draw[40] - s.draw[40]) < 0.002f, "shapes restored");
        check (p2.hasSnapshot (0) && ! p2.hasSnapshot (1), "snapshots restored");
        check (p2.themeIndex == 2 && std::abs (p2.uiScale - 1.25f) < 1e-6f, "theme and scale restored");
        check (std::abs (p2.param ("l3_depth") - 0.37f) < 1e-3f, "parameters restored");
    }
    // user preset save / load
    {
        const auto name = juce::String ("zz-snapshot-test-") + juce::String (juce::Time::currentTimeMillis());
        proc.setParam ("l4_cc", 93.0f);
        check (proc.saveUserPreset (name), "user preset saves");
        proc.loadFactoryPreset (0);
        const auto f = ccp::CCPainterProcessor::userPresetFolder().getChildFile (name + ".ccpaint");
        check (proc.loadUserPreset (f) && (int) proc.param ("l4_cc") == 93, "user preset loads");
        f.deleteFile();
    }
    proc.setPlayHead (nullptr);

    juce::VST3PluginFormat vst3;
    for (int i = 2; i < argc; ++i)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        vst3.findAllTypesForFile (found, argv[i]);
        check (found.size() == 1, "found plugin in " + juce::String (argv[i]));
        if (found.isEmpty()) continue;
        juce::String err;
        auto inst = vst3.createInstanceFromDescription (*found[0], 48000.0, 512, err);
        check (inst != nullptr, "instantiated " + found[0]->name + " " + err);
        if (inst == nullptr) continue;
        std::printf ("      %s: instrument=%d outputs=%d midiIn=%d midiOut=%d programs=%d params=%d\n", found[0]->name.toRawUTF8(),
                     (int) found[0]->isInstrument, inst->getTotalNumOutputChannels(), (int) inst->acceptsMidi(), (int) inst->producesMidi(),
                     inst->getNumPrograms(), (int) inst->getParameters().size());
        check (inst->producesMidi(), "reports MIDI output");
        inst->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (juce::jmax (2, inst->getTotalNumOutputChannels()), 512);
        juce::MidiBuffer m;
        for (int k = 0; k < 20; ++k) { b.clear(); m.clear(); inst->processBlock (b, m); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
        check (ed != nullptr, "editor opens");
        ed.reset();
        inst->releaseResources();
    }
    return failures == 0 ? 0 : 1;
}
