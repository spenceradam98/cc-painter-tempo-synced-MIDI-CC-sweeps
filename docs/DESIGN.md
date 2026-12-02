# CC Painter design notes

## Layout
- `Source/engine/` (no JUCE): `Engine` turns musical time into CC messages; `Presets` holds the factory painters.
- `Source/plugin/`: `CCPainterProcessor` (parameters, shapes, snapshots, presets, state),
  `PluginEditor` (lane rows with canvases, Build fader, snapshot bar), `Themes`, `PreviewSynth`.
- `tests/EngineTests.cpp`: engine tests run in CI. `tools/Snapshot.cpp`: theme screenshots and plugin smoke test.

## Timing
- Lanes are evaluated every 32 samples (0.7 ms at 48 kHz) and at every note-on, so steps land on
  the beat to the sample and output doesn't depend on the host block size (tested at 512 and 33).
- Clock per lane: host song position while playing; a free-running clock at the host or fallback
  tempo while stopped (if Run when stopped is on); or time since the last note-on for retrigger lanes.
- Random values are a hash of (seed, cycle number, step), so a random lane is identical every time
  the song plays through the same spot, regardless of block size.

## Output
- 7-bit CC, sent only when the value changes. Hardware rate enforces 4 ms per lane (about 3 lanes
  moving flat out still fits 5-pin MIDI bandwidth); a lane retargeted to a new CC or channel
  always sends immediately.
- Output range: `lo + (hi - lo) * value * depth * (Build if the lane follows it)`.
- Incoming MIDI passes through, minus CCs on a painted (channel, CC) pair (optional), learn messages
  and program changes 1 to 4 when snapshot recall is on. Output is sorted by sample offset.

## Thread safety
- Lane settings are APVTS parameters read each block. Shapes (128 draw points, 32 steps, seed) live
  in the processor behind a spin lock with a version counter; the audio thread takes them with a try-lock.
- MIDI learn and program-change recall are detected on the audio thread and applied to parameters
  on the message thread (AsyncUpdater); the learned CC overrides the parameter until then.

## Plugin codes
Manufacturer `Ccpt`, plugin `Ccp1` (instrument with MIDI out), `Ccmf` (AU MIDI FX).
