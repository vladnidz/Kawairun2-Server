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
#define KR_MAX_PARTICLES 28
#define KR_MAX_PLATFORMS 4
#define KR_MAX_ENEMIES   3
#define KR_MAX_POWERUPS  3

/* Powerup types (matches Powerup module in definitions-BfcuxT8j.js) */
typedef enum {
    KR_PWR_NONE = 0,
    KR_PWR_SHIELD,
    KR_PWR_MAGNET,
    KR_PWR_DASH
} KrPowerupType;

/* Enemy types (matches AIBee / AIGhost in definitions-BfcuxT8j.js) */
typedef enum {
    KR_ENEMY_BEE = 0,
    KR_ENEMY_GHOST = 1
} KrEnemyType;

/* Audio event flags returned by kr_sim_update */
#define KR_EVT_JUMP      (1u << 0)
#define KR_EVT_SLIDE     (1u << 1)
#define KR_EVT_COIN      (1u << 2)
#define KR_EVT_POWERUP   (1u << 3)
#define KR_EVT_HIT       (1u << 4)
#define KR_EVT_DASH      (1u << 5)
#define KR_EVT_COUNTDOWN (1u << 6)
#define KR_EVT_GO        (1u << 7)
#define KR_EVT_END       (1u << 8)

typedef struct {
    float x;
    float y;
    float vx;               /* Exact PlayerMultiplayer vx (xSpeed=7, *=0.8 friction) */
    float vy;
    int on_ground;
    int sliding;
    int rolling;            /* Exact roll combo state after slide release */
    int can_roll;           /* Exact rollPermissionTime=700ms window */
    int alive;
    float slide_timer;
    float roll_perm_timer;
    float anim_phase;
    int jumps;
    int coins;
    float score;
    int color_idx;
    /* Powerup / ability state */
    int shield_charges;
    float magnet_timer;
    float dash_timer;
    float dash_cooldown;
    /* Exact PlayerMultiplayer jump/hover/float state (GameEngine.js @ 45 FPS) */
    float jump_push;        /* Starts at 22.0, decremented by jump_grav */
    float jump_grav;        /* Starts at 1.5, 0 during 150ms hover, then 1.15 */
    int hover_avail;        /* 1 until hover plateau triggered or jump released */
    float hover_timer;      /* Exact hoverTime=150ms */
    int can_float;          /* 1 until air-float used */
    int float_in_air;       /* 1 while hovering motionless for floatTime=1200ms */
    float float_timer;      /* Exact floatTime=1200ms */
} KrRunner;

typedef struct {
    float x, y, w;
} KrPlatform;

typedef struct {
    float x, y, base_y;
    float phase;
    int active;
    KrEnemyType type;
} KrEnemy;

typedef struct {
    float x, y;
    int active;
    KrPowerupType type;
} KrPowerupItem;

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
    float countdown_timer;  /* 3.0 -> 0.0 (3-2-1-GO!) */
    int last_countdown_sec;
    int game_ended;
    int is_paused;

    /* Deterministic randoms[100] from AddReadyHandler.java */
    float randoms[KR_RANDOMS_COUNT];
    int random_cursor;

    /* Two local/synced runners */
    KrRunner runners[KR_MAX_PLAYERS];
    int active_players;     /* 1 or 2 */
    int winner;             /* -1 = none, 0 = P1, 1 = P2, 2 = draw */
    char online_result[16]; /* "win" / "lose" / "fail" */
    char remote_names[4][32];
    float remote_x[4];
    float remote_y[4];
    int remote_state[4];    /* 0=run, 1=jump, 2=slide, 3=dead */
    int remote_has_pos[4];
    int remote_count;

    /* World entities */
    float fog_timer;        /* PHFog hazard effect */
    float time_slow_timer;  /* PHTime slow-mo effect */
    float blind_timer;      /* PHBlind brief flash effect */
    float obstacle_x[KR_MAX_OBSTACLES];
    int obstacle_kind[KR_MAX_OBSTACLES];
    float coin_x[KR_MAX_COINS];
    float coin_y[KR_MAX_COINS];
    int coin_active[KR_MAX_COINS];
    KrPlatform platforms[KR_MAX_PLATFORMS];
    KrEnemy enemies[KR_MAX_ENEMIES];
    KrPowerupItem powerups[KR_MAX_POWERUPS];
    KrParticle particles[KR_MAX_PARTICLES];
} KrSim;

void kr_sim_init(KrSim *sim, int active_players);
void kr_sim_seed_randoms(KrSim *sim, const float *randoms, int count);
void kr_sim_reset_match(KrSim *sim);

/* Single exact 50 ms GameRoomExtension.java tick */
void kr_sim_server_tick(KrSim *sim);

/* Apply live server SetNewBackgroundX (x is negative on wire) */
void kr_sim_apply_server_sync(KrSim *sim, float neg_x, float speed);

/* Frame update (dt_ms in milliseconds) applying P1/P2 actions; returns KR_EVT_* bitmask */
uint32_t kr_sim_update(KrSim *sim, float dt_ms,
                       uint32_t p1_pressed_act, uint32_t p1_held_act,
                       uint32_t p2_pressed_act, uint32_t p2_held_act);

const char *kr_biome_name(KrBiome biome);

#endif /* KR_SIM_H */
