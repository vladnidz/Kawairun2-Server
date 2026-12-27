#include "kr_save.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const KrSkinDef SKINS[KR_SKIN_COUNT] = {
    { "CYAN NINJA",       0,  68, 220, 255, 255,  90,  72 },
    { "SAKURA RUNNER",   25, 255, 118, 175,  90, 120, 255 },
    { "GOLD FLASH",      50, 255, 210,  64, 255, 110,  40 },
    { "EMERALD SPIRIT",  75,  72, 225, 130, 240, 255, 160 },
    { "SHADOW WOLF",    120,  96,  92, 130, 255,  72,  82 },
    { "SOLAR CHAMPION", 200, 255, 148,  54, 255, 246, 150 }
};

const KrSkinDef *kr_skin_get(int idx) {
    if (idx < 0 || idx >= KR_SKIN_COUNT) return &SKINS[0];
    return &SKINS[idx];
}

void kr_save_init(KrSaveData *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->version = KR_SAVE_VERSION;
    s->unlocked_mask = 1u; /* Skin 0 always unlocked */
    s->equipped_skin = 0;
}

uint32_t kr_save_compute_checksum(const KrSaveData *s) {
    if (!s) return 0u;
    uint32_t h = 2166136261u;
    int vals[] = {
        s->version, s->total_coins, s->best_distance, s->highest_biome,
        s->matches_played, s->wins, s->losses, s->total_jumps,
        s->equipped_skin, s->part_hat, s->part_shoes, (int)s->unlocked_mask, s->audio_muted
    };
    for (size_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
        uint32_t v = (uint32_t)vals[i];
        h ^= v;
        h *= 16777619u;
    }
    for (const char *p = s->username; *p; p++) {
        h ^= (uint8_t)*p;
        h *= 16777619u;
    }
    return h;
}

void kr_save_record_match(KrSaveData *s, int coins_earned, int distance,
                          int biome_idx, int jumps, int won) {
    if (!s) return;
    if (coins_earned > 0) s->total_coins += coins_earned;
    if (distance > s->best_distance) s->best_distance = distance;
    if (biome_idx > s->highest_biome && biome_idx <= 4) s->highest_biome = biome_idx;
    if (jumps > 0) s->total_jumps += jumps;
    s->matches_played++;
    if (won == 1) s->wins++;
    else if (won == 0) s->losses++;
    s->checksum = kr_save_compute_checksum(s);
}

/* Returns: 1 = equipped already-owned, 2 = bought & equipped, 0 = not enough coins */
int kr_save_buy_or_equip_skin(KrSaveData *s, int skin_idx) {
    if (!s || skin_idx < 0 || skin_idx >= KR_SKIN_COUNT) return 0;
    uint32_t bit = (1u << (uint32_t)skin_idx);
    if (s->unlocked_mask & bit) {
        s->equipped_skin = skin_idx;
        s->checksum = kr_save_compute_checksum(s);
        return 1;
    }
    int cost = SKINS[skin_idx].cost;
    if (s->total_coins >= cost) {
        s->total_coins -= cost;
        s->unlocked_mask |= bit;
        s->equipped_skin = skin_idx;
        s->checksum = kr_save_compute_checksum(s);
        return 2;
    }
    return 0;
}

/* Returns 1 if added, 0 if full/duplicate/empty */
int kr_save_add_friend(KrSaveData *s, const char *name) {
    if (!s || !name || !name[0]) return 0;
    if (s->friends_count >= KR_MAX_FRIENDS) return 0;
    for (int i = 0; i < s->friends_count; i++) {
        if (strcmp(s->friends[i], name) == 0) return 0;
    }
    snprintf(s->friends[s->friends_count], sizeof(s->friends[0]), "%.23s", name);
    s->friends_count++;
    s->checksum = kr_save_compute_checksum(s);
    return 1;
}

/* Safely merges plain key=value fields from cloud SaveRecieve if present */
int kr_save_import_cloud_bytes(KrSaveData *s, const uint8_t *data, int len) {
    if (!s || !data || len <= 0) return 0;
    char buf[513];
    int copy = (len < 512) ? len : 512;
    memcpy(buf, data, (size_t)copy);
    buf[copy] = '\0';
    int merged = 0;
    char *p = buf;
    while (p && *p) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = '\0';
        int v = 0;
        if (sscanf(p, "coins=%d", &v) == 1 && v > s->total_coins) { s->total_coins = v; merged = 1; }
        else if (sscanf(p, "best=%d", &v) == 1 && v > s->best_distance) { s->best_distance = v; merged = 1; }
        else if (sscanf(p, "wins=%d", &v) == 1 && v > s->wins) { s->wins = v; merged = 1; }
        else if (sscanf(p, "losses=%d", &v) == 1 && v > s->losses) { s->losses = v; merged = 1; }
        p = nl ? (nl + 1) : NULL;
    }
    if (merged) s->checksum = kr_save_compute_checksum(s);
    return merged;
}

static void ensure_parent_dir(const char *path) {
    char dir[256];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash && slash != dir) {
        *slash = '\0';
        mkdir(dir, 0777);
    }
}

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return -1; }
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fclose(in); fclose(out); return -1;
        }
    }
    fflush(out);
    fclose(in);
    fclose(out);
    return 0;
}

int kr_save_write(const KrSaveData *s, const char *path) {
    if (!s || !path) return -1;
    ensure_parent_dir(path);
    FILE *fp = fopen(path, "w");
    if (!fp) return -1;
    uint32_t csum = kr_save_compute_checksum(s);
    fprintf(fp, "version=%d\n", s->version > 0 ? s->version : KR_SAVE_VERSION);
    fprintf(fp, "username=%s\n", s->username);
    fprintf(fp, "coins=%d\n", s->total_coins);
    fprintf(fp, "best=%d\n", s->best_distance);
    fprintf(fp, "biome=%d\n", s->highest_biome);
    fprintf(fp, "matches=%d\n", s->matches_played);
    fprintf(fp, "wins=%d\n", s->wins);
    fprintf(fp, "losses=%d\n", s->losses);
    fprintf(fp, "jumps=%d\n", s->total_jumps);
    fprintf(fp, "skin=%d\n", s->equipped_skin);
    fprintf(fp, "hat=%d\n", s->part_hat);
    fprintf(fp, "shoes=%d\n", s->part_shoes);
    fprintf(fp, "unlocked=%u\n", s->unlocked_mask | 1u);
    fprintf(fp, "muted=%d\n", s->audio_muted ? 1 : 0);
    for (int i = 0; i < s->friends_count && i < KR_MAX_FRIENDS; i++) {
        fprintf(fp, "friend=%s\n", s->friends[i]);
    }
    fprintf(fp, "checksum=%u\n", csum);
    fflush(fp);
    int rc = fclose(fp);
    return (rc == 0) ? 0 : -1;
}

int kr_save_write_atomic(const KrSaveData *s, const char *path, const char *bak_path) {
    if (!s || !path) return -1;
    char tmp[280];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (kr_save_write(s, tmp) != 0) {
        return -1;
    }
    /* Backup current save before replacing */
    if (bak_path) {
        copy_file(path, bak_path);
    }
    remove(path);
    if (rename(tmp, path) != 0) {
        /* Fallback copy if cross-device or FS quirk */
        if (copy_file(tmp, path) != 0) {
            return -1;
        }
        remove(tmp);
    }
    return 0;
}

int kr_save_load(KrSaveData *s, const char *path) {
    if (!s || !path) return -1;
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;

    KrSaveData tmp;
    kr_save_init(&tmp);
    int has_checksum = 0;
    uint32_t file_csum = 0u;
    int got_any = 0;

    char line[160];
    while (fgets(line, sizeof(line), fp)) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        int v = 0;
        unsigned int u = 0;
        if (sscanf(line, "version=%d", &v) == 1) {
            tmp.version = v; got_any = 1;
        } else if (strncmp(line, "username=", 9) == 0) {
            snprintf(tmp.username, sizeof(tmp.username), "%.31s", line + 9); got_any = 1;
        } else if (sscanf(line, "coins=%d", &v) == 1 && v >= 0) {
            tmp.total_coins = v; got_any = 1;
        } else if (sscanf(line, "best=%d", &v) == 1 && v >= 0) {
            tmp.best_distance = v; got_any = 1;
        } else if (sscanf(line, "biome=%d", &v) == 1 && v >= 0 && v <= 4) {
            tmp.highest_biome = v; got_any = 1;
        } else if (sscanf(line, "matches=%d", &v) == 1 && v >= 0) {
            tmp.matches_played = v; got_any = 1;
        } else if (sscanf(line, "wins=%d", &v) == 1 && v >= 0) {
            tmp.wins = v; got_any = 1;
        } else if (sscanf(line, "losses=%d", &v) == 1 && v >= 0) {
            tmp.losses = v; got_any = 1;
        } else if (sscanf(line, "jumps=%d", &v) == 1 && v >= 0) {
            tmp.total_jumps = v; got_any = 1;
        } else if (sscanf(line, "skin=%d", &v) == 1 && v >= 0 && v < KR_SKIN_COUNT) {
            tmp.equipped_skin = v; got_any = 1;
        } else if (sscanf(line, "hat=%d", &v) == 1 && v >= 0 && v <= 4) {
            tmp.part_hat = v; got_any = 1;
        } else if (sscanf(line, "shoes=%d", &v) == 1 && v >= 0 && v <= 3) {
            tmp.part_shoes = v; got_any = 1;
        } else if (sscanf(line, "unlocked=%u", &u) == 1) {
            tmp.unlocked_mask = u | 1u; got_any = 1;
        } else if (sscanf(line, "muted=%d", &v) == 1) {
            tmp.audio_muted = v ? 1 : 0; got_any = 1;
        } else if (strncmp(line, "friend=", 7) == 0 && tmp.friends_count < KR_MAX_FRIENDS) {
            snprintf(tmp.friends[tmp.friends_count++], sizeof(tmp.friends[0]), "%.23s", line + 7);
            got_any = 1;
        } else if (sscanf(line, "checksum=%u", &u) == 1) {
            has_checksum = 1;
            file_csum = u;
        }
    }
    fclose(fp);

    if (!got_any) return -1;
    if (has_checksum) {
        uint32_t expected = kr_save_compute_checksum(&tmp);
        if (file_csum != expected) {
            return -2; /* Corrupt checksum */
        }
        tmp.checksum = expected;
    } else {
        tmp.checksum = kr_save_compute_checksum(&tmp);
    }

    *s = tmp;
    return 0;
}

int kr_save_load_safe(KrSaveData *s, const char *path, const char *bak_path) {
    if (!s || !path) return -1;
    if (kr_save_load(s, path) == 0) {
        s->recovered_from_bak = 0;
        return 0;
    }
    if (bak_path && kr_save_load(s, bak_path) == 0) {
        s->recovered_from_bak = 1;
        /* Restore primary from good backup */
        kr_save_write(s, path);
        return 1;
    }
    return -1;
}
