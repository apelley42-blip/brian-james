# Brian James (Topo standalone, draft 0.1)

Host-tested core for a standalone Topo firmware: the garden scheduler, the voice driver and the pool allocator.

Build and run the tests (from this folder):

    cc -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Ifirmware/src -o /tmp/t_core tests/test_topo_standalone_core.c firmware/src/topo_standalone_core.c -lm && /tmp/t_core
    cc -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Ifirmware/src -o /tmp/t_voice tests/test_topo_voice_driver.c firmware/src/topo_voice_driver.c firmware/src/topo_standalone_core.c -lm && /tmp/t_voice

See docs/topo-standalone-spec.md for the design and open questions.

## Engine layout and all host tests

- `firmware/src/`: the engine (voices, drone, reverb, echo, garden scheduler, keys and the control map) and the device layer (`main_fm1.c`, `topo_fm1_audio.c`, `topo_fm1_start.c`, `topo_fm1_timer.c`), which needs the FM-1 BSP.
- `tests/`: every host test. Run them all with `tests/run_host_tests.sh` (needs only gcc).
- `tools/render_controls.c`: a 12 s WAV through the control map.

The FM-1 app that uses this engine is in `../fm1-app`, with its own README.

Notes:
- The sine uses a lookup table. The voice saturators and envelopes use fast approximations of tanh and exp, checked in the test suite. None of these has been listened to on the device.
- Start-up is a port of Topo's `fm1_cstart`: the boot guard, UBOOT recovery after two failed boots, and a fault handler that resets the core.
- Not yet on hardware: start-up, timer, fault reset, and the control map under real encoder input.
