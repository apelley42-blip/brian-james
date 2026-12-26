# Brian James: the FM-1 app

The standalone synth as an fm1-base app, for the host simulator and, later, the FM-1. The engine lives in `../topo-standalone`; this directory holds only the app glue (`app.c`), the platform header copy (`app.h`), the settings (`fm1.toml`) and the host script (`tests/standalone.txt`).

## Host simulator

Needs fm1-base checked out alongside this repository (`tools/build.py` from fm1-base):

    python3 /path/to/fm1-base/tools/build.py fm1-app --host
    build/host/brian\ james_host tests/standalone.txt /tmp/bj-out

The script checks the knobs and their held pages, the reverb, FREEZE, HOLD, the lead, chord changes, one-finger chords, the sound slots and the loops.

The template's BLE, MIDI, storage and speech checks are not part of this app, so its script is not the test to run.

## Controls

| Knob | On its own | FX held | LFO held | SEQ held | HOME held |
|---|---|---|---|---|---|
| KNOB 1 | pad detune | lead cutoff | pad sweep speed | pad attack | crush |
| KNOB 2 | pad warble | lead resonance | pad sweep depth | pad release | sub |
| KNOB 3 | pad filter | lead glide | echo time, 0.1 to 5.6 s | lead attack | tuning: how far lead notes stray |
| KNOB 4 | pad chorus | lead decay | pad / lead balance | lead release | the frozen wash's level |
| SELECT | reverb: OFF, ROOM, SPRING, PLATE | lead sound (7) | lead vibrato | | |
| ALGORITHM | echo feedback (up to 0.9) | tape amount | loop level | | |
| PRESETS | pad engine (11) | dust: hiss and crackle | loop wear | | |

MASTER is the overall volume. A tap is under 0.4 s with nothing else touched.

| Button | Does |
|---|---|
| ARP | HOLD on or off. Off: the keys play the pad. On: the pad keeps its chord and the keys play the lead. Keys pressed while ARP is down (HOLD already on) are a new chord |
| FX tapped | FREEZE: catches what is sounding and holds it as a wash; again lets go |
| SEQ tapped | one-finger chords on or off. A chord of two or more notes held as it goes on is the shape |
| HOME tapped | the start sound |
| SEL, ENV, EDIT, GLO | load sound 1 to 4; with SAVE held, keep the present sound there |
| REC | arm a lead loop (it starts on the first note), then close it; three at most. SEQ held: remove the newest. LFO held: reverse |
| PLAY | stop the loops, slowing like a tape, or start them. LFO held: half speed |
| OCT− / OCT+ | keys down or up one octave, −2 to +2 |

## Screen

`ui_metro.h`: signs in the line colours, numbers and station names of the Montreal metro, in a layout of this synth's own (it is not a map of the network and is not connected with its operator). At rest, the pad is on line 2 (orange) and the lead on line 1 (green), and the band says which of them the keys play. While FX, LFO, SEQ or HOME is held, each knob is a ride along that page's line. While loops play, each is a ring with a stop for every note and a train where it is; touching a knob brings the sign back for a moment. The four sounds are the four stations where lines meet: Snowdon, Lionel-Groulx, Berri-UQAM and Jean-Talon.

Only what has changed is painted, half a screen at a time, so the keys are not left waiting.

Button and encoder IDs follow Topo's `panel.c` default map. A hardware calibration can change them.

## Status

Earlier builds have run on one FM-1: sound, screen, backlight, keys and encoders work, and the FX, HOME, PLAY and ARP button numbers were read there. This version passes the host tests and the device build but has not been checked on hardware; the audio load (FX held: CPU and LATE) is still to be read. `../docs/BENCH_CHECK.md` and the spec in `../topo-standalone/docs` describe the version before this one.
