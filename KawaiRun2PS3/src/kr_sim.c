#include "kr_sim.h"
#include <math.h>
#include <string.h>

#define KR_GROUND_Y    560.0f
#define KR_JUMP_VEL   -690.0f
#define KR_GRAVITY    1880.0f
#define KR_SLIDE_TIME    0.45f
#define KR_PLAYER_H     72.0f
#define KR_SLIDE_H      36.0f
#define KR_PLAYER_W     36.0f

static float next_random(KrSim *sim) {
    float v = sim->randoms[sim->random_cursor % KR_RANDOMS_COUNT];
    sim->random_cursor = (sim->random_cursor + 1) % KR_RANDOMS_COUNT;
    return v;
}

static void spawn_burst(KrSim *sim, float x, float y, int count,
                        uint8_t r, uint8_t g, uint8_t b) {
    int spawned = 0;
    for (int i = 0; i < KR_MAX_PARTICLES && spawned < count; i++) {
        KrParticle *p = &sim->particles[i];
        if (p->life <= 0.0f) {
            float a = (float)(spawned + 1) / (float)(count + 1);
            p->x = x;
            p->y = y;
            p->vx = -120.0f + a * 190.0f;
            p->vy = -80.0f - (float)(spawned % 3) * 55.0f;
            p->life = 0.35f + a * 0.2f;
            p->r = r; p->g = g; p->b = b;
            spawned++;
        }
    }
}

const char *kr_biome_name(KrBiome biome) {
    static const char *names[KR_BIOME_COUNT] = {
        "VILLAGE", "CASTLE", "CAVES", "FACTORY", "RUINS"
    };
    if (biome < 0 || biome >= KR_BIOME_COUNT) return "VILLAGE";
    return names[biome];
}

void kr_sim_seed_randoms(KrSim *sim, const float *randoms, int count) {
    if (!sim) return;
    for (int i = 0; i < KR_RANDOMS_COUNT; i++) {
        if (randoms && count > 0) {
            sim->randoms[i] = randoms[i % count];
        } else {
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
    sim->biome = KR_BIOME_VILLAGE;
    sim->tick_count = 0;
    sim->tick_accum_ms = 0.0f;
    sim->game_ended = 0;
    sim->is_paused = 0;
    sim->winner = -1;
    sim->random_cursor = 0;
    memset(sim->particles, 0, sizeof(sim->particles));

    for (int i = 0; i < KR_MAX_PLAYERS; i++) {
        KrRunner *r = &sim->runners[i];
        r->x = (i == 0) ? 260.0f : 190.0f;
        r->y = KR_GROUND_Y;
        r->vy = 0.0f;
        r->on_ground = 1;
        r->sliding = 0;
        r->alive = (i < sim->active_players) ? 1 : 0;
        r->slide_timer = 0.0f;
        r->anim_phase = (float)i * 1.5f;
        r->jumps = 0;
        r->coins = 0;
        r->score = 0.0f;
        r->color_idx = i;
    }

    float ox = 920.0f;
    for (int i = 0; i < KR_MAX_OBSTACLES; i++) {
        float rnd = next_random(sim);
        sim->obstacle_x[i] = ox;
        sim->obstacle_kind[i] = (rnd > 0.52f) ? 1 : 0;
        ox += 320.0f + rnd * 260.0f;
    }

    float cx = 620.0f;
    for (int i = 0; i < KR_MAX_COINS; i++) {
        float rnd = next_random(sim);
        sim->coin_x[i] = cx;
        sim->coin_y[i] = (rnd > 0.5f) ? (KR_GROUND_Y - 115.0f) : (KR_GROUND_Y - 36.0f);
        sim->coin_active[i] = 1;
        cx += 210.0f + rnd * 140.0f;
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
    sim->biome = (KrBiome)(sim->completed_bgs % KR_BIOME_COUNT);

    if (sim->current_speed >= KR_STARTUP_SPEED_TARGET) {
        float target = KR_STARTUP_SPEED_TARGET + (float)sim->completed_bgs * KR_SPEED_PER_BG;
        if (target > KR_MAX_SPEED) {
            target = KR_MAX_SPEED;
        }
        sim->current_speed = target;
    }

    sim->tick_count++;
}

void kr_sim_apply_server_sync(KrSim *sim, float neg_x, float speed) {
    if (!sim) return;
    sim->online_synced = 1;
    sim->current_x = (neg_x < 0.0f) ? -neg_x : neg_x;
    sim->current_speed = (speed >= 0.0f) ? speed : 0.0f;
    if (sim->current_speed > KR_MAX_SPEED) sim->current_speed = KR_MAX_SPEED;
    sim->completed_bgs = (int)(sim->current_x / KR_BG_SEGMENT_PX);
    sim->biome = (KrBiome)(sim->completed_bgs % KR_BIOME_COUNT);
}

void kr_sim_update(KrSim *sim, float dt_ms,
                   uint32_t p1_pressed_act, uint32_t p1_held_act,
                   uint32_t p2_pressed_act, uint32_t p2_held_act) {
    if (!sim || sim->is_paused || sim->game_ended) return;
    if (dt_ms <= 0.0f) return;
    if (dt_ms > 100.0f) dt_ms = 100.0f;

    float dt = dt_ms / 1000.0f;

    /* Advance exact 50 ms server sync clock unless driven by live SFS2X */
    if (!sim->online_synced) {
        sim->tick_accum_ms += dt_ms;
        while (sim->tick_accum_ms >= (float)KR_SYNC_TICK_MS) {
            sim->tick_accum_ms -= (float)KR_SYNC_TICK_MS;
            kr_sim_server_tick(sim);
        }
    }

    uint32_t pressed[2] = { p1_pressed_act, p2_pressed_act };
    uint32_t held[2]    = { p1_held_act, p2_held_act };

    float scroll_px = sim->current_speed * 42.0f * dt;

    /* Scroll obstacles */
    float max_ox = 0.0f;
    for (int i = 0; i < KR_MAX_OBSTACLES; i++) {
        sim->obstacle_x[i] -= scroll_px;
        if (sim->obstacle_x[i] > max_ox) max_ox = sim->obstacle_x[i];
    }
    for (int i = 0; i < KR_MAX_OBSTACLES; i++) {
        if (sim->obstacle_x[i] < -80.0f) {
            float rnd = next_random(sim);
            float base = (max_ox > (float)KR_SCREEN_W) ? max_ox : (float)KR_SCREEN_W;
            sim->obstacle_x[i] = base + 300.0f + rnd * 260.0f;
            sim->obstacle_kind[i] = (rnd > 0.52f) ? 1 : 0;
            max_ox = sim->obstacle_x[i];
        }
    }

    /* Scroll coins */
    float max_cx = 0.0f;
    for (int i = 0; i < KR_MAX_COINS; i++) {
        sim->coin_x[i] -= scroll_px;
        if (sim->coin_x[i] > max_cx) max_cx = sim->coin_x[i];
    }
    for (int i = 0; i < KR_MAX_COINS; i++) {
        if (sim->coin_x[i] < -40.0f) {
            float rnd = next_random(sim);
            float base = (max_cx > (float)KR_SCREEN_W) ? max_cx : (float)KR_SCREEN_W;
            sim->coin_x[i] = base + 190.0f + rnd * 150.0f;
            sim->coin_y[i] = (rnd > 0.5f) ? (KR_GROUND_Y - 115.0f) : (KR_GROUND_Y - 36.0f);
            sim->coin_active[i] = 1;
            max_cx = sim->coin_x[i];
        }
    }

    /* Update particles */
    for (int i = 0; i < KR_MAX_PARTICLES; i++) {
        KrParticle *p = &sim->particles[i];
        if (p->life > 0.0f) {
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            p->vy += 420.0f * dt;
            p->life -= dt;
        }
    }

    /* Update runners */
    int alive_count = 0;
    int last_alive = -1;
    for (int i = 0; i < sim->active_players; i++) {
        KrRunner *r = &sim->runners[i];
        if (!r->alive) continue;

        r->anim_phase += (4.0f + sim->current_speed * 0.65f) * dt;

        if ((pressed[i] & (1u << KR_ACT_JUMP)) && r->on_ground) {
            r->vy = KR_JUMP_VEL;
            r->on_ground = 0;
            r->sliding = 0;
            r->slide_timer = 0.0f;
            r->jumps++;
            spawn_burst(sim, r->x + 18.0f, r->y - 4.0f, 5, 220, 235, 255);
        }

        if (pressed[i] & (1u << KR_ACT_SLIDE)) {
            if (r->on_ground) {
                r->sliding = 1;
                r->slide_timer = KR_SLIDE_TIME;
                spawn_burst(sim, r->x + 4.0f, r->y - 6.0f, 4, 240, 210, 150);
            } else if (r->vy < 560.0f) {
                r->vy = 560.0f;
            }
        }
        if (r->sliding) {
            r->slide_timer -= dt;
            if (r->slide_timer <= 0.0f && !(held[i] & (1u << KR_ACT_SLIDE))) {
                r->sliding = 0;
            }
        }

        float move_dx = 0.0f;
        if (held[i] & (1u << KR_ACT_LEFT))  move_dx -= 220.0f * dt;
        if (held[i] & (1u << KR_ACT_RIGHT)) move_dx += 220.0f * dt;
        r->x += move_dx;
        if (r->x < 80.0f)  r->x = 80.0f;
        if (r->x > 520.0f) r->x = 520.0f;

        if (!r->on_ground) {
            r->vy += KR_GRAVITY * dt;
            r->y += r->vy * dt;
            if (r->y >= KR_GROUND_Y) {
                r->y = KR_GROUND_Y;
                r->vy = 0.0f;
                r->on_ground = 1;
                spawn_burst(sim, r->x + 18.0f, KR_GROUND_Y - 2.0f, 4, 180, 220, 160);
            }
        }

        float rh = r->sliding ? KR_SLIDE_H : KR_PLAYER_H;
        float r_top = r->y - rh;
        float r_bot = r->y;
        float r_left = r->x;
        float r_right = r->x + KR_PLAYER_W;

        /* Coin pickup */
        for (int c = 0; c < KR_MAX_COINS; c++) {
            if (!sim->coin_active[c]) continue;
            float cx = sim->coin_x[c];
            float cy = sim->coin_y[c];
            if (r_right > cx - 12.0f && r_left < cx + 12.0f &&
                r_bot > cy - 12.0f && r_top < cy + 12.0f) {
                sim->coin_active[c] = 0;
                r->coins++;
                spawn_burst(sim, cx, cy, 6, 255, 220, 64);
            }
        }

        /* Obstacle collision */
        for (int o = 0; o < KR_MAX_OBSTACLES; o++) {
            float ox = sim->obstacle_x[o];
            float o_left = ox;
            float o_right = ox + 36.0f;
            float o_top, o_bot;
            if (sim->obstacle_kind[o] == 0) {
                o_top = KR_GROUND_Y - 44.0f;
                o_bot = KR_GROUND_Y;
            } else {
                o_top = KR_GROUND_Y - 120.0f;
                o_bot = KR_GROUND_Y - 46.0f;
            }
            if (r_right > o_left && r_left < o_right && r_bot > o_top && r_top < o_bot) {
                r->alive = 0;
                spawn_burst(sim, r->x + 18.0f, r->y - 28.0f, 8, 255, 96, 84);
                break;
            }
        }

        if (r->alive) {
            r->score = sim->current_x / 10.0f + (float)r->coins * 15.0f;
            alive_count++;
            last_alive = i;
        }
    }

    if (sim->active_players == 1 && alive_count == 0) {
        sim->game_ended = 1;
        sim->winner = -1;
    } else if (sim->active_players == 2 && alive_count <= 1) {
        sim->game_ended = 1;
        sim->winner = (alive_count == 1) ? last_alive : 2;
    }
}
