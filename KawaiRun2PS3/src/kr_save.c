#include "kr_save.h"
#include <stdio.h>
#include <string.h>

static const KrSkinDef SKINS[KR_SKIN_COUNT] = {
    { "CYAN NINJA",      0,  68, 220, 255, 255,  90,  72 },
    { "SAKURA RUNNER",  25, 255, 118, 175,  90, 120, 255 },
    { "GOLD FLASH",     50, 255, 210,  64, 255, 110,  40 },
    { "EMERALD SPIRIT", 75,  72, 225, 130, 240, 255, 160 },
    { "SHADOW WOLF",   120,  96,  92, 130, 255,  72,  82 },
    { "SOLAR CHAMPION",200, 255, 148,  54, 255, 246, 150 }
};

const KrSkinDef *kr_skin_get(int idx) {
    if (idx < 0 || idx >= KR_SKIN_COUNT) return &SKINS[0];
    return &SKINS[idx];
}

void kr_save_init(KrSaveData *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->unlocked_mask = 1u; /* Skin 0 always unlocked */
    s->equipped_skin = 0;
}

void kr_save_record_match(KrSaveData *s, int coins_earned, int distance, int won) {
    if (!s) return;
    if (coins_earned > 0) s->total_coins += coins_earned;
    if (distance > s->best_distance) s->best_distance = distance;
    s->matches_played++;
    if (won == 1) s->wins++;
    else if (won == 0) s->losses++;
}

/* Returns: 1 = equipped already-owned, 2 = bought & equipped, 0 = not enough coins */
int kr_save_buy_or_equip_skin(KrSaveData *s, int skin_idx) {
    if (!s || skin_idx < 0 || skin_idx >= KR_SKIN_COUNT) return 0;
    uint32_t bit = (1u << (uint32_t)skin_idx);
    if (s->unlocked_mask & bit) {
        s->equipped_skin = skin_idx;
        return 1;
    }
    int cost = SKINS[skin_idx].cost;
    if (s->total_coins >= cost) {
        s->total_coins -= cost;
        s->unlocked_mask |= bit;
        s->equipped_skin = skin_idx;
        return 2;
    }
    return 0;
}

int kr_save_write(const KrSaveData *s, const char *path) {
    if (!s || !path) return -1;
    FILE *fp = fopen(path, "w");
    if (!fp) return -1;
    fprintf(fp, "username=%s\n", s->username);
    fprintf(fp, "coins=%d\n", s->total_coins);
    fprintf(fp, "best=%d\n", s->best_distance);
    fprintf(fp, "matches=%d\n", s->matches_played);
    fprintf(fp, "wins=%d\n", s->wins);
    fprintf(fp, "losses=%d\n", s->losses);
    fprintf(fp, "skin=%d\n", s->equipped_skin);
    fprintf(fp, "unlocked=%u\n", s->unlocked_mask);
    fclose(fp);
    return 0;
}

int kr_save_load(KrSaveData *s, const char *path) {
    if (!s || !path) return -1;
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;
    char line[128];
    while (fgets(line, sizeof(line), fp)) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        int v = 0;
        unsigned int u = 0;
        if (strncmp(line, "username=", 9) == 0) {
            snprintf(s->username, sizeof(s->username), "%.31s", line + 9);
        } else if (sscanf(line, "coins=%d", &v) == 1) {
            s->total_coins = v;
        } else if (sscanf(line, "best=%d", &v) == 1) {
            s->best_distance = v;
        } else if (sscanf(line, "matches=%d", &v) == 1) {
            s->matches_played = v;
        } else if (sscanf(line, "wins=%d", &v) == 1) {
            s->wins = v;
        } else if (sscanf(line, "losses=%d", &v) == 1) {
            s->losses = v;
        } else if (sscanf(line, "skin=%d", &v) == 1 && v >= 0 && v < KR_SKIN_COUNT) {
            s->equipped_skin = v;
        } else if (sscanf(line, "unlocked=%u", &u) == 1) {
            s->unlocked_mask = u | 1u;
        }
    }
    fclose(fp);
    return 0;
}
