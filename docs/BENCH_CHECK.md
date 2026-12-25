# Brian James: bench check on the FM-1

Do not flash until Adam says so. Everything here is a check to run on the unit, not a result.

## Before flashing
- [x] Packaging builds with the pinned JieLi toolchain and the SDK V1.2.1 (bench build only, no install entry). Last build (commit 282e285): RAM .data+.bss 74064 of 98304 B; flash image 104440 B of 581564 B.
- [x] Host tests pass: `FASTMATH_DIR=<fm1-base>/include sh topo-standalone/tests/run_host_tests.sh` (15 passed).
- [x] Host build passes: `python3 <fm1-base>/tools/build.py fm1-app --host`.

## Screen
- [ ] Header reads BRIAN JAMES; HOLD ON / HOLD OFF changes with ARP.
- [ ] Mountain: five contour rings sharing one irregular outline with a lobe trailing to the lower-left. The rings must nest without crossing. Mountain morphs when sound plays; rest state is a calm shape, not a flicker.
- [ ] River draws in both bands (0-144 and 144-240) without a seam. Its course is traced from the Humber map and runs south of the mountain. Its width grows with the average wet send (0 to 3 px either side).
- [ ] Bank ridges along the river: mixed sizes, some larger; none sit inside the mountain.
- [ ] Trees: each garden part owns two trees. One shows at half density, two at full, none when muted. Check each part's trees against its density.
- [ ] Garden rows: the cursor part has a '>' at the left. A muted part says MUTED in place of its notes. For GLITCH and STRINGS (no rows of their own) the footer shows "> GLITCH" or "> STRINGS", with MUTED when muted. The footer text may collide with the footer's first line at this font width: check.
- [ ] Timer and VOICES cells update.
- [ ] Frame rate is steady (the host sim measured 0.9% of real time on the host CPU; the device is not measured yet).

## Controls (matrix ids from topo_fm1_controls.h)
- [ ] OCT- (id 0) and OCT+ (id 1) transpose the keys by one octave, limited to -2..+2.
- [ ] PLAY (id 12) starts and stops the garden.
- [ ] FX (id 2) toggles the room reverb on release. Holding FX and using a chord does not toggle it.
- [ ] ARP (hold, id 10) latches notes; check it against the panel, since a hardware calibration can move it.
- [ ] Encoders with FX held (the garden mix): SELECT moves the cursor (SHIMMER, LOW ANCHOR, KALIMBA, GLITCH, STRINGS). ALGO sets the cursor part's level. PRESETS sets its wet send. K1 sets its density. K2 toggles the clock swell. K3 toggles the loop randomness. K4 is still the drone's chorus.
- [ ] Keys 0-4 with FX held mute or unmute one part each: F3 SHIMMER, F#3 LOW ANCHOR, G3 KALIMBA, G#3 GLITCH, A3 STRINGS.
- [ ] Encoders without FX: SELECT (reverb model), ALGO (echo feedback), PRESET (echo head), K1-K4 (drone) each move their parameter, one detent per step.

## Garden pitch
- [ ] With a chord held (for example Dm7), the pitched parts move to the nearest held pitch class, keeping their octave. GLITCH stays a fixed kit. With nothing held, the tables play as written.

## Audio
- [ ] Sound comes out clean at the default level, with no clicks on note on/off.
- [ ] Room reverb on/off (FX) works. The plate reverb is removed in this build; no plate sound should be heard.
- [ ] Echo is 1.25 s (13781 samples): repeats land inside that length and decay, and the feedback and head controls respond.
- [ ] Wet send: with a part's wet at 0, its sound is dry only. With its level at 0, it is silent in the dry mix. At the defaults (level 1, wet 1) the sound matches the earlier build.
- [ ] Density: with the randomness and swell on, the gated drum hits vary from loop to loop; with both off, every loop plays the same.

## Open
- Calibration of the encoder and ARP IDs on Adam's unit is not confirmed in the code. Confirm on the bench before trusting the control map.
- The settings save and restore (octave, reverb on/off) is built and host-tested, but the power-cycle round trip is not tested on the unit.
- The package uses felucca-bsp at main (c29b169), not fm1-base's pinned commit. Check that pin before trusting the build.
- Not a release build: the app has no install entry or screenshot yet.
- The screen layout is checked only by the host build, not by looking at a render.
