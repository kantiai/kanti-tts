# Kanti Tiny on an ESP32-P4

On a real ESP32-P4, 1.0.1 ran about twice as fast as speech: 0.50 seconds of work for each second of sound, measured by [nicocesar](https://github.com/nicocesar), on two cores with the vector unit. All 50 test sentences gave the same samples as the desktop build.

## Measured on a real board (1.0.1)

By [nicocesar](https://github.com/nicocesar) in [#1](https://github.com/kantiai/kanti-tts/pull/1), 29 December 2026: Olimex ESP32-P4-PC, chip revision 1.3, 360 MHz, PSRAM at 200 MHz, ESP-IDF v5.5.5 (release/v5.5 at `93f18f1383e`). The 50 sentences of [`test/sentences.txt`](../test/sentences.txt), 128.5 seconds of speech:

| Build | Time to make it | Work for each second of speech | Same samples as the desktop |
|---|---:|---:|---:|
| Plain C, two cores (1.0.1) | 724.9 s | 5.64 s, measured | 50 of 50 |
| Vector unit, two cores (1.0.1) | 64.7 s | 0.50 s, measured | 50 of 50 |

Nothing else ran on the chip, and no sound was played.

In 1.0.1, `kt.c` and the hand-over between the cores reserved 513,264 bytes of RAM (237,936 bytes for unpacked tables in PSRAM, the rest in internal memory). The two task stacks added 18,432 bytes, leaving at least 272,356 bytes of internal RAM free with no network.

## Calculated speed since 1.0.2

Nobody has timed a version after 1.0.1 on a real ESP32-P4 yet. With `-DKT_CHIP_FAST` and `-DKT_PSRAM_UNPACK` (and 256 KB or 512 KB L2 cache in `sdkconfig.defaults`), 1.0.2 pre-unpacks the tables and int8 weights into PSRAM (+599 KB PSRAM, 0 B extra internal RAM; internal static BSS drops by 14,101 bytes vs 1.0.1):

| Build (1.0.2 to 1.1.3) | Work for each second of speech | Status |
|---|---|---|
| Plain C, two cores (`-DKT_CHIP_FAST -DKT_RV32_FAST -DKT_PSRAM_UNPACK`) | 1.67 s (512 KB L2) | Calculated |
| Vector unit, two cores (`-DKT_PIE_P4 -DKT_CHIP_FAST -DKT_PSRAM_UNPACK`) | 0.37 to 0.43 s | Calculated |

## Build

1. Add `engine/kt.c`, `engine/g2p.c` and `engine/kt_dual_freertos.c` to your ESP-IDF component.
2. Compile `kt.c` with `-O2 -ffp-contract=off -DKT_PIE_P4 -DKT_DUAL -DKT_CHIP_FAST -DKT_PSRAM_UNPACK '-DKT_WEIGHTS="kt_weights.h"'`. `KT_PIE_P4` turns on the vector unit, `KT_DUAL` uses both cores, `KT_CHIP_FAST` enables the fast unpack and unvoiced-frame skip, and `KT_PSRAM_UNPACK` pre-unpacks weights into PSRAM. For a plain-C build without the vector unit, replace `-DKT_PIE_P4` with `-DKT_RV32_FAST`. The P4 can fuse a multiplication and an addition, which changes the samples: keep `-ffp-contract=off`.
3. Compile `g2p.c` with `-Os -DKT_CHIP` (410 bytes more flash than 1.0.1 in 1.0.3, with the board reading rules; omit `-DKT_CHIP` for the full desktop reading set).
4. To put the tables and unpacked weights in PSRAM, define `KT_RAM_ATTR` as `EXT_RAM_BSS_ATTR` for `kt.c`, pass `-include esp_attr.h`, and set `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y` and `CONFIG_CACHE_L2_CACHE_256KB=y` (or 512 KB if your app has the SRAM headroom). Without `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`, the tables stay in internal memory. If you keep 128 KB L2 cache, use `-DKT_PSRAM_TABLES` instead of `-DKT_PSRAM_UNPACK`.

Start it as on the [ESP32-S3](ESP32-S3.md#run). While it works it keeps both cores busy, so see to the task watchdog if your program uses it: `-DKT_TICK` calls your `kt_tick()` many times a second, on both cores, and a `vTaskDelay(1)` there once a second is enough.

ESP-IDF v5.x up to v5.5.5 does not save the vector register `q3` when it switches tasks. Kanti does not use `q3`.

## Check your build

[`firmware/esp32-p4`](../firmware/esp32-p4/README.md) speaks the 50 sentences without sound, prints a checksum for each, and then the speed.

Version 1.0.2 reads the 3-bit weights with other vector instructions than 1.0.1, because one of the old ones gave wrong bytes on an [ESP32-S31](ESP32-S31.md). In an exact simulation of both, all weights come out the same. The new version has not run on a real ESP32-P4 yet.

The vector loops of 1.1.3 are those of 1.0.2 to 1.1.2, word for word.

### Four rows at a time: `-DKT_ROW4`

Version 1.1.3 also has a loop that multiplies four rows at once. It is off. We calculate 0.33 to 0.38 seconds of work for each second of speech with it, where we calculate 0.37 to 0.43 without.

It uses a vector instruction that has never run on a real chip, `esp.vmulas.s8.xacc.ld.xp`. We carried out each of its vector instructions in software, by the manual of the ESP32-S3 and by our loops that have run on real chips, and all 50 sentences came out right. If you have a board, add `-DKT_ROW4` to the flags of `kt.c`, run the 50 sentences and [tell us](https://github.com/kantiai/kanti-tts/issues) the checksums and the speed.

The program also builds for chips of revision 3.1 and later. It has not run on one yet.
