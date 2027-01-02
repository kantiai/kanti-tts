/* Kanti Tiny voice engine 2 (see kt.h).
 *
 *   text -> g2p.c -> phoneme ids -> encoder passes -> durations
 *   then in tiles of KT_F frames, so the memory does not grow with the sentence:
 *     62.5 fps passes -> pitch, voicing -> 125 fps passes -> filter-shape coefficients             (kt_ids: the network half)
 *     -> harmonic and noise gains on the spectra of a pulse train and of noise -> overlap-add -> PCM   (synth_job: the sound half)
 *   With KT_DUAL the sound half of tile n runs on the second core while the first core computes tile n + 1.
 *
 * All tables are one stream (adaptive binary range coder), unpacked once into kt_ram: 3-bit weights as bit planes, 4-bit as nibbles, the rest as bytes.
 * Matrix products are int8 x int8 with exact int32 sums (the vector units of the ESP32-S3 and ESP32-P4 do 16 at a time); the rest is float32 (kt_math.inc). */
#include <string.h>
#if defined(KT_WASM_FAST) && KT_WASM_FAST && (!defined(__wasm_simd128__) || defined(KT_DUAL))
#error "KT_WASM_FAST requires single-thread SIMD128"
#endif
#if defined(KT_WASM_FAST) && !KT_WASM_FAST && !defined(KT_NO_FAST)
#define KT_NO_FAST
#endif
#ifdef KT_CHIP_FAST
#ifndef KT_OPT_SKIP
#define KT_OPT_SKIP 1
#endif
#ifndef KT_OPT_UNPACK
#define KT_OPT_UNPACK 1
#endif
#ifndef KT_OPT_LOOP
#define KT_OPT_LOOP 1
#endif
#endif
#include "kt.h"
#include "g2p.h"
#define NFFT 1024
#define NB 513
#define HOP 192
#define WIN 768
/* Computers, phones and browsers (-msimd128): the same arithmetic with SIMD, see kt_fast.inc. -DKT_NO_FAST turns it off */
#if !defined(KT_NO_FAST) && (defined(__x86_64__) || (defined(__aarch64__) && !defined(__AARCH64EB__)) || defined(__wasm_simd128__)) && (defined(__clang__) || __GNUC__ >= 9) \
    && !defined(KT_CHIP) && !defined(KT_CHIP_FAST) && !defined(KT_DUAL) && !defined(KT_PIE) && !defined(KT_PIE_P4) && !defined(KT_PSRAM_UNPACK) && !defined(KT_PSRAM_TABLES) && !defined(KT_TABLES) && (!defined(KT_F) || KT_F == 8)
#define KT_FAST
#endif
/* Cortex-M with the DSP instructions: kt_arm_fast.inc, with its own order of the weights in kt_ram */
#if defined(KT_CHIP_FAST) && defined(KT_ARM_DSP) && defined(__ARM_FEATURE_MVE)
#define KT_HELIUM
#elif defined(KT_CHIP_FAST) && defined(KT_ARM_DSP) && defined(__arm__) && defined(__ARM_FEATURE_DSP) && !defined(KT_TABLES) && !defined(KT_PSRAM_UNPACK) && !defined(KT_PSRAM_TABLES)
#define KT_ARM_FAST
#endif
#include "kt_math.inc"

typedef struct { uint32_t w; uint16_t s, b; float ss, bs; uint16_t in, out; uint8_t bits; } kt_lin;      /* places in kt_ram; ss: largest row scale; bs = 0: no bias */
typedef struct { uint16_t t; float dss, gs, bs, rs; uint8_t k, d, u; } kt_pass;                           /* t: tap scales, gain, offset, output gain, taps */
typedef struct { const kt_lin *up, *dn; const kt_pass *p; uint16_t g; float gs; uint8_t n, pad; } kt_stack;
#if defined(_MSC_VER) && !defined(__clang__) && !defined(__attribute__)
#define __attribute__(x)        /* cl takes the portable C, which does not need it */
#endif
#include KT_WEIGHTS
#ifndef KT_RAM_ATTR
#define KT_RAM_ATTR             /* where the unpacked tables live, e.g. EXT_RAM_BSS_ATTR for the S3's external memory (read at about 3 MB per second of speech) */
#endif
#ifdef KT_TABLES                /* a file made by "make tables": the same bytes, read from flash. Saves 237,936 bytes of RAM and the unpacking at the start */
static const uint8_t kt_ram[KT_RAM + 32] __attribute__((aligned(16))) = {
#include KT_TABLES
};
#else
static uint8_t kt_ram[KT_RAM + 32] KT_RAM_ATTR __attribute__((aligned(16)));
#endif

#if defined(KT_PROF) && defined(__riscv)
#include "esp_cpu.h"
uint32_t kt_prof[16];
#define PF(k, ...) do { const uint32_t c_ = esp_cpu_get_cycle_count(); __VA_ARGS__; kt_prof[k] += esp_cpu_get_cycle_count() - c_; } while (0)
#elif defined(KT_PROF)
uint32_t kt_prof[16]; static uint32_t cc(void) { uint32_t c; __asm__ volatile("rsr.ccount %0" : "=r"(c)); return c; }
#define PF(k, ...) do { uint32_t c_ = cc(); __VA_ARGS__; kt_prof[k] += (cc() - c_) % 499990u; } while (0)      /* the simulator's esp32s3 board now and then jumps its clock by 500,000 ticks */
#else
#define PF(k, ...) do { __VA_ARGS__; } while (0)
#endif
#if defined(__GNUC__) && !defined(__clang__)
#define COLD __attribute__((noinline, optimize("Os")))
#else
#define COLD
#endif
#define KT_NC (KT_RH + KT_RN + KT_RP)
#ifndef KT_F
#define KT_F 8                  /* tile: 125 fps frames per step (even) */
#endif
#define KW (KT_F + 1)           /* rows a tile can hold (the last tile carries frame T) */
#define P16(n) (((n) + 15) & ~15)
#define MX(a, b) ((a) > (b) ? (a) : (b))
#define NF (KT_DA + 2 + KT_NW)
#define EMAX P16(MX(KT_EP, MX(KT_EA, KT_ED)))
#define DMAX P16(MX(KT_DP + 4, MX(NF, KT_DD)))

#ifdef KT_TICK
extern void kt_tick(void);
#define TICK() kt_tick()
#else
#define TICK() (void)0
#endif

#if !defined(KT_TABLES) && !defined(KT_FAST)
/* ---- the table stream: every value is a walk down a binary tree of adaptive probabilities */
static struct { const uint8_t *p; uint32_t r, c; } Z;
static COLD int zsym(int bits, uint16_t *t) {
    int n = 1;
    for (int i = 0; i < bits; i++) {
        uint16_t *q = t + 2 * n; const uint32_t x = (Z.r >> 16) * (((uint32_t)q[0] + q[1]) >> 1);
        if (Z.c < x) { Z.r = x; n *= 2; q[0] += (65535 - q[0]) >> 5; q[1] += (65535 - q[1]) >> 7; } else { Z.c -= x; Z.r -= x; n = 2 * n + 1; q[0] -= q[0] >> 5; q[1] -= q[1] >> 7; }
        while (Z.r < 1u << 24) { Z.r <<= 8; Z.c = Z.c << 8 | *Z.p++; }
    }
    return n - (1 << bits);
}
#ifdef KT_ARM_FAST
static COLD void arm_put(uint8_t *o, int bits, int i, int v);
#endif
static COLD void unpack_all(void) {
    uint16_t *t = (uint16_t *)(void *)g_fr;                                                           /* 512 probabilities; the FFT buffer is free at this point */
    Z.p = kt_z; Z.r = 0xFFFFFFFFu; Z.c = 0; for (int i = 0; i < 4; i++) Z.c = Z.c << 8 | *Z.p++;
    memset(kt_ram, 0, sizeof kt_ram);
    for (const kt_seg *s = kt_segs; s->bits; s++) {
        uint8_t *o = kt_ram + s->at; if (s->fresh) for (int i = 0; i < 1024; i++) t[i] = 32768;
        const int st = P16(s->in);
        for (int r = 0; r < s->out; r++, TICK()) for (int i = 0; i < st; i++) {
            if (s->bits > 4 && i >= s->in) break;
            const int v = i < s->in ? zsym(s->bits, t) : 1 << (s->bits - 1);
#ifdef KT_ARM_FAST
            if (s->bits < 5) { arm_put(o, s->bits, r * st + i, v); continue; }
#endif
            if (s->bits == 3) { const int k = r * st + i, a = k & 15, g = k >> 4 & 7; uint8_t *b = o + (k >> 7) * 48; b[(g >> 2) * 16 + a] |= (uint8_t)((v & 3) << (2 * (g & 3))); b[32 + a] |= (uint8_t)((v >> 2) << g); }
            else if (s->bits == 4) { const int k = r * st + i; o[(k >> 5) * 16 + (k & 15)] |= (uint8_t)(v << (k >> 2 & 4)); }
            else o[r * s->in + i] = (uint8_t)(v - (1 << (s->bits - 1)));
        }
    }
}
#endif

/* ---- matrix products */
#ifdef KT_ARM_FAST
typedef struct { int8_t xq[4 * EMAX], row[P16(KT_DP)]; float sx[KW]; } kt_wk __attribute__((aligned(16)));      /* two rows of weights as 16-bit pairs */
#elif defined(KT_CHIP_FAST)
typedef struct { int8_t xq[KW * EMAX], row[8 * EMAX + 16]; float sx[KW]; } kt_wk __attribute__((aligned(16)));      /* the vector unit wants 16-byte places, and reads 16 bytes past a row */
#else
typedef struct { int8_t xq[KW * EMAX], row[8 * EMAX + 128]; float sx[KW]; } kt_wk __attribute__((aligned(16)));      /* scratch of one core; the vector unit wants 16-byte places */
#endif
static kt_wk g_wk;
#ifdef KT_DUAL
static kt_wk g_wk2;
#else
#define g_wk2 g_wk
#endif
#if defined(KT_PIE_P4) && defined(KT_ROW4) && !defined(KT_CHIP_FAST)
#error "KT_ROW4 needs KT_CHIP_FAST"
#endif
/* ESP32-P4 and S31: only with -DKT_ROW4, because its instruction esp.vmulas.s8.xacc.ld.xp has never run on a real chip. Without it dot8() does every row, as in 1.0.1 to 1.1.2 */
#if defined(KT_CHIP_FAST) && !defined(KT_NO_ROW4) && (defined(KT_PIE) || defined(KT_HELIUM) || (defined(KT_PIE_P4) && defined(KT_ROW4)))
/* row4(): one row of weights times four rows of inputs that lie st bytes apart, to four floats that lie ys apart: sum * (sx * s) + b. A function of its own, so that the registers suffice.
 * c5 and c3: how many groups of five and of three blocks of 16 the row has (Helium: c5 blocks) */
#undef KT_ROW4
#define KT_ROW4
typedef struct { int st, c5, c3, ys; float s, b; } kt_row;
#define ROW4_OUT(A, B, C, D) do { const float s_ = R->s, b_ = R->b; const int ys_ = R->ys; \
        y[0] = (float)(A) * (sx[0] * s_) + b_; y += ys_; y[0] = (float)(B) * (sx[1] * s_) + b_; y += ys_; y[0] = (float)(C) * (sx[2] * s_) + b_; y += ys_; y[0] = (float)(D) * (sx[3] * s_) + b_; } while (0)
#else
#undef KT_ROW4
#endif
#if defined(KT_PIE)
static const uint8_t KM[5][16] __attribute__((aligned(16))) = {{3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3}, {4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4}, {15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15}, {8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8}, {0}};
#ifdef KT_OPT_UNPACK
static void planes(const uint8_t *b, int8_t *o, int n) {      /* n blocks of 128 3-bit weights (48 bytes) -> int8; 3 ssai per block */
    const uint8_t *m = KM[0]; __asm__ volatile("ee.vld.128.ip q6, %0, 16\n ee.vld.128.ip q7, %0, 0\n" : "+r"(m));
#define PL_OUT(L, H) "ee.andq q3, " L ", q6\n ee.andq q4, " H ", q7\n ee.orq q3, q3, q4\n ee.vsubs.s8 q3, q3, q7\n ee.vst.128.ip q3, %1, 16\n"
    while (n--) __asm__ volatile(
        "ee.vld.128.ip q0, %0, 16\n ee.vld.128.ip q1, %0, 16\n ee.vld.128.ip q2, %0, 16\n"
        "ssai 2\n"
        "ee.vsl.32 q4, q2\n" PL_OUT("q0", "q4")
        "ssai 1\n"
        "ee.vsl.32 q4, q2\n ee.vsr.32 q5, q2\n"
        "ssai 2\n"
        "ee.vsr.32 q0, q0\n" PL_OUT("q0", "q4")
        "ee.vsr.32 q0, q0\n" PL_OUT("q0", "q2")
        "ee.vsr.32 q0, q0\n" PL_OUT("q0", "q5")
        "ee.vsr.32 q2, q2\n" PL_OUT("q1", "q2")
        "ee.vsr.32 q1, q1\n ee.vsr.32 q5, q5\n" PL_OUT("q1", "q5")
        "ee.vsr.32 q1, q1\n ee.vsr.32 q2, q2\n" PL_OUT("q1", "q2")
        "ee.vsr.32 q1, q1\n ee.vsr.32 q5, q5\n" PL_OUT("q1", "q5")
        : "+r"(b), "+r"(o) :: "memory");
#undef PL_OUT
}
#else
static void planes(const uint8_t *b, int8_t *o, int n) {      /* n blocks of 128 3-bit weights (48 bytes) -> int8 */
    const uint8_t *m = KM[0]; __asm__ volatile("ee.vld.128.ip q6, %0, 16\n ee.vld.128.ip q7, %0, 0\n" : "+r"(m));
#define PL(S, C, T) "movi.n a8, " #S "\n wsr.sar a8\n ee.vsr.32 q3, q0\n movi.n a8, " #C "\n wsr.sar a8\n ee.andq q3, q3, q6\n " T " q4, q2\n ee.andq q4, q4, q7\n ee.orq q3, q3, q4\n ee.vsubs.s8 q3, q3, q7\n ee.vst.128.ip q3, %1, 16\n"
    while (n--) __asm__ volatile("ee.vld.128.ip q0, %0, 16\n ee.vld.128.ip q1, %0, 16\n ee.vld.128.ip q2, %0, 16\n"
        PL(0, 2, "ee.vsl.32") PL(2, 1, "ee.vsl.32") PL(4, 0, "ee.vsr.32") PL(6, 1, "ee.vsr.32") "mv.qr q0, q1\n" PL(0, 2, "ee.vsr.32") PL(2, 3, "ee.vsr.32") PL(4, 4, "ee.vsr.32") PL(6, 5, "ee.vsr.32") : "+r"(b), "+r"(o) :: "a8", "memory");
}
#endif
static void nibbles(const uint8_t *b, int8_t *o, int n) {     /* n blocks of 32 4-bit weights (16 bytes) -> int8 */
#ifdef KT_OPT_UNPACK
    const uint8_t *m = KM[2]; __asm__ volatile("ee.vld.128.ip q6, %0, 16\n ee.vld.128.ip q7, %0, 0\n ssai 4\n" : "+r"(m));
#else
    const uint8_t *m = KM[2]; __asm__ volatile("ee.vld.128.ip q6, %0, 16\n ee.vld.128.ip q7, %0, 0\n movi.n a8, 4\n wsr.sar a8\n" : "+r"(m) :: "a8");
#endif
    while (n--) __asm__ volatile("ee.vld.128.ip q0, %0, 16\n ee.vsr.32 q1, q0\n ee.andq q0, q0, q6\n ee.andq q1, q1, q6\n ee.vsubs.s8 q0, q0, q7\n ee.vsubs.s8 q1, q1, q7\n ee.vst.128.ip q0, %1, 16\n ee.vst.128.ip q1, %1, 16\n" : "+r"(b), "+r"(o) :: "memory");
}
static inline int32_t dot8(const int8_t *w, const int8_t *x, int c) {
    int32_t v; __asm__ volatile("ee.zero.accx\n ee.vld.128.ip q0, %1, 16\n loopnez %3, 1f\n ee.vld.128.ip q1, %2, 16\n ee.vmulas.s8.accx.ld.ip q0, %1, 16, q0, q1\n 1:\n rur.accx_0 %0\n" : "=r"(v), "+r"(w), "+r"(x) : "r"(c) : "memory"); return v;
}
#ifdef KT_ROW4
/* Five (or three) blocks of weights wait in registers while the inputs stream past, each multiply also loads, and no block is used right after its load,
 * which would cost a cycle (technical reference manual 1.7.1). The accumulator runs on; each sum is a difference of two of its values. */
static __attribute__((noinline)) void row4(const int8_t *w, const int8_t *x, const kt_row *R, const float *sx, float *y) {
    int32_t a = 0, b = 0, e = 0, f = 0, t; int ad = R->st - 48, back = 4 * R->st - 48, c5 = R->c5, c3 = R->c3;
#define MA(U, X, V) "ee.vmulas.s8.accx.ld.ip " U ", %[x], " X ", " V "\n"
#define MP(U, V) "ee.vmulas.s8.accx.ld.xp " U ", %[x], %[ad], " V "\n"
#define END(S) "rur.accx_0 %[t]\n add %[" S "], %[" S "], %[t]\n"
#define FIVE(S) MA("q0", "16", "q0, q2") MA("q1", "16", "q1, q3") MP("q0", "q0, q4") MA("q1", "-16", "q1, q5") MA("q0", "32", "q0, q6") END(S)
#define THREE(S) MP("q0", "q0, q2") MA("q1", "-16", "q1, q3") MA("q0", "32", "q0, q4") END(S)
#define FIRST "ee.vld.128.ip q0, %[x], 16\n ee.vld.128.ip q1, %[x], 16\n"
#define WT(Q) "ee.vld.128.ip " Q ", %[w], 16\n"
    __asm__ volatile("ee.zero.accx\n movi %[t], 0\n beqz %[c5], 2f\n"
        "1:\n" WT("q2") WT("q3") WT("q4") WT("q5") WT("q6") FIRST FIVE("a") FIVE("b") FIVE("e") FIVE("f") "sub %[x], %[x], %[back]\n addi %[c5], %[c5], -1\n bnez %[c5], 1b\n"
        "2:\n beqz %[c3], 4f\n addi %[ad], %[ad], 32\n addi %[back], %[back], 32\n"
        "3:\n" WT("q2") WT("q3") WT("q4") FIRST THREE("a") THREE("b") THREE("e") THREE("f") "sub %[x], %[x], %[back]\n addi %[c3], %[c3], -1\n bnez %[c3], 3b\n"
        "4:\n"
        : [w] "+r"(w), [x] "+r"(x), [a] "+r"(a), [b] "+r"(b), [e] "+r"(e), [f] "+r"(f), [t] "=&r"(t), [ad] "+r"(ad), [back] "+r"(back), [c5] "+r"(c5), [c3] "+r"(c3) : : "memory");
#undef MA
#undef MP
#undef END
#undef FIVE
#undef THREE
#undef FIRST
#undef WT
    ROW4_OUT(a - f + t, b - a, e - b, f - e);
}
#endif
#elif defined(KT_PIE_P4)
#include "kt_p4.inc"
#elif defined(KT_HELIUM)
#include "kt_helium.inc"
#else
#ifdef KT_ARM_FAST
static inline int32_t dot8(const int8_t *w, const int8_t *x, int c) { int32_t a = 0; for (int i = 0; i < 16 * c; i++) a += (int32_t)w[i] * x[i]; return a; }      /* the two small matrices of 8 bits */
#else
#ifdef KT_OPT_UNPACK
/* SWAR 32-bit word-at-a-time unpack: reads each packed word once, 4 int8 lanes in parallel */
static void planes(const uint8_t *b, int8_t *o, int n) {
    const uint32_t *b32 = (const uint32_t *)(const void *)b;
    uint32_t *o32 = (uint32_t *)(void *)o;
    for (; n--; b32 += 12, o32 += 32) {
        for (int c = 0; c < 4; c++) {
            const uint32_t l0 = b32[c], l1 = b32[4 + c], nh = ~b32[8 + c];
            o32[0  + c] = (l0 & 0x03030303u)        | ((nh & 0x01010101u) * 0xFCu);
            o32[4  + c] = ((l0 >> 2) & 0x03030303u) | (((nh >> 1) & 0x01010101u) * 0xFCu);
            o32[8  + c] = ((l0 >> 4) & 0x03030303u) | (((nh >> 2) & 0x01010101u) * 0xFCu);
            o32[12 + c] = ((l0 >> 6) & 0x03030303u) | (((nh >> 3) & 0x01010101u) * 0xFCu);
            o32[16 + c] = (l1 & 0x03030303u)        | (((nh >> 4) & 0x01010101u) * 0xFCu);
            o32[20 + c] = ((l1 >> 2) & 0x03030303u) | (((nh >> 5) & 0x01010101u) * 0xFCu);
            o32[24 + c] = ((l1 >> 4) & 0x03030303u) | (((nh >> 6) & 0x01010101u) * 0xFCu);
            o32[28 + c] = ((l1 >> 6) & 0x03030303u) | (((nh >> 7) & 0x01010101u) * 0xFCu);
        }
    }
}
static void nibbles(const uint8_t *b, int8_t *o, int n) {
    const uint32_t *b32 = (const uint32_t *)(const void *)b;
    uint32_t *o32 = (uint32_t *)(void *)o;
    for (; n--; b32 += 4, o32 += 8) {
        for (int c = 0; c < 4; c++) {
            const uint32_t x = b32[c], nx = ~x;
            o32[c]     = (x & 0x07070707u)        | (((nx >> 3) & 0x01010101u) * 0xF8u);
            o32[4 + c] = ((x >> 4) & 0x07070707u) | (((nx >> 7) & 0x01010101u) * 0xF8u);
        }
    }
}
#else
static void planes(const uint8_t *b, int8_t *o, int n) { for (; n--; b += 48) for (int g = 0; g < 8; g++) for (int a = 0; a < 16; a++) *o++ = (int8_t)(((b[(g >> 2) * 16 + a] >> (2 * (g & 3)) & 3) | (b[32 + a] >> g & 1) << 2) - 4); }
static void nibbles(const uint8_t *b, int8_t *o, int n) { for (; n--; b += 16) for (int g = 0; g < 8; g += 4) for (int a = 0; a < 16; a++) *o++ = (int8_t)((b[a] >> g & 15) - 8); }
#endif
#if defined(KT_ARM_DSP)
#include "kt_arm_dsp.inc"
#else
static inline int32_t dot8(const int8_t *w, const int8_t *x, int c) { int32_t a = 0; for (int i = 0; i < 16 * c; i++) a += (int32_t)w[i] * x[i]; return a; }
#endif
#ifdef KT_RV32_FAST
#include "kt_rv32.inc"
#endif
#endif
#endif
#ifdef KT_CHIP_FAST
typedef union { float f; int32_t i; } kt_fi;
#ifdef __XTENSA__               /* gcc would go through the stack */
static inline int32_t f_bits(float f) { int32_t i; __asm__("rfr %0, %1" : "=a"(i) : "f"(f)); return i; }
#else
static inline int32_t f_bits(float f) { const kt_fi u = {f}; return u.i; }
#endif
/* The largest absolute value of a row. The step that makes a row finds it on the way (kt_top), so quant() need not read the row twice; 0: not known.
 * Without a maximum instruction for floats it is compared as a whole number: for floats from 0 up the order is the same. */
#if defined(__riscv_flen) || (defined(__ARM_FP) && (__ARM_ARCH >= 8 || (__ARM_FP & 8)))      /* Arm: FPv5, which a Cortex-M4 has not */
typedef float kt_max;
#define MAX0 1e-20f
#define MAXV(m, v) ((m) = __builtin_fmaxf(m, v))
#define MAXA(m, v) ((m) = __builtin_fmaxf(m, __builtin_fabsf(v)))
#define MAXF(m) (m)
#else
typedef int32_t kt_max;
#define MAX0 0x1E3CE508         /* 1e-20 */
#define MAXV(m, v) do { const int32_t i_ = f_bits(v); if (i_ > m) m = i_; } while (0)
#define MAXA(m, v) do { const int32_t i_ = f_bits(v) & 0x7FFFFFFF; if (i_ > m) m = i_; } while (0)
static inline float max_f(int32_t m) { kt_fi u; u.i = m; return u.f; }
#define MAXF(m) max_f(m)
#endif
static float kt_top[KW];
#define TOPS kt_top
static inline float row_top(const float *x, int n) { kt_max m = MAX0; for (int i = 0; i < n; i++) MAXA(m, x[i]); return MAXF(m); }
#else
#define TOPS NULL
#endif
#ifdef KT_CHIP_FAST
typedef uint32_t __attribute__((may_alias)) kt_bits;
/* f_gelu() over a row, with one test in place of two: is the number, as bits without its sign, below 6.0. Returns the largest value if that is also the largest absolute one:
 * GELU never goes below -0.17, so it is from 0.25 on. Else 0 */
static float gelu_row(float *h, int n) {
    kt_max m = MAX0;
#ifdef KT_PIE
    /* as the C below, 18 instructions a number; the rare ones from 6 up and from -6 down wait behind the loop */
    const float c6 = 6.0f, c64 = 64.0f; const uint32_t lim = 0x81800000u; int k, t;
    __asm__ volatile("loopnez %[n], 4f\n l32i %[k], %[h], 0\n add %[t], %[k], %[k]\n bgeu %[t], %[lim], 5f\n wfr f0, %[k]\n add.s f0, f0, %[c6]\n mul.s f0, f0, %[c64]\n trunc.s %[k], f0, 0\n"
        " addx4 %[t], %[k], %[g]\n lsi f1, %[t], 0\n lsi f2, %[t], 4\n float.s f3, %[k], 0\n sub.s f2, f2, f1\n sub.s f0, f0, f3\n mul.s f0, f0, f2\n add.s f0, f0, f1\n rfr %[k], f0\n"
        "3:\n max %[m], %[m], %[k]\n s32i %[k], %[h], 0\n addi %[h], %[h], 4\n"
        "4:\n j 6f\n"
        "5:\n bgez %[k], 3b\n movi %[k], 0\n j 3b\n"
        "6:\n" : [h] "+r"(h), [m] "+r"(m), [k] "=&r"(k), [t] "=&r"(t) : [n] "r"(n), [lim] "r"(lim), [g] "r"(g_gelu), [c6] "f"(c6), [c64] "f"(c64) : "f0", "f1", "f2", "f3", "memory");
    n = 0;
#endif
    for (; n > 0; n--, h++) {
        const uint32_t k = *(const kt_bits *)(const void *)h; const float u = *h;
        if (k << 1 < 0x81800000u) { const float t = (u + 6.0f) * 64.0f; const int i = (int)t; const float *g = g_gelu + i, a = g[0], v = a + (t - (float)i) * (g[1] - a); *h = v; MAXV(m, v); }
        else if (k >> 31) *h = 0.0f; else MAXV(m, u);
    }
    const float top = MAXF(m); return top >= 0.25f ? top : 0.0f;
}
#endif
/* to 8 bits; tops (may be NULL): what is known of the largest values */
static void quant(kt_wk *K, const float *X, int J, int n, int xs, const float *tops) {
    const int st = P16(n);
    for (int j = 0; j < J; j++) {
        const float *x = X + j * xs; int8_t *q = K->xq + j * st;
#ifdef KT_CHIP_FAST
        int i = 0; const float m = tops && tops[j] != 0.0f ? tops[j] : row_top(x, n);
#else
        (void)tops; float m = 1e-20f; int i = 0; for (i = 0; i < n; i++) { const float a = f_abs(x[i]); if (a > m) m = a; }
#endif
        const float inv = 127.0f * f_recip(m);
#ifdef KT_CHIP_FAST
        /* four at a time, so that no step waits for the one before */
#ifdef KT_PIE
        { const float *p = x; int8_t *o = q; int t; const float c = 12582912.0f;
#define Q4(A) A("f0", "0", "0") A("f1", "4", "1") A("f2", "8", "2") A("f3", "12", "3")
#define QL(F, B, I) " lsi " F ", %[p], " B "\n"
#define QM(F, B, I) " mul.s " F ", " F ", %[v]\n"
#define QA(F, B, I) " add.s " F ", " F ", %[c]\n"
#define QS(F, B, I) " rfr %[t], " F "\n s8i %[t], %[o], " I "\n"
          __asm__ volatile("loopnez %[n], 1f\n" Q4(QL) Q4(QM) Q4(QA) Q4(QS) " addi %[p], %[p], 16\n addi %[o], %[o], 4\n 1:\n" : [p] "+r"(p), [o] "+r"(o), [t] "=&r"(t) : [n] "r"(n >> 2), [v] "f"(inv), [c] "f"(c) : "f0", "f1", "f2", "f3", "memory"); i = n & ~3; }
#else
        for (i = 0; i + 4 <= n; i += 4) {
            const float a = x[i] * inv, b = x[i + 1] * inv, c = x[i + 2] * inv, d = x[i + 3] * inv, e = a + 12582912.0f, f = b + 12582912.0f, g = c + 12582912.0f, h = d + 12582912.0f;
            q[i] = (int8_t)f_bits(e); q[i + 1] = (int8_t)f_bits(f); q[i + 2] = (int8_t)f_bits(g); q[i + 3] = (int8_t)f_bits(h);
        }
#endif
        for (; i < n; i++) q[i] = (int8_t)f_bits(x[i] * inv + 12582912.0f);
#else
        for (i = 0; i < n; i++) { union { float f; int32_t i; } v; v.f = x[i] * inv + 12582912.0f; q[i] = (int8_t)v.i; }
#endif
        for (; i < st; i++) q[i] = 0;
        K->sx[j] = m * (1.0f / 127.0f);
    }
}
#ifdef KT_CHIP_FAST
/* f_exp(k * -0.0288811325f) for the k of this voice, k < 102: every row of every product needs one */
static const float kt_sc[102] = {
    1.0f, 0.971531928f, 0.9438743f, 0.917004049f, 0.890898705f, 0.865536571f, 0.840896368f, 0.816957653f, 0.793700337f, 0.771104991f, 0.74915278f, 0.727825224f,
    0.707104445f, 0.686976075f, 0.667419493f, 0.648419559f, 0.629960418f, 0.612026751f, 0.594603539f, 0.577676356f, 0.561231017f, 0.545253873f, 0.529731512f, 0.51465112f,
    0.5f, 0.485765994f, 0.47193715f, 0.458502024f, 0.445449382f, 0.432768255f, 0.420448184f, 0.408478826f, 0.396850139f, 0.385552496f, 0.37457639f, 0.363912612f,
    0.353552759f, 0.343488097f, 0.333709747f, 0.32420975f, 0.314980209f, 0.306013376f, 0.297301769f, 0.288838148f, 0.280615509f, 0.272626966f, 0.264865786f, 0.25732556f,
    0.25f, 0.242883012f, 0.23596859f, 0.229251012f, 0.222724661f, 0.216384143f, 0.210224092f, 0.204239398f, 0.198425084f, 0.192776248f, 0.18728818f, 0.181956291f,
    0.176776111f, 0.171744049f, 0.166854888f, 0.16210489f, 0.157490104f, 0.153006688f, 0.148650885f, 0.144419074f, 0.140307769f, 0.136313468f, 0.132432878f, 0.128662765f,
    0.125f, 0.121441506f, 0.117984317f, 0.114625506f, 0.111362331f, 0.108192071f, 0.105112031f, 0.102119699f, 0.0992125422f, 0.0963881463f, 0.0936441049f, 0.0909781456f,
    0.0883881897f, 0.0858720243f, 0.0834274292f, 0.0810524449f, 0.0787450522f, 0.0765033439f, 0.0743254572f, 0.072209537f, 0.0701538846f, 0.0681567416f, 0.066216439f, 0.0643313825f,
    0.0625f, 0.0607207529f, 0.0589921586f, 0.0573127531f, 0.0556811765f, 0.0540960468f,
};
static inline float scale(uint32_t at, int i) { const unsigned k = kt_ram[at + (uint32_t)i] ^ 128u; return k < 102 ? kt_sc[k] : f_exp((float)k * -0.0288811325f); }
#else
static inline float scale(uint32_t at, int i) { return f_exp((float)(kt_ram[at + i] ^ 128) * -0.0288811325f); }      /* 2^(-k/24) */
#endif
#if defined(KT_HOT_SRAM) && !KT_HOT_SRAM
#undef KT_HOT_SRAM
#endif
#if defined(KT_HOT_SRAM) && !defined(KT_TABLES) && !defined(KT_PSRAM_UNPACK)
#define KT_HOT_ONE (P16(KT_DD) * KT_ED * 3 / 8)
#if KT_HOT_SRAM >= 2
static uint8_t kt_hot[2 * KT_HOT_ONE] __attribute__((aligned(16)));
#else
static uint8_t kt_hot[KT_HOT_ONE] __attribute__((aligned(16)));
#endif
static inline const uint8_t *kt_wptr(const kt_lin *l) {
    if (l == &kt_d_up[0]) return kt_hot;
#if KT_HOT_SRAM >= 2
    if (l == &kt_d_dn[0]) return kt_hot + KT_HOT_ONE;
#endif
    return kt_ram + l->w;
}
#define KT_WPTR(l) kt_wptr(l)
#else
#define KT_WPTR(l) (kt_ram + (l)->w)
#endif
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
#include "kt_psram.inc"
#endif
#ifdef KT_ARM_FAST
#include "kt_arm_fast.inc"
#endif
/* -DKT_KEEP=1 or 2: one or both matrices of the decoder, which runs six times a tile, stay unpacked. 104,960 bytes each (Cortex-M4, M7, M33: 209,920), in the chip's own RAM:
 * give the place with KT_KEEP_ATTR if need be. External memory is too slow for it on an ESP32-S3 */
#if defined(KT_KEEP) && KT_KEEP
#if !defined(KT_CHIP_FAST) || defined(KT_RV32_FAST) || defined(KT_PSRAM_UNPACK)
#error "KT_KEEP needs KT_CHIP_FAST, and goes with neither KT_RV32_FAST nor KT_PSRAM_UNPACK"
#endif
#ifndef KT_KEEP_ATTR
#define KT_KEEP_ATTR
#endif
#define KEEP1 (KT_ED * P16(KT_DD))
#ifdef KT_ARM_FAST
typedef int16_t kt_kept;
#else
typedef int8_t kt_kept;
#endif
static kt_kept kt_keep[KT_KEEP > 1 ? 2 : 1][KEEP1] KT_KEEP_ATTR __attribute__((aligned(16)));
static const kt_kept *kept(const kt_lin *l) { return l == &kt_d_up[0] ? kt_keep[0] : KT_KEEP > 1 && l == &kt_d_dn[0] ? kt_keep[sizeof kt_keep / sizeof *kt_keep - 1] : NULL; }
static void keep_init(void) {
    for (int i = 0; i < (KT_KEEP > 1 ? 2 : 1); i++) {
        const uint8_t *w = kt_ram + (i ? kt_d_dn : kt_d_up)[0].w;
#ifdef KT_ARM_FAST
        arm_rows3((const kt_u32 *)(const void *)w, (kt_u32 *)(void *)kt_keep[i], KEEP1 / 32);
#else
        planes(w, kt_keep[i], KEEP1 / 128);
#endif
    }
}
#else
#define kept(l) NULL
#endif
/* Y[j] = W X[j] + b for J rows. X may be used up: no caller reads it again, but for the 8-bit matrices. Matrix rows are unpacked in groups that fill whole vector blocks */
#ifdef KT_ARM_FAST
static void arm_lin(kt_wk *K, const kt_lin *l, const float *Xc, int J, int xs, float *Y, int ys, const float *tops) {
    const int n = l->in, st = P16(n), c = st >> 4, three = l->bits == 3, two = three && (st & 16) ? 2 : 1, bias = three ? 4 : 8;
    float *X = (float *)(uintptr_t)Xc; kt_arm F; F.step = xs; F.c = c; F.ys = ys; kt_u32 *buf = (kt_u32 *)(void *)K; const kt_u32 *w = (const kt_u32 *)(const void *)KT_WPTR(l), *const keep = (const kt_u32 *)(const void *)kept(l);
    for (int j = 0; j < J; j++) F.off[j] = -bias * arm_quant(X + j * xs, n, st, tops && tops[j] != 0.0f ? tops[j] : row_top(X + j * xs, n), F.sx + j);
    for (int o = 0; o < l->out; o++) {
        const kt_u32 *row = keep ? keep + o * (st >> 1) : buf + (o & (two - 1)) * (st >> 1);
        if (row == buf) PF(1, w = three ? arm_rows3(w, buf, two * st >> 5) : arm_rows4(w, buf, st >> 3));
        const float s = l->s == 0xFFFF ? l->ss : scale(l->s, o) * l->ss, b = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o] * l->bs : 0.0f;
        const kt_u32 *x = (const kt_u32 *)(const void *)X; float *y = Y + o; int j = 0;
        F.s = s; F.b = b;
        for (; j + 4 <= J; j += 4, x += 4 * xs, y += 4 * ys) arm_row4(row, x, &F, j, y);
        for (; j < J; j++, x += xs, y += ys) *y = (float)arm_dot1(row, x, c, F.off[j]) * (F.sx[j] * s) + b;
    }
}
#endif
static void lin(kt_wk *K, const kt_lin *l, const float *X, int J, int xs, float *Y, int ys, const float *tops) {
#ifdef KT_ARM_FAST
    if (l->bits != 8) { arm_lin(K, l, X, J, xs, Y, ys, tops); return; }
#endif
    const int st = P16(l->in), blk = l->bits == 3 ? 128 : 32; int g = 1; while (g * st & (blk - 1)) g *= 2;
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    const kt_ps_lin *pl = kp_find_lin(l);
#endif
#if defined(KT_HAVE_RV32_FAST)
    /* Process in chunks that fit packed int32 pairs inside K->xq (4 frames max when st > 368).
     * 2-row x 4-frame inner loop reuses each packed input word across 2 rows and 4 frames. */
    if (l->bits != 8 && J >= 2) {
        int jbase = 0;
        while (jbase < J) {
            int jm = J - jbase;
            while (jm > 2 && (jm >> 1) * 4 * st + (jm & 1) * st > (int)sizeof(K->xq)) jm -= 2;
            PF(0, quant(K, X + jbase * xs, jm, l->in, xs, tops ? tops + jbase : NULL));
            kt_rv32_pack_xq(K->xq, jm, st);
            const uint8_t *w = KT_WPTR(l); const int8_t *row = K->row;
            const int c = st >> 4;
            int o = 0;
            for (; o + 1 < l->out; o += 2) {
                const int8_t *r0, *r1;
#if defined(KT_PSRAM_UNPACK)
                r0 = pl->w + (size_t)o * (size_t)st; r1 = r0 + st;
#else
                if (g == 1) {
                    const int n = 2 * st / blk;
                    PF(1, l->bits == 3 ? planes(w, K->row, n) : nibbles(w, K->row, n));
                    w += n * (l->bits == 3 ? 48 : 16);
                    r0 = K->row; r1 = K->row + st;
                } else {
                    if (!(o & (g - 1))) { row = K->row; const int n = g * st / blk; PF(1, l->bits == 3 ? planes(w, K->row, n) : nibbles(w, K->row, n)); w += n * (l->bits == 3 ? 48 : 16); }
                    r0 = row; r1 = row + st; row += 2 * st;
                }
#endif
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
                const float s0 = pl->sc[o], b0 = pl->bi ? pl->bi[o] : 0.0f;
                const float s1 = pl->sc[o + 1], b1 = pl->bi ? pl->bi[o + 1] : 0.0f;
#else
                const float s0 = l->s == 0xFFFF ? l->ss : scale(l->s, o) * l->ss, b0 = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o] * l->bs : 0.0f;
                const float s1 = l->s == 0xFFFF ? l->ss : scale(l->s, o + 1) * l->ss, b1 = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o + 1] * l->bs : 0.0f;
#endif
                float *y = Y + jbase * ys + o;
                int j = 0;
                const int32_t *px = (const int32_t *)(const void *)K->xq;
                for (; j + 4 <= jm; j += 4, y += 4 * ys, px += 2 * st) {
                    int32_t d[8]; kt_rv32_dot2x4(r0, r1, px, px + st, c, d);
                    y[0] = (float)d[0] * (K->sx[j] * s0) + b0;
                    y[ys] = (float)d[1] * (K->sx[j + 1] * s0) + b0;
                    y[2 * ys] = (float)d[2] * (K->sx[j + 2] * s0) + b0;
                    y[3 * ys] = (float)d[3] * (K->sx[j + 3] * s0) + b0;
                    y[1] = (float)d[4] * (K->sx[j] * s1) + b1;
                    y[ys + 1] = (float)d[5] * (K->sx[j + 1] * s1) + b1;
                    y[2 * ys + 1] = (float)d[6] * (K->sx[j + 2] * s1) + b1;
                    y[3 * ys + 1] = (float)d[7] * (K->sx[j + 3] * s1) + b1;
                }
                for (; j + 2 <= jm; j += 2, y += 2 * ys, px += st) {
                    int32_t d[4]; kt_rv32_dot2x2(r0, r1, px, c, d);
                    y[0] = (float)d[0] * (K->sx[j] * s0) + b0;
                    y[ys] = (float)d[1] * (K->sx[j + 1] * s0) + b0;
                    y[1] = (float)d[2] * (K->sx[j] * s1) + b1;
                    y[ys + 1] = (float)d[3] * (K->sx[j + 1] * s1) + b1;
                }
                if (j < jm) {
                    y[0] = (float)dot8(r0, (const int8_t *)(const void *)px, c) * (K->sx[j] * s0) + b0;
                    y[1] = (float)dot8(r1, (const int8_t *)(const void *)px, c) * (K->sx[j] * s1) + b1;
                }
            }
            if (o < l->out) {
                const int8_t *r0;
#if defined(KT_PSRAM_UNPACK)
                r0 = pl->w + (size_t)o * (size_t)st;
#else
                if (!(o & (g - 1))) { row = K->row; const int n = g * st / blk; PF(1, l->bits == 3 ? planes(w, K->row, n) : nibbles(w, K->row, n)); w += n * (l->bits == 3 ? 48 : 16); }
                r0 = row;
#endif
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
                const float s = pl->sc[o], b = pl->bi ? pl->bi[o] : 0.0f;
#else
                const float s = l->s == 0xFFFF ? l->ss : scale(l->s, o) * l->ss, b = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o] * l->bs : 0.0f;
#endif
                float *y = Y + jbase * ys + o;
                int j = 0;
                const int32_t *px = (const int32_t *)(const void *)K->xq;
                for (; j + 4 <= jm; j += 4, y += 4 * ys, px += 2 * st) {
                    int32_t d[4]; kt_rv32_dot1x4(r0, px, px + st, c, d);
                    y[0] = (float)d[0] * (K->sx[j] * s) + b;
                    y[ys] = (float)d[1] * (K->sx[j + 1] * s) + b;
                    y[2 * ys] = (float)d[2] * (K->sx[j + 2] * s) + b;
                    y[3 * ys] = (float)d[3] * (K->sx[j + 3] * s) + b;
                }
                for (; j + 2 <= jm; j += 2, y += 2 * ys, px += st) {
                    int32_t d[2]; kt_rv32_dot1x2(r0, px, c, d);
                    y[0] = (float)d[0] * (K->sx[j] * s) + b;
                    y[ys] = (float)d[1] * (K->sx[j + 1] * s) + b;
                }
                if (j < jm) *y = (float)dot8(r0, (const int8_t *)(const void *)px, c) * (K->sx[j] * s) + b;
            }
            jbase += jm;
        }
        return;
    }
#endif
#if defined(KT_HAVE_ARM_DSP)
    const int c = st >> 4;
    int jbase = 0;
    while (jbase < J) {
        int jm = J - jbase;
        while (jm > 1 && jm * st * 2 > (int)sizeof(K->xq)) jm--;
        PF(0, quant(K, X + jbase * xs, jm, l->in, xs, tops ? tops + jbase : NULL));
        kt_arm_expand_xq(K->xq, jm, st);
        const uint32_t *xq16 = (const uint32_t *)(const void *)K->xq;
        const int st16 = st >> 1; /* uint32 words per frame */
        const uint8_t *w = KT_WPTR(l); const int8_t *row = K->row;
        for (int o = 0; o < l->out; o++, row += st) {
#if defined(KT_PSRAM_UNPACK)
            row = pl->w + (size_t)o * (size_t)st;
#else
            if (l->bits == 8) row = (const int8_t *)w + o * st;
            else if (!(o & (g - 1))) { row = K->row; const int n = g * st / blk; PF(1, l->bits == 3 ? planes(w, K->row, n) : nibbles(w, K->row, n)); w += n * (l->bits == 3 ? 48 : 16); }
#endif
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
            const float s = pl->sc[o], b = pl->bi ? pl->bi[o] : 0.0f;
#else
            const float s = l->s == 0xFFFF ? l->ss : scale(l->s, o) * l->ss, b = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o] * l->bs : 0.0f;
#endif
            float *y = Y + jbase * ys + o; int j = 0;
            for (; j + 4 <= jm; j += 4, y += 4 * ys) {
                int32_t d[4];
                kt_arm_dot1x4_i16(row, xq16 + j * st16, xq16 + (j + 1) * st16, xq16 + (j + 2) * st16, xq16 + (j + 3) * st16, c, d);
                y[0] = (float)d[0] * (K->sx[j] * s) + b;
                y[ys] = (float)d[1] * (K->sx[j + 1] * s) + b;
                y[2 * ys] = (float)d[2] * (K->sx[j + 2] * s) + b;
                y[3 * ys] = (float)d[3] * (K->sx[j + 3] * s) + b;
            }
            for (; j + 2 <= jm; j += 2, y += 2 * ys) {
                int32_t d[2];
                kt_arm_dot1x2_i16(row, xq16 + j * st16, xq16 + (j + 1) * st16, c, d);
                y[0] = (float)d[0] * (K->sx[j] * s) + b;
                y[ys] = (float)d[1] * (K->sx[j + 1] * s) + b;
            }
            if (j < jm) *y = (float)kt_arm_dot1x1_i16(row, xq16 + j * st16, c) * (K->sx[j] * s) + b;
        }
        jbase += jm;
    }
    return;
#else
    PF(0, quant(K, X, J, l->in, xs, tops));
#ifndef KT_ARM_FAST
    const int8_t *const keep = kept(l);
#endif
#ifdef KT_ROW4
    kt_row R = {st, st / 16, 0, ys, 0.0f, 0.0f};
#ifndef KT_HELIUM
    R.c5 = st / 80; R.c3 = st / 16 - 5 * R.c5; while (R.c5 && R.c3 % 3) { R.c5--; R.c3 += 5; } R.c3 = R.c3 % 3 ? -1 : R.c3 / 3;      /* -1: no such sum, dot8() does it */
#endif
#endif
    const uint8_t *w = KT_WPTR(l); const int8_t *row = K->row;
#ifndef KT_ARM_FAST
    if (keep) row = keep;
#endif
    for (int o = 0; o < l->out; o++, row += st) {
#if defined(KT_PSRAM_UNPACK)
        row = pl->w + (size_t)o * (size_t)st;
#else
        if (l->bits == 8) row = (const int8_t *)w + o * st;
#ifndef KT_ARM_FAST
        else if (!keep && !(o & (g - 1))) { row = K->row; const int n = g * st / blk; PF(1, l->bits == 3 ? planes(w, K->row, n) : nibbles(w, K->row, n)); w += n * (l->bits == 3 ? 48 : 16); }
#endif
#endif
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
        const float s = pl->sc[o], b = pl->bi ? pl->bi[o] : 0.0f;
#else
        const float s = l->s == 0xFFFF ? l->ss : scale(l->s, o) * l->ss, b = l->bs != 0.0f ? (float)(int8_t)kt_ram[l->b + o] * l->bs : 0.0f;
#endif
        float *y = Y + o; const int8_t *x = K->xq;
#if defined(KT_OPT_LOOP) && !defined(KT_PIE) && !defined(KT_PIE_P4) && !defined(KT_HELIUM)
        int j = 0;
        for (; j + 4 <= J; j += 4, y += 4 * ys, x += 4 * st) {
            const int8_t *x0 = x, *x1 = x + st, *x2 = x + 2 * st, *x3 = x + 3 * st;
            int32_t a0 = 0, a1 = 0, a2 = 0, a3 = 0;
            for (int i = 0; i < st; i++) { const int32_t rv = row[i]; a0 += rv * x0[i]; a1 += rv * x1[i]; a2 += rv * x2[i]; a3 += rv * x3[i]; }
            y[0] = (float)a0 * (K->sx[j] * s) + b;
            y[ys] = (float)a1 * (K->sx[j + 1] * s) + b;
            y[2 * ys] = (float)a2 * (K->sx[j + 2] * s) + b;
            y[3 * ys] = (float)a3 * (K->sx[j + 3] * s) + b;
        }
        for (; j < J; j++, y += ys, x += st) *y = (float)dot8(row, x, st >> 4) * (K->sx[j] * s) + b;
#else
        int j = 0;
#ifdef KT_ROW4
        if (R.c3 >= 0) { R.s = s; R.b = b; for (; j + 4 <= J; j += 4, y += 4 * ys, x += 4 * st) row4(row, x, &R, K->sx + j, y); }
#endif
        for (; j < J; j++, y += ys, x += st) *y = (float)dot8(row, x, st >> 4) * (K->sx[j] * s) + b;
#endif
    }
#endif
}

/* ---- the passes. A pass keeps the last 2 * pad rows of its input, so it answers pad rows late. */
#ifndef KT_FAST
static void norm(float *x, int n) {
    float mu = 0.0f, v = 0.0f; const float r = f_recip((float)n); for (int i = 0; i < n; i++) mu += x[i]; mu *= r;
    for (int i = 0; i < n; i++) { const float d = x[i] - mu; x[i] = d; v += d * d; } v = f_rsqrt(v * r + 1e-6f); for (int i = 0; i < n; i++) x[i] *= v;
}
#endif
static float g_h[KW * EMAX], g_t[KW * DMAX];
#ifndef KT_FAST
static void run_pass(const kt_stack *S, const kt_pass *p, const float *x, float *y, int J, int D) {      /* rows x[-pad .. J-1+pad] are readable */
    const int k = p->k, c = k / 2; const uint8_t *q = kt_ram + p->t; const int8_t *g = (const int8_t *)q + D, *bi = g + D, *re = bi + D, *w = re + D;
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    const kt_ps_pass *pp = kp_find_pass(p);
    const float *ts = pp->ts;
#else
#ifdef KT_CHIP_FAST
    float *ts = g_h;                                                     /* g_h is free until the first matrix product */
#else
    float ts[DMAX];
#endif
    for (int i = 0; i < D; i++) ts[i] = scale(p->t, i) * p->dss;
#endif
#ifdef KT_OPT_LOOP
    const int dD = p->d * D; const float *x0 = x - c * dD;
    PF(2, for (int i = 0; i < D; i++) {
        const int8_t *a = w + i * k; const float tsi = ts[i]; const float *xi = x0 + i; float *ti = g_t + i;
        if (k == 7) {
            const float a0 = (float)a[0], a1 = (float)a[1], a2 = (float)a[2], a3 = (float)a[3], a4 = (float)a[4], a5 = (float)a[5], a6 = (float)a[6];
            for (int j = 0; j < J; j++, xi += D, ti += D) {
                float v = a0 * xi[0] + a1 * xi[dD]; v += a2 * xi[2 * dD]; v += a3 * xi[3 * dD]; v += a4 * xi[4 * dD]; v += a5 * xi[5 * dD]; v += a6 * xi[6 * dD];
                *ti = v * tsi;
            }
        } else {
            for (int j = 0; j < J; j++, xi += D, ti += D) {
                const float *z = xi; float v = 0.0f; for (int n = 0; n < k; n++, z += dD) v += (float)a[n] * *z; *ti = v * tsi;
            }
        }
    });
    {   /* gains and offsets once for all rows, in g_h as well */
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
        const float *gg = pp->g, *bb = pp->bi;
#else
        float *gg = g_h, *bb = g_h + D; for (int i = 0; i < D; i++) { gg[i] = (float)g[i] * p->gs; bb[i] = (float)bi[i] * p->bs; }
#endif
        for (int j = 0; j < J; j++) { float *t = g_t + j * D; kt_max m = MAX0; PF(3, norm(t, D); for (int i = 0; i < D; i++) { const float v = t[i] * gg[i] + bb[i]; t[i] = v; MAXA(m, v); }); kt_top[j] = MAXF(m); }
    }
#else
    for (int j = 0; j < J; j++) {
        float *t = g_t + j * D; const float *r = x + (j - c * p->d) * D; const int dD = p->d * D;
        PF(2, for (int i = 0; i < D; i++) { const int8_t *a = w + i * k; const float *z = r + i; float v = 0.0f; for (int n = 0; n < k; n++, z += dD) v += (float)a[n] * *z; t[i] = v * ts[i]; });
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
        PF(3, norm(t, D); for (int i = 0; i < D; i++) t[i] = t[i] * pp->g[i] + pp->bi[i]);
#else
        PF(3, norm(t, D); for (int i = 0; i < D; i++) t[i] = t[i] * ((float)g[i] * p->gs) + (float)bi[i] * p->bs);
#endif
    }
#endif
    const kt_lin *up = S->up + p->u, *dn = S->dn + p->u; const int E = up->out; PF(4, lin(&g_wk, up, g_t, J, D, g_h, E, TOPS));
#ifdef KT_CHIP_FAST
    PF(5, for (int j = 0; j < J; j++) kt_top[j] = gelu_row(g_h + j * E, E));
#else
    PF(5, for (int i = 0; i < J * E; i++) g_h[i] = f_gelu(g_h[i]));
#endif
    PF(4, lin(&g_wk, dn, g_h, J, E, g_t, D, TOPS));
    TICK();
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    for (int j = 0; j < J; j++) for (int i = 0; i < D; i++) y[j * D + i] = x[j * D + i] + g_t[j * D + i] * pp->re[i];
#elif defined(KT_CHIP_FAST)
    for (int i = 0; i < D; i++) g_h[i] = (float)re[i] * p->rs;
    for (int j = 0; j < J; j++, x += D, y += D) { const float *t = g_t + j * D; for (int i = 0; i < D; i++) y[i] = x[i] + t[i] * g_h[i]; }
#else
    for (int j = 0; j < J; j++) for (int i = 0; i < D; i++) y[j * D + i] = x[j * D + i] + g_t[j * D + i] * ((float)re[i] * p->rs);
#endif
}
#endif
static float g_hist[MX(KT_HISTP * KT_DP, KT_HISTA * KT_DA + KT_HISTD * KT_DD)], g_x[MX((2 * KT_PADP + KW) * KT_DP, MX((2 * KT_PADA + KW) * KT_DA, (2 * KT_PADD + KW) * KT_DD))];
typedef struct { float *hist; int have[8], outn[8]; } kt_run;
#ifdef KT_FAST
static void fast_pass(const kt_stack *S, const kt_pass *p, const float *x, float *y, int J, int D);
static void fast_norm(const kt_stack *S, float *x, int J, int D);
#endif
/* in: J rows in x (rows after the end of the sentence are zero); out: x holds the rows that became ready, scaled by the stack's last norm; returns their count */
COLD static int push(const kt_stack *S, kt_run *R, float *x, int J, int D, int total) {
    float *h = R->hist;
    for (int i = 0; i < S->n; i++) {
        const kt_pass *p = S->p + i; const int pad = p->k / 2 * p->d; const size_t H = (size_t)(2 * pad * D) * sizeof(float);
        memcpy(g_x, h, H); memcpy(g_x + 2 * pad * D, x, (size_t)(J * D) * sizeof(float)); memcpy(h, g_x + J * D, H); h += 2 * pad * D;
        const int first = R->have[i] - pad, skip = first < 0 ? (-first < J ? -first : J) : 0; int m = J - skip; if (R->outn[i] + m > total) m = total - R->outn[i]; if (m < 0) m = 0;
#ifdef KT_FAST
        if (m) fast_pass(S, p, g_x + (pad + skip) * D, x, m, D);
#else
        if (m) run_pass(S, p, g_x + (pad + skip) * D, x, m, D);
#endif
        R->have[i] += J; R->outn[i] += m; J -= skip; if (J <= 0) return 0;
        memset(x + m * D, 0, (size_t)((J - m) * D) * sizeof(float));
    }
#ifdef KT_FAST
    fast_norm(S, x, J, D); return J;
#else
    const int8_t *g = (const int8_t *)kt_ram + S->g; int m = J; for (int j = 0; j < m; j++) { float *r = x + j * D; norm(r, D); for (int i = 0; i < D; i++) r[i] *= (float)g[i] * S->gs; }
    return m;
#endif
}

/* ---- the sound half */
#ifdef KT_FAST
#define KT_SRC_MASK 4095        /* room for eight frames */
#else
#define KT_SRC_MASK 2047
#endif
static int16_t r_sh[KT_SRC_MASK + 1], r_sn[KT_SRC_MASK + 1]; static float g_ola[WIN];
#ifndef KT_FAST
static float g_aH[2][NB], g_aN[2][NB], g_ph[2][NB], g_Y[4][NB], g_S[4][NB];
#endif
#define SRC 4096.0f             /* fixed point of the two source rings */
typedef struct { uint32_t ph, rs; int src, T, n, done; int16_t K, rest; float rK; kt_sink out; void *user; } kt_syn;
#define KT_REST 7               /* the last 56 ms after a mark such as . or , are silence: the voice is quiet by then, and would let a faint puff of noise rise at the very edge */
static int mark(int v) { return v >= ESP_PH_EXCL && v <= ESP_PH_QUEST; }
static kt_syn Q; static float hz[256]; static uint8_t vu[256];                       /* pitch and voicing of the frames (ring) */
typedef struct { int j, n, last; float C[(KW + 1) * KT_NC]; } kt_job;

#ifndef KT_FAST
/* one hop of source from frame centre i0 to i1: a pulse train with all harmonics up to 11 kHz at equal strength, sum of sin(kx) in closed form, and white noise */
static void source(int i0, int i1, int s0, int s1) {
    const float f0 = hz[i0 & 255], f1 = hz[i1 & 255]; const int u0 = vu[i0 & 255], u1 = vu[i1 & 255];
    for (int s = s0; s < s1; s++) {
        const float w = (float)((s + HOP / 2) % HOP) * (1.0f / HOP); float f = f0 + (f1 - f0) * w, a = 0.0f; if (f < 40.0f) f = 40.0f;
        Q.ph += (uint32_t)f_round(f * 2796.20264f) << 6;                                           /* 2^32 / 24000 / 64 */
        if (u0 | u1) {
            int K = Q.K; while (K < 120 && f * (float)(K + 1) <= 11000.0f) K++; while (K > 1 && f * (float)K > 11000.0f) K--;
            if (K != Q.K) { Q.K = (int16_t)K; Q.rK = f_rsqrt((float)K) * (SRC / 1.0f); }
            const uint32_t h = Q.ph >> 1; const float d = s32(h);                                   /* half the angle */
            if (d > 1e-3f) a = s32((uint32_t)((uint64_t)Q.ph * (uint32_t)K >> 1)) * s32((uint32_t)((uint64_t)Q.ph * (uint32_t)(K + 1) >> 1)) * f_recip(d);
            else a = (float)(int32_t)Q.ph * 1.46291804e-9f * (float)(K * (K + 1) / 2);
            a *= Q.rK * ((float)u0 + (float)(u1 - u0) * w);
        }
        r_sh[s & KT_SRC_MASK] = (int16_t)f_round(a * 0.5f); Q.rs = Q.rs * 1664525u + 1013904223u; r_sn[s & KT_SRC_MASK] = (int16_t)((int32_t)Q.rs >> 16);
    }
}
#ifdef KT_OPT_SKIP
static COLD int voiced_any(int j) {
    int any = 0, t = j * HOP - WIN / 2; const int in = t >= 0 && t + WIN <= Q.n;
    for (int i = 0; i < WIN; i++, t++) { int u = t; if (!in) { if (u < 0) u = -u; if (u >= Q.n) u = 2 * (Q.n - 1) - u; if (u < 0) u = 0; } any |= r_sh[u & KT_SRC_MASK]; }
    return any != 0;
}
#endif
COLD static int fill(const int16_t *r, int j, float g, float *dst) {                       /* windowed source frame j, reflected at both ends; 0 if silent */
    int any = 0; memset(dst, 0, NFFT * sizeof(float)); int t = j * HOP - WIN / 2; const int in = t >= 0 && t + WIN <= Q.n; dst += (NFFT - WIN) / 2;
    for (int i = 0; i < WIN; i++, t++) { int u = t; if (!in) { if (u < 0) u = -u; if (u >= Q.n) u = 2 * (Q.n - 1) - u; if (u < 0) u = 0; } const int v = r[u & KT_SRC_MASK]; any |= v; dst[i] = (float)v * g * g_win[i]; }
    return any;
}
#endif
COLD static void emit(int j) {                                                           /* the 192 samples that frame j completes */
    int16_t pcm[HOP]; int k = 0; const int s0 = j * HOP - WIN / 2;
    for (int i = 0; i < HOP; i++) {
        const int s = s0 + i; if (s < 0 || s >= Q.n) continue;
        float r = 1.0f / 1.5f; if (j < 4 || j > Q.T) { float ws = 0.0f; for (int q = j > 3 ? j - 3 : 0; q <= Q.T && q * HOP - WIN / 2 <= s; q++) { const int t = s - q * HOP + WIN / 2; if (t < WIN) ws += g_win[t] * g_win[t]; } r = ws > 1e-11f ? f_recip(ws) : 0.0f; }
        const int c = s >= Q.n - Q.rest ? 0 : f_round(g_ola[i] * r * (KT_GAIN * 32768.0f)); pcm[k++] = (int16_t)(c > 32767 ? 32767 : c < -32768 ? -32768 : c);
    }
    if (k) { Q.out(pcm, k, Q.user); Q.done += k; }
    memmove(g_ola, g_ola + HOP, (WIN - HOP) * sizeof(float)); memset(g_ola + WIN - HOP, 0, HOP * sizeof(float));
}
#ifndef KT_FAST
static void frames2(int j, const float *C, int two) {                                /* frames j and j + 1 (two = 0: only j) */
    const int8_t *mt = (const int8_t *)kt_ram + KT_MEANS; float x[2 * KT_NC]; const int nr = two + 1;
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    for (int r = 0; r < nr; r++) for (int k = 0; k < KT_NC; k++) x[r * KT_NC + k] = C[r * KT_NC + k] * kp_bscale[k] * kt_bss;
#else
    for (int r = 0; r < nr; r++) for (int k = 0; k < KT_NC; k++) x[r * KT_NC + k] = C[r * KT_NC + k] * scale(KT_BSCALE, k) * kt_bss;
#endif
#ifdef KT_OPT_SKIP
    const int v0 = voiced_any(j), v1 = two ? voiced_any(j + 1) : 0, any = v0 | v1;
    PF(6, lin(&g_wk2, &kt_BN, x + KT_RH, nr, KT_NC, g_aN[0], NB, NULL));
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aN[r][b] + kp_meanN[b]; g_aN[r][b] = a > 6.0f ? 6.0f : a; }
#else
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aN[r][b] + (float)mt[NB + b] * kt_mNs; g_aN[r][b] = a > 6.0f ? 6.0f : a; }
#endif
    if (any) {
        PF(6, lin(&g_wk2, &kt_BH, x, nr, KT_NC, g_aH[0], NB, NULL)); if (!two) memset(g_aH[1], 0, sizeof g_aH[1]);
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
        for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aH[r][b] + kp_meanH[b]; g_aH[r][b] = a > 6.0f ? 6.0f : a < -12.0f ? -12.0f : a; }
#else
        for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aH[r][b] + (float)mt[b] * kt_mHs; g_aH[r][b] = a > 6.0f ? 6.0f : a < -12.0f ? -12.0f : a; }
#endif
        PF(7, join2(g_aH[0], NULL, g_aH[1], NULL);
            for (int i = 0; i < NFFT; i++) { const float w = i == 0 || i == NFFT / 2 ? 1.0f / NFFT : i < NFFT / 2 ? 2.0f / NFFT : 0.0f; g_fr[i] *= w; g_fi[i] *= w; }
            fftn(g_fr, g_fi); split2(NULL, g_ph[0], NULL, g_ph[1]));
#if KT_RP
        float *rp = g_Y[0]; lin(&g_wk2, &kt_BP, x + KT_RH + KT_RN, nr, KT_NC, rp, KT_NPH, NULL);
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
        for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { g_ph[r][b] = g_ph[r][b] * kp_pha[b] + kp_phb[b] + (b < KT_NPH ? rp[r * KT_NPH + b] : 0.0f); }
#else
        for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { g_ph[r][b] = g_ph[r][b] * ((float)mt[2 * NB + b] * kt_pas) + (float)mt[3 * NB + b] * kt_pbs + (b < KT_NPH ? rp[r * KT_NPH + b] : 0.0f); }
#endif
#endif
    }
    for (int r = 0; r < nr; r++) {
        const int v = r ? v1 : v0;
        PF(8, if (v) fill(r_sh, j + r, 2.0f / (SRC * 256.0f), g_fr); else memset(g_fr, 0, NFFT * sizeof(float)); fill(r_sn, j + r, 1.0f / (32768.0f * 256.0f), g_fi); fftn(g_fr, g_fi); split2(g_S[0], g_S[1], g_S[2], g_S[3])); float *yr = g_Y[2 * r], *yi = g_Y[2 * r + 1];
        PF(9, for (int b = 0; b < NB; b++) {
            const float mn = f_exp(g_aN[r][b]); float re = mn * g_S[2][b], im = mn * g_S[3][b];
            if (v) { float s, c; const float m = f_exp(g_aH[r][b]); f_sincos(g_ph[r][b], &s, &c); s *= m; c *= m; re += c * g_S[0][b] - s * g_S[1][b]; im += c * g_S[1][b] + s * g_S[0][b]; }
            yr[b] = re; yi[b] = im;
        });
    }
#else
    PF(6, lin(&g_wk2, &kt_BH, x, nr, KT_NC, g_aH[0], NB, NULL); lin(&g_wk2, &kt_BN, x + KT_RH, nr, KT_NC, g_aN[0], NB, NULL)); if (!two) memset(g_aH[1], 0, sizeof g_aH[1]);
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aH[r][b] + kp_meanH[b]; g_aH[r][b] = a > 6.0f ? 6.0f : a < -12.0f ? -12.0f : a; a = g_aN[r][b] + kp_meanN[b]; g_aN[r][b] = a > 6.0f ? 6.0f : a; }
#else
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { float a = g_aH[r][b] + (float)mt[b] * kt_mHs; g_aH[r][b] = a > 6.0f ? 6.0f : a < -12.0f ? -12.0f : a; a = g_aN[r][b] + (float)mt[NB + b] * kt_mNs; g_aN[r][b] = a > 6.0f ? 6.0f : a; }
#endif
    /* phase: alpha x minimum phase + beta + a learned part below 4 kHz */
    PF(7, join2(g_aH[0], NULL, g_aH[1], NULL);
        for (int i = 0; i < NFFT; i++) { const float w = i == 0 || i == NFFT / 2 ? 1.0f / NFFT : i < NFFT / 2 ? 2.0f / NFFT : 0.0f; g_fr[i] *= w; g_fi[i] *= w; }
        fftn(g_fr, g_fi); split2(NULL, g_ph[0], NULL, g_ph[1]));
#if KT_RP
    float *rp = g_Y[0]; lin(&g_wk2, &kt_BP, x + KT_RH + KT_RN, nr, KT_NC, rp, KT_NPH, NULL);
#if defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { g_ph[r][b] = g_ph[r][b] * kp_pha[b] + kp_phb[b] + (b < KT_NPH ? rp[r * KT_NPH + b] : 0.0f); }
#else
    for (int r = 0; r < nr; r++) for (int b = 0; b < NB; b++) { g_ph[r][b] = g_ph[r][b] * ((float)mt[2 * NB + b] * kt_pas) + (float)mt[3 * NB + b] * kt_pbs + (b < KT_NPH ? rp[r * KT_NPH + b] : 0.0f); }
#endif
#endif
    for (int r = 0; r < nr; r++) {
        int v = 0; PF(8, v = fill(r_sh, j + r, 2.0f / (SRC * 256.0f), g_fr); fill(r_sn, j + r, 1.0f / (32768.0f * 256.0f), g_fi); fftn(g_fr, g_fi); split2(g_S[0], g_S[1], g_S[2], g_S[3])); float *yr = g_Y[2 * r], *yi = g_Y[2 * r + 1];
        PF(9, for (int b = 0; b < NB; b++) {
            const float mn = f_exp(g_aN[r][b]); float re = mn * g_S[2][b], im = mn * g_S[3][b];
            if (v) { float s, c; const float m = f_exp(g_aH[r][b]); f_sincos(g_ph[r][b], &s, &c); s *= m; c *= m; re += c * g_S[0][b] - s * g_S[1][b]; im += c * g_S[1][b] + s * g_S[0][b]; }
            yr[b] = re; yi[b] = im;
        });
    }
#endif
    if (!two) memset(g_Y[2], 0, 2 * sizeof g_Y[0]);
    PF(10, join2(g_Y[0], g_Y[1], g_Y[2], g_Y[3]));
    for (int r = 0; r < nr; r++) { const float *y = (r ? g_fi : g_fr) + (NFFT - WIN) / 2; for (int i = 0; i < WIN; i++) g_ola[i] += y[i] * g_win[i] * (1.0f / NFFT); PF(11, emit(j + r)); }
}
#endif
#ifdef KT_FAST
#include "kt_fast.inc"
static void fast_pass(const kt_stack *S, const kt_pass *p, const float *x, float *y, int J, int D) { KF(pass, S, p, x, y, J, D); }
static void fast_norm(const kt_stack *S, float *x, int J, int D) { KF(norm, x, J, D, kf_stack[S == &kt_d ? 0 : S == &kt_a ? 1 : 2], NULL, kf_sx); }
static void fast_lin(kt_wk *K, const kt_lin *l, const float *X, int J, int xs, float *Y, int ys) { if (l->bits == 8) lin(K, l, X, J, xs, Y, ys, NULL); else KF(lin, l, X, J, xs, Y, ys, 0, NULL); }
#define KT_LIN(K, l, X, J, xs, Y, ys) fast_lin(K, l, X, J, xs, Y, ys)
#else
#define KT_LIN(K, l, X, J, xs, Y, ys) lin(K, l, X, J, xs, Y, ys, NULL)
#endif

static void synth_job(void *arg) {
#ifdef KT_FAST
    const kt_job *q = arg; const int m = q->n > 8 ? 8 : 0;
    if (m) KF(sound, q->j, m, 0, q->C);
    if (q->n > m || q->last) KF(sound, q->j + m, q->n - m, q->last, q->C + m * KT_NC);
#else
    const kt_job *q = arg;
    for (int k = 0; k < q->n; k += 2) {
        const int two = k + 1 < q->n, end = q->last && k + 2 >= q->n; int need = (q->j + k + two) * HOP + WIN / 2; if (need > Q.n || end) need = Q.n;
        while (Q.src < need) { int i0 = Q.src < HOP / 2 ? 0 : (Q.src - HOP / 2) / HOP, i1 = i0 + 1 < Q.T ? i0 + 1 : Q.T - 1, e = (i0 + 1) * HOP + HOP / 2; if (Q.src < HOP / 2) { i1 = 0; e = HOP / 2; } if (e > need) e = need; PF(12, source(i0, i1, Q.src, e)); Q.src = e; }
        frames2(q->j + k, q->C + k * KT_NC, two);

        TICK();
    }
    if (q->last) { emit(q->j + q->n); emit(q->j + q->n + 1); }
#endif
}

/* ---- the network half */
static int8_t g_enc[KT_MAX_TOK * KT_DP]; static float g_es[KT_MAX_TOK];               /* encoder output, 8 bits and a scale per symbol */
/* Encoding finishes before the tiles start. Within a tile xa is consumed
 * before xd is produced. Likewise za is saved in qa before g is built.
 * The sound core reads only the copy in job, never these two workspaces. */
static float g_tile[KW * MX(KT_DP + 4, KT_DD)];
static float g_slow = 1.0f;                                                          /* durations times this; 1 leaves them exactly as they were */
/* Up to 2 the silence at the end of a line (KT_REST) stays clear of the last sound; at 4 it would cut into it. */
void kt_speed(float speed) { g_slow = speed > 2.0f ? 0.5f : speed >= 0.5f ? 1.0f / speed : speed > 0.0f ? 2.0f : 1.0f; }
static COLD void encode(const uint8_t *ids, int L, uint8_t *dur) {
    float *x = g_tile; const int D = KT_DP; float mu[KT_DP] = {0}; const uint8_t *q = kt_ram;
#if KT_CTX
    int ask = 0, exc = 0, mark = -1;
#endif
   
    kt_run R = {g_hist, {0}, {0}}; memset(g_hist, 0, sizeof g_hist); int in = 0, out = 0;
    for (int go = !KT_CTX; go < 2; go++) for (int i = 0; go ? out < L : i < L;) {                 /* first the mean over the sentence, then the passes */
        const int m = go ? KT_F : 1; if (go) memset(x, 0, KW * KT_DP * sizeof *x);
        for (int k = 0; k < m; k++) {
            const int t = go ? in + k : i; if (t >= L) break; float *r = x + k * D; const int v = ids[t]; int8_t *w = g_wk.row; const int st = P16(D), blk = 128; (void)st;
#ifdef KT_ARM_FAST
            arm_bytes(q + kt_emb_w + v * D / blk * 48, w, D);
#else
            planes(q + kt_emb_w + v * D / blk * 48, w, 1 + (D - 1) / blk);
#endif
            const float s = scale(kt_emb_s, v) * kt_emb_ss; for (int c = 0; c < D; c++) r[c] = (float)w[c] * s;
#if KT_CTX
            if (t > mark || !t) { mark = t; while (mark < L - 1 && ids[mark] != ESP_PH_DOT && ids[mark] != ESP_PH_QUEST && ids[mark] != ESP_PH_EXCL) mark++; ask = ids[mark] == ESP_PH_QUEST; exc = ids[mark] == ESP_PH_EXCL; }   /* the end mark of this symbol's own sentence */
            const int8_t *cx = (const int8_t *)q + kt_cx; const float a = ask ? kt_cxs[0] : 0.0f, b = exc ? kt_cxs[1] : 0.0f, n0 = t < 32 ? (1.0f - (float)t * 0.03125f) * kt_cxs[2] : 0.0f, n1 = L - 1 - t < 32 ? (1.0f - (float)(L - 1 - t) * 0.03125f) * kt_cxs[3] : 0.0f;
#if KT_CTX > 2
            const float n5 = ask && mark - t < 16 ? (1.0f - (float)(mark - t) * 0.0625f) * kt_cxs[5] : 0.0f; for (int c = 0; c < D; c++) r[c] += (float)cx[5 * D + c] * n5;
#endif
            for (int c = 0; c < D; c++) { r[c] += (float)cx[c] * a + (float)cx[D + c] * b + (float)cx[2 * D + c] * n0 + (float)cx[3 * D + c] * n1; if (go) r[c] += mu[c] * ((float)cx[4 * D + c] * kt_cxs[4]); else mu[c] += r[c]; }
#endif
        }
        if (!go) { i++; if (i == L) { const float n = f_recip((float)L); for (int c = 0; c < D; c++) mu[c] *= n; } continue; }
        in += m; const int n = push(&kt_enc, &R, x, m, D, L);
        for (int j = 0; j < n && out < L; j++, out++) {
            const float *r = x + j * D; float ld, a = 1e-20f; KT_LIN(&g_wk, &kt_dur, r, 1, D, &ld, 1); const float len = f_exp(ld) - 1.0f; int v = f_round(len * g_slow);
            if (v < 1 && f_round(len) > 0) v = 1;          /* no sound is lost at high speed */
#ifdef KT_DUMP
            kt_dump("ld", out, &ld, 1);
#endif
            dur[out] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            for (int c = 0; c < D; c++) { const float b = f_abs(r[c]); if (b > a) a = b; } g_es[out] = a * (1.0f / 127.0f); a = 127.0f * f_recip(a); for (int c = 0; c < D; c++) g_enc[out * D + c] = (int8_t)f_round(r[c] * a);
        }
    }
}

#ifdef KT_CHIP_FAST
COLD
#endif
void kt_init(void) { static int ready; if (!ready) {
#if !defined(KT_TABLES) && !defined(KT_FAST)
    unpack_all();
#endif
#if defined(KT_HOT_SRAM) && !defined(KT_TABLES) && !defined(KT_PSRAM_UNPACK)
    memcpy(kt_hot, kt_ram + kt_d_up[0].w, KT_HOT_ONE);
#if KT_HOT_SRAM >= 2
    memcpy(kt_hot + KT_HOT_ONE, kt_ram + kt_d_dn[0].w, KT_HOT_ONE);
#endif
#endif
#if defined(KT_KEEP) && KT_KEEP
    keep_init();
#endif
#ifdef KT_FAST
    kf_unpack(); tables(); kf_init(); ready = 1; } }
#elif defined(KT_PSRAM_UNPACK) || defined(KT_PSRAM_TABLES)
    tables(); kt_psram_init(); ready = 1; } }
#else
    tables(); ready = 1; } }
#endif
COLD int kt_ids(const uint8_t *ids, int L, uint32_t seed, kt_sink out, void *user) {
    static float mid[KW * MX(NF, KT_DP + 4)];
    float *xa = g_tile, *xd = g_tile, *za = mid, *g = mid;
    static uint8_t dur[KT_MAX_TOK]; static float f[(KW + 1) * NF], C[KW * KT_NC], qa[(KT_F / 2 + 3) * KT_DA], lr[64]; static uint8_t vr[64]; static kt_job job[2];
    kt_init(); if (L < 2 || L > KT_MAX_TOK) return -1;
#ifdef KT_DUMP
    { float t[KT_MAX_TOK]; for (int i = 0; i < L; i++) t[i] = ids[i]; kt_dump("ids", L, t, L); }
#endif
    PF(13, encode(ids, L, dur)); int T2 = 0; for (int i = 0; i < L; i++) T2 += dur[i];
    if (T2 < 8) return -2;
    const int T = 2 * T2, J = T + 1, F2 = KT_F / 2; kt_run ra = {g_hist, {0}, {0}}, rd = {g_hist + KT_HISTA * KT_DA, {0}, {0}};
    memset(g_hist, 0, sizeof g_hist); memset(g_ola, 0, sizeof g_ola); memset(f, 0, sizeof f); memset(&Q, 0, sizeof Q); Q.rs = seed ? seed : 1u; Q.T = T; Q.n = T * HOP; Q.rest = mark(ids[L - 2]) ? KT_REST * HOP : 0; Q.out = out; Q.user = user;
    int tok = 0, r = 0, in2 = 0, a_in = 0, a_out = 0, qn = 0, d_in = 0, d_out = 0, jb = 0, busy = 0; job[0].n = job[1].n = 0; job[0].j = 0;
    while (d_out < J) {
        /* 62.5 fps: up to F2 rows in; every row is its symbol's encoding and the place inside the symbol */
        int real = 0; for (; real < F2 && in2 + real < T2; real++) {
            float *u = xa + real * (KT_DP + 4); while (r >= dur[tok]) { tok++; r = 0; }
            const float ln = (float)dur[tok], rel = (float)r + 0.5f, q = f_recip(ln), s = g_es[tok]; const int8_t *e = g_enc + tok * KT_DP; for (int c = 0; c < KT_DP; c++) u[c] = (float)e[c] * s;
            u[KT_DP] = rel * q; u[KT_DP + 1] = 1.0f - rel * q; u[KT_DP + 2] = f_log(ln) * (1.0f / 3.0f); u[KT_DP + 3] = rel < ln * 0.5f ? 1.0f : 0.0f; r++;
        }
        memset(za, 0, sizeof mid); if (real) KT_LIN(&g_wk, &kt_fin, xa, real, KT_DP + 4, za, KT_DA);
        in2 += F2; int na = push(&kt_a, &ra, za, F2, KT_DA, T2); if (na > T2 - a_in) na = T2 - a_in;
        /* pitch and voicing; a row waits in qa until the 2 frames after it are known (5-tap pitch filter over voiced frames) */
        if (na > 0) {
            float pv[4 * KW]; memcpy(qa + qn * KT_DA, za, (size_t)(na * KT_DA) * sizeof(float)); KT_LIN(&g_wk, &kt_pit, za, na, KT_DA, pv, 4);
            for (int k = 0; k < 2 * na; k++) { const int t = 2 * a_in + k; lr[t & 63] = pv[2 * k]; vr[t & 63] = pv[2 * k + 1] > 0.0f; }
            a_in += na; qn += na;
        }
        na = a_in == T2 ? qn : qn - 1; if (na > F2) na = F2;
        /* f row 0 = the frame before this tile; rows 1.. = new 125 fps frames; conditioning row j = mean(frame j-1, frame j) */
        int nn = 0, rows = 0;
        for (int k = 0; k < 2 * na; k++) {
            const int t = 2 * a_out + k; float *v = f + (1 + nn) * NF, lf = lr[t & 63]; const int on = vr[t & 63]; nn++;
            if (on) { static const uint8_t K5[5] = {1, 3, 4, 3, 1}; float a = 0.0f, b = 0.0f; for (int q = -2; q <= 2; q++) if (t + q >= 0 && t + q < T && vr[(t + q) & 63]) { a += (float)K5[q + 2] * lr[(t + q) & 63]; b += (float)K5[q + 2]; } lf = a * f_recip(b); }
            hz[t & 255] = 200.0f * f_exp(lf * 0.693147182f); vu[t & 255] = (uint8_t)on; memcpy(v, qa + (k >> 1) * KT_DA, KT_DA * sizeof(float)); v[KT_DA] = k & 1 ? 1.0f : -1.0f; v[KT_DA + 1] = (float)on;
            for (int w = 0; w < KT_NW / 2; w++) { float s = 0.0f, c = 0.0f; if (on) f_sincos(lf * (float)(w + 1) * 1.57079633f, &s, &c); v[KT_DA + 2 + w] = s; v[KT_DA + 2 + KT_NW / 2 + w] = c; }
        }
        if (nn) {
            if (a_out == 0) memcpy(f, f + NF, NF * sizeof(float));
            a_out += na; qn -= na; memmove(qa, qa + na * KT_DA, (size_t)(qn * KT_DA) * sizeof(float));
            for (int k = 0; k < nn; k++, rows++) for (int i = 0; i < NF; i++) g[rows * NF + i] = 0.5f * (f[k * NF + i] + f[(k + 1) * NF + i]);
            memcpy(f, f + nn * NF, NF * sizeof(float)); if (a_out == T2) { memcpy(g + rows * NF, f, NF * sizeof(float)); rows++; }        /* conditioning row T = frame T-1 */
            KT_LIN(&g_wk, &kt_cin, g, rows, NF, xd, KT_DD);
        }
        d_in += rows; if (d_in >= J && rows < KT_F) { memset(xd + rows * KT_DD, 0, (size_t)((KT_F - rows) * KT_DD) * sizeof(float)); rows = KT_F; }
        if (!rows) continue;
        int nd = push(&kt_d, &rd, xd, rows, KT_DD, J); if (nd > J - d_out) nd = J - d_out;
        if (nd <= 0) continue;
        KT_LIN(&g_wk, &kt_out, xd, nd, KT_DD, C, KT_NC);
#ifdef KT_DUMP
        for (int k = 0; k < nd; k++) kt_dump("coef", d_out + k, C + k * KT_NC, KT_NC);
#endif
        /* the sound half of this tile: an even number of frames (an odd one waits for the next tile) */
        kt_job *q = job + jb; memcpy(q->C + q->n * KT_NC, C, (size_t)(nd * KT_NC) * sizeof(float)); q->n += nd; d_out += nd; q->last = d_out == J; const int keep = q->last ? 0 : q->n & 1;
        kt_job *nx = job + (jb ^ 1);
#ifdef KT_DUAL
        if (busy) kt_join();
#endif
        q->n -= keep; nx->j = q->j + q->n; nx->n = keep; if (keep) memcpy(nx->C, q->C + q->n * KT_NC, KT_NC * sizeof(float));
#ifdef KT_DUAL
        kt_fork(synth_job, q); busy = 1;
#else
        synth_job(q);
#endif
        jb ^= 1;
    }
#ifdef KT_DUAL
    if (busy) kt_join();
#endif
    (void)busy; return Q.done;
}

/* "What time is it?" ends low, like a statement; "Is it late?" ends high. The first kind gets a full stop in place of its question mark */
static COLD void questions(uint8_t *p, int n) {
    static const char T[] = "1\x1b\x2d\x18\0" "1\x1b\x25\x29\0" "1\x1b\x28\x18\x2b\0" "1\x1b\x09\x28\0" "1\x0e\x19\x32\0" "1\x0e\x09\x2c\0" "2\x1b\x25\x14\0" "3\x1d\x14\x0b\0" "3\x17\x15\x2c\0" "3\x0a\x2d\x18\0";   /* what where which why who how | when | and so but */
    int st = 1, wh = 0;
    for (int i = 0; i < n;) {
        const int v = p[i++];
        if (v == ESP_PH_DOT || v == ESP_PH_QUEST || v == ESP_PH_EXCL) { if (v == ESP_PH_QUEST && wh) p[i - 1] = ESP_PH_DOT; st = 1; wh = 0; }
        else if (v >= ESP_PH_COMMA && v < ESP_PH_QUEST) { st = 1; wh &= 1; }          /* "When you leave, will you call?" */
        else if (v > ESP_PH_QUEST) {
            char w[8]; int k = 0; for (i--; i < n && p[i] > ESP_PH_QUEST; i++) if (p[i] != 48 && p[i] != 49 && k < 7) w[k++] = (char)p[i];
            if (!st) continue;
            w[k] = 0; st = 0;
            for (const char *t = T; *t; t += strlen(t) + 1) {
                const int m = (int)strlen(t + 1), c = *t - '0';
                if (memcmp(w, t + 1, (size_t)m) || !(k == m || (c < 3 && k == m + 1 && w[m] == (w[m - 1] == 24 ? 23 : 28)))) continue;
                if (c == 3) st = 1; else wh = c;
            }
        }
    }
}

COLD int kt_say(const char *text, uint32_t seed, kt_sink out, void *user) {
    /* Besides BOS and EOS, allow two extra IDs to detect overflow.
       G2P can clip just after a space and then strip that space. */
    enum { max_phones = 1023 };
    static uint8_t ids[max_phones + 4];
    int n = esp_g2p_text_to_ids(text, ids, (int)sizeof ids, NULL), a = 1, tot = 0;
    if (n < 3) return -1;
    n--;                                            /* ids[0] and ids[n] are the edge symbols */
    if (!mark(ids[n - 1])) ids[n++] = ESP_PH_DOT;   /* without a mark the last sound runs into noise, so the line gets a full stop */
    if (n - 1 > max_phones) return -1;             /* count the final mark, written or implied */
#if KT_CTX
    questions(ids, n);
#endif
    while (a < n) {
        int e = n; uint8_t pc[KT_MAX_TOK];
        if (n - a > KT_MAX_TOK - 2) {               /* split: the last sentence end, else clause mark, else space, that fits */
            e = a + KT_MAX_TOK - 2; int f = 0, c = 0, s = 0;
            for (int i = a + 20; i < e; i++) { if (ids[i] == ESP_PH_DOT || ids[i] == ESP_PH_QUEST || ids[i] == ESP_PH_EXCL) f = i + 1; if (ids[i] >= ESP_PH_COMMA && ids[i] <= ESP_PH_QUEST) c = i + 1; if (ids[i] == ESP_PH_SPACE) s = i + 1; }
            e = f ? f : c ? c : s ? s : e;
        }
        pc[0] = 0; memcpy(pc + 1, ids + a, (size_t)(e - a)); pc[e - a + 1] = 0; const int r = kt_ids(pc, e - a + 2, seed + (uint32_t)a, out, user); if (r < 0) return tot ? tot : r;
        tot += r; a = e; while (a < n && ids[a] == ESP_PH_SPACE) a++;
    }
    return tot;
}
