# make say TEXT="..."   build, write kanti.wav and play it
# make test             speak 50 sentences and check every sample
# make test-chip        the small build for microcontrollers: the same 50 sentences, and short lines such as "No. 5" and "1/2 cup"
# make test-base        the same 50 sentences as on a processor without AVX2 or the ARM dot product, and with the portable C
# make test-compiler    the same 50 sentences with CC at every optimization level
# make tables           write engine/kt_tables.h, the weights already unpacked, for an ESP32-S3 without PSRAM
# make test-tables      the same 50 sentences with those tables
CC ?= cc
TEXT ?= Hello, I am Kanti, a tiny voice that lives on a chip.
SRC = kanti.c engine/kt.c engine/g2p.c
CFLAGS_KANTI = -O3 -std=c99 -ffp-contract=off -Iengine '-DKT_WEIGHTS="kt_weights.h"'

.PHONY: say test test-chip test-base test-compiler tables test-tables clean
kanti: $(SRC) $(wildcard engine/*.h engine/*.inc)
	$(CC) $(CFLAGS_KANTI) $(SRC) -o $@ -lm

say: kanti
	@./kanti "$(TEXT)" kanti.wav
	@if command -v afplay >/dev/null 2>&1; then afplay kanti.wav; \
	elif command -v aplay >/dev/null 2>&1; then aplay -q kanti.wav; else echo "Open kanti.wav to hear it."; fi || echo "Open kanti.wav to hear it."

test: kanti test-chip test-base
	@sh test/accents.sh
	@sh test/reading.sh && echo "Reading rules and traps pass"
	@sh test/full.sh
	@sh test/prices.sh
	@sh test/line-end.sh && echo "Lines end in silence, with or without a full stop"
	@$(CC) $(CFLAGS_KANTI) test/speed.c engine/kt.c engine/g2p.c -o test-speed -lm && ./test-speed
	@./kanti --lines test/sentences.txt > test/got.txt
	@cmp test/got.txt test/expected.txt && echo "50 of 50 sentences match, sample for sample"
	@set -e; dir=$$(mktemp -d); \
	trap 'rm -f "$$dir/digits.wav" "$$dir/words.wav"; rmdir "$$dir"' EXIT; \
	./kanti "Version 1.2.3 is ready." "$$dir/digits.wav" >/dev/null; \
	./kanti "Version one point two point three is ready." "$$dir/words.wav" >/dev/null; \
	cmp "$$dir/digits.wav" "$$dir/words.wav" && echo "Version number matches the spoken form"
	@sh test/negative.sh

test-chip: $(SRC) $(wildcard engine/*.h engine/*.inc)
	$(CC) $(CFLAGS_KANTI) -DKT_CHIP $(SRC) -o kanti-chip -lm
	@./kanti-chip --lines test/sentences.txt > test/got.txt
	@cmp test/got.txt test/expected.txt && echo "50 of 50 sentences match, sample for sample (chip build)"
	@sh test/chip.sh

test-base: $(SRC) $(wildcard engine/*.h engine/*.inc)
	@set -e; for f in KT_FAST_BASE KT_NO_FAST; do $(CC) $(CFLAGS_KANTI) -D$$f $(SRC) -o kanti-base -lm; \
	./kanti-base --lines test/sentences.txt > test/got.txt; cmp test/got.txt test/expected.txt; echo "50 of 50 sentences match, sample for sample (-D$$f)"; done

test-compiler:
	@CC="$(CC)" sh test/samples.sh

tables: engine/kt_tables.h
engine/kt_tables.h: engine/kt_tables.c engine/kt.c engine/kt_weights.h engine/kt_math.inc
	$(CC) $(CFLAGS_KANTI) engine/kt_tables.c engine/g2p.c -o kt_tables -lm
	@./kt_tables > $@.part && mv $@.part $@ && rm -f kt_tables

test-tables: engine/kt_tables.h
	$(CC) $(CFLAGS_KANTI) '-DKT_TABLES="kt_tables.h"' $(SRC) -o kanti-tables -lm
	@./kanti-tables --lines test/sentences.txt > test/got.txt
	@cmp test/got.txt test/expected.txt && echo "50 of 50 sentences match, sample for sample (tables in flash)"

clean:
	rm -f test-speed kanti kanti.wav test/got.txt kanti-tables kanti-chip kanti-base kt_tables engine/kt_tables.h
