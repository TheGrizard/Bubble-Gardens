# SPDX-License-Identifier: MPL-2.0
# desktop renderer: make -C app/tools, then app/tools/render ... (fm1-base in base/, or set FM1_BASE)
CFLAGS = $(WERROR) -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wdouble-promotion -Wshadow -ffp-contract=off -I$(FM1_BASE)/include
FM1_BASE ?= ../../base
SRC = ../dsp/engine.c ../dsp/fx.c ../dsp/patch.c ../dsp/seq.c ../dsp/dsp_init.c
render: ../dsp/*.c ../dsp/*.h render.c
	$(CC) $(CFLAGS) -o render render.c $(SRC) -lm
clean-render:
	rm -f render
# the bug sweep: every setting scrambled, played hard, under the sanitizers (./fuzz ROUNDS SECONDS SEED; ONLY=n tells
# what round n did)
fuzz: ../dsp/*.c ../dsp/*.h fuzz.c
	$(CC) $(CFLAGS) -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=shift-base -o fuzz fuzz.c $(SRC) -lm
.PHONY: clean-render
denorm: ../dsp/*.c ../dsp/*.h denorm.c
	$(CC) $(CFLAGS) -o denorm denorm.c $(SRC) -lm
