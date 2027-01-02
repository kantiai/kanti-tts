/* SPDX-License-Identifier: Apache-2.0
 * The three chip-specific loops of kt.c for the vector unit of the ESP32-P4 and the ESP32-S31 (PIE), for -DKT_PIE_P4. The same results as the C versions in kt.c.
 *
 *   - The unit does not stop at an address that is no multiple of 16, it reads the block below. All buffers of kt.c are aligned.
 *   - Vector loads and stores take their address from x8-x15 and x24-x31 only, so the operands are tied to a0-a5.
 *   - q3 is not used: ESP-IDF v5.x up to v5.5.5 does not save it when it switches tasks.
 *   - Plain loops, no hardware loops. */
static const uint8_t KP[4][16] __attribute__((aligned(16))) = {
    {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4},
    {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15},
    {8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8},
};

/* q5 = the high bits at bit 2, q0 = the low bits at bits 0-1: one row of 16 */
#define KP_ROW \
    "esp.andq q5, q5, q7\n" \
    "esp.andq q1, q0, q6\n" \
    "esp.orq q5, q5, q1\n" \
    "esp.vsub.s8 q5, q5, q7\n" \
    "esp.vst.128.ip q5, a1, 16\n"

/* n blocks of 128 3-bit weights: 16 bytes of low bits for rows 0-3, 16 for
 * rows 4-7, 16 of high bits. n >= 1. */
static void planes(const uint8_t *b_in, int8_t *o_in, int n_in)
{
    register const uint8_t *b __asm__("a0") = b_in;
    register int8_t *o __asm__("a1") = o_in;
    register int n __asm__("a2") = n_in;
    register const uint8_t *m __asm__("a3") = KP[0];
    register int one __asm__("a4") = 1;
    register int two __asm__("a5") = 2;
    __asm__ volatile(
        "esp.vld.128.ip q6, a3, 16\n"
        "esp.vld.128.ip q7, a3, 0\n"
        "esp.movx.w.sar a5\n"
        "1:\n"
        "esp.vld.128.ip q0, a0, 32\n"
        "esp.vld.128.ip q2, a0, -16\n"
        /* Avoid esp.vsl.32 on ESP32-S31 v0.0 (xespv2p2) and mask with q6 (=3) first so vadd.u8 (saturating) stays in 0..12. */
        "esp.andq q5, q2, q6\n"             /* row 0: isolate bits 0-1 (0..3) */
        "esp.vadd.u8 q5, q5, q5\n"          /* 0..6 */
        "esp.vadd.u8 q5, q5, q5\n"          /* 0..12: bit 2 = high bit 0 */
        KP_ROW
        "esp.movx.w.sar a4\n"
        "esp.andq q5, q2, q6\n"             /* row 1: isolate bits 0-1 (0..3) */
        "esp.vadd.u8 q5, q5, q5\n"          /* 0..6: bit 2 = high bit 1 */
        "esp.vsr.u32 q4, q2\n"              /* q4: the odd rows from here on */
        "esp.movx.w.sar a5\n"
        "esp.vsr.u32 q0, q0\n"
        KP_ROW
        "esp.vsr.u32 q0, q0\n"
        "esp.orq q5, q2, q2\n"              /* row 2 */
        KP_ROW
        "esp.vsr.u32 q0, q0\n"
        "esp.orq q5, q4, q4\n"              /* row 3 */
        KP_ROW
        "esp.vld.128.ip q0, a0, 32\n"
        "esp.vsr.u32 q2, q2\n"
        "esp.orq q5, q2, q2\n"              /* row 4 */
        KP_ROW
        "esp.vsr.u32 q0, q0\n"
        "esp.vsr.u32 q4, q4\n"
        "esp.orq q5, q4, q4\n"              /* row 5 */
        KP_ROW
        "esp.vsr.u32 q0, q0\n"
        "esp.vsr.u32 q5, q2\n"              /* row 6 */
        KP_ROW
        "esp.vsr.u32 q0, q0\n"
        "esp.vsr.u32 q5, q4\n"              /* row 7 */
        KP_ROW
        "addi a2, a2, -1\n"
        "bnez a2, 1b\n"
        : "+r"(b), "+r"(o), "+r"(n), "+r"(m)
        : "r"(one), "r"(two)
        : "memory");
}

/* n blocks of 32 4-bit weights, low nibbles first. n >= 1. */
static void nibbles(const uint8_t *b_in, int8_t *o_in, int n_in)
{
    register const uint8_t *b __asm__("a0") = b_in;
    register int8_t *o __asm__("a1") = o_in;
    register int n __asm__("a2") = n_in;
    register const uint8_t *m __asm__("a3") = KP[2];
    register int four __asm__("a4") = 4;
    __asm__ volatile(
        "esp.vld.128.ip q6, a3, 16\n"
        "esp.vld.128.ip q7, a3, 0\n"
        "esp.movx.w.sar a4\n"
        "1:\n"
        "esp.vld.128.ip q0, a0, 16\n"
        "esp.vsr.u32 q1, q0\n"
        "esp.andq q0, q0, q6\n"
        "esp.andq q1, q1, q6\n"
        "esp.vsub.s8 q0, q0, q7\n"
        "esp.vsub.s8 q1, q1, q7\n"
        "esp.vst.128.ip q0, a1, 16\n"
        "esp.vst.128.ip q1, a1, 16\n"
        "addi a2, a2, -1\n"
        "bnez a2, 1b\n"
        : "+r"(b), "+r"(o), "+r"(n), "+r"(m)
        : "r"(four)
        : "memory");
}

#define KP_MAC \
    "esp.vmulas.s8.xacc.ld.ip q0, a0, 16, q0, q1\n" \
    "esp.vld.128.ip q1, a1, 16\n"

/* c * 16 int8 pairs, c >= 1. The 40-bit sum is exact and fits 32 bits. The
 * last pair is multiplied without a load, so nothing past the end is read. */
static inline int32_t dot8(const int8_t *w_in, const int8_t *x_in, int c)
{
    register const int8_t *w __asm__("a0") = w_in;
    register const int8_t *x __asm__("a1") = x_in;
    register int fours __asm__("a2") = (c - 1) >> 2;
    register int ones __asm__("a3") = (c - 1) & 3;
    register int32_t v __asm__("a4");
    __asm__ volatile(
        "esp.zero.xacc\n"
        "esp.vld.128.ip q0, a0, 16\n"
        "esp.vld.128.ip q1, a1, 16\n"
        "beqz a2, 2f\n"
        "1:\n"
        KP_MAC KP_MAC KP_MAC KP_MAC
        "addi a2, a2, -1\n"
        "bnez a2, 1b\n"
        "2:\n"
        "beqz a3, 4f\n"
        "3:\n"
        KP_MAC
        "addi a3, a3, -1\n"
        "bnez a3, 3b\n"
        "4:\n"
        "esp.vmulas.s8.xacc q0, q1\n"
        "esp.movx.r.xacc.l a4\n"
        : "+r"(w), "+r"(x), "+r"(fours), "+r"(ones), "=r"(v)
        :
        : "memory");
    return v;
}

#ifdef KT_ROW4
/* As row4() for the ESP32-S3 in kt.c: weights wait in registers, every multiply also loads inputs, no block is used right after its load. */
#define KP_MA(U, X, V) "esp.vmulas.s8.xacc.ld.ip " U ", a1, " X ", " V "\n"
#define KP_MP(U, V) "esp.vmulas.s8.xacc.ld.xp " U ", a1, a2, " V "\n"
#define KP_END(S) "esp.movx.r.xacc.l t3\n add " S ", " S ", t3\n"
#define KP_5(S) KP_MA("q0", "16", "q0, q2") KP_MA("q1", "16", "q1, q4") KP_MP("q0", "q0, q5") KP_MA("q1", "-16", "q1, q6") KP_MA("q0", "32", "q0, q7") KP_END(S)
#define KP_3(S) KP_MP("q0", "q0, q2") KP_MA("q1", "-16", "q1, q4") KP_MA("q0", "32", "q0, q5") KP_END(S)
#define KP_X "esp.vld.128.ip q0, a1, 16\n esp.vld.128.ip q1, a1, 16\n"
#define KP_W(Q) "esp.vld.128.ip " Q ", a0, 16\n"
static __attribute__((noinline)) void row4(const int8_t *w_in, const int8_t *x_in, const kt_row *R_in, const float *sx_in, float *y_in)
{
    const kt_row *R = R_in;
    const float *sx = sx_in;
    float *y = y_in;
    const int st = R->st, c5_in = R->c5, c3_in = R->c3;
    register const int8_t *w __asm__("a0") = w_in;
    register const int8_t *x __asm__("a1") = x_in;
    register int ad __asm__("a2") = st - 48;
    register int back __asm__("a3") = 4 * st - 48;
    register int c5 __asm__("a4") = c5_in;
    register int c3 __asm__("a5") = c3_in;
    register int32_t t __asm__("t3") = 0;
    int32_t a = 0, b = 0, e = 0, f = 0;
    __asm__ volatile(
        "esp.zero.xacc\n"
        "beqz a4, 2f\n"
        "1:\n"
        KP_W("q2") KP_W("q4") KP_W("q5") KP_W("q6") KP_W("q7") KP_X
        KP_5("%[a]") KP_5("%[b]") KP_5("%[e]") KP_5("%[f]")
        "sub a1, a1, a3\n"
        "addi a4, a4, -1\n"
        "bnez a4, 1b\n"
        "2:\n"
        "beqz a5, 4f\n"
        "addi a2, a2, 32\n"
        "addi a3, a3, 32\n"
        "3:\n"
        KP_W("q2") KP_W("q4") KP_W("q5") KP_X
        KP_3("%[a]") KP_3("%[b]") KP_3("%[e]") KP_3("%[f]")
        "sub a1, a1, a3\n"
        "addi a5, a5, -1\n"
        "bnez a5, 3b\n"
        "4:\n"
        : "+r"(w), "+r"(x), "+r"(ad), "+r"(back), "+r"(c5), "+r"(c3), "+r"(t), [a] "+r"(a), [b] "+r"(b), [e] "+r"(e), [f] "+r"(f)
        :
        : "memory");
    ROW4_OUT(a - f + t, b - a, e - b, f - e);
}
#endif
