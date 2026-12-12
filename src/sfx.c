#include "sfx.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLES_PER_TICK 128

/* Le moteur tourne en boucle continue (2 oscillateurs + bruit).
   Les one-shots sont synthétisés à la volée dans un buffer intermédiaire. */
struct Sfx {
    SDL_AudioStream *stream;
    float phase1, phase2, noise_state;
    float engine_gain, engine_target;
    float skid_gain, skid_target;
    float skid_phase;
    float oneshot[48000 / 4];   /* max ~0,25 s de one-shot à 48 kHz mono f32 */
    int oneshot_len, oneshot_pos;
    float oneshot_gain;
    uint32_t rng;
};

static float next_noise(Sfx *s)
{
    s->rng = s->rng * 1664525u + 1013904223u;
    return (float)((int32_t)s->rng >> 9) / 8388608.0f;
}

static void push_oneshot(Sfx *s, const float *buf, int len, float gain)
{
    const int n = len < 12000 ? len : 12000;
    memcpy(s->oneshot, buf, n * sizeof(float));
    s->oneshot_len = n;
    s->oneshot_pos = 0;
    s->oneshot_gain = gain;
}

static void make_crash(Sfx *s)
{
    float buf[6000];
    for (int i = 0; i < 6000; ++i) {
        const float t = (float)i / 48000.0f;
        const float env = expf(-t * 26.0f);
        buf[i] = next_noise(s) * env * 0.9f + sinf(2.0f * M_PI * 70.0f * t) * env * 0.35f;
    }
    push_oneshot(s, buf, 6000, 0.85f);
}

static void make_checkpoint(Sfx *s)
{
    float buf[8000];
    for (int i = 0; i < 8000; ++i) {
        const float t = (float)i / 48000.0f;
        const float env = t < 0.08f ? t / 0.08f : expf(-(t - 0.08f) * 9.0f);
        const float f = t < 0.09f ? 660.0f : 990.0f;
        buf[i] = sinf(2.0f * M_PI * f * t) * env * 0.5f;
    }
    push_oneshot(s, buf, 8000, 0.7f);
}

static void make_lap(Sfx *s)
{
    float buf[14000];
    for (int i = 0; i < 14000; ++i) {
        const float t = (float)i / 48000.0f;
        const float env = t < 0.05f ? t / 0.05f : expf(-(t - 0.05f) * 5.0f);
        const float f = t < 0.11f ? 523.0f : (t < 0.22f ? 659.0f : 784.0f);
        buf[i] = sinf(2.0f * M_PI * f * t) * env * 0.5f;
    }
    push_oneshot(s, buf, 14000, 0.7f);
}

static void make_win(Sfx *s)
{
    float buf[24000];
    const float notes[6] = { 523.0f, 659.0f, 784.0f, 1047.0f, 784.0f, 1047.0f };
    for (int i = 0; i < 24000; ++i) {
        const float t = (float)i / 48000.0f;
        const int n = (int)(t / 0.09f);
        const float env = expf(-(t - n * 0.09f) * 4.5f);
        buf[i] = sinf(2.0f * M_PI * notes[n < 6 ? n : 5] * t) * env * 0.45f;
    }
    push_oneshot(s, buf, 24000, 0.8f);
}

static void make_beep(Sfx *s, float freq, float dur)
{
    const int n = (int)(dur * 48000.0f);
    float buf[24000];
    for (int i = 0; i < n; ++i) {
        const float t = (float)i / 48000.0f;
        const float env = t < 0.01f ? t / 0.01f : expf(-(t - 0.01f) * 6.0f);
        buf[i] = sinf(2.0f * M_PI * freq * t) * env * 0.55f;
    }
    push_oneshot(s, buf, n, 0.8f);
}

static void fill_buffer(Sfx *s, float *out, int frames)
{
    for (int i = 0; i < frames; ++i) {
        /* Moteur : fondamentale + harmonique + bruit filtré par le régime. */
        const float f1 = 42.0f + s->engine_target * 150.0f;
        const float f2 = f1 * 1.51f;
        s->phase1 += f1 / 48000.0f;
        s->phase2 += f2 / 48000.0f;
        if (s->phase1 > 1.0f) s->phase1 -= 1.0f;
        if (s->phase2 > 1.0f) s->phase2 -= 1.0f;
        float sample = (sinf(2.0f * M_PI * s->phase1) * 0.6f
                        + sinf(2.0f * M_PI * s->phase2) * 0.25f
                        + next_noise(s) * (0.06f + s->engine_target * 0.22f))
                       * s->engine_gain;

        /* Dérapage : souffle large bande. */
        s->skid_phase += 1.0f / 48000.0f;
        if (s->skid_phase > 1.0f) s->skid_phase -= 1.0f;
        sample += next_noise(s) * s->skid_gain * 0.45f;

        if (s->oneshot_pos < s->oneshot_len)
            sample += s->oneshot[s->oneshot_pos++] * s->oneshot_gain;

        out[i] = sample * 0.55f;
    }
    s->engine_gain += (s->engine_target - s->engine_gain) * 0.10f;
    s->skid_gain += (s->skid_target - s->skid_gain) * 0.18f;
}

static void SDLCALL audio_callback(void *userdata, SDL_AudioStream *stream,
                                   int additional_amount, int total)
{
    Sfx *s = (Sfx *)userdata;
    (void)stream; (void)total;
    if (additional_amount <= 0) return;
    float buf[4096];
    while (additional_amount > 0) {
        const int frames = additional_amount / (int)sizeof(float);
        const int chunk = frames > 4096 ? 4096 : frames;
        if (chunk <= 0) break;
        fill_buffer(s, buf, chunk);
        SDL_PutAudioStreamData(stream, buf, chunk * (int)sizeof(float));
        additional_amount -= chunk * (int)sizeof(float);
    }
}

Sfx *sfx_create(void)
{
    Sfx *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->rng = 2463534242u;

    const SDL_AudioSpec spec = { SDL_AUDIO_F32, 1, 48000 };
    s->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                          &spec, audio_callback, s);
    if (!s->stream) {
        free(s);
        return NULL;
    }
    SDL_ResumeAudioStreamDevice(s->stream);
    return s;
}

void sfx_destroy(Sfx *s)
{
    if (!s) return;
    if (s->stream) SDL_DestroyAudioStream(s->stream);
    free(s);
}

void sfx_engine(Sfx *s, float rpm, float load)
{
    if (rpm < 0.0f) rpm = 0.0f;
    if (rpm > 1.0f) rpm = 1.0f;
    s->engine_target = 0.10f + rpm * 0.30f + load * 0.12f;
}

void sfx_skid(Sfx *s, float intensity)
{
    if (intensity < 0.0f) intensity = 0.0f;
    if (intensity > 1.0f) intensity = 1.0f;
    s->skid_target = intensity * 0.55f;
}

void sfx_crash(Sfx *s)   { make_crash(s); }
void sfx_checkpoint(Sfx *s) { make_checkpoint(s); }
void sfx_lap(Sfx *s)     { make_lap(s); }
void sfx_win(Sfx *s)     { make_win(s); }

void sfx_countdown(Sfx *s, int n)
{
    if (n > 0) make_beep(s, 440.0f, 0.12f);
    else make_beep(s, 880.0f, 0.35f);
}
