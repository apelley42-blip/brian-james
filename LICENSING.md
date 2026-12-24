# Licensing

Brian James is a personal FM-1 synth. The repository's licence is in `LICENSE` (GPL-3.0-only).

## Per file

| Part | Licence | Source |
|---|---|---|
| `topo-standalone/firmware/src/` (engine, drone, voices, echo, LUT, keys, controls) | GPL-3.0-only | Derived from Topo by Hügelton / Leo Kuroshita (GPL-3.0). |
| `topo-standalone/firmware/src/topo_reverb_plate.*` | MPL-2.0 | Ported from AMB-1 (`app/dsp/amb.c`), copyright Charles Vestal. Not in the current firmware build; kept in the repo. |
| `fm1-app/` (the app: screen, controls, glue) | GPL-3.0-only | This project. |
| Uses of `fastmath.h` | MPL-2.0 | fm1-base (`include/fastmath.h`). Used unchanged. |
| `felucca-bsp` (chip, boards, loader, not in this repo) | MPL-2.0 | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments. Pulled in at build time. |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` | Apache-2.0 | JieLi. Not in git; fetched by `tools/setup_toolchain.sh`. Text in `LICENSES/Apache-2.0.txt`. |

MPL-2.0 files can be combined with GPL code. The MPL files keep their own licence, and their headers are unchanged.

## Texts

- `LICENSE`: GPL-3.0-only.
- `LICENSES/MPL-2.0.txt`: Mozilla Public License 2.0.
- `LICENSES/Apache-2.0.txt`: Apache License 2.0. Required in every package that carries the JieLi SDK files.

## Credits

- Topo: Hügelton Instruments / Leo Kuroshita.
- AMB-1 plate reverb: Charles Vestal.
- fm1-base and `fastmath.h`: Charles Vestal.
- felucca-bsp: Leo Kuroshita (@kurogedelic).
