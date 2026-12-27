#ifndef KR_SIM_H
#define KR_SIM_H

#include <stdint.h>
#include "kr_config.h"

/*
 * Exact server-matched sync simulation from GameRoomExtension.java
 * plus local 2-player runner kinematics for Milestone 1 & 2.
 */

typedef struct {
    float x;
    float y;
    float vy;
    int on_ground;
    int sliding;
    int alive;
    float slide_timer;
    int jumps;
    float score;
    int color_idx;
} KrRunner;

typedef struct {
    /* Sync state matching GameRoomExtension.java */
    float current_x;        /* Positive distance traveled; server sends -current_x */
    float current_speed;    /* 0 -> 8.0 ramp -> up to 30.0 */
    int completed_bgs;      /* (int)(current_x / 1500.0f) */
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

    /* Simple obstacle track derived from randoms[] */
    float obstacle_x[8];
    int obstacle_kind[8];   /* 0 = low hurdle (jump), 1 = high bar (slide) */
} KrSim;

void kr_sim_init(KrSim *sim, int active_players);
void kr_sim_seed_randoms(KrSim *sim, const float *randoms, int count);
void kr_sim_reset_match(KrSim *sim);

/* Single exact 50 ms GameRoomExtension.java tick */
void kr_sim_server_tick(KrSim *sim);

/* Frame update (dt_ms in milliseconds) applying P1/P2 actions */
void kr_sim_update(KrSim *sim, float dt_ms,
                   uint32_t p1_pressed_act, uint32_t p1_held_act,
                   uint32_t p2_pressed_act, uint32_t p2_held_act);

#endif /* KR_SIM_H */
