# SPDX-License-Identifier: Apache-2.0
# Is the C3 voice still the same voice? Every target compares the samples with test/expected.txt, made by the desktop build.
#   make            the C3 voice on this computer: 50 sentences, then the same at three speeds. Needs only a C compiler
#   make checks     the same with checks of arrays and arithmetic, and 20 million rounds of the number format. Needs Clang
#   make chip       the machine code of the C3, assembly included, on an emulated RISC-V processor. Needs riscv32-esp-elf-gcc and qemu-system-riscv32
#   make emulator   the whole program on an emulated ESP32-C3, after "idf.py build". N=3 sentences. Needs esptool and qemu-system-riscv32
#   make tables     write voice/kt_c3_tables.h again, after a change of the weights
CC ?= cc
N ?= 3
O ?= out
R = ../../..
V = ../voice
SRC = $(R)/kanti.c $(V)/kt_c3.c $(R)/engine/g2p.c
FLAGS = -std=gnu99 -O2 -fwrapv -fno-strict-aliasing -DKT_MAX_TOK=128 -I$(V) -I$(R)/engine
TABLES = $(CC) -std=gnu99 -O2 -ffp-contract=off -fwrapv -I$(V) -I$(R)/engine '-DKT_WEIGHTS="kt_weights.h"' $(V)/tables.c $(R)/engine/g2p.c -o $(O)/tables -lm && $(O)/tables
RV ?= riscv32-esp-elf-
QEMU ?= qemu-system-riscv32

.PHONY: desktop checks chip emulator tables clean
desktop: | $(O)
	@$(TABLES) > $(O)/tables.h && cmp $(O)/tables.h $(V)/kt_c3_tables.h && echo "The tables for the C3 hold the published weights"
	@$(CC) $(FLAGS) $(SRC) -o $(O)/kanti-c3 -lm
	@$(O)/kanti-c3 --lines $(R)/test/sentences.txt > $(O)/desktop.txt
	@cmp $(O)/desktop.txt $(R)/test/expected.txt && echo "50 of 50 sentences match, sample for sample (the C3 voice on this computer)"
	@$(CC) $(FLAGS) $(R)/test/speed.c $(V)/kt_c3.c $(R)/engine/g2p.c -o $(O)/speed-c3 -lm && $(O)/speed-c3
	@$(CC) $(filter-out -DKT_MAX_TOK=128,$(FLAGS)) -ffp-contract=off '-DKT_WEIGHTS="kt_weights.h"' $(R)/test/speed.c $(R)/engine/kt.c $(R)/engine/g2p.c -o $(O)/speed -lm
	@$(O)/speed-c3 $(R)/test/sentences.txt > $(O)/speed-c3.txt && $(O)/speed $(R)/test/sentences.txt > $(O)/speed.txt
	@cmp $(O)/speed-c3.txt $(O)/speed.txt && echo "50 of 50 sentences at three speeds match engine/kt.c"

checks: | $(O)
	@$(CC) $(FLAGS) -g -fsanitize=bounds,integer-divide-by-zero,shift-exponent,unreachable,null -fno-sanitize-recover=all $(SRC) -o $(O)/kanti-c3-checks -lm
	@$(O)/kanti-c3-checks --lines $(R)/test/sentences.txt > $(O)/checks.txt
	@cmp $(O)/checks.txt $(R)/test/expected.txt && echo "50 of 50 sentences match with array and arithmetic checks"
	@$(CC) -std=gnu99 -O2 -ffp-contract=off -fwrapv -I$(V) pf_test.c -o $(O)/pf_test -lm && $(O)/pf_test 20

chip: | $(O)
	@sed 's/\\/\\\\/g; s/"/\\"/g; s/^/"/; s/$$/",/' $(R)/test/sentences.txt > $(O)/sentences.inc
	@$(RV)gcc -march=rv32imc_zicsr_zifencei -mabi=ilp32 $(FLAGS) -I$(O) -nostartfiles -T chip/virt.ld chip/start.S chip/main.c $(V)/kt_c3.c $(V)/kt_rv32.S $(R)/engine/g2p.c -o $(O)/chip.elf --specs=nosys.specs -Wl,--gc-sections > $(O)/link.txt 2>&1 || { cat $(O)/link.txt; exit 1; }
	@$(QEMU) -M virt -cpu rv32 -m 64 -bios none -kernel $(O)/chip.elf -semihosting -nographic -monitor none -serial null > $(O)/chip.txt 2>&1
	@cmp $(O)/chip.txt $(R)/test/expected.txt && echo "50 of 50 sentences match, sample for sample (the machine code of the C3)"

emulator: | $(O)
	@QEMU=$(QEMU) bash emulator.sh $(O) $(N)

tables: | $(O)
	$(TABLES) > $(O)/tables.h && cp $(O)/tables.h $(V)/kt_c3_tables.h

$(O):
	@mkdir -p $@

clean:
	rm -rf $(O)
