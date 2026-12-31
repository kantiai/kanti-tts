/* kt_speed changes the length and nothing else: back at 1 the samples are the same as before. */
#include <stdint.h>
#include <stdio.h>
#include "kt.h"

static const char TEXT[] = "Motion detected at the front door at 3:45 PM.";

static void checksum(const int16_t *pcm, int n, void *user) {
    uint32_t *sum = user;
    for (int i = 0; i < n; i++) *sum = (*sum ^ (uint16_t)pcm[i]) * 16777619u;
}

static int say(float speed, uint32_t *sum) {
    *sum = 2166136261u;
    kt_speed(speed);
    return kt_say(TEXT, 1, checksum, sum);
}

int main(void) {
    static const float speeds[] = {0.5f, 0.75f, 1.5f, 2.0f};
    uint32_t first, sum;
    int normal = kt_say(TEXT, 1, checksum, (first = 2166136261u, &first));
    for (int i = 0; i < 4; i++) {
        float ratio = (float)normal / (float)say(speeds[i], &sum) / speeds[i];
        if (ratio < 0.9f || ratio > 1.1f) {
            fprintf(stderr, "Speed %.2f gives the wrong length\n", (double)speeds[i]);
            return 1;
        }
    }
    if (say(1.0f, &sum) != normal || sum != first) {
        fprintf(stderr, "Speed 1 changed the sound\n");
        return 1;
    }
    puts("Speeds 0.5 to 2 give the right length, and 1 the same samples");
    return 0;
}
