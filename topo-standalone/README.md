# Brian James (Topo standalone, draft 0.1)

Host-tested core for a standalone Topo firmware: the garden scheduler, the voice driver and the pool allocator.

Build and run the tests (from this folder):

    cc -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Ifirmware/src -o /tmp/t_core tests/test_topo_standalone_core.c firmware/src/topo_standalone_core.c -lm && /tmp/t_core
    cc -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Ifirmware/src -o /tmp/t_voice tests/test_topo_voice_driver.c firmware/src/topo_voice_driver.c firmware/src/topo_standalone_core.c -lm && /tmp/t_voice

See docs/topo-standalone-spec.md for the design and open questions.
