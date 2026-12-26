# Brian James: the FM-1 app

The standalone synth as an fm1-base app, for the host simulator and, later, the FM-1. The engine lives in `../topo-standalone`; this directory holds only the app glue (`app.c`), the platform header copy (`app.h`), the settings (`fm1.toml`) and the host script (`tests/standalone.txt`).

## Host simulator

Needs fm1-base checked out alongside this repository (`tools/build.py` from fm1-base):

    python3 /path/to/fm1-base/tools/build.py fm1-app --host
    build/host/brian\ james_host tests/standalone.txt /tmp/bj-out

The script checks the knobs and their held pages, the reverb, HOLD, the lead, chord changes, the sound slots and the loop.

The template's BLE, MIDI, storage and speech checks are not part of this app, so its script is not the test to run.

## Controls

| Knob | On its own | FX held | LFO held | SEQ held |
|---|---|---|---|---|
| KNOB 1 | pad detune | lead cutoff | pad sweep speed | pad attack |
| KNOB 2 | pad warble | lead resonance | pad sweep depth | pad release |
| KNOB 3 | pad filter | lead glide | echo time, 0.1 to 5.6 s | lead attack |
| KNOB 4 | pad chorus | lead decay | pad / lead balance | lead release |
| SELECT | reverb: ROOM, SPRING, PLATE | lead: SINE, SAW, SQUARE, PLUCK | lead vibrato | |
| ALGORITHM | echo feedback (up to 0.9) | tape amount | loop level | |
| PRESETS | pad engine (11) | dust: hiss and crackle | loop wear | |

MASTER is the overall volume.

| Button | Does |
|---|---|
| ARP | HOLD on or off. Off: the keys play the pad. On: the pad keeps its chord and the keys play the lead. Keys pressed while ARP is down (HOLD already on) are a new chord |
| FX (a quick tap) | reverb on or off |
| OCT− / OCT+ | keys down or up one octave, −2 to +2 |
| SEL, ENV, EDIT, GLO | load sound 1 to 4; with SAVE held, keep the present sound there |
| HOME | the start sound |
| REC | arm the lead loop (it starts on the first note), then close it |
| PLAY | stop or start the loop |

Button and encoder IDs follow Topo's `panel.c` default map. A hardware calibration can change them.

## Status

Earlier builds have run on one FM-1: sound, screen, backlight, keys and encoders work, and the FX, HOME, PLAY and ARP button numbers were read there. This version passes the host tests and the device build but has not been checked on hardware; the audio load (FX held: CPU and LATE) is still to be read. `../docs/BENCH_CHECK.md` and the spec in `../topo-standalone/docs` describe the version before this one.
