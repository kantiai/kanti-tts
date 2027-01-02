# Kanti Tiny on an ESP32-S3

Kanti Tiny is built for ESP32-S3 class chips. On a real ESP32-S3 with quad PSRAM it needs **0.844 seconds of work for each second of speech**, measured by [justinmclean](https://github.com/justinmclean), and all 50 test sentences match the desktop build, sample for sample. That run used the two options that came in 1.0.2: the faster unpack and loop paths (`-DKT_CHIP_FAST`), and the hottest decoder weights in internal SRAM (`-DKT_HOT_SRAM=1`). Speeds below that are not marked as measured are calculated.

## Measured on a real board (quad PSRAM)

By [justinmclean](https://github.com/justinmclean), on 31 December 2026 ([issue #18](https://github.com/kantiai/kanti-tts/issues/18)) and 1 January 2027 ([#19](https://github.com/kantiai/kanti-tts/pull/19)): M5Stack CoreS3 SE (ESP32-S3 v0.2, 240 MHz, 16 MB flash, 8 MB **quad** PSRAM at 80 MHz, 16 KB instruction cache, 32 KB data cache, Wi-Fi off), built with ESP-IDF v5.5.5 and GCC 14.2.0, both cores, tables in PSRAM. The 50 sentences of [`test/sentences.txt`](../test/sentences.txt), 128.5 seconds of speech:

| | 1.0.2, `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` | 1.0.1 |
|---|---|---|
| Sentences matching `test/expected.txt` | 50 of 50 | 50 of 50 |
| Seconds of work for each second of speech | **0.844** (108.5 s for 128.5 s) | 0.988 (127.0 s for 128.5 s) |
| Range over the 50 sentences | 0.836 to 0.857 | 0.975 to 1.007 (6 of 50 slower than speech) |
| `kt_init()` | not noted | 525.5 ms |
| Lowest free internal RAM, Wi-Fi off | 56,584 bytes | 67,332 bytes (largest free block 31,744 bytes at the end) |

The run with 1.0.2 was built with PlatformIO and needed two lines in `sdkconfig`, which put the functions of FreeRTOS and of the heap into flash:

```
CONFIG_FREERTOS_PLACE_FUNCTIONS_INTO_FLASH=y
CONFIG_HEAP_PLACE_FUNCTION_INTO_FLASH=y
```

Without them the test program does not link with ESP-IDF v5.5.5: internal RAM is 11,352 bytes short. We got the same number here. Both lines are now in the program's own settings, and both speed and free RAM above include them.

The test program is in [`firmware/esp32-s3`](../firmware/esp32-s3/README.md): it speaks the same 50 sentences and prints the time for each, the speed and the lowest free RAM. Run it on your board and [tell us the numbers](https://github.com/kantiai/kanti-tts/issues).

On 80 MHz quad PSRAM, 1.0.1 only just kept up with speech. Since 1.0.2 every one of the 50 sentences is ready sooner than it plays. An N16R8 or Nano ESP32 with octal PSRAM has roughly twice the PSRAM bandwidth, though no octal-PSRAM board has been timed yet.

### Why we had calculated 0.72 to 0.82

The board is 0.02 to 0.12 slower than that. The two options save 0.144 seconds of work for each second of speech, and we had expected 0.17 to 0.27. By our count, fewer instructions bring 0.06 to 0.08 of it. That leaves 0.07 to 0.09 for the 44% fewer PSRAM reads, less than we had put down for them. Either a read from quad PSRAM costs the voice less waiting than we assumed, or FreeRTOS and the heap, which now run from flash, take some of the gain back. Our calculation did not include the second. The other values with `-DKT_HOT_SRAM` in the quad PSRAM column below now start from the measured one.

## Calculated speed and memory since 1.0.2

In 1.0.2, reusing scratch buffers in `engine/kt.c` frees **14,101 bytes** of internal static RAM (499,147 bytes total static BSS vs 513,248 in 1.0.1, of which 237,936 bytes sit in PSRAM). `-DKT_CHIP_FAST` adds 0 bytes of RAM and cuts Core 0 instructions by ~11%.

On quad PSRAM boards, the two shared decoder matrices (`d_up` and `d_dn`, 39,360 bytes each) are read 6 times per tile and overflow the 32 KB data cache (~9.3 MB/s of PSRAM reads). Adding `-DKT_HOT_SRAM=1` copies `d_up` into internal SRAM at `kt_init()` (+39,360 bytes internal SRAM, or +25,259 bytes net vs 1.0.1; 56,584 bytes stayed free on the CoreS3 SE with Wi-Fi off and the two lines above), cutting PSRAM reads by **44%** on a 32 KB data cache (5.2 MB/s) and by **75%** on a 64 KB data cache (2.1 MB/s). Adding `-DKT_HOT_SRAM=2` keeps both `d_up` and `d_dn` in internal SRAM (+78,720 bytes internal SRAM; +64,619 bytes net vs 1.0.1) and cuts PSRAM reads by **81%** (1.8 MB/s), which would leave about 17 KB of internal RAM free on a CoreS3 SE, with the two lines above and Wi-Fi off.

Versions 1.0.3 to 1.1.2 change nothing in the voice code for this chip, so its speed is that of 1.0.2. Version 1.1.3 has less work to do there. Speeds are **calculated** unless marked as measured:

| Configuration (two cores, 240 MHz) | Flash linked (`-DKT_CHIP`) | Extra internal RAM vs 1.0.2 base | Quad PSRAM (80 MHz) | Octal PSRAM (N16R8) |
|---|---:|---:|---|---|
| 1.0.1 baseline (`-DKT_PIE -DKT_DUAL`) | 258,486 B | +14,101 B | **0.988, measured by justinmclean** (0.975 to 1.007) | 0.56 to 0.97, calculated |
| 1.0.3 `-DKT_CHIP_FAST` | **257,409 B** | 0 B | 0.90 to 0.94, calculated | 0.51 to 0.89, calculated |
| 1.0.3 `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` | **257,460 B** | +39,360 B | **0.844, measured by justinmclean** (0.836 to 0.857, 32 KB cache) / 0.76 to 0.81 (64 KB cache), calculated | 0.48 to 0.82, calculated |
| 1.0.3 `-DKT_CHIP_FAST -DKT_HOT_SRAM=2` | **257,501 B** | +78,720 B | 0.75 to 0.81, calculated | 0.46 to 0.78, calculated |
| 1.1.3 `-DKT_CHIP_FAST` | **259,082 B** | 0 B | 0.80 to 0.90, calculated | 0.41 to 0.85, calculated |
| 1.1.3 `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` | **259,140 B** | +39,360 B | 0.74 to 0.80, calculated | 0.38 to 0.78, calculated |

Flash sizes above are linked with ESP-IDF v5.5.2 (`xtensa-esp32s3-elf-gcc` 14.2.0, `--gc-sections --relax`), all below the 260,241-byte ceiling. Without `-DKT_CHIP_FAST`, 1.1.3 `-DKT_CHIP` links to 256,934 bytes. [Other boards](BOARDS.md).

## Build

Built with ESP-IDF v5.5.2 and its gcc 14.2.0.

1. Add `engine/kt.c`, `engine/g2p.c` and `engine/kt_dual_freertos.c` to your ESP-IDF component.
2. Compile `kt.c` with `-O2 -ffp-contract=off -DKT_PIE -DKT_DUAL -DKT_CHIP_FAST '-DKT_WEIGHTS="kt_weights.h"'`. `KT_PIE` turns on the vector unit, `KT_DUAL` uses both cores, and `KT_CHIP_FAST` enables the fast unpack and unvoiced-frame skip with zero extra RAM. **Do not enable `-DKT_PSRAM_UNPACK` on ESP32-S3:** unpacking 3-bit weights triples PSRAM reads and makes the S3 slower.
3. Compile `g2p.c` with `-Os -DKT_CHIP`. `-DKT_CHIP` keeps the full dictionary, all 73 homographs, temperatures, units, times, ratios, halves, thirds and quarters (`1/2`), `No. 5`, network addresses, money, phone numbers and Latin-1/Extended-A accents within 253 KB. Leave `-DKT_CHIP` off if you have about 9.1 KB of spare flash and want the desktop web/file path, numeric date, math operator, other fraction and extra abbreviation rules on the chip too.
4. To put `kt_ram` in PSRAM, add `-include esp_attr.h` and `-DKT_RAM_ATTR=EXT_RAM_BSS_ATTR` to the options for `kt.c`, and enable `CONFIG_SPIRAM=y`, `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y`, and `CONFIG_ESP32S3_DATA_CACHE_LINE_64B=y` in `sdkconfig`. Without `-include esp_attr.h` the build will fail; without `CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y` the tables stay in internal RAM.
5. On boards with **quad PSRAM** (such as M5Stack CoreS3 SE or N8R2), add `-DKT_HOT_SRAM=1` to `kt.c` if you have 40 KB of spare internal RAM. If the link stops with "region `dram0_0_seg` overflowed", add the two `sdkconfig` lines from [above](#measured-on-a-real-board-quad-psram).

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
