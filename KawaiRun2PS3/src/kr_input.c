#include "kr_input.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static float apply_radial_deadzone(float v, float dz) {
    float a = fabsf(v);
    if (a <= dz) {
        return 0.0f;
    }
    float scaled = (a - dz) / (1.0f - dz);
    if (scaled > 1.0f) {
        scaled = 1.0f;
    }
    return (v < 0.0f) ? -scaled : scaled;
}

static uint32_t token_bit(KrBindingToken tok) {
    if (tok <= KR_TOK_NONE || tok >= KR_TOK_COUNT) {
        return 0u;
    }
    return (1u << (uint32_t)tok);
}

static uint32_t act_bit(KrGameAction act) {
    if (act <= KR_ACT_NONE || act >= KR_ACT_COUNT) {
        return 0u;
    }
    return (1u << (uint32_t)act);
}

void kr_input_reset_defaults(KrInputSystem *sys, int player_idx) {
    if (!sys || player_idx < 0 || player_idx >= KR_MAX_PLAYERS) {
        return;
    }
    KrPadConfig *c = &sys->cfg[player_idx];
    memset(c, 0, sizeof(*c));
    c->swap_ab = 0;
    c->invert_cursor_y = 0;
    c->move_deadzone = KR_MOVEMENT_DEADZONE_NORM;
    c->cursor_deadzone = KR_CURSOR_DEADZONE_NORM;
    c->precision_min_scale = KR_PRECISION_MIN_SCALE;

    if (player_idx == 0) {
        /* Exact DefaultPad1() from ControllerConfig.cs */
        c->map[KR_BTN_UP][0]       = KR_TOK_ARROW_UP;
        c->map[KR_BTN_DOWN][0]     = KR_TOK_ARROW_DOWN;
        c->map[KR_BTN_LEFT][0]     = KR_TOK_ARROW_LEFT;
        c->map[KR_BTN_RIGHT][0]    = KR_TOK_ARROW_RIGHT;
        c->map[KR_BTN_CROSS][0]    = KR_TOK_ARROW_UP;
        c->map[KR_BTN_CROSS][1]    = KR_TOK_CURSOR_CLICK;
        c->map[KR_BTN_CIRCLE][0]   = KR_TOK_ARROW_DOWN;
        c->map[KR_BTN_CIRCLE][1]   = KR_TOK_SPACE;
        c->map[KR_BTN_SQUARE][0]   = KR_TOK_ENTER;
        c->map[KR_BTN_TRIANGLE][0] = KR_TOK_M;
        c->map[KR_BTN_L1][0]       = KR_TOK_Z;
        c->map[KR_BTN_R1][0]       = KR_TOK_X;
        c->map[KR_BTN_L2][0]       = KR_TOK_C;
        c->map[KR_BTN_R2][0]       = KR_TOK_PRECISION_MODIFIER;
        c->map[KR_BTN_START][0]    = KR_TOK_P;
        c->map[KR_BTN_L3][0]       = KR_TOK_CURSOR_RECENTER;
        c->map[KR_BTN_R3][0]       = KR_TOK_TOGGLE_OSK;
    } else {
        /* Exact DefaultPad2() from ControllerConfig.cs */
        c->map[KR_BTN_UP][0]       = KR_TOK_W;
        c->map[KR_BTN_DOWN][0]     = KR_TOK_S;
        c->map[KR_BTN_LEFT][0]     = KR_TOK_A;
        c->map[KR_BTN_RIGHT][0]    = KR_TOK_D;
        c->map[KR_BTN_CROSS][0]    = KR_TOK_W;
        c->map[KR_BTN_CIRCLE][0]   = KR_TOK_S;
        c->map[KR_BTN_CIRCLE][1]   = KR_TOK_SPACE;
        c->map[KR_BTN_SQUARE][0]   = KR_TOK_ENTER;
        c->map[KR_BTN_TRIANGLE][0] = KR_TOK_M;
    }
}

void kr_input_init(KrInputSystem *sys) {
    if (!sys) {
        return;
    }
    memset(sys, 0, sizeof(*sys));
    kr_input_reset_defaults(sys, 0);
    kr_input_reset_defaults(sys, 1);
}

void kr_input_set_binding(KrInputSystem *sys, int player_idx, KrPadButton btn, int slot, KrBindingToken tok) {
    if (!sys || player_idx < 0 || player_idx >= KR_MAX_PLAYERS) {
        return;
    }
    if (btn < 0 || btn >= KR_BTN_COUNT || slot < 0 || slot >= KR_SLOTS_PER_BTN) {
        return;
    }
    if (tok < KR_TOK_NONE || tok >= KR_TOK_COUNT) {
        return;
    }
    sys->cfg[player_idx].map[btn][slot] = tok;
}

KrBindingToken kr_input_get_binding(const KrInputSystem *sys, int player_idx, KrPadButton btn, int slot) {
    if (!sys || player_idx < 0 || player_idx >= KR_MAX_PLAYERS) {
        return KR_TOK_NONE;
    }
    if (btn < 0 || btn >= KR_BTN_COUNT || slot < 0 || slot >= KR_SLOTS_PER_BTN) {
        return KR_TOK_NONE;
    }
    return sys->cfg[player_idx].map[btn][slot];
}

void kr_input_swap_ab(KrInputSystem *sys, int player_idx, int swap) {
    if (!sys || player_idx < 0 || player_idx >= KR_MAX_PLAYERS) {
        return;
    }
    sys->cfg[player_idx].swap_ab = swap ? 1 : 0;
}

static uint32_t tokens_to_actions(uint32_t tok_mask, int player_idx) {
    uint32_t act = 0u;
    if (player_idx == 0) {
        if (tok_mask & token_bit(KR_TOK_ARROW_UP))    act |= act_bit(KR_ACT_JUMP);
        if (tok_mask & token_bit(KR_TOK_ARROW_DOWN))  act |= act_bit(KR_ACT_SLIDE);
        if (tok_mask & token_bit(KR_TOK_ARROW_LEFT))  act |= act_bit(KR_ACT_LEFT);
        if (tok_mask & token_bit(KR_TOK_ARROW_RIGHT)) act |= act_bit(KR_ACT_RIGHT);
    } else {
        if (tok_mask & token_bit(KR_TOK_W)) act |= act_bit(KR_ACT_JUMP);
        if (tok_mask & token_bit(KR_TOK_S)) act |= act_bit(KR_ACT_SLIDE);
        if (tok_mask & token_bit(KR_TOK_A)) act |= act_bit(KR_ACT_LEFT);
        if (tok_mask & token_bit(KR_TOK_D)) act |= act_bit(KR_ACT_RIGHT);
    }
    /* Shared tokens for menu / abilities */
    if (tok_mask & token_bit(KR_TOK_ENTER))        act |= act_bit(KR_ACT_CONFIRM);
    if (tok_mask & token_bit(KR_TOK_CURSOR_CLICK)) act |= act_bit(KR_ACT_CONFIRM);
    if (tok_mask & token_bit(KR_TOK_SPACE))        act |= act_bit(KR_ACT_SLIDE);
    if (tok_mask & token_bit(KR_TOK_M))            act |= act_bit(KR_ACT_MENU);
    if (tok_mask & token_bit(KR_TOK_P))            act |= act_bit(KR_ACT_PAUSE);
    if (tok_mask & token_bit(KR_TOK_Z))            act |= act_bit(KR_ACT_ABILITY_1);
    if (tok_mask & token_bit(KR_TOK_X))            act |= act_bit(KR_ACT_ABILITY_2);
    if (tok_mask & token_bit(KR_TOK_C))            act |= act_bit(KR_ACT_ABILITY_3);
    return act;
}

void kr_input_update(KrInputSystem *sys, int player_idx, const KrRawPad *raw) {
    if (!sys || !raw || player_idx < 0 || player_idx >= KR_MAX_PLAYERS) {
        return;
    }
    const KrPadConfig *cfg = &sys->cfg[player_idx];
    KrPadState *st = &sys->state[player_idx];

    uint32_t prev_btn = st->held_btn;
    uint32_t prev_tok = st->held_tok;
    uint32_t prev_act = st->held_act;

    st->connected = raw->connected ? 1 : 0;
    uint32_t mask = raw->connected ? raw->buttons_mask : 0u;

    if (cfg->swap_ab) {
        uint32_t cross_on = (mask >> KR_BTN_CROSS) & 1u;
        uint32_t circle_on = (mask >> KR_BTN_CIRCLE) & 1u;
        mask &= ~((1u << KR_BTN_CROSS) | (1u << KR_BTN_CIRCLE));
        if (circle_on) mask |= (1u << KR_BTN_CROSS);
        if (cross_on)  mask |= (1u << KR_BTN_CIRCLE);
    }

    st->held_btn = mask;
    st->pressed_btn = mask & ~prev_btn;
    st->released_btn = prev_btn & ~mask;

    st->move_x = raw->connected ? apply_radial_deadzone(raw->lx, cfg->move_deadzone) : 0.0f;
    st->move_y = raw->connected ? apply_radial_deadzone(raw->ly, cfg->move_deadzone) : 0.0f;

    float ry = cfg->invert_cursor_y ? -raw->ry : raw->ry;
    st->cursor_x = raw->connected ? apply_radial_deadzone(raw->rx, cfg->cursor_deadzone) : 0.0f;
    st->cursor_y = raw->connected ? apply_radial_deadzone(ry, cfg->cursor_deadzone) : 0.0f;

    uint32_t tok_mask = 0u;
    for (int b = 0; b < KR_BTN_COUNT; b++) {
        if (mask & (1u << (uint32_t)b)) {
            for (int s = 0; s < KR_SLOTS_PER_BTN; s++) {
                tok_mask |= token_bit(cfg->map[b][s]);
            }
        }
    }

    /* Fold left stick movement into directional tokens (exact MOVE_ARROWS / MOVE_WASD) */
    if (st->move_y < -0.5f) tok_mask |= token_bit(player_idx == 0 ? KR_TOK_ARROW_UP : KR_TOK_W);
    if (st->move_y >  0.5f) tok_mask |= token_bit(player_idx == 0 ? KR_TOK_ARROW_DOWN : KR_TOK_S);
    if (st->move_x < -0.5f) tok_mask |= token_bit(player_idx == 0 ? KR_TOK_ARROW_LEFT : KR_TOK_A);
    if (st->move_x >  0.5f) tok_mask |= token_bit(player_idx == 0 ? KR_TOK_ARROW_RIGHT : KR_TOK_D);

    /* Apply precision modifier scaling */
    if (tok_mask & token_bit(KR_TOK_PRECISION_MODIFIER)) {
        st->cursor_x *= cfg->precision_min_scale;
        st->cursor_y *= cfg->precision_min_scale;
    }

    st->held_tok = tok_mask;
    st->pressed_tok = tok_mask & ~prev_tok;

    uint32_t act_mask = tokens_to_actions(tok_mask, player_idx);
    /* Direct Circle cancel in menu navigation */
    if (mask & (1u << KR_BTN_CIRCLE)) {
        act_mask |= act_bit(KR_ACT_CANCEL);
    }
    st->held_act = act_mask;
    st->pressed_act = act_mask & ~prev_act;
}

const char *kr_button_name(KrPadButton btn) {
    static const char *names[KR_BTN_COUNT] = {
        "UP", "DOWN", "LEFT", "RIGHT",
        "CROSS (X)", "CIRCLE (O)", "SQUARE ([])", "TRIANGLE (^)",
        "L1", "R1", "L2", "R2",
        "START", "SELECT", "L3", "R3"
    };
    if (btn < 0 || btn >= KR_BTN_COUNT) return "?";
    return names[btn];
}

const char *kr_token_name(KrBindingToken tok) {
    static const char *names[KR_TOK_COUNT] = {
        "NONE",
        "ARROW_UP", "ARROW_DOWN", "ARROW_LEFT", "ARROW_RIGHT",
        "W", "A", "S", "D",
        "SPACE", "ENTER", "M", "P", "Z", "X", "C",
        "CURSOR_CLICK", "CURSOR_RECENTER", "TOGGLE_OSK",
        "CURSOR_MOVE", "MOVE_ARROWS", "MOVE_WASD", "PRECISION"
    };
    if (tok < 0 || tok >= KR_TOK_COUNT) return "?";
    return names[tok];
}

int kr_input_save_cfg(const KrInputSystem *sys, const char *path) {
    if (!sys || !path) return -1;
    FILE *fp = fopen(path, "w");
    if (!fp) return -1;
    for (int p = 0; p < KR_MAX_PLAYERS; p++) {
        fprintf(fp, "p%d.swap_ab=%d\n", p + 1, sys->cfg[p].swap_ab);
        fprintf(fp, "p%d.invert_y=%d\n", p + 1, sys->cfg[p].invert_cursor_y);
        for (int b = 0; b < KR_BTN_COUNT; b++) {
            fprintf(fp, "p%d.b%d=%d,%d\n", p + 1, b,
                    (int)sys->cfg[p].map[b][0], (int)sys->cfg[p].map[b][1]);
        }
    }
    fclose(fp);
    return 0;
}

int kr_input_load_cfg(KrInputSystem *sys, const char *path) {
    if (!sys || !path) return -1;
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;
    char line[128];
    while (fgets(line, sizeof(line), fp)) {
        int p = 0, b = 0, t0 = 0, t1 = 0, val = 0;
        if (sscanf(line, "p%d.swap_ab=%d", &p, &val) == 2 && (p == 1 || p == 2)) {
            sys->cfg[p - 1].swap_ab = val ? 1 : 0;
        } else if (sscanf(line, "p%d.invert_y=%d", &p, &val) == 2 && (p == 1 || p == 2)) {
            sys->cfg[p - 1].invert_cursor_y = val ? 1 : 0;
        } else if (sscanf(line, "p%d.b%d=%d,%d", &p, &b, &t0, &t1) == 4 &&
                   (p == 1 || p == 2) && b >= 0 && b < KR_BTN_COUNT) {
            if (t0 >= 0 && t0 < KR_TOK_COUNT) sys->cfg[p - 1].map[b][0] = (KrBindingToken)t0;
            if (t1 >= 0 && t1 < KR_TOK_COUNT) sys->cfg[p - 1].map[b][1] = (KrBindingToken)t1;
        }
    }
    fclose(fp);
    return 0;
}
