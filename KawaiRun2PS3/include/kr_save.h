#ifndef KR_SAVE_H
#define KR_SAVE_H

#include <stdint.h>

#define KR_SAVE_PATH "/dev_hdd0/game/KR2P00001/USRDIR/save.cfg"
#define KR_SKIN_COUNT 6

typedef struct {
    const char *name;
    int cost;
    uint8_t body_r, body_g, body_b;
    uint8_t band_r, band_g, band_b;
} KrSkinDef;

typedef struct {
    char username[32];
    int total_coins;
    int best_distance;
    int matches_played;
    int wins;
    int losses;
    int equipped_skin;      /* 0..KR_SKIN_COUNT-1 */
    uint32_t unlocked_mask; /* bit i = skin i unlocked */
} KrSaveData;

void kr_save_init(KrSaveData *s);
int  kr_save_load(KrSaveData *s, const char *path);
int  kr_save_write(const KrSaveData *s, const char *path);
void kr_save_record_match(KrSaveData *s, int coins_earned, int distance, int won);
int  kr_save_buy_or_equip_skin(KrSaveData *s, int skin_idx);
const KrSkinDef *kr_skin_get(int idx);

#endif /* KR_SAVE_H */
