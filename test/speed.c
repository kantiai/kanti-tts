/* kt_speed changes the length and nothing else: back at 1 the samples are the same as before.
 * With a file of sentences it prints samples and checksum of each line at three speeds, to compare two builds. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "kt.h"

static const char TEXT[] = "Motion detected at the front door at 3:45 PM.";
static int quiet;                               /* samples of silence at the end so far */

static void checksum(const int16_t *pcm, int n, void *user) {
    uint32_t *sum = user;
    for (int i = 0; i < n; i++) { *sum = (*sum ^ (uint16_t)pcm[i]) * 16777619u; quiet = pcm[i] ? 0 : quiet + 1; }
}

static int say(const char *text, float speed, uint32_t *sum) {
    *sum = 2166136261u; quiet = 0;
    kt_speed(speed);
    return kt_say(text, 1, checksum, sum);
}

static int lines(const char *path) {
    static const float speeds[] = {0.5f, 1.25f, 2.0f};
    char line[2000]; uint32_t sum; FILE *in = fopen(path, "r");
    if (!in) { perror(path); return 1; }
    for (int i = 1; fgets(line, sizeof line, in); i++) {
        line[strcspn(line, "\r\n")] = 0;
        for (int k = 0; k < 3; k++) { const int n = say(line, speeds[k], &sum); printf("%d %.2f %d %u\n", i, (double)speeds[k], n, (unsigned)sum); }
    }
    return fclose(in) != 0;
}

int main(int argc, char **argv) {
    static const float speeds[] = {0.5f, 0.75f, 1.5f, 2.0f}, edge[][2] = {{3.0f, 2.0f}, {1e30f, 2.0f}, {0.1f, 0.5f}, {0.0f, 1.0f}, {-1.0f, 1.0f}};
    uint32_t first, sum, same;
    if (argc > 1) return lines(argv[1]);
    int normal = kt_say(TEXT, 1, checksum, (first = 2166136261u, &first));
    for (int i = 0; i < 4; i++) {
        float ratio = (float)normal / (float)say(TEXT, speeds[i], &sum) / speeds[i];
        if (ratio < 0.9f || ratio > 1.1f) {
            fprintf(stderr, "Speed %.2f gives the wrong length\n", (double)speeds[i]);
            return 1;
        }
        if (quiet < 7 * KT_HOP) {
            fprintf(stderr, "Noise at the end at speed %.2f\n", (double)speeds[i]);
            return 1;
        }
    }
    for (int i = 0; i < 5; i++) {
        const int n = say(TEXT, edge[i][0], &sum);
        if (n != say(TEXT, edge[i][1], &same) || sum != same) {
            fprintf(stderr, "Speed %g is not held at %g\n", (double)edge[i][0], (double)edge[i][1]);
            return 1;
        }
    }
    if (say(TEXT, 1.0f, &sum) != normal || sum != first) {
        fprintf(stderr, "Speed 1 changed the sound\n");
        return 1;
    }
    puts("Speeds 0.5 to 2 give the right length, and 1 the same samples");
    return 0;
}
