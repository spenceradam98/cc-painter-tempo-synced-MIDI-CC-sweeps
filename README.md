# CC Painter

Tempo-synced MIDI CC movement for any synth, plugin or hardware: filter sweeps for rave builds,
resonance wobbles, pan drift, per-note filter envelopes for gear that has none. CC Painter makes
no sound of its own (apart from an optional preview synth); it moves other instruments' controls.

Part of Batch 4 (rave / electro). Pairs with outrigger, Bleep Cellar and Vac Lead.

## What it does
- **4 lanes**, each with its own CC number (0 to 127), MIDI channel, and length from 1/16 to 32 bars.
- **Three modes per lane:** Draw (paint a curve freehand or load Ramp, Triangle, Sine, Square,
  Exp Rise, Exp Fall, Wobble), Steps (1 to 32 step heights), Random (seeded steps that repeat
  exactly on every playthrough until you roll a new seed).
- **Per lane:** Depth, Phase, Smoothing (glide up to about a second), Min / Max range (set Min above
  Max to invert), Steps, and whether it follows Build.
- **Build macro:** one big fader that scales the depth of every lane marked Build. Ride it up for risers.
- **Retrigger on note:** Free (follows the song), Note loop, or Note one-shot (a per-note envelope
  that holds its last value).
- **MIDI learn:** press LEARN on a lane and move a knob on your controller or synth; the lane takes
  that CC number and channel.
- **Snapshots:** four slots holding the whole painter (lanes, shapes, Build). Click to recall;
  press STORE then a slot to save. Program change 1 to 4 on the input recalls them too.
- **Hardware rate:** at most one message per lane every 4 ms so 5-pin DIN never clogs.
- **Block input CC:** incoming CCs that a lane is already painting are dropped so they don't fight.
- **Run when stopped:** lanes keep moving at the host tempo (or the Tempo knob in the standalone).
- **Preview synth:** a small saw synth on the plugin's audio output that follows CC 74 cutoff,
  71 resonance, 10 pan, 7 volume, 11 expression and 1 vibrato, so you can hear the lanes without
  routing anything. On by default in the standalone app.
- 8 factory presets (Rave Riser 8, Hoover Wobble, Acid Steps, Pluck Envelope, Pirate Random,
  Dub Pan Drift, Electro Gate, Garage Skip), user presets (`.ccpaint`), 4 themes (Warehouse,
  Smiley, Pirate Tower, Chrome Electro), resizable 75% to 150%.

## Routing
- **Ableton Live:** put CC Painter on a MIDI track, then set the synth track's "MIDI From" to that
  track (post FX). For hardware, set CC Painter's track MIDI To your interface.
- **Logic Pro:** use the "CC Painter MIDI FX" AU in the synth's MIDI FX slot.
- **FL Studio / Bitwig / Reaper:** load the VST3 as an instrument and route its MIDI output to the target.
- **Standalone:** choose the MIDI output device (for example the port outrigger sends to an MC-303).

## Not to be confused with
Rave Phase (audio phaser / flanger sweeps) and Pump Room (audio duck curve). CC Painter only sends MIDI.

## Build
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```
JUCE 8.0.4 is fetched automatically (or pass `-DJUCE_DIR=/path/to/JUCE`). Formats: VST3 + AU +
AU MIDI FX + Standalone on macOS (universal, macOS 11+), VST3 + Standalone on Windows.
`-DCCPAINTER_BUILD_SNAPSHOT=ON` builds a tool that renders the themes to PNG and smoke-tests the plugin.
