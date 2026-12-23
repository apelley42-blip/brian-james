# Topo Standalone: spec for a drone and ambient instrument on the M-VAVE FM-1

## 1. Goal

Build a standalone firmware for the M-VAVE FM-1 that is a drone and ambient instrument. It is not a sequencer. It starts from the Topo proof of concept (a fork of Felucca), removes what the instrument doesn't need, and uses the freed space for a plate reverb and a tape loop, the sound of Charles Vestal's AMB-1.

The instrument is fully playable from the keys with no pattern editing. It keeps Felucca's MIDI input and its project save and load.

## 2. Hardware and build

- Target: M-VAVE FM-1 only. Do not add other devices.
- Toolchain: JieLi toolchain (`tools/get_toolchain.sh`) and AC79 SDK. Build with `build.py` as the Topo repo does now.
- Address check: `tools/build.py` forbids literal hardware-like addresses in `firmware/src` (for example `0x2000000`). Write `(1u << 25)` instead.
- Compile flags for host tests: `-O1` (not `-O0`, which produces assembler errors in csync), `-Wall -Wno-unused-function`, plus the include paths `-Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 -Ifirmware/src -Ibuild/gen`.

### 2.1 Testable interfaces

Before porting any effect or changing the garden, isolate the logic that the host tests need, so it runs without the UI, the audio interrupt or the hardware:

- **Clock:** the garden and the hold timer take the time as an argument (milliseconds), not from `fm1_ms` directly. The firmware passes `fm1_ms`; the tests pass fake times.
- **Scheduler:** the garden's loop scheduler is a plain module with `start`, `stop` and `tick(now)`. It knows nothing about the UI or the keys.
- **Probability and ratchet:** `probability_for(base, epoch)` and `ratchet_hits(step)` are pure functions.
- **Detune:** the cents-to-offset conversion is a pure function.
- **Pool allocator:** effects request their buffers from one allocator that reports used and free bytes, so the tests can check the 8 KB rule.

## 3. Memory budget (measured on the current Topo build)

| Resource | Used | Total | Notes |
|---|---|---|---|
| Program flash | ~525 KB | 568 KB | about 55 KB free on Topo |
| RAM | ~62.5 KB | 72 KB | about 11 KB free on Topo |
| Sample/delay pool | ~319 KB | 360 KB | 8 KB must always stay free |

The main consumers in Felucca that the standalone can drop: the sample engine and its ADPCM packs (about 126 KB, in flash), the step sequencer and its patterns, the drum engine, the 128 KB delay (in the pool), and most of the menu and editor code that only serves those.

**The reverb and tape loop do not fit as estimated.** AMB-1's plate reverb (about 139 KB) and tape loop (about 124 KB) add up to about 263 KB. Freeing the 128 KB delay gives the pool only part of that, so the port must shrink something. In order of preference:

1. Shorten the tape loop (for example to two thirds of AMB-1's length), or run it at half the sample rate.
2. Reuse scratch buffers between the plate and the tape loop, where their use doesn't overlap.
3. Cut the plate's delay lines to the shortest that still sound like a plate.

**Step 0 is a measurement, not a port.** Before porting either effect, report the real sizes in the Topo build and the pool that is free after removing the delay, and get the decision on which shrink to use. Target: at least 8 KB of pool free at the end.

## 4. What stays (keep from Topo)

- **TOPO engine** (`firmware/src/eng_topo.c`): eleven timbre modes, tape wow and flutter, drift LFO, breathing, presets, CHOIR with its vowel table, the SUB and SAWS modes.
- **Keys and KEY HOLD**: the keys' notes stay on when the hold is latched. OCT- alone ends the hold and the octave stays. Turning the hold off releases held notes.
- **CHORD DRIFT**: a held chord changes with voice leading (bass to root, the other voices to the nearest tone without doubling). OFF, 30 s, 1 min, 2 min, 5 min.
- **Garden gate** (`firmware/src/topo_garden.c`): the instrument's generative layer. Specified in section 6.
- **REV FREEZE** on the FX layer, across the reverb types that remain.
- **MIDI IN** and the project save and load, with the same file format for the parts that remain.
- **Install path**: the firmware artifact and `tools/fm1_install.py`.
- **Internal scheduler:** the transport's clock (the state that says whether it is running, and the tick) stays inside the firmware. It has no pattern editing and no UI. The garden uses it, and save and load depend on it.

## 5. What goes (remove)

- The step sequencer, its patterns, the record and song chain, the slicer, and the count-in. The internal scheduler from section 4 stays.
- The drum engine and the drum grid.
- The sample engine (`eng_sample.c`), the ADPCM engine and its packs, and SLICE.
- The DIGITAL and FM4 options, unless they are needed for a drone sound.
- Menu rows and editor pages that only serve the removed features.

**Engine slots: three, not four.** The instrument has three engine slots: TOPO, and two others chosen for drone sounds (for example the ANALOG or PHYS engines, to be decided after measuring their memory). If save and load compatibility needs the old slot numbers, keep them as unused placeholders, not as a fourth engine.

## 6. The garden gate (unchanged from Topo)

This is the behaviour a tester should hear. The numbers are the firmware's values; do not change them without a listening test.

- **Power-on and CLEAR ALL:** only the TOPO drone is loaded. Nothing sounds until a key is played. The garden's scheduler is idle, so its three generative parts are silent.
- **Start:** KEY HOLD latched, with a note sounding continuously for 20 seconds, starts the garden. Use the clock from section 2.1.
- **Stop:** turning KEY HOLD off stops the garden. The parts stay loaded. Each start runs the loops from step 1.
- **Tempo:** 72 BPM.
- **Parts:**
  1. TOPO TAPE PD: the drone, C major, no steps. Played by the keys.
  2. GRAIN SHIMMER: notes E4 (64, 4 quarter-steps, PROB 80), G4 (67, 3, PROB 60), A4 (69, 3, PROB 70, with 3 ratchet hits). 13 quarter-step loop. Detune +7 cents.
  3. TOPO LOW ANCHOR: C2 (36, 11 steps, always), A1 (33, 6, PROB 55), G1 (31, 4, PROB 40). 23 quarter-step loop. Detune -4 cents.
  4. PHYS KALIMBA: C5 (72, 1 eighth, PROB 70), G5 (79, 1, PROB 50, 2 ratchet hits), E5 (76, 2, PROB 60), D5 (74, 1, PROB 40), A5 (81, 1, PROB 45). 17 eighth-step loop. Detune +3 cents.
- **Probability shifts:** each time a part's loop comes round to step 1 (not at the start), each note's PROB moves through three values: base, base +15, base -15, clamped to 1..100. "Always" (PROB 0) stays always. A start resets the shifts.
- **Ratchet:** a step with ratchet hits retriggers within its step, evenly divided.

## 7. Effects

- **Plate reverb:** a Dattorro plate, ported from AMB-1 (MPL-2.0). Keep AMB-1's attribution in the source and in `CREDITS.md`. Estimated size: about 139 KB in AMB-1, to be shrunk per section 3.
- **Tape loop:** a tape delay loop, ported from AMB-1 (MPL-2.0). Estimated size: about 124 KB, to be shrunk per section 3.
- **Felucca's ROOM, SPRING and HALL** reverbs can be removed if the plate reverb replaces them. Decide after measuring. Keep REV FREEZE on whichever remains.
- **Mix:** the reverb and tape go in the FX layer, with the same key-map approach as Topo.

## 8. Menu

Keep the menu short. A player should not need it to play.

- AUDIO: KEY HOLD, CHORD DRIFT, TUNE, MASTER.
- FX: REVERB (plate), TAPE (on/off and amount), REV FREEZE.
- SYSTEM: CLEAR ALL, SAVE, LOAD, USB SERIAL, ABOUT.

Keep each tab within 8 rows, which is the limit of the screen.

## 9. Acceptance tests

Each must pass before the next step. The tests run on the interfaces from section 2.1, not through the UI.

1. Power-on is silent. No sound, transport stopped, 72 BPM.
2. A key played with KEY HOLD off sounds only while held.
3. KEY HOLD latched and a note held for 19 seconds does not start the garden. At 20 seconds it does.
4. Turning KEY HOLD off stops the garden within one block.
5. A second start runs the loops from step 1.
6. Each part's note probabilities shift at its loop top, not at the start.
7. The ratchet glitch on SHIMMER step 9 retriggers three times; KALIMBA step 3 retriggers twice.
8. Detune offsets are applied only while the garden runs.
9. The plate reverb and tape loop fit the memory budget after the shrink chosen in section 3, leaving at least 8 KB of pool free.
10. The firmware builds in CI and passes the host tests on all variants.

## 10. Process for the builder

- Work in small steps. After each one, run the host tests and the build check.
- Do section 2.1 first, before porting any effect or changing the garden.
- Do the measurement in section 3 before the port, and report the numbers before choosing the shrink.
- Do not change the garden numbers in section 6 unless a listening test says so, and say what you changed.
- Do not add a feature that is not in this spec without asking.
- When a memory budget is exceeded, report the numbers before changing anything else.
- Keep all AMB-1-derived code under its MPL-2.0 notice, and list it in `CREDITS.md`.

## 11. Open questions

- Which two engines, besides TOPO, go in the standalone's three engine slots?
- Do save and load need the old slot numbers kept as placeholders, and if so, how many?
- Which shrink for the reverb and tape loop: a shorter tape loop, a half-rate tape loop, shared scratch buffers, or shorter plate delays?
- Are ROOM, SPRING and HALL kept, or replaced by the plate?
- How much CPU do CHOIR and STRINGS use on the FM-1? Not measured yet.
- Should the standalone keep Felucca's name and version string, or use its own?
- Is the standalone a fork of this repo, or a new repo that copies the files it keeps?
