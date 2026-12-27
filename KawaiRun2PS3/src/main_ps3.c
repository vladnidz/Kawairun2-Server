/*
 * Kawairun 2 PS3 Port — Milestone 1
 * Native 720p PSL1GHT + SDL2 shell with DualShock 3 P1 & P2 support,
 * exact ControllerConfig.cs button mapping & remapper UI, and exact
 * GameRoomExtension.java 50 ms sync tick simulation.
 */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>
#include <io/pad.h>
#include <net/net.h>
#include <sysmodule/sysmodule.h>
#include <sysutil/sysutil.h>

#include "kr_config.h"
#include "kr_input.h"
#include "kr_menu.h"
#include "kr_sim.h"

static volatile int g_running = 1;

static void log_msg(const char *msg) {
    FILE *fp = fopen(KR_LOG_PATH, "a");
    if (fp) {
        fprintf(fp, "%s\n", msg);
        fclose(fp);
    }
}

static void sysutil_cb(u64 status, u64 param, void *userdata) {
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) {
        g_running = 0;
    }
}

/* Compact 5x7 bitmap font (ASCII 32..95, lowercase auto-uppercased) */
static const uint8_t FONT_5X7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /*   */
    {0x00,0x00,0x5F,0x00,0x00}, /* ! */
    {0x00,0x07,0x00,0x07,0x00}, /* " */
    {0x14,0x7F,0x14,0x7F,0x14}, /* # */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* $ */
    {0x23,0x13,0x08,0x64,0x62}, /* % */
    {0x36,0x49,0x55,0x22,0x50}, /* & */
    {0x00,0x05,0x03,0x00,0x00}, /* ' */
    {0x00,0x1C,0x22,0x41,0x00}, /* ( */
    {0x00,0x41,0x22,0x1C,0x00}, /* ) */
    {0x14,0x08,0x3E,0x08,0x14}, /* * */
    {0x08,0x08,0x3E,0x08,0x08}, /* + */
    {0x00,0x50,0x30,0x00,0x00}, /* , */
    {0x08,0x08,0x08,0x08,0x08}, /* - */
    {0x00,0x60,0x60,0x00,0x00}, /* . */
    {0x20,0x10,0x08,0x04,0x02}, /* / */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0 */
    {0x00,0x42,0x7F,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */
    {0x21,0x41,0x45,0x4B,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4 */
    {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6 */
    {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */
    {0x06,0x49,0x49,0x29,0x1E}, /* 9 */
    {0x00,0x36,0x36,0x00,0x00}, /* : */
    {0x00,0x56,0x36,0x00,0x00}, /* ; */
    {0x08,0x14,0x22,0x41,0x00}, /* < */
    {0x14,0x14,0x14,0x14,0x14}, /* = */
    {0x00,0x41,0x22,0x14,0x08}, /* > */
    {0x02,0x01,0x51,0x09,0x06}, /* ? */
    {0x32,0x49,0x79,0x41,0x3E}, /* @ */
    {0x7E,0x11,0x11,0x11,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */
    {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */
    {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */
    {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */
    {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */
    {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */
    {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */
    {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */
    {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */
    {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */
    {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */
    {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */
    {0x00,0x7F,0x41,0x41,0x00}, /* [ */
    {0x02,0x04,0x08,0x10,0x20}, /* \ */
    {0x00,0x41,0x41,0x7F,0x00}, /* ] */
    {0x04,0x02,0x01,0x02,0x04}, /* ^ */
    {0x40,0x40,0x40,0x40,0x40}  /* _ */
};

static void draw_rect(SDL_Renderer *r, int x, int y, int w, int h,
                      uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca) {
    SDL_Rect rc = { x, y, w, h };
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    SDL_RenderFillRect(r, &rc);
}

static void draw_text(SDL_Renderer *r, int x, int y, int scale, const char *s,
                      uint8_t cr, uint8_t cg, uint8_t cb) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
    int cx = x;
    for (const char *p = s; *p; p++) {
        unsigned char ch = (unsigned char)toupper((unsigned char)*p);
        if (ch < 32 || ch > 95) {
            cx += 6 * scale;
            continue;
        }
        const uint8_t *col = FONT_5X7[ch - 32];
        for (int i = 0; i < 5; i++) {
            uint8_t bits = col[i];
            for (int j = 0; j < 7; j++) {
                if (bits & (1u << j)) {
                    SDL_Rect px = { cx + i * scale, y + j * scale, scale, scale };
                    SDL_RenderFillRect(r, &px);
                }
            }
        }
        cx += 6 * scale;
    }
}

static void poll_ps3_pad(int port, const padInfo *info, KrRawPad *out) {
    memset(out, 0, sizeof(*out));
    if (!info || port < 0 || port >= MAX_PADS || !info->status[port]) {
        return;
    }
    padData pd;
    memset(&pd, 0, sizeof(pd));
    ioPadGetData((u32)port, &pd);
    if (pd.len <= 0) {
        return;
    }
    out->connected = 1;
    uint32_t m = 0u;
    if (pd.BTN_UP)       m |= (1u << KR_BTN_UP);
    if (pd.BTN_DOWN)     m |= (1u << KR_BTN_DOWN);
    if (pd.BTN_LEFT)     m |= (1u << KR_BTN_LEFT);
    if (pd.BTN_RIGHT)    m |= (1u << KR_BTN_RIGHT);
    if (pd.BTN_CROSS)    m |= (1u << KR_BTN_CROSS);
    if (pd.BTN_CIRCLE)   m |= (1u << KR_BTN_CIRCLE);
    if (pd.BTN_SQUARE)   m |= (1u << KR_BTN_SQUARE);
    if (pd.BTN_TRIANGLE) m |= (1u << KR_BTN_TRIANGLE);
    if (pd.BTN_L1)       m |= (1u << KR_BTN_L1);
    if (pd.BTN_R1)       m |= (1u << KR_BTN_R1);
    if (pd.BTN_L2)       m |= (1u << KR_BTN_L2);
    if (pd.BTN_R2)       m |= (1u << KR_BTN_R2);
    if (pd.BTN_START)    m |= (1u << KR_BTN_START);
    if (pd.BTN_SELECT)   m |= (1u << KR_BTN_SELECT);
    if (pd.BTN_L3)       m |= (1u << KR_BTN_L3);
    if (pd.BTN_R3)       m |= (1u << KR_BTN_R3);
    out->buttons_mask = m;

    out->lx = ((float)pd.ANA_L_H - 128.0f) / 128.0f;
    out->ly = ((float)pd.ANA_L_V - 128.0f) / 128.0f;
    out->rx = ((float)pd.ANA_R_H - 128.0f) / 128.0f;
    out->ry = ((float)pd.ANA_R_V - 128.0f) / 128.0f;
}

static void render_header(SDL_Renderer *r, const KrInputSystem *input) {
    draw_rect(r, 0, 0, KR_SCREEN_W, 74, 24, 28, 48, 255);
    draw_rect(r, 0, 72, KR_SCREEN_W, 2, 255, 165, 64, 255);
    draw_text(r, 36, 20, 4, "KAWAIRUN 2 PS3", 255, 220, 110);

    char pstat[64];
    snprintf(pstat, sizeof(pstat), "P1:%s  P2:%s",
             input->state[0].connected ? "ON" : "OFF",
             input->state[1].connected ? "ON" : "OFF");
    draw_text(r, 920, 28, 2, pstat, 180, 235, 190);
}

static void render_main_menu(SDL_Renderer *r, const KrMenu *menu, const KrInputSystem *input) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);

    draw_text(r, 36, 108, 2, "MILESTONE 1: EXACT 2P GAMEPAD + SYNC ENGINE", 140, 190, 255);

    for (int i = 0; i < KR_MAIN_ITEM_COUNT; i++) {
        int y = 180 + i * 74;
        int sel = (i == menu->main_sel);
        if (sel) {
            draw_rect(r, 120, y - 10, 1040, 56, 56, 68, 120, 255);
            draw_rect(r, 120, y - 10, 8, 56, 255, 165, 64, 255);
        } else {
            draw_rect(r, 120, y - 10, 1040, 56, 26, 30, 52, 255);
        }
        draw_text(r, 156, y + 6, 3, kr_main_menu_label(i),
                  sel ? 255 : 210, sel ? 245 : 215, sel ? 180 : 230);
    }

    draw_rect(r, 0, 654, KR_SCREEN_W, 66, 20, 22, 38, 255);
    draw_text(r, 36, 676, 2, "UP/DOWN: NAVIGATE   CROSS(X): SELECT   PS BUTTON: EXIT", 170, 180, 205);
}

static void render_controls(SDL_Renderer *r, const KrMenu *menu, const KrInputSystem *input) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "CONTROLS - PLAYER %d (L1/R1 SWITCH)", menu->remap_player + 1);
    draw_text(r, 36, 94, 2, hdr, 255, 220, 110);

    int start_y = 132;
    int row_h = 26;
    for (int b = 0; b < KR_BTN_COUNT; b++) {
        int y = start_y + b * row_h;
        int sel = (menu->remap_row == b);
        if (sel) {
            draw_rect(r, 40, y - 2, 1200, row_h - 2,
                      menu->remap_editing ? 110 : 48,
                      menu->remap_editing ? 68 : 60,
                      menu->remap_editing ? 42 : 110, 255);
        }
        draw_text(r, 60, y + 4, 2, kr_button_name((KrPadButton)b), 235, 235, 245);

        for (int s = 0; s < 2; s++) {
            KrBindingToken tok = kr_input_get_binding(input, menu->remap_player, (KrPadButton)b, s);
            int sx = (s == 0) ? 440 : 820;
            int active_slot = sel && (menu->remap_slot == s);
            if (active_slot) {
                draw_rect(r, sx - 8, y, 320, row_h - 6, 80, 110, 170, 255);
            }
            draw_text(r, sx, y + 4, 2, kr_token_name(tok),
                      active_slot ? 255 : 190, active_slot ? 255 : 210, active_slot ? 180 : 230);
        }
    }

    int extra_y = start_y + KR_BTN_COUNT * row_h + 12;
    const char *extras[3] = {
        input->cfg[menu->remap_player].swap_ab ? "SWAP CROSS/CIRCLE: ON" : "SWAP CROSS/CIRCLE: OFF",
        "RESET PLAYER DEFAULTS",
        "SAVE TO CONTROLLER.CFG"
    };
    for (int e = 0; e < 3; e++) {
        int y = extra_y + e * 30;
        int sel = (menu->remap_row == KR_BTN_COUNT + e);
        if (sel) draw_rect(r, 40, y - 2, 1200, 26, 62, 82, 130, 255);
        draw_text(r, 60, y + 4, 2, extras[e], sel ? 255 : 210, sel ? 245 : 220, sel ? 150 : 230);
    }

    if (menu->status_timer > 0) {
        draw_text(r, 660, extra_y + 34, 2, menu->status_msg, 120, 255, 160);
    }

    draw_rect(r, 0, 668, KR_SCREEN_W, 52, 20, 22, 38, 255);
    draw_text(r, 36, 684, 2, "L/R: SLOT OR EDIT VALUE   X: EDIT/OK   O: BACK", 170, 180, 205);
}

static void render_game(SDL_Renderer *r, const KrSim *sim, const KrInputSystem *input) {
    /* Sky gradient bands */
    draw_rect(r, 0, 0, KR_SCREEN_W, 560, 42, 68, 128, 255);
    draw_rect(r, 0, 260, KR_SCREEN_W, 300, 72, 108, 175, 255);

    /* Parallax 1500px background markers matching GameRoomExtension.java */
    int bg_offset = (int)fmodf(sim->current_x, KR_BG_SEGMENT_PX);
    for (int i = -1; i < 4; i++) {
        int px = i * 420 - (bg_offset % 420);
        draw_rect(r, px, 420, 16, 140, 56, 86, 148, 255);
        draw_rect(r, px - 30, 390, 76, 30, 96, 136, 198, 255);
    }

    /* Ground */
    draw_rect(r, 0, 560, KR_SCREEN_W, 160, 52, 42, 34, 255);
    draw_rect(r, 0, 560, KR_SCREEN_W, 8, 92, 192, 92, 255);

    /* Obstacles */
    for (int o = 0; o < 8; o++) {
        int ox = (int)sim->obstacle_x[o];
        if (ox < -60 || ox > KR_SCREEN_W + 60) continue;
        if (sim->obstacle_kind[o] == 0) {
            draw_rect(r, ox, 516, 36, 44, 225, 82, 72, 255);
            draw_rect(r, ox + 4, 520, 28, 8, 255, 195, 120, 255);
        } else {
            draw_rect(r, ox, 440, 36, 74, 235, 168, 52, 255);
            draw_rect(r, ox + 4, 502, 28, 8, 255, 240, 150, 255);
        }
    }

    /* Runners */
    for (int i = 0; i < sim->active_players; i++) {
        const KrRunner *ru = &sim->runners[i];
        int rh = ru->sliding ? 36 : 72;
        int rx = (int)ru->x;
        int ry = (int)ru->y - rh;
        if (!ru->alive) {
            draw_rect(r, rx, ry + rh - 18, 36, 18, 120, 120, 130, 255);
            continue;
        }
        if (i == 0) {
            draw_rect(r, rx, ry, 36, rh, 68, 220, 255, 255);
            draw_text(r, rx, ry - 20, 2, "P1", 150, 240, 255);
        } else {
            draw_rect(r, rx, ry, 36, rh, 255, 118, 175, 255);
            draw_text(r, rx, ry - 20, 2, "P2", 255, 180, 215);
        }
    }

    /* HUD */
    draw_rect(r, 0, 0, KR_SCREEN_W, 60, 16, 20, 36, 220);
    char hud[128];
    snprintf(hud, sizeof(hud), "X:%d  SPEED:%.2f  BG:%d  P1:%s  P2:%s",
             (int)sim->current_x, sim->current_speed, sim->completed_bgs,
             input->state[0].connected ? "ON" : "OFF",
             input->state[1].connected ? "ON" : "OFF");
    draw_text(r, 24, 20, 2, hud, 255, 235, 170);

    if (sim->is_paused) {
        draw_rect(r, 380, 260, 520, 160, 20, 24, 42, 240);
        draw_text(r, 520, 290, 4, "PAUSED", 255, 220, 110);
        draw_text(r, 420, 360, 2, "START: RESUME   O: MAIN MENU", 220, 225, 240);
    } else if (sim->game_ended) {
        draw_rect(r, 340, 250, 600, 180, 20, 24, 42, 245);
        const char *wt = "RUN OVER";
        if (sim->active_players == 2) {
            if (sim->winner == 0) wt = "PLAYER 1 WINS!";
            else if (sim->winner == 1) wt = "PLAYER 2 WINS!";
            else wt = "DRAW!";
        }
        draw_text(r, 440, 285, 4, wt, 255, 220, 110);
        draw_text(r, 390, 368, 2, "CROSS(X): RETRY   CIRCLE(O): MENU", 220, 225, 240);
    }

    draw_text(r, 24, 682, 2, "CROSS/UP: JUMP   CIRCLE/DOWN: SLIDE   START: PAUSE", 220, 230, 245);
}

static void render_info_screen(SDL_Renderer *r, const KrInputSystem *input,
                               const char *title, const char *l1,
                               const char *l2, const char *l3) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);
    draw_rect(r, 90, 150, 1100, 420, 26, 30, 52, 255);
    draw_text(r, 130, 190, 3, title, 255, 220, 110);
    draw_text(r, 130, 270, 2, l1, 210, 225, 245);
    draw_text(r, 130, 330, 2, l2, 210, 225, 245);
    draw_text(r, 130, 390, 2, l3, 180, 235, 190);
    draw_text(r, 130, 500, 2, "PRESS CIRCLE (O) OR TRIANGLE TO GO BACK", 255, 195, 120);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    log_msg("[KR2] Startup begin");
    sysModuleLoad(SYSMODULE_NET);
    netInitialize();
    sysUtilRegisterCallback(0, sysutil_cb, NULL);
    ioPadInit(7);
    log_msg("[KR2] ioPadInit(7) done");

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        log_msg("[KR2] SDL_Init failed");
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("Kawairun 2 PS3",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       KR_SCREEN_W, KR_SCREEN_H, 0);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!win || !ren) {
        log_msg("[KR2] Window/Renderer creation failed");
        SDL_Quit();
        return 1;
    }
    log_msg("[KR2] 720p SDL2 renderer ready");

    KrInputSystem input;
    KrMenu menu;
    KrSim sim;
    kr_input_init(&input);
    kr_input_load_cfg(&input, KR_CFG_PATH);
    kr_menu_init(&menu);
    kr_sim_init(&sim, 2);

    KrScreen prev_screen = menu.screen;
    u32 last_ticks = SDL_GetTicks();

    while (g_running) {
        sysUtilCheckCallback();

        padInfo pinfo;
        memset(&pinfo, 0, sizeof(pinfo));
        ioPadGetInfo(&pinfo);

        KrRawPad r0, r1;
        poll_ps3_pad(0, &pinfo, &r0);
        poll_ps3_pad(1, &pinfo, &r1);
        kr_input_update(&input, 0, &r0);
        kr_input_update(&input, 1, &r1);

        u32 now = SDL_GetTicks();
        float dt_ms = (float)(now - last_ticks);
        last_ticks = now;

        if (menu.screen == KR_SCREEN_LOCAL_2P) {
            if (prev_screen != KR_SCREEN_LOCAL_2P) {
                kr_sim_init(&sim, (menu.main_sel == KR_MAIN_PLAY_SOLO) ? 1 : 2);
            }
            uint32_t p1_btn = input.state[0].pressed_btn;
            if (p1_btn & (1u << KR_BTN_START)) {
                sim.is_paused = !sim.is_paused;
            }
            if ((sim.is_paused || sim.game_ended) && (p1_btn & (1u << KR_BTN_CIRCLE))) {
                menu.screen = KR_SCREEN_MAIN_MENU;
            } else if (sim.game_ended && (p1_btn & (1u << KR_BTN_CROSS))) {
                kr_sim_reset_match(&sim);
            } else {
                kr_sim_update(&sim, dt_ms,
                              input.state[0].pressed_act, input.state[0].held_act,
                              input.state[1].pressed_act, input.state[1].held_act);
            }
            render_game(ren, &sim, &input);
        } else {
            kr_menu_update(&menu, &input);
            if (menu.screen == KR_SCREEN_MAIN_MENU) {
                render_main_menu(ren, &menu, &input);
            } else if (menu.screen == KR_SCREEN_CONTROLS) {
                render_controls(ren, &menu, &input);
            } else if (menu.screen == KR_SCREEN_ONLINE_LOBBY) {
                render_info_screen(ren, &input,
                    "ONLINE MULTIPLAYER (SMARTFOXSERVER 2X)",
                    "SERVER: KAWAIRUN2.PUZZLEBEST.TECH:9933 (TCP OPEN)",
                    "NEXT: MILESTONE 3 ADDS NATIVE SFS2X BINARY CLIENT",
                    "SYNC: FINDPARTNER -> ADDREADY -> SETNEWBACKGROUNDX");
            } else {
                render_info_screen(ren, &input,
                    "KAWAIRUN 2 PS3 PORT - MILESTONE 1",
                    "EXACT SYNC CONSTANTS: GAMEROOMEXTENSION.JAVA",
                    "EXACT PAD MAPPINGS: CONTROLLERCONFIG.CS",
                    "REPO: VLADNIDZ/KAWAIRUN2-SERVER");
            }
        }
        prev_screen = menu.screen;

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    log_msg("[KR2] Clean exit");
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    ioPadEnd();
    netDeinitialize();
    return 0;
}
