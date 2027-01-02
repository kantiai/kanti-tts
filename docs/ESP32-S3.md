# Kanti Tiny on an ESP32-S3

Kanti Tiny is built for ESP32-S3 class chips. Version 1.0.1 has run on a real ESP32-S3 with quad PSRAM and matched all 50 test sentences, sample for sample. Version 1.0.2 adds faster unpack and loop paths (`-DKT_CHIP_FAST`) and an option to keep the hottest decoder weights in internal SRAM (`-DKT_HOT_SRAM=1`) to cut quad-PSRAM reads; all 1.0.2 speeds below are calculated until someone times 1.0.2 on a real board.

## Measured on a real board (1.0.1, quad PSRAM)

31 December 2026, [issue #18](https://github.com/kantiai/kanti-tts/issues/18) by [justinmclean](https://github.com/justinmclean): M5Stack CoreS3 SE (ESP32-S3 v0.2, 240 MHz, 16 MB flash, 8 MB **quad** PSRAM at 80 MHz, 16 KB instruction cache, 32 KB data cache, Wi-Fi off), built with ESP-IDF v5.5.5 and GCC 14.2.0 using `-DKT_PIE -DKT_DUAL` and tables in PSRAM. The 50 sentences of [`test/sentences.txt`](../test/sentences.txt), 128.5 seconds of speech:

| Metric | Measured (1.0.1) |
|---|---|
| Sentences matching `test/expected.txt` | 50 of 50 |
| Speed | **0.988** seconds of work per second of speech (127.0 s for 128.5 s) |
| Range over the 50 sentences | 0.975 to 1.007 (6 of 50 slower than speech) |
| `kt_init()` | 525.5 ms |
| Lowest free internal RAM | 67,332 bytes (largest free block 31,744 bytes at end, Wi-Fi off) |

The test program is in [`firmware/esp32-s3`](../firmware/esp32-s3/README.md): it speaks the same 50 sentences and prints the time for each, the speed and the lowest free RAM. Run it on your board and [tell us the numbers](https://github.com/kantiai/kanti-tts/issues).

On 80 MHz quad PSRAM, 1.0.1 only just keeps up with speech and needs a short output buffer. An N16R8 or Nano ESP32 with octal PSRAM has roughly twice the PSRAM bandwidth, though no octal-PSRAM board has been timed yet.

## Calculated speed and memory since 1.0.2

In 1.0.2, reusing scratch buffers in `engine/kt.c` frees **14,101 bytes** of internal static RAM (499,147 bytes total static BSS vs 513,248 in 1.0.1, of which 237,936 bytes sit in PSRAM). `-DKT_CHIP_FAST` adds 0 bytes of RAM and cuts Core 0 instructions by ~11%.

On quad PSRAM boards, the two shared decoder matrices (`d_up` and `d_dn`, 39,360 bytes each) are read 6 times per tile and overflow the 32 KB data cache (~9.3 MB/s of PSRAM reads). Adding `-DKT_HOT_SRAM=1` copies `d_up` into internal SRAM at `kt_init()` (+39,360 bytes internal SRAM, or +25,259 bytes net vs 1.0.1, leaving ~42 KB free on a CoreS3 SE with Wi-Fi off), cutting PSRAM reads by **44%** on a 32 KB data cache (5.2 MB/s) and by **75%** on a 64 KB data cache (2.1 MB/s). Adding `-DKT_HOT_SRAM=2` keeps both `d_up` and `d_dn` in internal SRAM (+78,720 bytes internal SRAM; +64,619 bytes net vs 1.0.1) and cuts PSRAM reads by **81%** (1.8 MB/s), leaving only a few kilobytes of free internal RAM on a CoreS3 SE.

1.0.3 changes only how text is read, so the voice code and its speed are those of 1.0.2. All of these speeds are **calculated** until someone times a real board:

| Configuration (two cores, 240 MHz) | Flash linked (`-DKT_CHIP`) | Extra internal RAM vs 1.0.2 base | Quad PSRAM (80 MHz) | Octal PSRAM (N16R8) |
|---|---:|---:|---|---|
| 1.0.1 baseline (`-DKT_PIE -DKT_DUAL`) | 258,486 B | +14,101 B | **0.988, measured** (0.975 to 1.007) | 0.56 to 0.97, calculated |
| 1.0.3 `-DKT_CHIP_FAST` | **257,409 B** | 0 B | 0.90 to 0.94, calculated | 0.51 to 0.89, calculated |
| 1.0.3 `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` | **257,460 B** | +39,360 B | 0.72 to 0.82 (32 KB cache) / 0.60 to 0.70 (64 KB cache), calculated | 0.48 to 0.82, calculated |
| 1.0.3 `-DKT_CHIP_FAST -DKT_HOT_SRAM=2` | **257,501 B** | +78,720 B | 0.58 to 0.68, calculated | 0.46 to 0.78, calculated |
| 1.1.1 `-DKT_CHIP_FAST` | **259,046 B** | 0 B | 0.80 to 0.90, calculated | 0.41 to 0.85, calculated |
| 1.1.1 `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` | **259,104 B** | +39,360 B | 0.62 to 0.78, calculated | 0.38 to 0.78, calculated |

Flash sizes above are linked with ESP-IDF v5.5.2 (`xtensa-esp32s3-elf-gcc` 14.2.0, `--gc-sections --relax`), all below the 260,241-byte ceiling. Without `-DKT_CHIP_FAST`, 1.0.3 `-DKT_CHIP` links to 256,898 bytes. [Other boards](BOARDS.md).

## Build

Built with ESP-IDF v5.5.2 and its gcc 14.2.0.

1. Add `engine/kt.c`, `engine/g2p.c` and `engine/kt_dual_freertos.c` to your ESP-IDF component.
2. Compile `kt.c` with `-O2 -ffp-contract=off -DKT_PIE -DKT_DUAL -DKT_CHIP_FAST '-DKT_WEIGHTS="kt_weights.h"'`. `KT_PIE` turns on the vector unit, `KT_DUAL` uses both cores, and `KT_CHIP_FAST` enables the fast unpack and unvoiced-frame skip with zero extra RAM. **Do not enable `-DKT_PSRAM_UNPACK` on ESP32-S3:** unpacking 3-bit weights triples PSRAM reads and makes the S3 slower.
3. Compile `g2p.c` with `-Os -DKT_CHIP`. `-DKT_CHIP` keeps the full dictionary, all 73 homographs, temperatures, units, times, ratios, halves, thirds and quarters (`1/2`), `No. 5`, network addresses, money, phone numbers and Latin-1/Extended-A accents within the 251 KB chip budget. Leave `-DKT_CHIP` off if you have about 9.1 KB of spare flash and want the desktop web/file path, numeric date, math operator, other fraction and extra abbreviation rules on the chip too.
4. To put `kt_ram` in PSRAM, add `-include esp_attr.h` and `-DKT_RAM_ATTR=EXT_RAM_BSS_ATTR` to the options for `kt.c`, and enable `CONFIG_SPIRAM=y`, `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`, and `CONFIG_ESP32S3_DATA_CACHE_LINE_64B=y` in `sdkconfig`. Without `-include esp_attr.h` the build will fail; without `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y` the tables stay in internal RAM.
5. On boards with **quad PSRAM** (such as M5Stack CoreS3 SE or N8R2), add `-DKT_HOT_SRAM=1` to `kt.c` if you have 40 KB of spare internal RAM.

## Run

**Fragment for an ESP-IDF task.** Supply your own `sink` callback. For a complete desktop program, see [`kanti.c`](../kanti.c).

```c
void kt_dual_start(void);           /* in engine/kt_dual_freertos.c */

kt_dual_start();                    /* once */
kt_init();                          /* once: unpacks the tables */
kt_say("Hello.", 1, sink, NULL);    /* from a task pinned to core 0 */
```

The sink is called on core 1 with 8 ms of sound at a time.

## Check your build

`test/expected.txt` holds the number of samples and a checksum for each line of `test/sentences.txt`, spoken with the seed `0x5EED1234`. A build that gives the same numbers is right. [`firmware/esp32-s3`](../firmware/esp32-s3/README.md) prints them on the chip.

## Without PSRAM

An option for boards such as the ESP32-S3 N8. The tables are unpacked on your computer and read from flash, so they take no RAM. The normal build above does not change.

1. Run `make tables` in the root folder of the repository. It writes `engine/kt_tables.h`.
2. Add `'-DKT_TABLES="kt_tables.h"'` to the options for `kt.c`, and leave out `KT_RAM_ATTR` and `KT_HOT_SRAM`.

The option takes 237,936 bytes less RAM and 46,012 bytes more flash. Built for both cores in 1.0.2, `kt.c` reserves 261,211 bytes of static RAM instead of 499,147 (14,101 bytes less than 1.0.1). Task stacks come on top.

On an emulated ESP32-S3 without PSRAM, both cores in use, all 50 test sentences gave the same samples as the desktop build. The test program, built with ESP-IDF v6.1.1, had at least 109,724 bytes of internal RAM free (1.0.1), with Wi-Fi off. It has not run on a real board, and we do not know its speed yet.

Test it: `make test-tables` on your computer, or [the emulator test](../firmware/esp32-s3-no-psram/README.md).
