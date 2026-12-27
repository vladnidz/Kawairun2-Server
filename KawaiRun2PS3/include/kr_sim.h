#ifndef KR_SIM_H
#define KR_SIM_H

#include <stdint.h>
#include "kr_config.h"

/*
 * Exact server-matched sync simulation from GameRoomExtension.java
 * plus Milestone 2 biome progression, coins, particles & online sync hook.
 */

#define KR_MAX_OBSTACLES 8
#define KR_MAX_COINS     12
#define KR_MAX_PARTICLES 24

typedef struct {
    float x;
    float y;
    float vy;
    int on_ground;
    int sliding;
    int alive;
    float slide_timer;
    float anim_phase;
    int jumps;
    int coins;
    float score;
    int color_idx;
} KrRunner;

typedef struct {
    float x, y, vx, vy, life;
    uint8_t r, g, b;
} KrParticle;

typedef struct {
    /* Sync state matching GameRoomExtension.java */
    float current_x;        /* Positive distance traveled; server sends -current_x */
    float current_speed;    /* 0 -> 8.0 ramp -> up to 30.0 */
    int completed_bgs;      /* (int)(current_x / 1500.0f) */
    KrBiome biome;          /* Cycles Village -> Castle -> Caves -> Factory -> Ruins */
    int online_synced;      /* 1 = driven by live SetNewBackgroundX */
    int tick_count;
    float tick_accum_ms;
    int game_ended;
    int is_paused;

    /* Deterministic randoms[100] from AddReadyHandler.java */
    float randoms[KR_RANDOMS_COUNT];
    int random_cursor;

    /* Two local/synced runners */
    KrRunner runners[KR_MAX_PLAYERS];
    int active_players;     /* 1 or 2 */
    int winner;             /* -1 = none, 0 = P1, 1 = P2, 2 = draw */

    /* Obstacle track derived from randoms[] */
    float obstacle_x[KR_MAX_OBSTACLES];
    int obstacle_kind[KR_MAX_OBSTACLES];   /* 0 = low hurdle (jump), 1 = high bar (slide) */

    /* Collectible coins */
    float coin_x[KR_MAX_COINS];
    float coin_y[KR_MAX_COINS];
    int coin_active[KR_MAX_COINS];

    /* Jump / slide / coin burst particles */
    KrParticle particles[KR_MAX_PARTICLES];
} KrSim;

void kr_sim_init(KrSim *sim, int active_players);
void kr_sim_seed_randoms(KrSim *sim, const float *randoms, int count);
void kr_sim_reset_match(KrSim *sim);

/* Single exact 50 ms GameRoomExtension.java tick */
void kr_sim_server_tick(KrSim *sim);

/* Apply live server SetNewBackgroundX (x is negative on wire) */
void kr_sim_apply_server_sync(KrSim *sim, float neg_x, float speed);

/* Frame update (dt_ms in milliseconds) applying P1/P2 actions */
void kr_sim_update(KrSim *sim, float dt_ms,
                   uint32_t p1_pressed_act, uint32_t p1_held_act,
                   uint32_t p2_pressed_act, uint32_t p2_held_act);

const char *kr_biome_name(KrBiome biome);

#endif /* KR_SIM_H */
