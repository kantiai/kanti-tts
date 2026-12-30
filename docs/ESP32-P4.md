# Kanti Tiny on an ESP32-P4

On a real ESP32-P4 the voice is about twice as fast as speech: 0.50 seconds of work for each second of sound, on two cores with the vector unit. All 50 test sentences gave the same samples as the desktop build.

## Measured on a real board

29 December 2026, Olimex ESP32-P4-PC, chip revision 1.3, 360 MHz, PSRAM at 200 MHz, ESP-IDF v5.5.5 (release/v5.5 at `93f18f1383e`). The 50 sentences of [`test/sentences.txt`](../test/sentences.txt), 128.5 seconds of speech:

| Build | Time to make it | Work for each second of speech | Same samples as the desktop |
|---|---:|---:|---:|
| Plain C, two cores | 724.9 s | 5.64 s | 50 of 50 |
| Vector unit, two cores | 64.7 s | 0.50 s | 50 of 50 |

Nothing else ran on the chip, and no sound was played.

`kt.c` and the hand-over between the cores reserve 513,264 bytes of RAM. Of that, 237,936 bytes are the unpacked tables, in PSRAM here. The two task stacks add 18,432 bytes. The test program had at least 272,356 bytes of internal RAM free, with no network.

## Build

1. Add `engine/kt.c`, `engine/g2p.c` and `engine/kt_dual_freertos.c` to your ESP-IDF component.
2. Compile `kt.c` with `-O2 -ffp-contract=off -DKT_PIE_P4 -DKT_DUAL '-DKT_WEIGHTS="kt_weights.h"'`. `KT_PIE_P4` turns on the vector unit, `KT_DUAL` uses both cores. The P4 can fuse a multiplication and an addition, which changes the samples: keep `-ffp-contract=off`.
3. Compile `g2p.c` with `-Os -DKT_CHIP` (saves 155 bytes of flash vs 1.0.1 while keeping board reading rules; omit `-DKT_CHIP` for the full desktop reading set).
4. To put the tables in PSRAM, define `KT_RAM_ATTR` as `EXT_RAM_BSS_ATTR` for `kt.c`, include `esp_attr.h` before it, and set `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`. Without that setting the tables stay in internal memory.

Start it as on the [ESP32-S3](ESP32-S3.md#run). While it works it keeps both cores busy, so see to the task watchdog if your program uses it: `-DKT_TICK` calls your `kt_tick()` many times a second, on both cores, and a `vTaskDelay(1)` there once a second is enough.

ESP-IDF v5.x up to v5.5.5 does not save the vector register `q3` when it switches tasks. Kanti does not use `q3`.

## Check your build

[`firmware/esp32-p4`](../firmware/esp32-p4/README.md) speaks the 50 sentences without sound, prints a checksum for each, and then the speed.

The program also builds for chips of revision 3.1 and later. It has not run on one yet.
