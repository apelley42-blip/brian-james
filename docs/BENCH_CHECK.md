# Brian James: bench check on the FM-1

Do not flash until Adam says so. Everything here is a check to run on the unit, not a result.

## Before flashing
- [x] Packaging builds (c70cfb3 onward, with the pinned JieLi toolchain; bench build only, no install entry). RAM .data+.bss 92040 of 98304 B.
- [ ] Host tests pass: `bash topo-standalone/tests/run_host_tests.sh` (13 passed on c70cfb3).
- [ ] Host build passes: `python3 <fm1-base>/tools/build.py fm1-app --host`.

## Screen
- [ ] Header reads BRIAN JAMES; HOLD ON / HOLD OFF changes with ARP.
- [ ] Mountain morphs when sound plays; rest state is a calm shape, not a flicker.
- [ ] River and trees draw in both bands (0-144 and 144-240) without a seam.
- [ ] Timer and VOICES cells update; footer reads "DRONE TOPO: silent till hold".
- [ ] Frame rate is steady (the host sim measured 0.9% of real time on the host CPU; the device is not measured yet).

## Controls (matrix ids from topo_fm1_controls.h)
- [ ] OCT- (id 0) and OCT+ (id 1) transpose the keys by one octave, limited to -2..+2.
- [ ] FX (id 2) and PLAY (id 12) respond.
- [ ] ARP (hold, id 10) latches notes; check it against the panel, since a hardware calibration can move it.
- [ ] Encoders: SELECT, ALGO, PRESET, K1-K4 each move their parameter, one detent per step.

## Audio
- [ ] Sound comes out clean at the default level, with no clicks on note on/off.
- [ ] Room reverb on/off (FX) works. The plate reverb is removed in this build; no plate sound should be heard.
- [ ] Echo is 1.25 s (13781 samples): repeats land inside that length and decay, and the feedback and head controls respond.

## Open
- Calibration of the encoder and ARP IDs on Adam's unit is not confirmed in the code. Confirm on the bench before trusting the control map.
- App settings do not persist across power cycles (not started).
- The package uses felucca-bsp at main (c29b169), not fm1-base's pinned commit. Check that pin before trusting the build.
- Not a release build: the app has no install entry or screenshot yet.
