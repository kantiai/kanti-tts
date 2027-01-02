#ifndef KT_H
#define KT_H
#include <stdint.h>
/* Kanti Tiny voice engine 2 (24 kHz, text to PCM), pure C99, no malloc. Build with -DKT_WEIGHTS='"kt_weights.h"' -ffp-contract=off.
 * -DKT_PIE : ESP32-S3 vector unit.  -DKT_PIE_P4 : ESP32-P4 and ESP32-S31 vector unit.  -DKT_DUAL : sound synthesis runs as jobs on a second core; the platform supplies kt_fork / kt_join.
 * On x86-64, 64-bit ARM and WebAssembly with -msimd128 the SIMD paths of kt_fast.inc are on by themselves: the same samples, several times faster, about 0.9 MB more RAM. -DKT_NO_FAST keeps the portable C.
 * Opt-in microcontroller speed flags (off by default): -DKT_CHIP_FAST (zero extra RAM), -DKT_HOT_SRAM=1 (keep hottest decoder weights in internal SRAM, +39,360 B RAM; =2 for +78,720 B), -DKT_ARM_DSP (Cortex-M4/M7/M33 SMLAD, Cortex-M55/M85 Helium), -DKT_RV32_FAST (32-bit RISC-V), -DKT_PSRAM_UNPACK (ESP32-P4 with >=256 KB L2; never on ESP32-S3),
 * -DKT_KEEP=1 or 2 (one or both decoder matrices stay unpacked in the chip's own RAM: +104,960 B each, +209,920 B each with KT_ARM_DSP on M4/M7/M33).
 * -DKT_ROW4 (ESP32-P4 and ESP32-S31, with -DKT_PIE_P4 -DKT_CHIP_FAST): four rows at a time, with a vector instruction that has never run on a real chip. Off unless you ask for it: please check the samples.
 * -DKT_NO_ROW4 (ESP32-S3, Cortex-M55/M85): one row at a time, as before 1.1.3. */
#define KT_VERSION "1.1.3"
#ifndef KT_MAX_TOK
#define KT_MAX_TOK 256          /* phonemes per piece; longer text is split at punctuation or a space */
#endif
#define KT_HOP 192
typedef void (*kt_sink)(const int16_t *pcm, int n, void *user);          /* up to 192 samples (8 ms) per call; with KT_DUAL it is called on the second core */
void kt_init(void);                                                        /* optional: unpack the tables at power-up, so that the first sentence does not wait for it */
void kt_speed(float speed);                                                 /* 1 = the voice's own timing (default), 2 = twice as fast. 0.5 to 2; beyond that it stays at 0.5 or 2, and 0 or less means 1.
                                                                              Also in the ESP32-C3 build. It counts from the next kt_say(); set it on the task that calls kt_say() */
/* Lines over 1,023 phoneme IDs (including spaces and the final mark, written or implied) fail before the first sample. */
int kt_say(const char *text, uint32_t seed, kt_sink out, void *user);      /* returns samples written, < 0 on error. A text without a mark at its end is read as if it had a full stop */
int kt_ids(const uint8_t *ids, int n, uint32_t seed, kt_sink out, void *user);
#ifdef KT_DUAL
void kt_fork(void (*job)(void *), void *arg);                              /* run job(arg) on the other core */
void kt_join(void);                                                        /* wait until it has finished */
#endif
#ifdef KT_DUMP
extern void kt_dump(const char *what, int row, const float *v, int n);
#endif
#ifdef KT_PROF
extern uint32_t kt_prof[16];
#endif
#endif
