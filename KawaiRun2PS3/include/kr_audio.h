#ifndef KR_AUDIO_H
#define KR_AUDIO_H

#include <stdint.h>

typedef enum {
    KR_SFX_JUMP = 0,
    KR_SFX_SLIDE,
    KR_SFX_COIN,
    KR_SFX_POWERUP,
    KR_SFX_HIT,
    KR_SFX_DASH,
    KR_SFX_COUNTDOWN,
    KR_SFX_GO,
    KR_SFX_MENU_MOVE,
    KR_SFX_MENU_OK,
    KR_SFX_WIN,
    KR_SFX_LOSE,
    KR_SFX_COUNT
} KrSfxId;

#define KR_AUDIO_SAMPLE_RATE 22050
#define KR_MAX_VOICES        6
#define KR_BGM_DIR           "/dev_hdd0/game/KR2P00001/USRDIR/music"
#define KR_SFX_DIR           "/dev_hdd0/game/KR2P00001/USRDIR/sfx"

typedef struct {
    int loaded;
    int16_t *pcm;       /* Mono S16 stored at native WAV sample_rate */
    int num_samples;
    int sample_rate;
} KrSfxClip;

typedef struct {
    int loaded;
    int16_t *pcm;       /* Mono S16 stored at native WAV sample_rate */
    int num_samples;
    int sample_rate;
    double cursor_f;    /* Fractional playhead for exact resampling */
    int cursor;         /* Integer playhead (kept in sync for inspection) */
    float volume;
} KrBgmTrack;

typedef struct {
    int active;
    int use_clip;       /* 1 = play sfx_clips[id], 0 = synth fallback */
    double clip_pos;
    KrSfxId id;
    float phase;
    float elapsed;
    float duration;
    float freq_start;
    float freq_end;
    float volume;
    int wave; /* 0 = square, 1 = triangle, 2 = noise */
} KrVoice;

typedef struct {
    int initialized;
    int muted;
    int sample_rate;
    float master_volume;
    uint32_t rng_state;
    KrVoice voices[KR_MAX_VOICES];
    KrSfxClip sfx_clips[KR_SFX_COUNT];
    KrBgmTrack bgm;
} KrAudioEngine;

void kr_audio_init(KrAudioEngine *eng);
void kr_audio_play(KrAudioEngine *eng, KrSfxId id);
void kr_audio_set_muted(KrAudioEngine *eng, int muted);
int  kr_audio_load_bgm_wav(KrAudioEngine *eng, const char *path);
void kr_audio_unload_bgm(KrAudioEngine *eng);
int  kr_audio_load_sfx_wav(KrAudioEngine *eng, KrSfxId id, const char *path);
void kr_audio_unload_sfx(KrAudioEngine *eng);
void kr_audio_mix_s16(KrAudioEngine *eng, int16_t *out, int samples);

/* Platform SDL2 hooks (compiled when KR_ENABLE_AUDIO is defined) */
int  kr_audio_start_sdl(KrAudioEngine *eng);
void kr_audio_stop_sdl(KrAudioEngine *eng);

#endif /* KR_AUDIO_H */
