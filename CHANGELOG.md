# Changelog

## 1.1.3 (3 January 2027)

- **Times with zero minutes.** `10:00:05` is now "ten oh oh, oh five", with a short pause before the seconds, and `23:00:09` is "twenty three oh oh, oh nine". One "oh" was missing, so it sounded like 10:05. Found by [gtxaspec](https://github.com/gtxaspec) in [#20](https://github.com/kantiai/kanti-tts/issues/20), fixed by [idrassi](https://github.com/idrassi) in [#22](https://github.com/kantiai/kanti-tts/pull/22). All other clock times are read as before.
- **ESP32-S3, measured.** An M5Stack CoreS3 SE needs 0.844 seconds of work for each second of speech with `-DKT_CHIP_FAST -DKT_HOT_SRAM=1` (1.0.1: 0.988). We had calculated 0.72 to 0.82, and [the notes](docs/ESP32-S3.md#why-we-had-calculated-072-to-082) say why that was too low. Measured by [justinmclean](https://github.com/justinmclean) in [#19](https://github.com/kantiai/kanti-tts/pull/19).
- **The ESP32-S3 test program links again** with the settings it comes with. Internal RAM was 11,352 bytes short in ESP-IDF 5.5.5. justinmclean found the two lines that fix it.
- **ESP32-S31, measured.** A Waveshare ESP32-S31-Zero needs 0.732 seconds with `-DKT_CHIP_FAST` (1.0.1: 0.772), and `-DKT_PSRAM_UNPACK` makes it slower there. Measured by [iboguslavsky](https://github.com/iboguslavsky) in [#16](https://github.com/kantiai/kanti-tts/pull/16). The recommended flags for this chip are now the ones of the fastest run.

### Faster on microcontrollers

The same voice with less work, and no more RAM than before. Every sample is the same as in 1.1.2. On computers, phones and in browsers the voice code has not changed.

Instructions for one second of speech, counted in an emulator with `-DKT_CHIP_FAST` (nobody has timed 1.1.3 on a real board yet):

| Processor | 1.1.2 | 1.1.3 |
|---|---:|---:|
| Cortex-M7 and M33 (Teensy 4.1, STM32H7, Pico 2), `-DKT_ARM_DSP` | 402 million | 307 million |
| Cortex-M55 and M85, `-DKT_ARM_DSP` | 395 million | 154 million, with Helium |
| ESP32-S3, the core that does the network | 97 million | 87 million |
| Pico 2 with its RISC-V cores, `-DKT_RV32_FAST` | 3,615 million | 3,233 million |

- **Cortex-M4, M7 and M33** also need 8.5 KB less RAM.
- **ESP32-S3:** the vector unit no longer waits for its own loads, which saves about 11 million more cycles a second. The emulator does not show this; it is calculated from Espressif's manual.
- **ESP32-P4 and S31: try `-DKT_ROW4`.** It multiplies four rows at once, 132 million instructions in place of 146 on a P4 with `-DKT_PSRAM_UNPACK`. It is off, because one of its vector instructions has never run on a real chip. Without it these two chips keep the vector loops of 1.1.2, which have run on a real S31. If you have such a board, [please tell us](https://github.com/kantiai/kanti-tts/issues) what the 50 sentences give with it: [P4](docs/ESP32-P4.md#four-rows-at-a-time--dkt_row4), [S31](docs/ESP32-S31.md#four-rows-at-a-time--dkt_row4).
- **New option `-DKT_KEEP=1` or `2`** for chips with a lot of spare RAM of their own. [What it brings](docs/BOARDS.md#spare-ram).
- **Flash:** 0.1 to 2 KB more. On an ESP32-S3 the voice with its engine, dictionary and rules now takes 259,082 bytes, 253 KB (1.0.3 to 1.1.2: 257,409 bytes, 251 KB).
- **Two new files.** If you copy the engine into your project, add `engine/kt_arm_fast.inc` and `engine/kt_helium.inc`.
- The ESP32-C3 has its own engine, which has not changed.

The voice has not changed: all 50 reference sentences give the same samples.

## 1.1.2 (2 January 2027)

The engine builds with GCC on 64-bit ARM again: Raspberry Pi, ARM servers, Alpine containers. If you build there, skip 1.1.0 and 1.1.1. Every sample is the same as in 1.1.1.

- **GCC on 64-bit ARM.** 1.1.0 and 1.1.1 stopped there with almost every version. GCC 13.1, 14, 15 and 16 gave "internal compiler error: in aarch64_function_arg_alignment". GCC 9 to 12 gave "selected processor does not support `sdot`", and so did 13.5 with the assembler of Debian 12. Of the systems we tried, only Ubuntu 24.04 with its GCC 13.3 could build them. The changelog of 1.1.1 said that GCC was fine. That was wrong.
- **Clang 10 to 16 on 64-bit ARM Linux.** 1.1.0 and 1.1.1 stopped with "unknown architectural extension: dotprod".
- **Microsoft's compiler.** `cl` takes the sources as they are now. It stopped at `__attribute__` before. It gets the portable C, at the old speed.
- **A test with many compilers.** Every push now builds the engine with GCC 9 to 16, Clang 14 to the newest, Alpine, Zig, the Android NDK, Apple's compiler and Microsoft's, on x86-64 and on real 64-bit ARM machines, and compares the 50 test sentences sample for sample. `CC=gcc-14 sh test/samples.sh` does it with yours.

Builds with Apple's compiler, the Android NDK and Zig, for the browser and for microcontrollers compile to the same code as with 1.1.1, so there is no need to update them.

## 1.1.1 (2 January 2027)

The engine builds for iPhone, Android and ARM64 Linux with clang again. Every sample is the same as in 1.1.0.

- **Clang for ARM64.** 1.1.0 stopped with "instruction requires: dotprod" when clang built it for an iPhone, for Android or for ARM64 Linux. Apple's compiler on a Mac was fine. (Corrected in 1.1.2: this said that gcc was fine too. It was not.)
- **Zig 0.14 for Apple silicon.** The link stopped with "unexpected remainder". That is solved too.

## 1.1.0 (2 January 2027)

For computers, phones and browsers: the same voice, several times faster. Every sample is the same as in 1.0.4.

- **Fast paths for x86-64 and 64-bit ARM.** They are on by themselves. The 50 test sentences, 128.5 seconds of speech, take 0.30 seconds on one thread of an Apple M4 (1.0.4: 1.93) and 1.01 seconds on one thread of a 2.2 GHz Intel Xeon (1.0.4: 17.3). The engine uses AVX2 or the ARM dot product when the processor has it, and SSE2 or plain NEON when not.
- **The browser build uses the same code.** With `-msimd128` the fast path is on by itself. `-DKT_WASM_FAST` is no longer needed, and `engine/kt_wasm.inc` is gone.
- **Two new files.** If you copy the engine into your project, add `engine/kt_fast.inc` and `engine/kt_simd.inc`.
- **Memory.** The fast paths use about 0.9 MB more RAM. `-DKT_NO_FAST` keeps the portable C of 1.0.4.
- **Microcontrollers.** Their builds compile to the same code as 1.0.4, so there is no need to update them.

Speed ideas from [Kanti Blood](https://github.com/fspecii/kanti-blood) by [fspecii](https://github.com/fspecii), our voice rewritten in the Blood language. Thank you.

## 1.0.4 (1 January 2027)

For the full build: web, Python, phones, desktop and everything else without `-DKT_CHIP`. Version 1.0.2 read some short lines there worse than 1.0.1. Version 1.0.3 fixed most of them for microcontrollers only, and now the full build has the same fixes:

- **Ranges with a unit.** `10-20kg` is "ten to twenty kilograms" again. 1.0.2 lost the "to".
- **Timers.** `45:30` is "forty five thirty" again, not "forty five to thirty". `45:00` is "forty five", and `120:00` is "one hundred twenty".
- **Initials.** `the CPU's`, `the NBA's` and `the FBI's` are letters again. `the EU's`, `the US's` and `the ID's` are too, for the first time.
- **Roman numerals.** `Schedule IV`, `Category V`, `Tier III`, `Factor VIII` and `Wilhelm II` are read as numbers again. New: `Final Fantasy IV` and `Grand Theft Auto V`.
- **Words in context.** "The sensor read 20 degrees" has the past "read", "I am content to wait" and "live album" sound right again. "A quick read for kids" stays right.

It also fixes what we found while comparing:

- **Short forms that are words too.** "Call Max." was "Call maximum.", and "a fig." was "a figure.". Now `max.`, `fig.`, `ref.` and `est.` are short forms only in front of a number or a lower-case word. `est. 5 min` is "estimated", and `Est. 1995` is still "established".
- **Counts are not fractions.** `Page 1/10` was "page one tenth" and is now "page one of ten". The same goes for `Step 2/5`, `Score 4/5` and `9/10 doctors`. `Room 1/8` and `6/8 time` are plain numbers.
- **Fractions.** `5/8 inch` is also right after "to" and "by", `1/2kg` and `3/4in` have their fraction back, and `1/32` is new.
- **`no.` as an answer.** "The answer is no. 3 tries left." keeps its "no". "You are no. 3 in line." is still "number three".

`make test` has 77 short lines for the full build, each against its spelled out form.

Builds with `-DKT_CHIP` compile to the same code as 1.0.3, so there is no need to update a microcontroller. The voice has not changed: all 50 reference sentences give the same samples.

## 1.0.3 (1 January 2027)

For microcontrollers. Version 1.0.2 had to leave out some reading rules in its small chip build (`-DKT_CHIP`), and there it read some short lines worse than 1.0.1. That is fixed:

- **Fractions.** `1/2 cup`, `2/3` and `3/4` are "one half cup", "two thirds" and "three quarters" again. 1.0.2 said "one two" for `1/2`.
- **`No. 5` and `ext. 204`** are "number five" and "extension two hundred four" again. 1.0.2 said "no. five".
- **`=`** is "equals" again. 1.0.2 left it out.
- **Ranges with a unit.** `10-20kg` is "ten to twenty kilograms" again.
- **Timers.** `45:30` is "forty five thirty" again, not "forty five to thirty". Ratios such as `16:9` and `30:45` keep their "to".
- **Initials, Roman numerals and words in context.** `the CPU's`, `Schedule IV`, `Category V`, "the sensor read 20 degrees", "I am content to wait" and "live album" sound right again.

`make test` now also builds the chip version. It speaks the 50 reference sentences there, and 41 short lines such as these against their spelled out form.

The small build is 66 bytes smaller than in 1.0.2: 257,409 bytes linked on an ESP32-S3 with `-DKT_CHIP_FAST`, still 251 KB. An ESP32-P4, ESP32-S31, ESP32-C3, Pico 2 or Cortex-M chip takes 371 to 403 bytes more. The memory it uses is the same. The voice has not changed: all 50 reference sentences give the same samples.

Builds without `-DKT_CHIP` (web, Python, phones, desktop) compile to the same code as 1.0.2, so there is no need to update them.

## 1.0.2 (1 January 2027)

- **Speaking speed.** `kt_speed(1.25f)` speaks 1.25 times as fast, from 0.5 to 2, and the pitch stays the same. It works in every build, the ESP32-C3 included. At 1, the default, every sample is the same as before. Contributed by [gtxaspec](https://github.com/gtxaspec) in [#9](https://github.com/kantiai/kanti-tts/pull/9).
- **ESP32-S31.** Runs on a real board faster than speech: 0.772 seconds of work for each second, 50 of 50 sentences right. The fix replaces a vector instruction that gave wrong bytes on that chip; the ESP32-P4 shares the code, gives the same bytes in an exact simulation, and has not run it on a real board yet. Contributed by [iboguslavsky](https://github.com/iboguslavsky) in [#16](https://github.com/kantiai/kanti-tts/pull/16).
- **A test program for the ESP32-S3 with PSRAM.** [`firmware/esp32-s3`](firmware/esp32-s3/README.md) speaks the 50 sentences and prints the time for each. Contributed by [justinmclean](https://github.com/justinmclean) in [#19](https://github.com/kantiai/kanti-tts/pull/19).
- **Prices and currency fixes.** Prices on both sides of the $1,000 boundary (such as `$1,000.01`, `$999.01`, `£1.01`, and `€2.01`) now say "one cent" and "one penny" cleanly, with unified dollar, pound, euro, yen and rupee handling. Contributed by [langrenlibai](https://github.com/langrenlibai) in [#12](https://github.com/kantiai/kanti-tts/pull/12).
- **Negative readings in parentheses and Unicode minus.** Readings like `(-12.5°C)` and Unicode minus `−5°C` now speak "minus". Contributed by [langrenlibai](https://github.com/langrenlibai) in [#13](https://github.com/kantiai/kanti-tts/pull/13).
- **Reject overlong lines cleanly.** `kt_say()` now returns an error before the first sample if a line expands past 1,023 phoneme IDs instead of dropping trailing words. Contributed by [langrenlibai](https://github.com/langrenlibai) in [#14](https://github.com/kantiai/kanti-tts/pull/14).
- **Better everyday reading (default build).** Added spoken rules for math and comparison operators (`≥`, `≤`, `÷`, `±`, `×`, `!=`, `<`, `>`), ratios (`16:9`, `1:25,000`), unambiguous ISO, slashed and dotted dates (`2027-01-01`, `28/02/2026`, `15.11.2026`) and date ranges (`20/11 to 27/11`), clock times with seconds (`10:30:00`, `23:59:10`), web, email, file and network addresses (IPv4, IPv6, MAC, `.sh`, `.ly`, `.pptx`, `json`, `conf`), vulgar and slash fractions, currency prefixes (`US$`, `CA$`, `AU$`, `NZ$`, `HK$`), units (`Mbps`, `Gbps`, `Ω`, `m²`, `m³`, `1 ft`), dotted abbreviations (`Ave.`, `Rd.`, `Ln.`, `approx.`, `dept.`, `fig.`, `Vol.`, `max.`, `Est.`), extended accented Latin letters (Czech, Polish, Turkish, Vietnamese, German and Nordic), and homograph context fixes (such as `Live coverage`). Accented letters were reported by [rxolve](https://github.com/rxolve) in [#8](https://github.com/kantiai/kanti-tts/issues/8), network addresses, seconds and device initials such as `PoE` and `SSID` by [gtxaspec](https://github.com/gtxaspec) in [#10](https://github.com/kantiai/kanti-tts/issues/10).
- **Smaller on chips (`-DKT_CHIP`).** Packed the spelling-rule trees, dictionary metadata, Latin accent tables, and context/normalizer tables with shared byte-pair compression. Defining `-DKT_CHIP` on microcontrollers keeps the full dictionary, 73 homographs, temperatures, units, times, ratios, network addresses, money, phone numbers and Latin-1/Extended-A accents in 256,964 bytes linked on ESP32-S3 with ESP-IDF v5.5.2 (257,475 bytes with `-DKT_CHIP_FAST`; both smaller than 1.0.1's 258,486 bytes under the same flags and below the 260,241-byte ceiling). ESP32-C3 takes 385 bytes more flash than 1.0.1, for the speed control, and 153 bytes less static RAM; ESP32-P4 stays within 35 bytes of 1.0.1. Reusing scratch workspaces in `engine/kt.c` also cuts 14,101 bytes of static BSS on ESP32-S3 and ESP32-P4 (499,147 vs 513,248 bytes). Default builds (web, Python, phones, desktop) include all reading rules.
- **Faster microcontroller kernels (opt-in, off by default).** Added `-DKT_CHIP_FAST` (zero extra RAM: unvoiced frame-pair skip, 32-bit SWAR / 3-`ssai` PIE weight unpack, and 4-frame tiled linear/dwconv loops), `-DKT_HOT_SRAM=1` (+39,360 B internal SRAM to keep the hottest decoder weights off quad PSRAM on ESP32-S3), `-DKT_ARM_DSP` (`engine/kt_arm_dsp.inc` using `SXTB16`/`LDRD`/`SMLAD` for Cortex-M7 and Cortex-M33 with plain-C fallback), `-DKT_RV32_FAST` (`engine/kt_rv32.inc` with 2-frame packed int32 dots and Hazard3 `Zbb clz`), and `-DKT_PSRAM_UNPACK` / `-DKT_PSRAM_TABLES` (`engine/kt_psram.inc`, enabled on ESP32-P4 with >=256 KB L2 cache; never on ESP32-S3). Documented the real ESP32-S3 quad-PSRAM run of 1.0.1 (50 of 50 match, 0.988 s/s) by [justinmclean](https://github.com/justinmclean) in [#18](https://github.com/kantiai/kanti-tts/issues/18).
- **Faster browser engine (`-DKT_WASM_FAST=2`).** Added opt-in C99 WebAssembly SIMD128 and relaxed-SIMD kernels (`engine/kt_wasm.inc`) with scalar fallback, leaving native and chip builds untouched. Draws on [warp-tts](https://github.com/chuanqisun/warp-tts) by [Chuanqi Sun](https://github.com/chuanqisun) (Apache-2.0).

Voice weights, `test/expected.txt` (50 of 50 reference sentences), and 200 ordinary English sentences are byte-for-byte identical to 1.0.1. Zero heap allocation.

## 1.0.1 (30 December 2026)

- **Lines end cleanly.** A line used to end on a faint puff of noise, and on a louder one when it had no mark at its end. The last 56 ms after a mark such as `.`, `?` or `,` are now silent, and a line without a mark at its end is read as if it had a full stop.
- **Version numbers.** `1.2.3` is read as "one point two point three". Contributed by [rsiqueira](https://github.com/rsiqueira) in [#4](https://github.com/kantiai/kanti-tts/pull/4).
- **Accented letters.** Words such as café and naïve keep every letter. Contributed by [rsiqueira](https://github.com/rsiqueira) in [#6](https://github.com/kantiai/kanti-tts/pull/6).
- **ESP32-P4.** A build for its vector unit, measured on a real board. Contributed by [nicocesar](https://github.com/nicocesar) in [#1](https://github.com/kantiai/kanti-tts/pull/1).
- `KT_VERSION` in `engine/kt.h` holds the version.

`kt_say()`, the build options and the memory use are the same as before. The voice now takes 260,241 bytes on an ESP32-S3, up from 259,878. `test/expected.txt` is new because every line has a new ending. The length of each test sentence is the same.

## 1.0.0 (29 December 2026)

- First public version.
