# Kanti Tiny on an ESP32-S3

Kanti Tiny is built for ESP32-S3 class chips. It makes the same samples as the desktop build in emulators of the ESP32-S3 with 2, 4 and 8 MB of PSRAM, and of the ESP32 with PSRAM. Kanti Tiny has run on a real ESP32-C3 and a real ESP32-P4. It has not run on the other boards yet, and their speeds are estimates.

You need an ESP32-S3 with PSRAM. With `-DKT_CHIP`, the voice takes 256,924 bytes of flash (linked with ESP-IDF v5.5.2, 1,562 bytes smaller than 1.0.1's 258,486 bytes under the same flags, and 3,317 bytes under the 260,241-byte ceiling). Static BSS for `kt.c` is 499,139 bytes (14,109 bytes less than 1.0.1's 513,248 bytes; the 1.0.1 emulator build used 501,935 bytes of RAM in total, of which 237,904 bytes are the unpacked tables in PSRAM and the rest stays in internal memory). Use the standard caches (16 KB for code, 32 KB for data) and leave room for Wi-Fi if you need it.

With both cores in use, the most memory touched in the emulator was 517,248 bytes, stacks included. Estimated speed on two cores: 0.56 to 0.97 seconds of work for each second of speech with 8 MB of PSRAM, and 0.60 to 1.09 with 2 MB. [Other boards](BOARDS.md).

## Build

Built with ESP-IDF v5.5.2 and its gcc 14.2.0.

1. Add `engine/kt.c`, `engine/g2p.c` and `engine/kt_dual_freertos.c` to your ESP-IDF component.
2. Compile `kt.c` with `-O2 -ffp-contract=off -DKT_PIE -DKT_DUAL '-DKT_WEIGHTS="kt_weights.h"'`. `KT_PIE` turns on the vector unit, `KT_DUAL` uses both cores.
3. Compile `g2p.c` with `-Os -DKT_CHIP`. `-DKT_CHIP` keeps the full dictionary, all 73 homographs, temperatures, units, times, ratios, network addresses, money, phone numbers and Latin-1/Extended-A accents within the 254 KB chip budget. Leave `-DKT_CHIP` off if you have ~6.4 KB of spare flash and want the desktop web/file path, numeric date, math operator/fraction and extra abbreviation rules on the chip too.
4. To put the tables in PSRAM, define `KT_RAM_ATTR` as `EXT_RAM_BSS_ATTR` for `kt.c`.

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

`test/expected.txt` holds the number of samples and a checksum for each line of `test/sentences.txt`, spoken with the seed `0x5EED1234`. A build that gives the same numbers is right.



## Without PSRAM

An option for boards such as the ESP32-S3 N8. The tables are unpacked on your computer and read from flash, so they take no RAM. The normal build above does not change.

1. Run `make tables` in the main folder of the project. It writes `engine/kt_tables.h`.
2. Add `'-DKT_TABLES="kt_tables.h"'` to the options for `kt.c`, and leave out `KT_RAM_ATTR`.

The option takes 237,936 bytes less RAM and 46,012 bytes more flash. Built for both cores, `kt.c` reserves 275,324 bytes of RAM instead of 513,272. Task stacks come on top.

On an emulated ESP32-S3 without PSRAM, both cores in use, all 50 test sentences gave the same samples as the desktop build. The test program, built with ESP-IDF v6.1.1, had at least 109,724 bytes of internal RAM free, with Wi-Fi off. It has not run on a real board, and we do not know its speed yet.

Test it: `make test-tables` on your computer, or [the emulator test](../firmware/esp32-s3-no-psram/README.md).
