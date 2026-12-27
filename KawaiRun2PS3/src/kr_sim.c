#include "kr_sim.h"
#include <math.h>
#include <string.h>

#define KR_GROUND_Y       560.0f
/* Exact PlayerMultiplayer physics constants from GameEngine.js (45 FPS stage 750x400) */
#define KR_ORIG_FPS       45.0f
#define KR_STAGE_SX       (1280.0f / 750.0f)
#define KR_STAGE_SY       (720.0f / 400.0f)
#define KR_ORIG_X_SPEED   7.0f
#define KR_ORIG_X_FRIC    0.8f
#define KR_ORIG_X_MIN     (75.0f * KR_STAGE_SX)
#define KR_ORIG_X_MAX     (680.0f * KR_STAGE_SX)
#define KR_ORIG_JUMP_PUSH 22.0f
#define KR_ORIG_JUMP_GRAV 1.5f
#define KR_ORIG_RESET_GRV 1.15f
#define KR_HOVER_TIME     0.150f
#define KR_ROLL_PERM_TIME 0.700f
#define KR_SLIDE_TIME     (KR_ORIG_SLIDE_TIME_MS / 1000.0f)
#define KR_FLOAT_TIME     (KR_ORIG_FLOAT_TIME_MS / 1000.0f)
#define KR_PLAYER_H       72.0f
#define KR_SLIDE_H        36.0f
#define KR_PLAYER_W       36.0f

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
    sim->countdown_timer = 3.0f;
    sim->last_countdown_sec = 4;
    sim->game_ended = 0;
    sim->is_paused = 0;
    sim->winner = -1;
    sim->online_result[0] = '\0';
    sim->random_cursor = 0;
    memset(sim->particles, 0, sizeof(sim->particles));

    for (int i = 0; i < KR_MAX_PLAYERS; i++) {
        KrRunner *r = &sim->runners[i];
        r->x = (i == 0) ? 260.0f : 190.0f;
        r->y = KR_GROUND_Y;
        r->vx = 0.0f;
        r->vy = 0.0f;
        r->on_ground = 1;
        r->sliding = 0;
        r->rolling = 0;
        r->can_roll = 0;
        r->alive = (i < sim->active_players) ? 1 : 0;
        r->slide_timer = 0.0f;
        r->roll_perm_timer = 0.0f;
        r->anim_phase = (float)i * 1.5f;
        r->jumps = 0;
        r->coins = 0;
        r->score = 0.0f;
        r->color_idx = i;
        r->shield_charges = 0;
        r->magnet_timer = 0.0f;
        r->dash_timer = 0.0f;
        r->dash_cooldown = 0.0f;
        r->jump_push = 0.0f;
        r->jump_grav = KR_ORIG_JUMP_GRAV;
        r->hover_avail = 1;
        r->hover_timer = 0.0f;
        r->can_float = 1;
        r->float_in_air = 0;
        r->float_timer = KR_FLOAT_TIME;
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
        sim->coin_y[i] = (rnd > 0.5f) ? (KR_GROUND_Y - 120.0f) : (KR_GROUND_Y - 36.0f);
        sim->coin_active[i] = 1;
        cx += 210.0f + rnd * 140.0f;
    }

    float px = 780.0f;
    for (int i = 0; i < KR_MAX_PLATFORMS; i++) {
        float rnd = next_random(sim);
        sim->platforms[i].x = px;
        sim->platforms[i].y = KR_GROUND_Y - 110.0f - (rnd * 55.0f);
        sim->platforms[i].w = 180.0f + rnd * 100.0f;
        px += 580.0f + rnd * 320.0f;
    }

    float ex = 1550.0f;
    for (int i = 0; i < KR_MAX_ENEMIES; i++) {
        float rnd = next_random(sim);
        sim->enemies[i].x = ex;
        sim->enemies[i].base_y = (i % 2 == 0) ? (KR_GROUND_Y - 125.0f) : (KR_GROUND_Y - 62.0f);
        sim->enemies[i].y = sim->enemies[i].base_y;
        sim->enemies[i].phase = rnd * 6.28f;
        sim->enemies[i].active = 1;
        sim->enemies[i].type = (i % 2 == 0) ? KR_ENEMY_BEE : KR_ENEMY_GHOST;
        ex += 920.0f + rnd * 460.0f;
    }

    float pwx = 1150.0f;
    for (int i = 0; i < KR_MAX_POWERUPS; i++) {
        float rnd = next_random(sim);
        sim->powerups[i].x = pwx;
        sim->powerups[i].y = KR_GROUND_Y - 95.0f - rnd * 45.0f;
        sim->powerups[i].active = 1;
        sim->powerups[i].type = (KrPowerupType)(KR_PWR_SHIELD + (i % 3));
        pwx += 1100.0f + rnd * 480.0f;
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
    sim->countdown_timer = 0.0f;
    sim->current_x = (neg_x < 0.0f) ? -neg_x : neg_x;
    sim->current_speed = (speed >= 0.0f) ? speed : 0.0f;
    if (sim->current_speed > KR_MAX_SPEED) sim->current_speed = KR_MAX_SPEED;
    sim->completed_bgs = (int)(sim->current_x / KR_BG_SEGMENT_PX);
    sim->biome = (KrBiome)(sim->completed_bgs % KR_BIOME_COUNT);
}

static void handle_runner_hit(KrSim *sim, KrRunner *r, uint32_t *evts) {
    if (r->dash_timer > 0.0f) return; /* Invincible during dash */
    if (r->shield_charges > 0) {
        r->shield_charges--;
        r->dash_timer = 0.6f; /* Brief i-frames after shield break */
        spawn_burst(sim, r->x + 18.0f, r->y - 36.0f, 10, 100, 225, 255);
        *evts |= KR_EVT_POWERUP;
        return;
    }
    r->alive = 0;
    spawn_burst(sim, r->x + 18.0f, r->y - 28.0f, 10, 255, 96, 84);
    *evts |= KR_EVT_HIT;
}

uint32_t kr_sim_update(KrSim *sim, float dt_ms,
                       uint32_t p1_pressed_act, uint32_t p1_held_act,
                       uint32_t p2_pressed_act, uint32_t p2_held_act) {
    uint32_t evts = 0u;
    if (!sim || sim->is_paused || sim->game_ended) return evts;
    if (dt_ms <= 0.0f) return evts;
    if (dt_ms > 100.0f) dt_ms = 100.0f;

    float dt = dt_ms / 1000.0f;

    /* Pre-race countdown (3-2-1-GO!) */
    if (sim->countdown_timer > 0.0f && !sim->online_synced) {
        int sec = (int)ceilf(sim->countdown_timer);
        if (sec < sim->last_countdown_sec && sec >= 1) {
            sim->last_countdown_sec = sec;
            evts |= KR_EVT_COUNTDOWN;
        }
        sim->countdown_timer -= dt;
        if (sim->countdown_timer <= 0.0f) {
            sim->countdown_timer = 0.0f;
            evts |= KR_EVT_GO;
        }
        return evts;
    }

    if (!sim->online_synced) {
        sim->tick_accum_ms += dt_ms;
        while (sim->tick_accum_ms >= (float)KR_SYNC_TICK_MS) {
            sim->tick_accum_ms -= (float)KR_SYNC_TICK_MS;
            kr_sim_server_tick(sim);
        }
    }

    uint32_t pressed[2] = { p1_pressed_act, p2_pressed_act };
    uint32_t held[2]    = { p1_held_act, p2_held_act };

    if (sim->fog_timer > 0.0f) sim->fog_timer -= dt;
    if (sim->time_slow_timer > 0.0f) sim->time_slow_timer -= dt;
    if (sim->blind_timer > 0.0f) sim->blind_timer -= dt;

    float time_scale = (sim->time_slow_timer > 0.0f) ? 0.62f : 1.0f;
    float scroll_px = sim->current_speed * 42.0f * dt * time_scale;

    /* Obstacles — biome-tuned chunk spacing (Village/Castle/Caves/Factory/Ruins) */
    static const float biome_gap[KR_BIOME_COUNT]   = { 340.0f, 300.0f, 275.0f, 255.0f, 240.0f };
    static const float biome_hi_p[KR_BIOME_COUNT]  = { 0.45f,  0.52f,  0.62f,  0.50f,  0.56f };
    int bi = (int)sim->biome;
    if (bi < 0 || bi >= KR_BIOME_COUNT) bi = 0;

    float max_ox = 0.0f;
    for (int i = 0; i < KR_MAX_OBSTACLES; i++) {
        sim->obstacle_x[i] -= scroll_px;
        if (sim->obstacle_x[i] > max_ox) max_ox = sim->obstacle_x[i];
    }
    for (int i = 0; i < KR_MAX_OBSTACLES; i++) {
        if (sim->obstacle_x[i] < -80.0f) {
            float rnd = next_random(sim);
            float base = (max_ox > (float)KR_SCREEN_W) ? max_ox : (float)KR_SCREEN_W;
            sim->obstacle_x[i] = base + biome_gap[bi] + rnd * 210.0f;
            sim->obstacle_kind[i] = (rnd > biome_hi_p[bi]) ? 1 : 0;
            max_ox = sim->obstacle_x[i];
        }
    }

    /* Platforms */
    float max_px = 0.0f;
    for (int i = 0; i < KR_MAX_PLATFORMS; i++) {
        sim->platforms[i].x -= scroll_px;
        if (sim->platforms[i].x > max_px) max_px = sim->platforms[i].x;
    }
    for (int i = 0; i < KR_MAX_PLATFORMS; i++) {
        if (sim->platforms[i].x + sim->platforms[i].w < -60.0f) {
            float rnd = next_random(sim);
            float base = (max_px > (float)KR_SCREEN_W) ? max_px : (float)KR_SCREEN_W;
            sim->platforms[i].x = base + 560.0f + rnd * 320.0f;
            sim->platforms[i].y = KR_GROUND_Y - 110.0f - (rnd * 55.0f);
            sim->platforms[i].w = 180.0f + rnd * 100.0f;
            max_px = sim->platforms[i].x;
        }
    }

    /* Coins */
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
            sim->coin_y[i] = (rnd > 0.5f) ? (KR_GROUND_Y - 120.0f) : (KR_GROUND_Y - 36.0f);
            sim->coin_active[i] = 1;
            max_cx = sim->coin_x[i];
        }
    }

    /* Powerups */
    float max_pwx = 0.0f;
    for (int i = 0; i < KR_MAX_POWERUPS; i++) {
        sim->powerups[i].x -= scroll_px;
        if (sim->powerups[i].x > max_pwx) max_pwx = sim->powerups[i].x;
    }
    for (int i = 0; i < KR_MAX_POWERUPS; i++) {
        if (sim->powerups[i].x < -60.0f) {
            float rnd = next_random(sim);
            float base = (max_pwx > (float)KR_SCREEN_W) ? max_pwx : (float)KR_SCREEN_W;
            sim->powerups[i].x = base + 1150.0f + rnd * 520.0f;
            sim->powerups[i].y = KR_GROUND_Y - 95.0f - rnd * 45.0f;
            sim->powerups[i].active = 1;
            sim->powerups[i].type = (KrPowerupType)(KR_PWR_SHIELD + ((int)(rnd * 3.0f) % 3));
            max_pwx = sim->powerups[i].x;
        }
    }

    /* AI Enemies (AIBee sinusoidal, AIGhost faster glide) */
    for (int i = 0; i < KR_MAX_ENEMIES; i++) {
        KrEnemy *e = &sim->enemies[i];
        float extra = (e->type == KR_ENEMY_GHOST) ? 1.38f : 1.18f;
        e->x -= scroll_px * extra;
        e->phase += dt * (e->type == KR_ENEMY_BEE ? 7.5f : 3.2f);
        float amp = (e->type == KR_ENEMY_BEE) ? 28.0f : 14.0f;
        e->y = e->base_y + sinf(e->phase) * amp;
        if (e->x < -80.0f) {
            float rnd = next_random(sim);
            e->x = (float)KR_SCREEN_W + 780.0f + rnd * 640.0f;
            e->type = (rnd > 0.5f) ? KR_ENEMY_GHOST : KR_ENEMY_BEE;
            e->base_y = (e->type == KR_ENEMY_BEE) ? (KR_GROUND_Y - 125.0f) : (KR_GROUND_Y - 62.0f);
            e->active = 1;
        }
    }

    /* Particles */
    for (int i = 0; i < KR_MAX_PARTICLES; i++) {
        KrParticle *p = &sim->particles[i];
        if (p->life > 0.0f) {
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            p->vy += 420.0f * dt;
            p->life -= dt;
        }
    }

    /* Runners */
    int alive_count = 0;
    int last_alive = -1;
    for (int i = 0; i < sim->active_players; i++) {
        KrRunner *r = &sim->runners[i];
        if (!r->alive) continue;

        r->anim_phase += (4.0f + sim->current_speed * 0.65f) * dt;
        if (r->magnet_timer > 0.0f) r->magnet_timer -= dt;
        if (r->dash_timer > 0.0f) r->dash_timer -= dt;
        if (r->dash_cooldown > 0.0f) r->dash_cooldown -= dt;

        /* Ability 1 (Z / L1): Dash burst */
        if ((pressed[i] & (1u << KR_ACT_ABILITY_1)) && r->dash_cooldown <= 0.0f) {
            r->dash_timer = 0.55f;
            r->dash_cooldown = 4.0f;
            spawn_burst(sim, r->x, r->y - 36.0f, 8, 255, 240, 120);
            evts |= KR_EVT_DASH;
        }

        /* Exact PlayerMultiplayer physics (GameEngine.js @ 45 FPS) */
        float ticks = dt * KR_ORIG_FPS;
        float slow_c = (sim->time_slow_timer > 0.0f) ? 0.5f : 1.0f;

        if ((pressed[i] & (1u << KR_ACT_JUMP)) && r->on_ground) {
            r->jump_push = KR_ORIG_JUMP_PUSH;
            r->jump_grav = KR_ORIG_JUMP_GRAV;
            r->hover_avail = 1;
            r->hover_timer = 0.0f;
            r->can_float = 1;
            r->float_in_air = 0;
            r->on_ground = 0;
            r->sliding = 0;
            r->rolling = 0;
            r->can_roll = 0;
            r->slide_timer = 0.0f;
            r->jumps++;
            spawn_burst(sim, r->x + 18.0f, r->y - 4.0f, 5, 220, 235, 255);
            evts |= KR_EVT_JUMP;
        } else if ((pressed[i] & (1u << KR_ACT_JUMP)) && !r->on_ground &&
                   r->jump_push < 15.0f && !r->float_in_air && r->can_float) {
            /* Exact air-float freeze (floatTime=1200ms) */
            r->float_in_air = 1;
            r->jump_push = 0.0f;
            r->float_timer = KR_FLOAT_TIME;
            r->can_float = 0;
            spawn_burst(sim, r->x + 18.0f, r->y - 12.0f, 4, 180, 235, 255);
        }

        /* Releasing Jump cancels hover plateau & resets gravity to 1.15 */
        if (!r->on_ground && !(held[i] & (1u << KR_ACT_JUMP))) {
            r->hover_avail = 0;
            if (r->jump_grav == 0.0f) {
                r->jump_grav = KR_ORIG_RESET_GRV;
                r->hover_timer = 0.0f;
            }
        }

        if (r->hover_timer > 0.0f) {
            r->hover_timer -= dt;
            if (r->hover_timer <= 0.0f) {
                r->hover_timer = 0.0f;
                r->jump_grav = KR_ORIG_RESET_GRV;
            }
        }
        if (r->float_in_air) {
            r->float_timer -= dt;
            if (r->float_timer <= 0.0f) {
                r->float_in_air = 0;
                r->float_timer = 0.0f;
            }
        }

        /* Slide & Roll combo (slideTime=1200ms, rollPermissionTime=700ms) */
        if (pressed[i] & (1u << KR_ACT_SLIDE)) {
            if (r->float_in_air) {
                r->float_in_air = 0;
                r->float_timer = 0.0f;
            }
            if (r->on_ground && !r->sliding && !r->can_roll) {
                r->sliding = 1;
                r->slide_timer = KR_SLIDE_TIME;
                spawn_burst(sim, r->x + 4.0f, r->y - 6.0f, 4, 240, 210, 150);
                evts |= KR_EVT_SLIDE;
            } else if (r->on_ground && r->can_roll && !r->rolling) {
                r->rolling = 1;
                r->sliding = 1;
                r->can_roll = 0;
                r->slide_timer = KR_SLIDE_TIME * 0.75f;
                spawn_burst(sim, r->x + 12.0f, r->y - 8.0f, 6, 255, 220, 140);
                evts |= KR_EVT_SLIDE;
            } else if (!r->on_ground && r->jump_push > -18.0f) {
                r->jump_push = -18.0f;
            }
        }
        if (r->sliding) {
            r->slide_timer -= dt;
            if (!(held[i] & (1u << KR_ACT_SLIDE)) && r->slide_timer > 0.0f && !r->rolling) {
                r->sliding = 0;
                r->can_roll = 1;
                r->roll_perm_timer = KR_ROLL_PERM_TIME;
            } else if (r->slide_timer <= 0.0f && !(held[i] & (1u << KR_ACT_SLIDE))) {
                r->sliding = 0;
                r->rolling = 0;
            }
        }
        if (r->can_roll) {
            r->roll_perm_timer -= dt;
            if (r->roll_perm_timer <= 0.0f) {
                r->can_roll = 0;
                r->roll_perm_timer = 0.0f;
            }
        }

        /* Exact horizontal velocity + 0.8 friction per 45Hz tick */
        if (held[i] & (1u << KR_ACT_RIGHT)) r->vx = KR_ORIG_X_SPEED * slow_c;
        if (held[i] & (1u << KR_ACT_LEFT))  r->vx = -KR_ORIG_X_SPEED * slow_c;
        r->x += r->vx * KR_STAGE_SX * ticks;
        r->vx *= powf(KR_ORIG_X_FRIC, ticks);
        if (r->x < KR_ORIG_X_MIN) r->x = KR_ORIG_X_MIN;
        if (r->x > KR_ORIG_X_MAX) r->x = KR_ORIG_X_MAX;

        /* Exact vertical integration with hover plateau & floatInAir */
        float prev_y = r->y;
        int landed_plat = 0;
        if (!r->on_ground) {
            if (r->jump_push < 10.0f && r->hover_avail) {
                r->jump_push -= 5.0f;
                r->jump_grav = 0.0f;
                r->hover_avail = 0;
                r->hover_timer = KR_HOVER_TIME;
            }
            if (!r->float_in_air) {
                r->vy = -r->jump_push * KR_STAGE_SY * ticks;
                r->y += r->vy;
                r->jump_push -= r->jump_grav * ticks;
            } else {
                r->vy = 0.0f;
            }
        }
        if (r->vy >= 0.0f) {
            for (int p = 0; p < KR_MAX_PLATFORMS; p++) {
                const KrPlatform *pl = &sim->platforms[p];
                if (r->x + KR_PLAYER_W > pl->x && r->x < pl->x + pl->w) {
                    if (prev_y <= pl->y + 8.0f && r->y >= pl->y) {
                        r->y = pl->y;
                        r->vy = 0.0f;
                        r->jump_push = 0.0f;
                        r->on_ground = 1;
                        r->float_in_air = 0;
                        r->can_float = 1;
                        landed_plat = 1;
                        break;
                    }
                }
            }
        }
        if (r->on_ground && !landed_plat && r->y < KR_GROUND_Y - 1.0f) {
            int on_any = 0;
            for (int p = 0; p < KR_MAX_PLATFORMS; p++) {
                const KrPlatform *pl = &sim->platforms[p];
                if (r->x + KR_PLAYER_W > pl->x && r->x < pl->x + pl->w &&
                    fabsf(r->y - pl->y) < 4.0f) {
                    on_any = 1; break;
                }
            }
            if (!on_any) {
                r->on_ground = 0;
                r->jump_push = 0.0f;
                r->jump_grav = KR_ORIG_RESET_GRV;
            }
        }
        if (r->y >= KR_GROUND_Y) {
            r->y = KR_GROUND_Y;
            r->vy = 0.0f;
            r->jump_push = 0.0f;
            r->on_ground = 1;
            r->float_in_air = 0;
            r->can_float = 1;
        }

        float rh = r->sliding ? KR_SLIDE_H : KR_PLAYER_H;
        float r_top = r->y - rh;
        float r_bot = r->y;
        float r_left = r->x;
        float r_right = r->x + KR_PLAYER_W;

        /* Coins + Magnet pull */
        for (int c = 0; c < KR_MAX_COINS; c++) {
            if (!sim->coin_active[c]) continue;
            float cx = sim->coin_x[c];
            float cy = sim->coin_y[c];
            if (r->magnet_timer > 0.0f) {
                float dx = (r->x + 18.0f) - cx;
                float dy = (r->y - 36.0f) - cy;
                float dist2 = dx * dx + dy * dy;
                if (dist2 < 240.0f * 240.0f && dist2 > 4.0f) {
                    float dist = sqrtf(dist2);
                    sim->coin_x[c] += (dx / dist) * 420.0f * dt;
                    sim->coin_y[c] += (dy / dist) * 420.0f * dt;
                    cx = sim->coin_x[c];
                    cy = sim->coin_y[c];
                }
            }
            if (r_right > cx - 12.0f && r_left < cx + 12.0f &&
                r_bot > cy - 12.0f && r_top < cy + 12.0f) {
                sim->coin_active[c] = 0;
                r->coins++;
                spawn_burst(sim, cx, cy, 6, 255, 220, 64);
                evts |= KR_EVT_COIN;
            }
        }

        /* Powerups */
        for (int p = 0; p < KR_MAX_POWERUPS; p++) {
            KrPowerupItem *pw = &sim->powerups[p];
            if (!pw->active) continue;
            if (r_right > pw->x - 16.0f && r_left < pw->x + 16.0f &&
                r_bot > pw->y - 16.0f && r_top < pw->y + 16.0f) {
                pw->active = 0;
                if (pw->type == KR_PWR_SHIELD)      r->shield_charges = 1;
                else if (pw->type == KR_PWR_MAGNET) r->magnet_timer = 7.0f;
                else if (pw->type == KR_PWR_DASH)   r->dash_timer = 2.0f;
                spawn_burst(sim, pw->x, pw->y, 10, 120, 255, 210);
                evts |= KR_EVT_POWERUP;
            }
        }

        /* Obstacles */
        for (int o = 0; o < KR_MAX_OBSTACLES && r->alive; o++) {
            float ox = sim->obstacle_x[o];
            float o_left = ox, o_right = ox + 36.0f;
            float o_top = (sim->obstacle_kind[o] == 0) ? (KR_GROUND_Y - 44.0f) : (KR_GROUND_Y - 120.0f);
            float o_bot = (sim->obstacle_kind[o] == 0) ? KR_GROUND_Y : (KR_GROUND_Y - 46.0f);
            if (r_right > o_left && r_left < o_right && r_bot > o_top && r_top < o_bot) {
                handle_runner_hit(sim, r, &evts);
            }
        }

        /* AI Enemies */
        for (int e = 0; e < KR_MAX_ENEMIES && r->alive; e++) {
            KrEnemy *en = &sim->enemies[e];
            if (!en->active) continue;
            if (r_right > en->x - 14.0f && r_left < en->x + 14.0f &&
                r_bot > en->y - 14.0f && r_top < en->y + 14.0f) {
                handle_runner_hit(sim, r, &evts);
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
        evts |= KR_EVT_END;
    } else if (sim->active_players == 2 && alive_count <= 1) {
        sim->game_ended = 1;
        sim->winner = (alive_count == 1) ? last_alive : 2;
        evts |= KR_EVT_END;
    }
    return evts;
}
