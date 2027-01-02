/* SPDX-License-Identifier: Apache-2.0
 * Matrix products for Cortex-M4, M7 and M33 (-DKT_CHIP_FAST -DKT_ARM_DSP). Needs no more RAM than the portable C, and the sums are the same whole numbers.
 *
 *   - SMLAD wants pairs of 16-bit numbers. Weights lie in kt_ram so that one AND takes out a pair: three words hold 32 weights of 3 bits, five pairs in each
 *     word and the sixteenth pair in the six spare bits. They come out as 0..7 (4 bits: 0..15); the sum of the inputs takes the 4 (8) out again.
 *   - Pair 2m is {4m, 4m + 2}, pair 2m + 1 is {4m + 1, 4m + 3}, for weights and inputs alike.
 *   - The inputs become pairs in their own place: the caller does not need the floats again. So all rows of a tile fit, and every weight is unpacked once a product. */
typedef uint32_t __attribute__((may_alias)) kt_u32;
/* where weight i of a stream goes: word and bit */
static COLD void arm_put(uint8_t *o, int bits, int i, int v) {
    uint32_t *w = (uint32_t *)(void *)o; const int p = (i >> 2) * 2 + (i & 1), half = (i & 2) * 8;      /* pair and half of it */
    if (bits == 4) { w[p >> 2] |= (uint32_t)v << (4 * (p & 3) + half); return; }
    const int q = p & 15; w += (p >> 4) * 3;
    if (q < 15) w[q / 5] |= (uint32_t)v << (3 * (q % 5) + half);
    else for (int b = 0; b < 3; b++) w[b] |= (uint32_t)(v >> b & 1) << (15 + half);
}
static const kt_u32 *arm_rows3(const kt_u32 *w_in, kt_u32 *o_in, int n_in) {       /* n blocks of 32 weights, 28 instructions each; gcc makes two of every shift and AND */
    register const kt_u32 *w __asm__("r0") = w_in; register kt_u32 *o __asm__("r1") = o_in; register int n __asm__("r2") = n_in; register uint32_t m __asm__("r3") = 0x00070007u;
#define A_(T, W, N) " and " T ", r3, " W ", lsr #" #N "\n"
#define O_ " stmia r1!, {r4-r7}\n"
    __asm__ volatile("1:\n ldmia r0!, {r8-r10}\n"
        " and r4, r3, r8\n" A_("r5", "r8", 3) A_("r6", "r8", 6) A_("r7", "r8", 9) O_ A_("r4", "r8", 12) " and r5, r3, r9\n" A_("r6", "r9", 3) A_("r7", "r9", 6) O_
        A_("r4", "r9", 9) A_("r5", "r9", 12) " and r6, r3, r10\n" A_("r7", "r10", 3) O_ A_("r4", "r10", 6) A_("r5", "r10", 9) A_("r6", "r10", 12)
        " and r8, r8, #0x80008000\n and r9, r9, #0x80008000\n and r10, r10, #0x80008000\n lsr r7, r8, #15\n orr r7, r7, r9, lsr #14\n orr r7, r7, r10, lsr #13\n" O_
        " subs r2, r2, #1\n bne 1b\n" : "+r"(w), "+r"(o), "+r"(n) : "r"(m) : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "cc", "memory");
    return w;
}
static const kt_u32 *arm_rows4(const kt_u32 *w, kt_u32 *o, int n) {       /* n words of 8 weights */
    for (; n--; o += 4) { const uint32_t a = *w++; o[0] = a & 0x000F000Fu; o[1] = a >> 4 & 0x000F000Fu; o[2] = a >> 8 & 0x000F000Fu; o[3] = a >> 12 & 0x000F000Fu; }
    return w;
}
/* one row of inputs to pairs in place, a row of st numbers in the first st / 2 words; returns their sum */
static int32_t arm_quant(float *x, int n, int st, float m, float *sx) {
    const float inv = 127.0f * f_recip(m); kt_u32 *o = (kt_u32 *)(void *)x; int32_t sum = 0; int i = 0; *sx = m * (1.0f / 127.0f);
    typedef union { float f; uint32_t u; } bits;
#define ARM_Q(k) ((bits){x[i + (k)] * inv + 12582912.0f}.u)                                          /* the whole number lies in the low half */
#define ARM_PUT(a, b, c, d) do { const uint32_t a_ = a, b_ = b, c_ = c, d_ = d; uint32_t p, q; \
        __asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(p) : "r"(a_), "r"(c_)); __asm__("pkhbt %0, %1, %2, lsl #16" : "=r"(q) : "r"(b_), "r"(d_)); o[0] = p; o[1] = q; \
        __asm__("smlad %0, %1, %2, %0" : "+r"(sum) : "r"(p), "r"(0x00010001)); __asm__("smlad %0, %1, %2, %0" : "+r"(sum) : "r"(q), "r"(0x00010001)); } while (0)
    for (; i + 4 <= n; i += 4, o += 2) ARM_PUT(ARM_Q(0), ARM_Q(1), ARM_Q(2), ARM_Q(3));
    if (i < n) { ARM_PUT(ARM_Q(0), i + 1 < n ? ARM_Q(1) : 0, i + 2 < n ? ARM_Q(2) : 0, 0); i += 4; o += 2; }
    for (; i < st; i += 4, o += 2) o[0] = o[1] = 0;
    return sum;
}
/* one row of weights times four rows of inputs, 16 * c numbers, to floats */
#define ARM_4(X, A) " ldrd r12, lr, [%[" X "]], #8\n smlad %[" A "], r10, r12, %[" A "]\n smlad %[" A "], r11, lr, %[" A "]\n"
#define ARM_8 " ldrd r10, r11, [%[w]], #8\n" ARM_4("x0", "a0") ARM_4("x1", "a1") ARM_4("x2", "a2") ARM_4("x3", "a3")
typedef struct { float sx[KW]; int32_t off[KW]; int step, c, ys; float s, b; } kt_arm;      /* of each row: scale, and what the sum starts from */
static __attribute__((noinline)) void arm_row4(const kt_u32 *w, const kt_u32 *x, const kt_arm *F, int j, float *y) {
    const int step = F->step, c = F->c, ys = F->ys; const float *sx = F->sx + j; const int32_t *o = F->off + j; const float s = F->s, b = F->b;
    register const kt_u32 *rw __asm__("r0") = w, *x0 __asm__("r1") = x, *x1 __asm__("r2") = x + step, *x2 __asm__("r3") = x + 2 * step, *x3 __asm__("r4") = x + 3 * step;
    register int n __asm__("r5") = c; register int32_t a0 __asm__("r6") = o[0], a1 __asm__("r7") = o[1], a2 __asm__("r8") = o[2], a3 __asm__("r9") = o[3];
    __asm__ volatile("1:\n" ARM_8 ARM_8 ARM_8 ARM_8 " subs %[n], %[n], #1\n bne 1b\n"
        : [w] "+r"(rw), [x0] "+r"(x0), [x1] "+r"(x1), [x2] "+r"(x2), [x3] "+r"(x3), [n] "+r"(n), [a0] "+r"(a0), [a1] "+r"(a1), [a2] "+r"(a2), [a3] "+r"(a3)
        : : "r10", "r11", "r12", "lr", "cc", "memory");
    y[0] = (float)a0 * (sx[0] * s) + b; y += ys; y[0] = (float)a1 * (sx[1] * s) + b; y += ys; y[0] = (float)a2 * (sx[2] * s) + b; y += ys; y[0] = (float)a3 * (sx[3] * s) + b;
}
#define ARM_2 " ldrd r10, r11, [%[w]], #8\n ldrd r12, lr, [%[x]], #8\n smlad %[a], r10, r12, %[a]\n smlad %[a], r11, lr, %[a]\n"
static __attribute__((noinline)) int32_t arm_dot1(const kt_u32 *w, const kt_u32 *x, int c, int32_t a) {
    __asm__ volatile("1:\n" ARM_2 ARM_2 ARM_2 ARM_2 " subs %[c], %[c], #1\n bne 1b\n" : [w] "+r"(w), [x] "+r"(x), [c] "+r"(c), [a] "+r"(a) : : "r10", "r11", "r12", "lr", "cc", "memory");
    return a;
}
/* n weights of 3 bits from kt_ram as int8, for the symbols' encodings */
static void arm_bytes(const uint8_t *b, int8_t *o, int n) {
    kt_u32 t[16]; const kt_u32 *w = (const kt_u32 *)(const void *)b;
    for (; n > 0; n -= 32) { w = arm_rows3(w, t, 1); for (int i = 0; i < 32; i++) *o++ = (int8_t)((int)(t[(i >> 2) * 2 + (i & 1)] >> (i & 2) * 8 & 15) - 4); }
}
