# Brian James: the FM-1 app

The standalone synth as an fm1-base app, for the host simulator and, later, the FM-1. The engine lives in `../topo-standalone`; this directory holds only the app glue (`app.c`), the platform header copy (`app.h`), the settings (`fm1.toml`) and the host script (`tests/standalone.txt`).

## Host simulator

Needs fm1-base checked out alongside this repository (`tools/build.py` from fm1-base):

    python3 /path/to/fm1-base/tools/build.py fm1-app --host
    build/host/brian\ james_host tests/standalone.txt /tmp/bj-out

The script checks the octave, the reverb bypass (FX), the garden (PLAY), the reverb model (SELECT), the echo feedback and head (ALGORITHM, PRESETS), the drone knobs (KNOB 1 to 4) and KEY HOLD (ARP).

The template's BLE, MIDI, storage and speech checks are not part of this app, so its script is not the test to run.

## Controls

| Control | Does |
|---|---|
| Keys A S D F G H J K (host) / the 27 keys (FM-1) | play the drone chord and the held notes; up to five notes sound |
| KNOB 1–4 | drone detune, warble, filter, chorus |
| ALGORITHM | echo feedback (up to 0.9) |
| PRESETS | echo head position |
| SELECT | reverb model: ROOM or SPRING |
| FX | reverb on or off |
| PLAY | garden start or stop |
| OCT− / OCT+ | keys down or up one octave, −2 to +2 |
| ARP | KEY HOLD: a latch, each press toggles it. With it on, holding a chord for 20 s starts the garden |
| MASTER | analogue on the FM-1, not in the map |

Button and encoder IDs follow Topo's `panel.c` default map. A hardware calibration can change them.

## Status

Built and tested on the host only. The FM-1 build needs the AC79 SDK files (V1.2.1 tag) for packaging, and the start-up, timer and fault handler are not yet checked on hardware.
