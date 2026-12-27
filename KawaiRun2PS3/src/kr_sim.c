#include "kr_sim.h"
#include <string.h>

#define KR_GROUND_Y    560.0f
#define KR_JUMP_VEL   -680.0f
#define KR_GRAVITY    1850.0f
#define KR_SLIDE_TIME    0.45f
#define KR_PLAYER_H     72.0f
#define KR_SLIDE_H      36.0f
#define KR_PLAYER_W     36.0f

static float next_random(KrSim *sim) {
    float v = sim->randoms[sim->random_cursor % KR_RANDOMS_COUNT];
    sim->random_cursor = (sim->random_cursor + 1) % KR_RANDOMS_COUNT;
    return v;
}

void kr_sim_seed_randoms(KrSim *sim, const float *randoms, int count) {
    if (!sim) return;
    for (int i = 0; i < KR_RANDOMS_COUNT; i++) {
        if (randoms && count > 0) {
            sim->randoms[i] = randoms[i % count];
        } else {
            /* Deterministic LCG fallback for offline local 2P */
            uint32_t s = (uint32_t)(i * 1664525u + 1013904223u);
            sim->randoms[i] = (float)(s & 0xFFFFu) / 65535.0f;
        }
    }
    sim->random_cursor = 0;
}

void kr_sim_reset_match(KrSim *sim) {
    if (!sim) return;
    sim->current_x = 0.0f;
    sim->current_speed = 0.0f;
    sim->completed_bgs = 0;
    sim->tick_count = 0;
    sim->tick_accum_ms = 0.0f;
    sim->game_ended = 0;
    sim->is_paused = 0;
    sim->winner = -1;
    sim->random_cursor = 0;

    for (int i = 0; i < KR_MAX_PLAYERS; i++) {
        KrRunner *r = &sim->runners[i];
        r->x = (i == 0) ? 260.0f : 190.0f;
        r->y = KR_GROUND_Y;
        r->vy = 0.0f;
        r->on_ground = 1;
        r->sliding = 0;
        r->alive = (i < sim->active_players) ? 1 : 0;
        r->slide_timer = 0.0f;
        r->jumps = 0;
        r->score = 0.0f;
        r->color_idx = i;
    }

    float ox = 920.0f;
    for (int i = 0; i < 8; i++) {
        float rnd = next_random(sim);
        sim->obstacle_x[i] = ox;
        sim->obstacle_kind[i] = (rnd > 0.52f) ? 1 : 0;
        ox += 320.0f + rnd * 260.0f;
    }
}

void kr_sim_init(KrSim *sim, int active_players) {
    if (!sim) return;
    memset(sim, 0, sizeof(*sim));
    sim->active_players = (active_players == 2) ? 2 : 1;
    kr_sim_seed_randoms(sim, NULL, 0);
    kr_sim_reset_match(sim);
}

/* Exact match to GameRoomExtension.java startGameSync() 50 ms task */
void kr_sim_server_tick(KrSim *sim) {
    if (!sim || sim->game_ended) return;

    if (sim->current_speed < KR_STARTUP_SPEED_TARGET) {
        sim->current_speed += KR_STARTUP_SPEED_RAMP;
        if (sim->current_speed > KR_STARTUP_SPEED_TARGET) {
            sim->current_speed = KR_STARTUP_SPEED_TARGET;
        }
    }

    sim->current_x += sim->current_speed * KR_ELAPSED_TICKS;
    sim->completed_bgs = (int)(sim->current_x / KR_BG_SEGMENT_PX);

    if (sim->current_speed >= KR_STARTUP_SPEED_TARGET) {
        float target = KR_STARTUP_SPEED_TARGET + (float)sim->completed_bgs * KR_SPEED_PER_BG;
        if (target > KR_MAX_SPEED) {
            target = KR_MAX_SPEED;
        }
        sim->current_speed = target;
    }

    sim->tick_count++;
}

void kr_sim_update(KrSim *sim, float dt_ms,
                   uint32_t p1_pressed_act, uint32_t p1_held_act,
                   uint32_t p2_pressed_act, uint32_t p2_held_act) {
    if (!sim || sim->is_paused || sim->game_ended) return;
    if (dt_ms <= 0.0f) return;
    if (dt_ms > 100.0f) dt_ms = 100.0f;

    float dt = dt_ms / 1000.0f;

    /* Advance exact 50 ms server sync clock */
    sim->tick_accum_ms += dt_ms;
    while (sim->tick_accum_ms >= (float)KR_SYNC_TICK_MS) {
        sim->tick_accum_ms -= (float)KR_SYNC_TICK_MS;
        kr_sim_server_tick(sim);
    }

    uint32_t pressed[2] = { p1_pressed_act, p2_pressed_act };
    uint32_t held[2]    = { p1_held_act, p2_held_act };

    float scroll_px = sim->current_speed * 42.0f * dt;

    /* Scroll obstacles */
    float max_ox = 0.0f;
    for (int i = 0; i < 8; i++) {
        sim->obstacle_x[i] -= scroll_px;
        if (sim->obstacle_x[i] > max_ox) max_ox = sim->obstacle_x[i];
    }
    for (int i = 0; i < 8; i++) {
        if (sim->obstacle_x[i] < -80.0f) {
            float rnd = next_random(sim);
            float base = (max_ox > (float)KR_SCREEN_W) ? max_ox : (float)KR_SCREEN_W;
            sim->obstacle_x[i] = base + 300.0f + rnd * 260.0f;
            sim->obstacle_kind[i] = (rnd > 0.52f) ? 1 : 0;
            max_ox = sim->obstacle_x[i];
        }
    }

    /* Update runners */
    int alive_count = 0;
    int last_alive = -1;
    for (int i = 0; i < sim->active_players; i++) {
        KrRunner *r = &sim->runners[i];
        if (!r->alive) continue;

        /* Jump */
        if ((pressed[i] & (1u << KR_ACT_JUMP)) && r->on_ground) {
            r->vy = KR_JUMP_VEL;
            r->on_ground = 0;
            r->sliding = 0;
            r->slide_timer = 0.0f;
            r->jumps++;
        }

        /* Slide / Fast-drop */
        if (pressed[i] & (1u << KR_ACT_SLIDE)) {
            if (r->on_ground) {
                r->sliding = 1;
                r->slide_timer = KR_SLIDE_TIME;
            } else if (r->vy < 550.0f) {
                r->vy = 550.0f;
            }
        }
        if (r->sliding) {
            r->slide_timer -= dt;
            if (r->slide_timer <= 0.0f && !(held[i] & (1u << KR_ACT_SLIDE))) {
                r->sliding = 0;
            }
        }

        /* Left / Right micro-positioning */
        float move_dx = 0.0f;
        if (held[i] & (1u << KR_ACT_LEFT))  move_dx -= 220.0f * dt;
        if (held[i] & (1u << KR_ACT_RIGHT)) move_dx += 220.0f * dt;
        r->x += move_dx;
        if (r->x < 80.0f)  r->x = 80.0f;
        if (r->x > 520.0f) r->x = 520.0f;

        /* Gravity */
        if (!r->on_ground) {
            r->vy += KR_GRAVITY * dt;
            r->y += r->vy * dt;
            if (r->y >= KR_GROUND_Y) {
                r->y = KR_GROUND_Y;
                r->vy = 0.0f;
                r->on_ground = 1;
            }
        }

        /* Collision check against obstacles */
        float rh = r->sliding ? KR_SLIDE_H : KR_PLAYER_H;
        float r_top = r->y - rh;
        float r_bot = r->y;
        float r_left = r->x;
        float r_right = r->x + KR_PLAYER_W;

        for (int o = 0; o < 8; o++) {
            float ox = sim->obstacle_x[o];
            float o_left = ox;
            float o_right = ox + 36.0f;
            float o_top, o_bot;
            if (sim->obstacle_kind[o] == 0) {
                /* Low hurdle: jump over it */
                o_top = KR_GROUND_Y - 44.0f;
                o_bot = KR_GROUND_Y;
            } else {
                /* High bar: slide under it */
                o_top = KR_GROUND_Y - 120.0f;
                o_bot = KR_GROUND_Y - 46.0f;
            }

            if (r_right > o_left && r_left < o_right && r_bot > o_top && r_top < o_bot) {
                r->alive = 0;
                break;
            }
        }

        if (r->alive) {
            r->score = sim->current_x / 10.0f;
            alive_count++;
            last_alive = i;
        }
    }

    if (sim->active_players == 1 && alive_count == 0) {
        sim->game_ended = 1;
        sim->winner = -1;
    } else if (sim->active_players == 2 && alive_count <= 1) {
        sim->game_ended = 1;
        sim->winner = (alive_count == 1) ? last_alive : 2; /* 2 = draw */
    }
}
