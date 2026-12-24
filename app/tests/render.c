/* PEAK on the computer: play a patch and write it to a WAV, with its numbers (peak, RMS, brightness).
 *   render OUT.wav SECONDS NOTES(60,64,67) HOLD_S [patch index | -p id=value ...]
 * Links the engine alone: no platform, no screen. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "peak.h"
#include "presets.h"

static uint32_t fake_ms;
uint32_t plat_ms(void) { return fake_ms += 20; }
int plat_cpu2_on(void) { return 1; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; return 0; }
int plat_cpu2_wait(void) { return 0; }

void eng_seq_out(int n, int v) { (void)n; (void)v; }
static void w32(FILE *f, uint32_t v) { fputc(v, f); fputc(v >> 8, f); fputc(v >> 16, f); fputc(v >> 24, f); }
static void w16(FILE *f, uint32_t v) { fputc(v, f); fputc(v >> 8, f); }

uint32_t plat_lock(void) { return 0; }
void plat_unlock(uint32_t f) { (void)f; }
int main(int argc, char **argv)
{
    static float l[ENG_MAXN], r[ENG_MAXN];
    static uint8_t p[NP];
    int notes[16], nn = 0, i, n, total, hold, k, raw = 0;
    double sum = 0, pk = 0, dsum = 0, prev = 0, wide = 0, cpu;
    FILE *f;
    char *s;
    clock_t t0;
    if (argc < 5)
        return 2;
    eng_init();
    eng_two_cores = 1;
    total = (int)(atof(argv[2]) * SR);
    hold = (int)(atof(argv[4]) * SR);
    for (s = strtok(argv[3], ","); s && nn < 16; s = strtok(0, ","))
        notes[nn++] = atoi(s);
    eng_defaults(p);
    for (i = 5; i < argc; i++) {
        if (!strcmp(argv[i], "-p"))
            continue;
        if (strchr(argv[i], '=')) {
            int id = atoi(argv[i]);
            for (k = 0; k < NP; k++)                       /* by its id's name or number */
                if (!strncmp(PARAM_ID[k], argv[i], strcspn(argv[i], "=")) && strlen(PARAM_ID[k]) == strcspn(argv[i], "="))
                    id = k;
            p[id] = (uint8_t)atoi(strchr(argv[i], '=') + 1);
        } else if (!strncmp(argv[i], "random:", 7)) {      /* random:CATEGORY:SEED */
            static uint8_t tmp[NP];
            preset_random(atoi(argv[i] + 7), (uint32_t)atoi(strrchr(argv[i], ':') + 1), p, tmp);
        } else if (!strcmp(argv[i], "raw")) {
            raw = 1;
        } else {
            preset_get(atoi(argv[i]), p);
        }
    }
    (void)raw;
    eng_load(p);
    f = strcmp(argv[1], "-") ? fopen(argv[1], "wb") : 0;
    if (f) {
        fwrite("RIFF", 1, 4, f); w32(f, 36 + total / 128 * 128 * 4); fwrite("WAVEfmt ", 1, 8, f); w32(f, 16); w16(f, 1); w16(f, 2);
        w32(f, 44100); w32(f, 176400); w16(f, 4); w16(f, 16); fwrite("data", 1, 4, f); w32(f, total / 128 * 128 * 4);
    }
    for (i = 0; i < nn; i++)
        eng_note(notes[i], 100);
    t0 = clock();
    for (n = 0; n + 128 <= total; n += 128) {
        if (n <= hold && n + 128 > hold) {
            eng_latch(0);
            for (i = 0; i < nn; i++)
                eng_note(notes[i], 0);
        }
        eng_poll();
        eng_render(l, r, 128);
        for (i = 0; i < 128; i++) {
            double a = l[i], b = r[i], m = 0.5 * (a + b);
            if (a != a || b != b) { printf("NAN at %d\n", n + i); return 1; }
            if (fabs(a) > pk) pk = fabs(a);
            if (fabs(b) > pk) pk = fabs(b);
            sum += 0.5 * (a * a + b * b);
            wide += 0.25 * (a - b) * (a - b);
            dsum += (m - prev) * (m - prev);
            prev = m;
            if (f) {
                double x = a > 1 ? 1 : a < -1 ? -1 : a, y = b > 1 ? 1 : b < -1 ? -1 : b;
                w16(f, (uint32_t)(int32_t)(x * 32767)); w16(f, (uint32_t)(int32_t)(y * 32767));
            }
        }
    }
    cpu = (double)(clock() - t0) / CLOCKS_PER_SEC / (total / 44100.0) * 100.0;
    printf("peak %6.1f dB  rms %6.1f dB  bright %6.0f Hz  width %4.2f  cpu %.2f%%\n", 20 * log10(pk + 1e-9), 10 * log10(sum / total + 1e-12),
           sqrt(dsum / (sum + 1e-12)) * 44100 / 6.2832, sqrt(wide / (sum + 1e-12)), cpu);
    if (f)
        fclose(f);
    return 0;
}
