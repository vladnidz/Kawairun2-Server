#include "kr_menu.h"
#include <stdio.h>
#include <string.h>

#define REMAP_ROW_SWAP_AB  (KR_BTN_COUNT)
#define REMAP_ROW_RESET    (KR_BTN_COUNT + 1)
#define REMAP_ROW_SAVE     (KR_BTN_COUNT + 2)
#define REMAP_ROW_COUNT    (KR_BTN_COUNT + 3)

void kr_menu_init(KrMenu *m) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->screen = KR_SCREEN_MAIN_MENU;
    m->main_sel = 0;
    snprintf(m->online_status, sizeof(m->online_status),
             "SFS2X target: %s:%d (Milestone 3)", KR_SERVER_HOST, KR_SERVER_PORT);
}

const char *kr_main_menu_label(int idx) {
    static const char *labels[KR_MAIN_ITEM_COUNT] = {
        "PLAY LOCAL 2 PLAYERS (DS3 #1 + #2)",
        "PLAY SOLO RUN",
        "ONLINE MULTIPLAYER (1V1 / 2V2 / PRIVATE)",
        "SKIN STORE & CUSTOMIZE",
        "PROFILE & STATS",
        "CONTROLS & BUTTON MAPPING",
        "ABOUT / PORT INFO"
    };
    if (idx < 0 || idx >= KR_MAIN_ITEM_COUNT) return "";
    return labels[idx];
}

static void set_status(KrMenu *m, const char *msg) {
    snprintf(m->status_msg, sizeof(m->status_msg), "%s", msg);
    m->status_timer = 150; /* ~2.5s at 60 FPS */
}

void kr_menu_update(KrMenu *m, KrInputSystem *input) {
    if (!m || !input) return;

    if (m->status_timer > 0) {
        m->status_timer--;
    }

    uint32_t p1 = input->state[0].pressed_btn;
    uint32_t up = (p1 & (1u << KR_BTN_UP));
    uint32_t down = (p1 & (1u << KR_BTN_DOWN));
    uint32_t left = (p1 & (1u << KR_BTN_LEFT));
    uint32_t right = (p1 & (1u << KR_BTN_RIGHT));
    uint32_t confirm = (p1 & (1u << KR_BTN_CROSS));
    uint32_t back = (p1 & (1u << KR_BTN_CIRCLE));
    uint32_t l1 = (p1 & (1u << KR_BTN_L1));
    uint32_t r1 = (p1 & (1u << KR_BTN_R1));

    if (m->screen == KR_SCREEN_MAIN_MENU) {
        if (up) {
            m->main_sel = (m->main_sel + KR_MAIN_ITEM_COUNT - 1) % KR_MAIN_ITEM_COUNT;
        } else if (down) {
            m->main_sel = (m->main_sel + 1) % KR_MAIN_ITEM_COUNT;
        } else if (confirm) {
            switch (m->main_sel) {
                case KR_MAIN_PLAY_LOCAL_2P:
                case KR_MAIN_PLAY_SOLO:
                    m->screen = KR_SCREEN_LOCAL_2P;
                    break;
                case KR_MAIN_ONLINE_SFS2X:
                    m->screen = KR_SCREEN_ONLINE_LOBBY;
                    break;
                case KR_MAIN_SKIN_STORE:
                    m->screen = KR_SCREEN_SKIN_STORE;
                    break;
                case KR_MAIN_PROFILE:
                    m->screen = KR_SCREEN_PROFILE;
                    break;
                case KR_MAIN_CONTROLS:
                    m->screen = KR_SCREEN_CONTROLS;
                    break;
                case KR_MAIN_ABOUT:
                    m->screen = KR_SCREEN_ABOUT;
                    break;
                default:
                    break;
            }
        }
        return;
    }

    if (m->screen == KR_SCREEN_ONLINE_LOBBY || m->screen == KR_SCREEN_ABOUT) {
        if (back || (p1 & (1u << KR_BTN_TRIANGLE))) {
            m->screen = KR_SCREEN_MAIN_MENU;
        }
        return;
    }

    if (m->screen == KR_SCREEN_CONTROLS) {
        /* Switch between P1 and P2 with L1/R1 */
        if (l1 || r1) {
            m->remap_player = m->remap_player ? 0 : 1;
            m->remap_editing = 0;
            set_status(m, m->remap_player == 0 ? "Editing Player 1 (DS3 #1)" : "Editing Player 2 (DS3 #2)");
            return;
        }

        if (m->remap_editing && m->remap_row < KR_BTN_COUNT) {
            KrBindingToken cur = kr_input_get_binding(input, m->remap_player,
                                                      (KrPadButton)m->remap_row, m->remap_slot);
            if (left) {
                int next = ((int)cur + KR_TOK_COUNT - 1) % KR_TOK_COUNT;
                kr_input_set_binding(input, m->remap_player, (KrPadButton)m->remap_row,
                                     m->remap_slot, (KrBindingToken)next);
            } else if (right) {
                int next = ((int)cur + 1) % KR_TOK_COUNT;
                kr_input_set_binding(input, m->remap_player, (KrPadButton)m->remap_row,
                                     m->remap_slot, (KrBindingToken)next);
            } else if (confirm || back) {
                m->remap_editing = 0;
                set_status(m, "Binding updated");
            }
            return;
        }

        if (back || (p1 & (1u << KR_BTN_TRIANGLE))) {
            m->screen = KR_SCREEN_MAIN_MENU;
            return;
        }
        if (up) {
            m->remap_row = (m->remap_row + REMAP_ROW_COUNT - 1) % REMAP_ROW_COUNT;
        } else if (down) {
            m->remap_row = (m->remap_row + 1) % REMAP_ROW_COUNT;
        } else if (left || right) {
            if (m->remap_row < KR_BTN_COUNT) {
                m->remap_slot = m->remap_slot ? 0 : 1;
            }
        } else if (confirm) {
            if (m->remap_row < KR_BTN_COUNT) {
                m->remap_editing = 1;
            } else if (m->remap_row == REMAP_ROW_SWAP_AB) {
                int next = input->cfg[m->remap_player].swap_ab ? 0 : 1;
                kr_input_swap_ab(input, m->remap_player, next);
                set_status(m, next ? "Swap X/O: ON" : "Swap X/O: OFF");
            } else if (m->remap_row == REMAP_ROW_RESET) {
                kr_input_reset_defaults(input, m->remap_player);
                set_status(m, "Defaults restored");
            } else if (m->remap_row == REMAP_ROW_SAVE) {
                if (kr_input_save_cfg(input, KR_CFG_PATH) == 0) {
                    set_status(m, "Saved to controller.cfg");
                } else {
                    set_status(m, "Save skipped (path unavailable)");
                }
            }
        }
    }
}
