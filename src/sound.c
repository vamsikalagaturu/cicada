#include "app.h"
#include <math.h>
#include <stdlib.h>

static Sound chime;
static bool ready;
static double next_at;

/* two bell partials a fifth apart (E6, B6) plus their inharmonic overtones, exponential decay */
void sound_init(void)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    const int rate = 44100, n = rate * 14 / 10;
    short *pcm = malloc(sizeof(short) * n);
    const float notes[][3] = {{1318.5f, 1.0f, 0.0f}, {1975.5f, 0.7f, 0.18f}};
    for (int i = 0; i < n; i++) {
        float t = (float)i / rate, v = 0;
        for (int k = 0; k < 2; k++) {
            float tt = t - notes[k][2];
            if (tt < 0) continue;
            float env = expf(-tt * 3.2f) * fminf(1.0f, tt * 400.0f);
            float f = notes[k][0];
            v += notes[k][1] * env * (sinf(6.2831853f * f * tt) + 0.35f * sinf(6.2831853f * f * 2.76f * tt) * expf(-tt * 6) +
                                      0.18f * sinf(6.2831853f * f * 5.40f * tt) * expf(-tt * 9));
        }
        pcm[i] = (short)(v * 0.32f * 32767);
    }
    Wave w = {.frameCount = n, .sampleRate = rate, .sampleSize = 16, .channels = 1, .data = pcm};
    chime = LoadSoundFromWave(w);
    free(pcm);
    ready = true;
}

void sound_chime(void)
{
    if (ready) PlaySound(chime);
}

void sound_update(bool ringing)
{
    if (!ready) return;
    double t = GetTime();
    if (!ringing) {
        next_at = 0;
        return;
    }
    if (t >= next_at) {
        PlaySound(chime);
        next_at = t + 1.6;
    }
}
