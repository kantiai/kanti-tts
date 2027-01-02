# Will Kanti talk on my board?

## Kanti Tiny, the voice in this repository

Kanti Tiny has run on four real chips: an ESP32-C3, an ESP32-P4, an ESP32-S31 and an ESP32-S3 (M5Stack CoreS3 SE, quad PSRAM). The ESP32-S3 and the ESP32-S31 have also been timed with the faster options that came in 1.0.2. Every speed in the table below that is not marked as measured is **calculated** from counted instructions and cache models, until someone times 1.1.3 on a real board.

| Board | Fits | RAM in bytes | Seconds of work for each second of speech (1.1.3, calculated unless marked measured) | Ran in an emulator of | Real board |
|---|---|---:|---|---|---|
| ESP32-P4 with PSRAM | Yes | 517,595 | **0.50, measured by [nicocesar](https://github.com/nicocesar) (1.0.1, [#1](https://github.com/kantiai/kanti-tts/pull/1))**<br>0.37 to 0.43, calculated (since 1.0.2) |  | Olimex ESP32-P4-PC (1.0.1): 50 of 50, every sample right |
| ESP32-S31 with PSRAM | Yes | ~518,000 | **0.732, measured by [iboguslavsky](https://github.com/iboguslavsky) (1.0.2 to 1.1.2, `-DKT_CHIP_FAST`)**<br>0.772, measured by the same (1.0.1) |  | Waveshare ESP32-S31-Zero (v0.0, 320 MHz, [#16](https://github.com/kantiai/kanti-tts/pull/16)): 50 of 50, every sample right ([notes](ESP32-S31.md)) |
| ESP32-S3 N16R8 (octal PSRAM) | Yes | 521,771 | 0.41 to 0.85, calculated (`-DKT_CHIP_FAST`) | the chip: ESP32-S3 with 8 MB PSRAM | Not yet |
| Arduino Nano ESP32 (octal PSRAM) | Yes | 521,771 | 0.41 to 0.85, calculated (`-DKT_CHIP_FAST`) | the chip: ESP32-S3 with 8 MB PSRAM | Not yet |
| ESP32-S3 with quad PSRAM (M5Stack CoreS3 SE, N8R2) | Yes | 521,771 (+39,360 with `KT_HOT_SRAM=1`) | **0.844, measured by [justinmclean](https://github.com/justinmclean) (1.0.2, `-DKT_CHIP_FAST -DKT_HOT_SRAM=1`)**<br>0.74 to 0.80, calculated (the same flags)<br>0.80 to 0.90, calculated (`-DKT_CHIP_FAST`)<br>0.988, measured by the same (1.0.1) | the chip: ESP32-S3 with 2 or 8 MB PSRAM | M5Stack CoreS3 SE ([#19](https://github.com/kantiai/kanti-tts/pull/19)): 50 of 50, 0.836 to 0.857 |
| ESP32 with PSRAM (WROVER) | Yes | 504,299 | 5.0 to 23, calculated | the chip: ESP32 with 4 MB PSRAM | Not yet |
| Teensy 4.1 (Cortex-M7, 600 MHz) | Yes | 495,791 | 0.38 to 0.93, calculated (`-DKT_CHIP_FAST -DKT_ARM_DSP`) | the processor only: Cortex-M7 | Not yet |
| NUCLEO-H743ZI2 / STM32H7 (Cortex-M7, 480 MHz) | Yes | 495,791 | 0.47 to 1.06, calculated (`-DKT_CHIP_FAST -DKT_ARM_DSP`) | the processor only: Cortex-M7 | Not yet |
| Raspberry Pi Pico 2, Arm cores (Cortex-M33, 150 MHz) | Yes | 495,791 | 2.15 to 4.02, calculated (`-DKT_CHIP_FAST -DKT_ARM_DSP`) | the processor only: Cortex-M33 | Not yet |
| Raspberry Pi Pico 2, RISC-V cores (Hazard3, 150 MHz) | Yes | 504,299 (162,179 with `kt_c3.c`) | 22.6 to 41.1, calculated (`kt.c` + `KT_RV32_FAST`)<br>4.82 to 8.85, calculated (`kt_c3.c` + `kt_rv32.S` in SRAM) | the processor only: 32-bit RISC-V | Not yet |
| ESP32-C3 | Yes | 293,427 | **6.0, measured by us (1.0.1)** | the chip: ESP32-C3 | 9 of 9 runs, every sample right |
| ESP32-S3 without PSRAM (N8) | Yes | 283,835 | Not known yet | the chip: ESP32-S3 without PSRAM | Not yet |
| ESP32 without PSRAM (WROOM) | No |  |  |  |  |
| ESP32-C6 | No |  |  |  |  |
| ESP8266 NodeMCU | No |  |  |  |  |
| Raspberry Pi Pico, Pico W | No |  |  |  |  |
| STM32F407 Discovery | No |  |  |  |  |
| nRF52840 DK | No |  |  |  |  |
| Arduino Uno R4 Minima | No |  |  |  |  |

- **ESP32-P4:** measured on a real board by [nicocesar](https://github.com/nicocesar) ([#1](https://github.com/kantiai/kanti-tts/pull/1), 1.0.1), on both cores with the vector unit (0.50 s/s; plain C was 5.64 s/s). Since 1.0.2, `-DKT_PSRAM_UNPACK` uses +599 KB of PSRAM and needs at least 256 KB L2 cache. [Numbers and build steps](ESP32-P4.md).
- **ESP32-S31:** measured on a real Waveshare ESP32-S31-Zero by [iboguslavsky](https://github.com/iboguslavsky), on both cores with the vector unit. [Numbers and build notes](ESP32-S31.md).
- **ESP32-S3:** measured on a real M5Stack CoreS3 SE with 80 MHz quad PSRAM by [justinmclean](https://github.com/justinmclean) ([issue #18](https://github.com/kantiai/kanti-tts/issues/18), [#19](https://github.com/kantiai/kanti-tts/pull/19)). We had calculated 0.72 to 0.82 for it. [Why that was too low](ESP32-S3.md#why-we-had-calculated-072-to-082). Part of the RAM sits in PSRAM; `-DKT_HOT_SRAM=1` moves the hottest 39,360-byte decoder table into internal RAM to cut quad-PSRAM reads. [Build notes for the ESP32-S3](ESP32-S3.md).
- **ESP32-C3:** measured by us on a real board with its own build, which keeps the tables in flash. RAM is the most that was in use. [Numbers and build steps](ESP32-C3.md).
- **ESP32-S3 without PSRAM:** fits with the tables in flash. [How to build it](ESP32-S3.md#without-psram).
- **Fits:** RAM includes stacks and reflects 1.0.2's 14,101-byte internal BSS reduction. Flash is 252 to 269 KB with `-DKT_CHIP` (more for the C3 and no-PSRAM flash-table builds). Your own program, Wi-Fi and sound output come on top.
- **Pico 2:** `engine/kt.c` takes nearly all of its 520 KB SRAM; `firmware/esp32-c3/voice/kt_c3.c` + `kt_rv32.S` takes 162 KB RAM and leaves room to hold the streaming tables in SRAM.
- **Below 1** means the chip works faster than the speech plays. The ESP32-S3, ESP32-S31 and ESP32-P4 numbers use both cores.

## Recommended build flags (1.1.3)

All speed flags are off by default so desktop, web and phone builds stay unchanged. Pass `-ffp-contract=off` for `engine/kt.c` and `-Os -DKT_CHIP` for `engine/g2p.c`.

| Board | Flags for `engine/kt.c` | Notes |
|---|---|---|
| ESP32-S3 (octal PSRAM, e.g. N16R8) | `-DKT_PIE -DKT_DUAL -DKT_CHIP_FAST` | Never enable `KT_PSRAM_UNPACK` on S3 (slower on S3's 32/64 KB D-cache). |
| ESP32-S3 (quad PSRAM, e.g. CoreS3 SE, N8R2) | `-DKT_PIE -DKT_DUAL -DKT_CHIP_FAST -DKT_HOT_SRAM=1` | The flags of the measured run. `+39,360 B` internal SRAM; [two lines in `sdkconfig`](ESP32-S3.md#measured-on-a-real-board-quad-psram) make room for it. Omit `-DKT_HOT_SRAM=1` if internal RAM is tight. Never enable `KT_PSRAM_UNPACK`. |
| ESP32-S3 without PSRAM (N8) | `-DKT_PIE -DKT_DUAL -DKT_CHIP_FAST '-DKT_TABLES="kt_tables.h"'` | Run `make tables` at the repo root first. |
| ESP32-P4 (vector unit, >=256 KB L2) | `-DKT_PIE_P4 -DKT_DUAL -DKT_CHIP_FAST -DKT_PSRAM_UNPACK` | Set `CONFIG_CACHE_L2_CACHE_256KB=y` (use `-DKT_PSRAM_TABLES` if keeping 128 KB L2). [`-DKT_ROW4`](ESP32-P4.md#four-rows-at-a-time--dkt_row4) is for trying out. |
| ESP32-P4 (plain C, >=256 KB L2) | `-DKT_DUAL -DKT_CHIP_FAST -DKT_RV32_FAST -DKT_PSRAM_UNPACK` | Optional plain-C comparison build. |
| ESP32-S31 (vector unit) | `-DKT_PIE_P4 -DKT_DUAL -DKT_CHIP_FAST` | The flags of the fastest measured run. Leave out `KT_PSRAM_UNPACK`: measured 8 per cent slower on this chip. [`-DKT_ROW4`](ESP32-S31.md#four-rows-at-a-time--dkt_row4) is for trying out. |
| Teensy 4.1 / STM32H7 (Cortex-M7) | `-DKT_CHIP_FAST -DKT_ARM_DSP` | Uses `SXTB16`/`LDRD`/`SMLAD`, 0 B extra RAM. |
| Raspberry Pi Pico 2, Arm (Cortex-M33) | `-DKT_CHIP_FAST -DKT_ARM_DSP` | Uses `SXTB16`/`LDRD`/`SMLAD`, 0 B extra RAM. |
| Raspberry Pi Pico 2, RISC-V (Hazard3) | `-DKT_CHIP_FAST -DKT_RV32_FAST` | Uses 2-frame packed int32 dots and `Zbb clz`, or build `firmware/esp32-c3/voice/kt_c3.c` + `kt_rv32.S` for 162 KB RAM. |

### Spare RAM

`-DKT_KEEP=1` keeps one of the two big decoder matrices unpacked in the chip's own RAM, `-DKT_KEEP=2` both. Use it only if that RAM is free anyway; the gain is small:

| Processor | RAM for each matrix | Fewer instructions with 1 | With 2 |
|---|---:|---:|---:|
| Cortex-M7 (Teensy 4.1, STM32H7) | 209,920 B | 3% | 6% |
| ESP32-P4 with `-DKT_ROW4`, if you leave out `-DKT_PSRAM_UNPACK` | 104,960 B | 4% | 7% |
| ESP32-S3, the network core | 104,960 B | 7% | 13% |

`KT_KEEP_ATTR` says where the matrices go, as an attribute with the name of a linker section. Do not put them in the PSRAM of an ESP32-S3.

## Time it on your board

If you have one of these boards, run all 50 reference sentences and post the output so we can replace the calculated numbers with real measurements.

With ESP-IDF, on an ESP32-S3 with PSRAM ([set up for quad PSRAM](../firmware/esp32-s3/README.md)) or an [ESP32-P4](../firmware/esp32-p4/README.md):

```sh
cd firmware/esp32-s3 && idf.py build flash monitor    # or firmware/esp32-p4
```

On any other board, run `kt_say()` over the 50 lines of `test/sentences.txt` with seed `0x5EED1234`, compare each `index samples checksum` line against `test/expected.txt`, and measure wall time per line. [Open an issue](https://github.com/kantiai/kanti-tts/issues) and paste back:

1. Board model, clock speed, and PSRAM type/speed (quad or octal, MHz)
2. Toolchain and SDK version, plus the exact `kt.c` / `g2p.c` build flags
3. Checksum result (`50 of 50 match` or any mismatch)
4. Total seconds of work for the 128.5 s of speech (and per-sentence min/max s/s), `kt_init()` time in ms, and lowest free internal RAM

### What the emulators show

Each emulator run made all 50 sentences of `test/sentences.txt` (seed `0x5EED1234`, 3,084,672 samples) and matched `test/expected.txt`, sample for sample.

"The processor only" means that an emulator with the same kind of processor ran the voice without the board's external memory controller. An emulator does not show real board speed; calculated ranges combine counted instructions with each chip's memory and cache timings.

## Our earlier 16 kHz voice, the one in the film

This is not Kanti Tiny, and it sounds rougher. The firmware of our earlier voice is not in this repository.

| Board | Fits | Seconds of work for each second of speech | Ran in an emulator of | Real board |
|---|---|---|---|---|
| ESP32-S3 N16R8 | Yes | 5.2 to 24, calculated |  |  |
| Arduino Nano ESP32 | Yes | 5.2 to 24, calculated |  |  |
| ESP32-S3 N8R2 | Yes | 5.2 to 24, calculated |  |  |
| ESP32 with PSRAM (WROVER) | Yes | 5.2 to 24, calculated |  |  |
| ESP32-P4 with PSRAM | Yes | 3.0 to 14, calculated |  |  |
| Raspberry Pi Pico 2, Arm cores | Yes | 8.0 to 36, calculated |  |  |
| Raspberry Pi Pico 2, RISC-V cores | Yes | 8.0 to 36, calculated |  |  |
| Teensy 4.1 | Yes | 1.5 to 9.3, calculated |  |  |
| NUCLEO-H743ZI2 | Yes | 1.7 to 8.6, calculated |  |  |
| ESP32-C3 | Yes | 12.6, measured by us | ESP32-C3 | 20.6 s for one hello. All 9 runs gave the right samples |
| ESP32-S3 without PSRAM (N8) | Yes | 5.2 to 24, calculated |  |  |
| ESP32 without PSRAM (WROOM) | Yes | 5.2 to 24, calculated | ESP32 |  |
| ESP32-C6 | Yes | 7.5 to 34, calculated |  |  |
| ESP8266 NodeMCU | Yes | 25.9, measured by us | ESP8266 processor | 42.0 s for one hello, heard through a speaker |
| Raspberry Pi Pico, Pico W | Yes | 10 to 47, calculated | Cortex-M0, in place of M0+ |  |
| STM32F407 Discovery | Yes | 6.7 to 28, calculated | STM32F405, in place of F407 |  |
| nRF52840 DK | Yes | 18 to 74, calculated |  |  |
| Arduino Uno R4 Minima | No |  |  |  |

The ESP32-C3 made three sentences, three times each. All nine had the same samples as the desktop build. [More about the ESP8266 and ESP32-C3 runs](ESP8266.md).
