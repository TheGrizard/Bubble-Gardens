# Mock-ups

DIMENSIONS and ENTITY, two personalities to come, as sound only: `jam.c` drives a copy of the app's engine with no sequencer, `demos.h` holds the
ten patches of clocks, dividers, LFOs, gates, sample and holds and bursts (the first six DIMENSIONS, the last four ENTITY).

    mkdir dsp; git archive v2.7 app/dsp | tar x --strip-components=2 -C dsp
    patch -p1 -d dsp < engine.patch
    gcc -O2 -Idsp -I../../base/include -I../../app -o jam jam.c dsp/dsp_init.c dsp/fx.c dsp/patch.c dsp/seq.c -lm
    ./jam 0 60 dividers.wav        # 0-9: DIVIDERS CROSSTALK KRELL BURSTS CHANCE WITH-THE-DRUMS SHORT-CIRCUIT MELTDOWN RIPPED-CABLES RAW-DRUMS
