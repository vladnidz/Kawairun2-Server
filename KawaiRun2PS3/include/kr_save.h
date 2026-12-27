#ifndef KR_SAVE_H
#define KR_SAVE_H

#include <stdint.h>

#define KR_SAVE_DIR      "/dev_hdd0/game/KR2P00001/USRDIR"
#define KR_SAVE_PATH     KR_SAVE_DIR "/save.cfg"
#define KR_SAVE_BAK_PATH KR_SAVE_DIR "/save.cfg.bak"
#define KR_SAVE_TMP_PATH KR_SAVE_DIR "/save.cfg.tmp"
#define KR_SAVE_VERSION  3
#define KR_SKIN_COUNT    6
#define KR_MAX_FRIENDS   6

typedef struct {
    const char *name;
    int cost;
    uint8_t body_r, body_g, body_b;
    uint8_t band_r, band_g, band_b;
} KrSkinDef;

typedef struct {
    int version;
    char username[32];
    int total_coins;
    int best_distance;
    int highest_biome;      /* 0=Village .. 4=Ruins */
    int matches_played;
    int wins;
    int losses;
    int total_jumps;
    int equipped_skin;      /* 0..KR_SKIN_COUNT-1 */
    int part_hat;           /* 0=NONE, 1=CAP, 2=CROWN, 3=NINJA, 4=HALO */
    int part_shoes;         /* 0=DARK, 1=RED, 2=GOLD, 3=CYAN */
    uint32_t unlocked_mask; /* bit i = skin i unlocked */
    char friends[KR_MAX_FRIENDS][24];
    int friends_count;
    int audio_muted;
    uint32_t checksum;      /* simple FNV-1a integrity check */
    int recovered_from_bak; /* 1 if loaded from .bak fallback */
} KrSaveData;

void kr_save_init(KrSaveData *s);
uint32_t kr_save_compute_checksum(const KrSaveData *s);
/* Loads primary path, falling back to bak_path if missing/corrupt */
int  kr_save_load_safe(KrSaveData *s, const char *path, const char *bak_path);
int  kr_save_load(KrSaveData *s, const char *path);
/* Atomic write: writes tmp -> backs up existing -> renames tmp into place */
int  kr_save_write_atomic(const KrSaveData *s, const char *path, const char *bak_path);
int  kr_save_write(const KrSaveData *s, const char *path);
void kr_save_record_match(KrSaveData *s, int coins_earned, int distance, int biome_idx, int jumps, int won);
int  kr_save_buy_or_equip_skin(KrSaveData *s, int skin_idx);
int  kr_save_add_friend(KrSaveData *s, const char *name);
int  kr_save_import_cloud_bytes(KrSaveData *s, const uint8_t *data, int len);
const KrSkinDef *kr_skin_get(int idx);

#endif /* KR_SAVE_H */
