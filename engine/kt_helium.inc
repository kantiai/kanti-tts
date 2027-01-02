/* SPDX-License-Identifier: Apache-2.0
 * The loops over whole numbers for Cortex-M52, M55 and M85 with Helium (MVE), for -DKT_CHIP_FAST -DKT_ARM_DSP. The same results as the C versions in kt.c. */
#define HE_ROW(L, N, S) "vshr.u8 q3, " L ", #" N "\n vand q3, q3, q6\n" S " vand q4, q4, q7\n vorr q3, q3, q4\n vsub.i8 q3, q3, q7\n vstrb.8 q3, [%[o]], #16\n"
#define HE_ROW0(L, S) "vand q3, " L ", q6\n" S " vand q4, q4, q7\n vorr q3, q3, q4\n vsub.i8 q3, q3, q7\n vstrb.8 q3, [%[o]], #16\n"
/* n blocks of 128 3-bit weights: 16 bytes of low bits for rows 0-3, 16 for rows 4-7, 16 of high bits */
static void planes(const uint8_t *b, int8_t *o, int n) {
    __asm__ volatile("vmov.i8 q6, #3\n vmov.i8 q7, #4\n"
        "1:\n vldrb.8 q0, [%[b]], #16\n vldrb.8 q1, [%[b]], #16\n vldrb.8 q2, [%[b]], #16\n"
        HE_ROW0("q0", "vshl.i8 q4, q2, #2\n") HE_ROW("q0", "2", "vshl.i8 q4, q2, #1\n") HE_ROW("q0", "4", "vmov q4, q2\n") HE_ROW("q0", "6", "vshr.u8 q4, q2, #1\n")
        HE_ROW0("q1", "vshr.u8 q4, q2, #2\n") HE_ROW("q1", "2", "vshr.u8 q4, q2, #3\n") HE_ROW("q1", "4", "vshr.u8 q4, q2, #4\n") HE_ROW("q1", "6", "vshr.u8 q4, q2, #5\n")
        " subs %[n], %[n], #1\n bne 1b\n"
        : [b] "+r"(b), [o] "+r"(o), [n] "+r"(n) : : "cc", "memory", "q0", "q1", "q2", "q3", "q4", "q6", "q7");
}
#undef HE_ROW
#undef HE_ROW0
/* n blocks of 32 4-bit weights, low nibbles first */
static void nibbles(const uint8_t *b, int8_t *o, int n) {
    __asm__ volatile("vmov.i8 q6, #15\n vmov.i8 q7, #8\n"
        "1:\n vldrb.8 q0, [%[b]], #16\n vshr.u8 q1, q0, #4\n vand q0, q0, q6\n vsub.i8 q1, q1, q7\n vsub.i8 q0, q0, q7\n vstrb.8 q0, [%[o]], #16\n vstrb.8 q1, [%[o]], #16\n subs %[n], %[n], #1\n bne 1b\n"
        : [b] "+r"(b), [o] "+r"(o), [n] "+r"(n) : : "cc", "memory", "q0", "q1", "q6", "q7");
}
static inline int32_t dot8(const int8_t *w, const int8_t *x, int c) {
    register int32_t a __asm__("r0") = 0;
    __asm__ volatile("1:\n vldrb.8 q0, [%[w]], #16\n vldrb.8 q1, [%[x]], #16\n vmladava.s8 %[a], q0, q1\n subs %[c], %[c], #1\n bne 1b\n" : [w] "+r"(w), [x] "+r"(x), [c] "+r"(c), [a] "+r"(a) : : "cc", "memory", "q0", "q1");
    return a;
}
#ifdef KT_ROW4
/* one row of weights times four rows of inputs, st bytes apart, c blocks of 16; each load overlaps with the multiply before it */
static __attribute__((noinline)) void row4(const int8_t *w, const int8_t *x, const kt_row *R, const float *sx, float *y) {
    const int st = R->st, c = R->c5; const int8_t *x1 = x + st, *x2 = x1 + st, *x3 = x2 + st;
    register int32_t a __asm__("r0") = 0, b __asm__("r2") = 0, e __asm__("r4") = 0, f __asm__("r6") = 0, n __asm__("lr") = c;
    __asm__ volatile("dls lr, lr\n"
        "1:\n vldrb.8 q0, [%[w]], #16\n vldrb.8 q1, [%[x]], #16\n vmladava.s8 %[a], q0, q1\n vldrb.8 q2, [%[y]], #16\n vmladava.s8 %[b], q0, q2\n"
        " vldrb.8 q1, [%[z]], #16\n vmladava.s8 %[e], q0, q1\n vldrb.8 q2, [%[u]], #16\n vmladava.s8 %[f], q0, q2\n le lr, 1b\n"
        : [w] "+r"(w), [x] "+r"(x), [y] "+r"(x1), [z] "+r"(x2), [u] "+r"(x3), [a] "+r"(a), [b] "+r"(b), [e] "+r"(e), [f] "+r"(f), "+r"(n) : : "cc", "memory", "q0", "q1", "q2");
    ROW4_OUT(a, b, e, f);
}
#endif
