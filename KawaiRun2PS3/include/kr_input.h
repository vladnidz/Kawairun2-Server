#ifndef KR_INPUT_H
#define KR_INPUT_H

#include <stdint.h>
#include "kr_config.h"

#define KR_MAX_PLAYERS 2
#define KR_SLOTS_PER_BTN 2

/* Raw normalized snapshot of one DualShock 3 controller */
typedef struct {
    int connected;
    uint32_t buttons_mask; /* bit (1u << KrPadButton) */
    float lx; /* [-1.0, 1.0] */
    float ly; /* [-1.0, 1.0], up = -1.0 */
    float rx; /* [-1.0, 1.0] */
    float ry; /* [-1.0, 1.0] */
} KrRawPad;

/* Per-player binding & sensitivity config (mirrors PadConfig in ControllerConfig.cs) */
typedef struct {
    int swap_ab;          /* Swap Cross (South) and Circle (East) */
    int invert_cursor_y;
    float move_deadzone;
    float cursor_deadzone;
    float precision_min_scale;
    KrBindingToken map[KR_BTN_COUNT][KR_SLOTS_PER_BTN];
} KrPadConfig;

/* Per-player processed state with edge detection */
typedef struct {
    int connected;
    uint32_t held_btn;
    uint32_t pressed_btn;
    uint32_t released_btn;
    uint32_t held_tok;      /* bit (1u << KrBindingToken) */
    uint32_t pressed_tok;
    uint32_t held_act;      /* bit (1u << KrGameAction) */
    uint32_t pressed_act;
    float move_x;           /* deadzone-applied [-1, 1] */
    float move_y;           /* deadzone-applied [-1, 1] */
    float cursor_x;
    float cursor_y;
} KrPadState;

typedef struct {
    KrPadConfig cfg[KR_MAX_PLAYERS];
    KrPadState state[KR_MAX_PLAYERS];
} KrInputSystem;

void kr_input_init(KrInputSystem *sys);
void kr_input_reset_defaults(KrInputSystem *sys, int player_idx);
void kr_input_update(KrInputSystem *sys, int player_idx, const KrRawPad *raw);

/* Remapping helpers */
void kr_input_set_binding(KrInputSystem *sys, int player_idx, KrPadButton btn, int slot, KrBindingToken tok);
KrBindingToken kr_input_get_binding(const KrInputSystem *sys, int player_idx, KrPadButton btn, int slot);
void kr_input_swap_ab(KrInputSystem *sys, int player_idx, int swap);

/* Token / Button names for UI */
const char *kr_button_name(KrPadButton btn);
const char *kr_token_name(KrBindingToken tok);

/* Config persistence (simple key=value file, host-testable) */
int kr_input_save_cfg(const KrInputSystem *sys, const char *path);
int kr_input_load_cfg(KrInputSystem *sys, const char *path);

#endif /* KR_INPUT_H */
