/* From the chip's sound to the speakers'. Its square waves have overtones far above what 48000 samples a second can
 * hold; cut off carelessly they come back as a harshness that a Game Boy doesn't have. So the sound is made at four
 * times the rate, and what is too high is taken out before three of four samples are left out. */
#include "port.h"

enum { TAPS = 128, KEEP = TAPS - TONE_TIMES };

static void MakeFilter(float taps[TAPS])
{
    const double cutoff = 0.5 / TONE_TIMES * 0.93; /* of the high rate */
    double sum = 0;
    for (int i = 0; i < TAPS; i++) {
        double x = i - (TAPS - 1) / 2.0, turn = 2 * SDL_PI_D * i / (TAPS - 1);
        double window = 0.35875 - 0.48829 * SDL_cos(turn) + 0.14128 * SDL_cos(2 * turn) - 0.01168 * SDL_cos(3 * turn);
        double v = SDL_sin(2 * SDL_PI_D * cutoff * x) / (SDL_PI_D * x) * window;
        taps[i] = (float)v;
        sum += v;
    }
    for (int i = 0; i < TAPS; i++) taps[i] = (float)(taps[i] / sum);
}

typedef struct { double b0, b1, b2, a1, a2, z[2][2]; } Filter;

static void Pass(Filter *f, float *samples, int count)
{
    for (int n = 0; n < count * 2; n++) {
        double *z = f->z[n & 1], in = samples[n], out = f->b0 * in + z[0];
        z[0] = f->b1 * in - f->a1 * out + z[1];
        z[1] = f->b2 * in - f->a2 * out;
        samples[n] = (float)out;
    }
}

/* What is above hz gets less, 12 dB an octave: the buzz of the square waves is rounder. */
static void SetLowpass(Filter *f, double hz, int rate)
{
    const double w = SDL_tan(SDL_PI_D * hz / rate), root = SDL_sqrt(2), a = 1 / (1 + root * w + w * w);
    f->b0 = f->b2 = w * w * a;
    f->b1 = 2 * f->b0;
    f->a1 = 2 * (w * w - 1) * a;
    f->a2 = (1 - root * w + w * w) * a;
}

/* What is below hz, or above it, gets louder or quieter by db. */
static void SetShelf(Filter *f, bool above, double hz, double db, int rate)
{
    const double a = SDL_pow(10, db / 40), w = 2 * SDL_PI_D * hz / rate, s = above ? -1 : 1, c = s * SDL_cos(w);
    const double k = SDL_sin(w) * SDL_sqrt(2 * a), a0 = a + 1 + (a - 1) * c + k;
    f->b0 = a * (a + 1 - (a - 1) * c + k) / a0;
    f->b1 = s * 2 * a * (a - 1 - (a + 1) * c) / a0;
    f->b2 = a * (a + 1 - (a - 1) * c - k) / a0;
    f->a1 = s * -2 * (a - 1 + (a + 1) * c) / a0;
    f->a2 = (a + 1 + (a - 1) * c - k) / a0;
}

/* The player's tone, bass and treble. */
void Equalize(float *samples, int count, int rate)
{
    enum { DB_A_STEP = 2, BASS = 250, TREBLE = 3000 };
    static Filter low, bass, treble;
    if (settings.tone) {
        SetLowpass(&low, settings.tone == TONE_SOFT ? 6000 : 3000, rate);
        Pass(&low, samples, count);
    }
    if (settings.bass) {
        SetShelf(&bass, false, BASS, settings.bass * DB_A_STEP, rate);
        Pass(&bass, samples, count);
    }
    if (settings.treble) {
        SetShelf(&treble, true, TREBLE, settings.treble * DB_A_STEP, rate);
        Pass(&treble, samples, count);
    }
    if (settings.bass <= 0 && settings.treble <= 0) return;
    for (int n = 0; n < count * 2; n++) { /* the loudest places bend rather than break */
        const float most = 0.7f, over = SDL_fabsf(samples[n]) - most;
        if (over > 0) samples[n] = SDL_copysignf(most + (1 - most) * over / (over + 1 - most), samples[n]);
    }
}

/* in: count * TONE_TIMES samples for each side. */
void Tone(const float *in, float *out, int count, int rate)
{
    static float taps[TAPS], line[(KEEP + TONE_MOST * TONE_TIMES) * 2];
    if (!taps[0]) MakeFilter(taps);
    SDL_memcpy(line + KEEP * 2, in, count * TONE_TIMES * 2 * sizeof *in);
    for (int n = 0; n < count; n++) {
        const float *from = line + n * TONE_TIMES * 2;
        float left = 0, right = 0;
        for (int i = 0; i < TAPS; i++) {
            left += from[i * 2] * taps[i];
            right += from[i * 2 + 1] * taps[i];
        }
        out[n * 2] = left;
        out[n * 2 + 1] = right;
    }
    SDL_memmove(line, line + count * TONE_TIMES * 2, KEEP * 2 * sizeof *line);
    Equalize(out, count, rate);
}
