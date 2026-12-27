#include "kr_audio.h"
#include <math.h>
#include <string.h>

#ifdef KR_ENABLE_AUDIO
#include <SDL2/SDL.h>
static SDL_AudioDeviceID g_dev = 0;

static void sdl_audio_cb(void *userdata, Uint8 *stream, int len) {
    KrAudioEngine *eng = (KrAudioEngine *)userdata;
    int samples = len / (int)sizeof(int16_t);
    kr_audio_mix_s16(eng, (int16_t *)stream, samples);
}
#endif

void kr_audio_init(KrAudioEngine *eng) {
    if (!eng) return;
    memset(eng, 0, sizeof(*eng));
    eng->master_volume = 0.35f;
    eng->rng_state = 0x12345678u;
    eng->initialized = 1;
}

void kr_audio_set_muted(KrAudioEngine *eng, int muted) {
    if (!eng) return;
    eng->muted = muted ? 1 : 0;
}

void kr_audio_play(KrAudioEngine *eng, KrSfxId id) {
    if (!eng || eng->muted || id < 0 || id >= KR_SFX_COUNT) return;

    int slot = 0;
    float max_elapsed = -1.0f;
    for (int i = 0; i < KR_MAX_VOICES; i++) {
        if (!eng->voices[i].active) { slot = i; break; }
        if (eng->voices[i].elapsed > max_elapsed) {
            max_elapsed = eng->voices[i].elapsed;
            slot = i;
        }
    }

    KrVoice *v = &eng->voices[slot];
    memset(v, 0, sizeof(*v));
    v->active = 1;
    v->id = id;

    switch (id) {
        case KR_SFX_JUMP:      v->freq_start = 260.0f; v->freq_end = 620.0f; v->duration = 0.14f; v->volume = 0.65f; v->wave = 0; break;
        case KR_SFX_SLIDE:     v->freq_start = 240.0f; v->freq_end = 110.0f; v->duration = 0.16f; v->volume = 0.45f; v->wave = 2; break;
        case KR_SFX_COIN:      v->freq_start = 880.0f; v->freq_end = 1320.0f; v->duration = 0.12f; v->volume = 0.60f; v->wave = 1; break;
        case KR_SFX_POWERUP:   v->freq_start = 440.0f; v->freq_end = 1175.0f; v->duration = 0.28f; v->volume = 0.70f; v->wave = 0; break;
        case KR_SFX_HIT:       v->freq_start = 180.0f; v->freq_end = 55.0f;  v->duration = 0.24f; v->volume = 0.85f; v->wave = 2; break;
        case KR_SFX_DASH:      v->freq_start = 320.0f; v->freq_end = 960.0f; v->duration = 0.18f; v->volume = 0.60f; v->wave = 2; break;
        case KR_SFX_COUNTDOWN: v->freq_start = 440.0f; v->freq_end = 440.0f; v->duration = 0.12f; v->volume = 0.55f; v->wave = 0; break;
        case KR_SFX_GO:        v->freq_start = 880.0f; v->freq_end = 1046.0f; v->duration = 0.22f; v->volume = 0.70f; v->wave = 0; break;
        case KR_SFX_MENU_MOVE: v->freq_start = 520.0f; v->freq_end = 600.0f; v->duration = 0.045f; v->volume = 0.35f; v->wave = 1; break;
        case KR_SFX_MENU_OK:   v->freq_start = 660.0f; v->freq_end = 880.0f; v->duration = 0.08f; v->volume = 0.45f; v->wave = 1; break;
        case KR_SFX_WIN:       v->freq_start = 523.0f; v->freq_end = 1046.0f; v->duration = 0.42f; v->volume = 0.75f; v->wave = 0; break;
        case KR_SFX_LOSE:      v->freq_start = 330.0f; v->freq_end = 130.0f; v->duration = 0.42f; v->volume = 0.70f; v->wave = 0; break;
        default: v->active = 0; break;
    }
}

void kr_audio_mix_s16(KrAudioEngine *eng, int16_t *out, int samples) {
    if (!out || samples <= 0) return;
    memset(out, 0, (size_t)samples * sizeof(int16_t));
    if (!eng || eng->muted) return;

    float dt = 1.0f / (float)KR_AUDIO_SAMPLE_RATE;

    for (int i = 0; i < samples; i++) {
        float mix = 0.0f;
        for (int vi = 0; vi < KR_MAX_VOICES; vi++) {
            KrVoice *v = &eng->voices[vi];
            if (!v->active) continue;

            float t = v->elapsed / v->duration;
            if (t >= 1.0f) {
                v->active = 0;
                continue;
            }
            float freq = v->freq_start + (v->freq_end - v->freq_start) * t;
            float env = 1.0f - t;
            float s = 0.0f;

            if (v->wave == 0) {
                s = (v->phase < 0.5f) ? 1.0f : -1.0f;
            } else if (v->wave == 1) {
                s = (v->phase < 0.5f) ? (4.0f * v->phase - 1.0f) : (3.0f - 4.0f * v->phase);
            } else {
                eng->rng_state = eng->rng_state * 1664525u + 1013904223u;
                s = ((float)(eng->rng_state >> 16) / 32767.5f) - 1.0f;
            }

            v->phase += freq * dt;
            if (v->phase >= 1.0f) v->phase -= (float)((int)v->phase);
            v->elapsed += dt;
            mix += s * env * v->volume;
        }
        mix *= eng->master_volume;
        if (mix > 1.0f) mix = 1.0f;
        if (mix < -1.0f) mix = -1.0f;
        out[i] = (int16_t)(mix * 32000.0f);
    }
}

int kr_audio_start_sdl(KrAudioEngine *eng) {
    if (!eng) return -1;
#ifdef KR_ENABLE_AUDIO
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = KR_AUDIO_SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = sdl_audio_cb;
    want.userdata = eng;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_dev == 0) return -1;
    SDL_PauseAudioDevice(g_dev, 0);
    return 0;
#else
    return 0;
#endif
}

void kr_audio_stop_sdl(KrAudioEngine *eng) {
    (void)eng;
#ifdef KR_ENABLE_AUDIO
    if (g_dev != 0) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
#endif
}
