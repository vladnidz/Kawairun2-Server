#include "kr_audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef KR_ENABLE_AUDIO
#include <SDL2/SDL.h>
static SDL_AudioDeviceID g_dev = 0;
static int g_out_freq = KR_AUDIO_SAMPLE_RATE;
static int g_out_ch = 1;

static void sdl_audio_cb(void *userdata, Uint8 *stream, int len) {
    KrAudioEngine *eng = (KrAudioEngine *)userdata;
    int total_samples = len / (int)sizeof(int16_t);
    int frames = (g_out_ch == 2) ? (total_samples / 2) : total_samples;
    if (frames <= 0) {
        memset(stream, 0, (size_t)len);
        return;
    }
    int16_t tmp[512];
    int16_t *dst = (int16_t *)stream;
    int done = 0;
    while (done < frames) {
        int chunk = frames - done;
        if (chunk > 512) chunk = 512;
        kr_audio_mix_s16(eng, tmp, chunk);
        if (g_out_ch == 2) {
            for (int i = 0; i < chunk; i++) {
                dst[(done + i) * 2]     = tmp[i];
                dst[(done + i) * 2 + 1] = tmp[i];
            }
        } else {
            memcpy(dst + done, tmp, (size_t)chunk * sizeof(int16_t));
        }
        done += chunk;
    }
    (void)g_out_freq;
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

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void kr_audio_unload_bgm(KrAudioEngine *eng) {
    if (!eng) return;
    if (eng->bgm.pcm) {
        free(eng->bgm.pcm);
    }
    memset(&eng->bgm, 0, sizeof(eng->bgm));
}

int kr_audio_load_bgm_wav(KrAudioEngine *eng, const char *path) {
    if (!eng || !path) return -1;
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;

    uint8_t hdr[12];
    if (fread(hdr, 1, 12, fp) != 12 ||
        memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
        fclose(fp);
        return -1;
    }

    int channels = 0, sample_rate = 0, bits = 0;
    uint32_t data_size = 0;
    long data_pos = 0;

    while (!feof(fp)) {
        uint8_t ch[8];
        if (fread(ch, 1, 8, fp) != 8) break;
        uint32_t sz = rd_le32(ch + 4);
        if (memcmp(ch, "fmt ", 4) == 0 && sz >= 16) {
            uint8_t fmt[16];
            if (fread(fmt, 1, 16, fp) != 16) break;
            if (rd_le16(fmt) != 1) { fclose(fp); return -1; } /* PCM only */
            channels = (int)rd_le16(fmt + 2);
            sample_rate = (int)rd_le32(fmt + 4);
            bits = (int)rd_le16(fmt + 14);
            if (sz > 16) fseek(fp, (long)(sz - 16), SEEK_CUR);
        } else if (memcmp(ch, "data", 4) == 0) {
            data_pos = ftell(fp);
            data_size = sz;
            break;
        } else {
            fseek(fp, (long)sz, SEEK_CUR);
        }
    }

    if (channels < 1 || channels > 2 || bits != 16 || sample_rate <= 0 || data_size == 0) {
        fclose(fp);
        return -1;
    }

    /* Cap loaded PCM to ~16 MB (~6 min mono 22kHz) for PS3 RAM safety */
    uint32_t frame_bytes = (uint32_t)(channels * 2);
    uint32_t total_frames = data_size / frame_bytes;
    double step = (double)sample_rate / (double)KR_AUDIO_SAMPLE_RATE;
    uint32_t out_samples = (uint32_t)((double)total_frames / step);
    if (out_samples == 0 || out_samples > 8 * 1024 * 1024u) {
        if (out_samples > 8 * 1024 * 1024u) out_samples = 8 * 1024 * 1024u;
        else { fclose(fp); return -1; }
    }

    int16_t *pcm = (int16_t *)malloc((size_t)out_samples * sizeof(int16_t));
    if (!pcm) { fclose(fp); return -1; }

    fseek(fp, data_pos, SEEK_SET);
    uint8_t *raw = (uint8_t *)malloc((size_t)total_frames * frame_bytes);
    if (!raw) { free(pcm); fclose(fp); return -1; }
    size_t got = fread(raw, 1, (size_t)total_frames * frame_bytes, fp);
    fclose(fp);

    uint32_t got_frames = (uint32_t)(got / frame_bytes);
    for (uint32_t i = 0; i < out_samples; i++) {
        uint32_t src = (uint32_t)((double)i * step);
        if (src >= got_frames) src = got_frames - 1;
        const uint8_t *p = raw + (size_t)src * frame_bytes;
        int32_t s = (int16_t)rd_le16(p);
        if (channels == 2) {
            int32_t r = (int16_t)rd_le16(p + 2);
            s = (s + r) / 2;
        }
        pcm[i] = (int16_t)s;
    }
    free(raw);

    kr_audio_unload_bgm(eng);
    eng->bgm.pcm = pcm;
    eng->bgm.num_samples = (int)out_samples;
    eng->bgm.cursor = 0;
    eng->bgm.volume = 0.28f;
    eng->bgm.loaded = 1;
    return 0;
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
        /* Mix looping official WAV BGM underneath SFX */
        if (eng->bgm.loaded && eng->bgm.pcm && eng->bgm.num_samples > 0) {
            float bg = (float)eng->bgm.pcm[eng->bgm.cursor] / 32768.0f;
            mix += bg * eng->bgm.volume;
            eng->bgm.cursor++;
            if (eng->bgm.cursor >= eng->bgm.num_samples) eng->bgm.cursor = 0;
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
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = sdl_audio_cb;
    want.userdata = eng;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_dev == 0) return -1;
    g_out_freq = have.freq;
    g_out_ch = have.channels;
    SDL_PauseAudioDevice(g_dev, 0);
    return 0;
#else
    return 0;
#endif
}

void kr_audio_stop_sdl(KrAudioEngine *eng) {
#ifdef KR_ENABLE_AUDIO
    if (g_dev != 0) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
#endif
    kr_audio_unload_bgm(eng);
}
