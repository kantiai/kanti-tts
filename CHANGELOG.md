# Changelog

## 1.0.2 (31 December 2026)

- **Prices and currency fixes.** Prices on both sides of the $1,000 boundary (such as `$1,000.01`, `$999.01`, `£1.01`, and `€2.01`) now say "one cent" and "one penny" cleanly, with unified dollar, pound, euro, yen and rupee handling. Contributed by [langrenlibai](https://github.com/langrenlibai) in [#12](https://github.com/kantiai/kanti-tts/pull/12).
- **Negative readings in parentheses and Unicode minus.** Readings like `(-12.5°C)` and Unicode minus `−5°C` now speak "minus". Contributed by [langrenlibai](https://github.com/langrenlibai) in [#13](https://github.com/kantiai/kanti-tts/pull/13).
- **Reject overlong lines cleanly.** `kt_say()` now returns an error before the first sample if a line expands past 1,023 phoneme IDs instead of dropping trailing words. Contributed by [langrenlibai](https://github.com/langrenlibai) in [#14](https://github.com/kantiai/kanti-tts/pull/14).
- **Better everyday reading (default build).** Added spoken rules for math and comparison operators (`≥`, `≤`, `÷`, `±`, `×`, `!=`, `<`, `>`), ratios (`16:9`, `1:25,000`), unambiguous ISO, slashed and dotted dates (`2027-01-01`, `28/02/2026`, `15.11.2026`) and date ranges (`20/11 to 27/11`), clock times with seconds (`10:30:00`, `23:59:10`), web, email, file and network addresses (IPv4, IPv6, MAC, `.sh`, `.ly`, `.pptx`, `json`, `conf`), vulgar and slash fractions, currency prefixes (`US$`, `CA$`, `AU$`, `NZ$`, `HK$`), units (`Mbps`, `Gbps`, `Ω`, `m²`, `m³`, `1 ft`), dotted abbreviations (`Ave.`, `Rd.`, `Ln.`, `approx.`, `dept.`, `fig.`, `Vol.`, `max.`, `Est.`), extended accented Latin letters (Czech, Polish, Turkish, Vietnamese, German and Nordic), and homograph context fixes (such as `Live coverage`).
- **Smaller on chips (`-DKT_CHIP`).** Packed the spelling-rule trees, dictionary metadata, Latin accent tables, and context/normalizer tables with shared byte-pair compression. Defining `-DKT_CHIP` on microcontrollers keeps the full dictionary, 73 homographs, temperatures, units, times, ratios, network addresses, money, phone numbers and Latin-1/Extended-A accents in 256,924 bytes linked on ESP32-S3 with ESP-IDF v5.5.2 (257,435 bytes with `-DKT_CHIP_FAST`; both smaller than 1.0.1's 258,486 bytes under the same flags and below the 260,241-byte ceiling). ESP32-C3 saves 117 bytes of flash (and 157 bytes of static RAM) and ESP32-P4 saves 111 bytes of flash vs 1.0.1. Reusing scratch workspaces in `engine/kt.c` also cuts 14,109 bytes of static BSS on ESP32-S3 and ESP32-P4 (499,139 vs 513,248 bytes). Default builds (web, Python, phones, desktop) include all reading rules.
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
