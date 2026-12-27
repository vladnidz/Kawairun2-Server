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

#include "kr_assets.h"
#include "kr_audio.h"
#include "kr_config.h"
#include "kr_input.h"
#include "kr_menu.h"
#include "kr_osk.h"
#include "kr_save.h"
#include "kr_sfs2x.h"
#include "kr_sim.h"

static volatile int g_running = 1;
static KrAssets g_assets;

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

/* Fast single-texture software framebuffer (1 RSX draw call/frame, zero stall) */
static uint32_t g_fb[KR_SCREEN_W * KR_SCREEN_H];

static void draw_rect(SDL_Renderer *r, int x, int y, int w, int h,
                      uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca) {
    (void)r; (void)ca;
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w; if (x1 > KR_SCREEN_W) x1 = KR_SCREEN_W;
    int y1 = y + h; if (y1 > KR_SCREEN_H) y1 = KR_SCREEN_H;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t col = 0xFF000000u | ((uint32_t)cr << 16) | ((uint32_t)cg << 8) | (uint32_t)cb;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = g_fb + py * KR_SCREEN_W;
        for (int px = x0; px < x1; px++) {
            row[px] = col;
        }
    }
}

static void draw_text(SDL_Renderer *r, int x, int y, int scale, const char *s,
                      uint8_t cr, uint8_t cg, uint8_t cb) {
    (void)r;
    if (scale <= 0 || !s) return;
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
                    draw_rect(NULL, cx + i * scale, y + j * scale, scale, scale, cr, cg, cb, 255);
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
    static uint32_t anim = 0;
    anim++;

    if (g_assets.menu_sky.loaded) {
        /* Real original Kawairun rainbow sky & smiling cloud (bmp_155.jpg) */
        kr_image_blit_scaled(&g_assets.menu_sky, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                             0, 0, KR_SCREEN_W, 560);
    } else {
        for (int band = 0; band < 18; band++) {
            int y = band * 26;
            draw_rect(r, 0, y, KR_SCREEN_W, 28,
                      (uint8_t)(66 + band * 6), (uint8_t)(168 + band * 4), (uint8_t)(244 - band * 2), 255);
        }
    }

    if (g_assets.bg_forest.loaded) {
        /* Real original hand-drawn forest parallax scrolling along the bottom */
        kr_image_blit_scroll_x(&g_assets.bg_forest, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                               (int)(anim * 2), 340, 244);
    } else {
        for (int i = 0; i < 10; i++) {
            int hx = ((i * 210) - (int)(anim % 210)) - 100;
            draw_rect(r, hx, 440, 230, 200, 74, 168, 86, 255);
        }
    }

    /* Ground strip & dirt road */
    draw_rect(r, 0, 560, KR_SCREEN_W, 24, 104, 206, 78, 255);
    draw_rect(r, 0, 584, KR_SCREEN_W, 136, 138, 92, 54, 255);
    draw_rect(r, 0, 584, KR_SCREEN_W, 8, 96, 62, 34, 255);

    /* Animated runner mascot silhouette on the path */
    int bob = (int)((anim / 5) % 2) * 5;
    int rx = 110;
    int ry = 516 - bob;
    draw_rect(r, rx + 8, ry - 18, 20, 20, 255, 214, 170, 255); /* head */
    draw_rect(r, rx + 4, ry - 22, 28, 8, 224, 62, 54, 255);    /* headband */
    draw_rect(r, rx - 10, ry - 18, 16, 6, 224, 62, 54, 255);   /* headband tail */
    draw_rect(r, rx + 6, ry + 2, 24, 26, 255, 136, 40, 255);   /* tunic */
    int leg = (int)((anim / 6) % 2);
    draw_rect(r, rx + (leg ? 2 : 18), ry + 28, 10, 18, 42, 50, 72, 255);
    draw_rect(r, rx + (leg ? 18 : 2), ry + 28, 10, 16, 42, 50, 72, 255);

    /* Top status strip */
    char pstat[64];
    snprintf(pstat, sizeof(pstat), "P1:%s  P2:%s   V2.2.0",
             input->state[0].connected ? "ON" : "OFF",
             input->state[1].connected ? "ON" : "OFF");
    draw_rect(r, 890, 18, 360, 38, 22, 34, 56, 255);
    draw_text(r, 912, 29, 2, pstat, 220, 248, 225);

    /* Outlined arcade title: KAWAIRUN 2 */
    draw_text(r, 94, 48, 8, "KAWAIRUN 2", 34, 28, 42);
    draw_text(r, 88, 42, 8, "KAWAIRUN 2", 255, 224, 72);
    draw_text(r, 92, 114, 2, "PLAYSTATION 3  -  ORIGINAL SWF ART + AUDIO", 28, 42, 68);

    /* Clean floating arcade menu cards */
    for (int i = 0; i < KR_MAIN_ITEM_COUNT; i++) {
        int y = 164 + i * 56;
        int sel = (i == menu->main_sel);
        int x = sel ? 330 : 350;
        int w = sel ? 620 : 580;
        draw_rect(r, x + 5, y + 5, w, 46, 24, 34, 48, 255);
        draw_rect(r, x - 3, y - 3, w + 6, 52, sel ? 255 : 42, sel ? 210 : 56, sel ? 64 : 84, 255);
        draw_rect(r, x, y, w, 46, sel ? 255 : 242, sel ? 140 : 246, sel ? 36 : 252, 255);
        draw_text(r, x + 34, y + 12, 3, kr_main_menu_label(i),
                  sel ? 255 : 32, sel ? 255 : 42, sel ? 255 : 68);
        if (sel) {
            draw_text(r, x + w - 42, y + 12, 3, "<", 255, 250, 190);
        }
    }

    draw_rect(r, 0, 660, KR_SCREEN_W, 60, 26, 28, 40, 255);
    draw_text(r, 36, 681, 2, "UP/DOWN: MOVE   CROSS(X): SELECT   PS BUTTON: QUIT", 230, 236, 248);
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

typedef struct {
    uint8_t sky_r, sky_g, sky_b;
    uint8_t mid_r, mid_g, mid_b;
    uint8_t pillar_r, pillar_g, pillar_b;
    uint8_t top_r, top_g, top_b;
    uint8_t gnd_r, gnd_g, gnd_b;
    uint8_t trim_r, trim_g, trim_b;
} KrBiomePalette;

static const KrBiomePalette BIOMES[KR_BIOME_COUNT] = {
    /* VILLAGE */ { 48, 88, 152,  82, 134, 198,  96, 128, 168,  68, 156,  86,  62, 46, 36,  92, 196,  92 },
    /* CASTLE  */ { 38, 42,  76,  64,  70, 118,  82,  86, 122, 118, 120, 150,  58, 56, 68, 132, 136, 162 },
    /* CAVES   */ { 22, 26,  44,  38,  46,  72,  54,  62,  90,  78,  96, 138,  42, 36, 48,  96, 180, 210 },
    /* FACTORY */ { 58, 44,  48,  92,  66,  60, 108,  86,  72, 146, 102,  62,  48, 44, 42, 218, 152,  54 },
    /* RUINS   */ { 46, 74,  82,  74, 116, 118,  92, 136, 124, 128, 174, 148,  64, 58, 46, 172, 188, 122 }
};

static void draw_runner(SDL_Renderer *r, const KrRunner *ru, int idx, const KrSaveData *save) {
    int rx = (int)ru->x;
    const KrSkinDef *sk = (idx == 0 && save) ? kr_skin_get(save->equipped_skin) : kr_skin_get(idx == 0 ? 0 : 1);
    uint8_t cr = sk->body_r, cg = sk->body_g, cb = sk->body_b;
    uint8_t br = sk->band_r, bg = sk->band_g, bb = sk->band_b;
    const char *lbl = (idx == 0) ? "P1" : "P2";

    if (!ru->alive) {
        draw_rect(r, rx, (int)ru->y - 16, 38, 16, 120, 120, 130, 255);
        return;
    }

    if (ru->sliding) {
        int ry = (int)ru->y - 34;
        draw_rect(r, rx - 4, ry + 8, 44, 18, cr, cg, cb, 255);
        draw_rect(r, rx + 26, ry, 18, 18, 255, 224, 189, 255);
        draw_rect(r, rx + 24, ry + 2, 22, 4, br, bg, bb, 255);
        draw_text(r, rx + 6, ry - 20, 2, lbl, cr, cg, cb);
        return;
    }

    int swing = ru->on_ground ? (int)(sinf(ru->anim_phase) * 9.0f) : 6;
    int ry = (int)ru->y - 72;
    int shoe_id = (idx == 0 && save) ? save->part_shoes : 0;
    uint8_t shr = (shoe_id == 1) ? 235 : (shoe_id == 2 ? 255 : (shoe_id == 3 ? 64 : 42));
    uint8_t shg = (shoe_id == 1) ?  64 : (shoe_id == 2 ? 210 : (shoe_id == 3 ? 220 : 48));
    uint8_t shb = (shoe_id == 1) ?  72 : (shoe_id == 2 ?  48 : (shoe_id == 3 ? 255 : 66));
    /* Legs + customizable shoes */
    draw_rect(r, rx + 6 + swing, ry + 48, 9, 19, 42, 48, 66, 255);
    draw_rect(r, rx + 20 - swing, ry + 48, 9, 19, 42, 48, 66, 255);
    draw_rect(r, rx + 6 + swing, ry + 67, 11, 5, shr, shg, shb, 255);
    draw_rect(r, rx + 20 - swing, ry + 67, 11, 5, shr, shg, shb, 255);
    /* Torso */
    draw_rect(r, rx + 4, ry + 22, 28, 28, cr, cg, cb, 255);
    /* Head + headband */
    draw_rect(r, rx + 6, ry, 24, 22, 255, 224, 189, 255);
    draw_rect(r, rx + 4, ry + 4, 28, 5, br, bg, bb, 255);
    draw_rect(r, rx - 6, ry + 6, 10, 4, br, bg, bb, 255);
    /* Customizable hat (0=NONE, 1=CAP, 2=CROWN, 3=NINJA, 4=HALO) */
    if (idx == 0 && save) {
        if (save->part_hat == 1) {
            draw_rect(r, rx + 4, ry - 6, 26, 7, br, bg, bb, 255);
            draw_rect(r, rx + 22, ry - 2, 14, 3, br, bg, bb, 255);
        } else if (save->part_hat == 2) {
            draw_rect(r, rx + 6, ry - 8, 24, 8, 255, 215, 56, 255);
            draw_rect(r, rx + 6, ry - 13, 5, 5, 255, 240, 120, 255);
            draw_rect(r, rx + 15, ry - 14, 6, 6, 255, 240, 120, 255);
            draw_rect(r, rx + 25, ry - 13, 5, 5, 255, 240, 120, 255);
        } else if (save->part_hat == 3) {
            draw_rect(r, rx + 3, ry - 5, 30, 8, 28, 32, 48, 255);
        } else if (save->part_hat == 4) {
            draw_rect(r, rx + 6, ry - 12, 24, 4, 255, 248, 170, 255);
        }
    }
    /* Eye */
    draw_rect(r, rx + 22, ry + 11, 4, 4, 20, 20, 28, 255);
    draw_text(r, rx + 6, ry - 26, 2, lbl, cr, cg, cb);
}

static void render_game(SDL_Renderer *r, const KrSim *sim, const KrInputSystem *input, const KrSaveData *save) {
    const KrBiomePalette *bp = &BIOMES[sim->biome % KR_BIOME_COUNT];
    const KrImage *bg_img = (sim->biome == KR_BIOME_CASTLE || sim->biome == KR_BIOME_CAVES) ? &g_assets.bg_graveyard :
                            ((sim->biome == KR_BIOME_FACTORY || sim->biome == KR_BIOME_RUINS) ? &g_assets.bg_snow :
                             &g_assets.bg_forest);
    int bg_offset = (int)sim->current_x;
    if (bg_img->loaded) {
        /* Real hand-drawn Kawairun SWF biome artwork scrolling with parallax! */
        if (g_assets.menu_sky.loaded) {
            kr_image_blit_scaled(&g_assets.menu_sky, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                                 0, 0, KR_SCREEN_W, 240);
        } else {
            draw_rect(r, 0, 0, KR_SCREEN_W, 240, bp->sky_r, bp->sky_g, bp->sky_b, 255);
        }
        kr_image_blit_scroll_x(bg_img, g_fb, KR_SCREEN_W, KR_SCREEN_H, bg_offset, 140, 420);
    } else {
        draw_rect(r, 0, 0, KR_SCREEN_W, 560, bp->sky_r, bp->sky_g, bp->sky_b, 255);
        draw_rect(r, 0, 260, KR_SCREEN_W, 300, bp->mid_r, bp->mid_g, bp->mid_b, 255);
    }

    /* Ground */
    draw_rect(r, 0, 560, KR_SCREEN_W, 160, bp->gnd_r, bp->gnd_g, bp->gnd_b, 255);
    draw_rect(r, 0, 560, KR_SCREEN_W, 8, bp->trim_r, bp->trim_g, bp->trim_b, 255);

    /* Platforms */
    for (int p = 0; p < KR_MAX_PLATFORMS; p++) {
        const KrPlatform *pl = &sim->platforms[p];
        if (pl->x + pl->w < -20.0f || pl->x > (float)KR_SCREEN_W + 20.0f) continue;
        draw_rect(r, (int)pl->x, (int)pl->y, (int)pl->w, 16, 98, 72, 52, 255);
        draw_rect(r, (int)pl->x, (int)pl->y, (int)pl->w, 5, bp->trim_r, bp->trim_g, bp->trim_b, 255);
    }

    /* Coins */
    for (int c = 0; c < KR_MAX_COINS; c++) {
        if (!sim->coin_active[c]) continue;
        int cx = (int)sim->coin_x[c];
        int cy = (int)sim->coin_y[c];
        if (cx < -20 || cx > KR_SCREEN_W + 20) continue;
        draw_rect(r, cx - 10, cy - 10, 20, 20, 255, 210, 48, 255);
        draw_rect(r, cx - 6, cy - 6, 12, 12, 255, 246, 160, 255);
    }

    /* Powerups (S = Shield, M = Magnet, D = Dash) */
    for (int p = 0; p < KR_MAX_POWERUPS; p++) {
        const KrPowerupItem *pw = &sim->powerups[p];
        if (!pw->active) continue;
        int px = (int)pw->x, py = (int)pw->y;
        if (px < -30 || px > KR_SCREEN_W + 30) continue;
        uint8_t pr = (pw->type == KR_PWR_SHIELD) ? 80 : (pw->type == KR_PWR_MAGNET ? 255 : 255);
        uint8_t pg = (pw->type == KR_PWR_SHIELD) ? 200 : (pw->type == KR_PWR_MAGNET ? 110 : 230);
        uint8_t pb = (pw->type == KR_PWR_SHIELD) ? 255 : (pw->type == KR_PWR_MAGNET ? 220 : 80);
        draw_rect(r, px - 14, py - 14, 28, 28, pr, pg, pb, 255);
        draw_text(r, px - 5, py - 7, 2,
                  pw->type == KR_PWR_SHIELD ? "S" : (pw->type == KR_PWR_MAGNET ? "M" : "D"),
                  16, 20, 32);
    }

    /* AI Enemies (AIBee & AIGhost) + right-edge warning indicator */
    for (int e = 0; e < KR_MAX_ENEMIES; e++) {
        const KrEnemy *en = &sim->enemies[e];
        if (!en->active) continue;
        int ex = (int)en->x, ey = (int)en->y;
        if (ex > KR_SCREEN_W && ex < KR_SCREEN_W + 360) {
            draw_rect(r, KR_SCREEN_W - 44, ey - 16, 36, 32, 235, 64, 52, 255);
            draw_text(r, KR_SCREEN_W - 31, ey - 8, 2, "!", 255, 245, 160);
            continue;
        }
        if (ex > KR_SCREEN_W - 10 && ex < KR_SCREEN_W + 260) {
            const KrImage *wn = (en->type == KR_ENEMY_BEE) ? &g_assets.ai_bee_warn : &g_assets.ai_ghost_warn;
            if (wn->loaded) {
                kr_image_blit_scaled(wn, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                                     KR_SCREEN_W - 136, ey - 32, 128, 72);
            }
        }
        if (ex < -40 || ex > KR_SCREEN_W + 40) continue;
        if (en->type == KR_ENEMY_BEE) {
            if (g_assets.ai_bee_icon.loaded) {
                kr_image_blit_scaled(&g_assets.ai_bee_icon, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                                     ex - 26, ey - 26, 52, 52);
            } else {
                draw_rect(r, ex - 16, ey - 10, 32, 20, 250, 210, 48, 255);
                draw_rect(r, ex - 8, ey - 10, 6, 20, 28, 28, 32, 255);
                draw_rect(r, ex + 4, ey - 10, 6, 20, 28, 28, 32, 255);
                draw_rect(r, ex - 6, ey - 18, 12, 8, 225, 240, 255, 255);
            }
        } else {
            if (g_assets.ai_ghost_icon.loaded) {
                kr_image_blit_scaled(&g_assets.ai_ghost_icon, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                                     ex - 28, ey - 28, 56, 56);
            } else {
                draw_rect(r, ex - 14, ey - 16, 28, 32, 220, 235, 255, 255);
                draw_rect(r, ex - 8, ey - 8, 5, 5, 30, 36, 62, 255);
                draw_rect(r, ex + 3, ey - 8, 5, 5, 30, 36, 62, 255);
            }
        }
    }

    /* Obstacles */
    for (int o = 0; o < KR_MAX_OBSTACLES; o++) {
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

    /* Particles */
    for (int i = 0; i < KR_MAX_PARTICLES; i++) {
        const KrParticle *p = &sim->particles[i];
        if (p->life <= 0.0f) continue;
        draw_rect(r, (int)p->x, (int)p->y, 6, 6, p->r, p->g, p->b, 255);
    }

    /* Remote opponent avatars in online matches (from SFS2X UserOrder) */
    if (sim->online_synced && sim->remote_count > 1) {
        for (int i = 0; i < sim->remote_count && i < 4; i++) {
            if (sim->remote_names[i][0] == '\0' || strcmp(sim->remote_names[i], "null") == 0) continue;
            if (save && save->username[0] && strcmp(sim->remote_names[i], save->username) == 0) continue;
            int ox = sim->remote_has_pos[i] ? (int)sim->remote_x[i] : (170 - (i % 3) * 48);
            int oy = sim->remote_has_pos[i] ? ((int)sim->remote_y[i] - 72) : (560 - 72);
            if (ox < 20) ox = 20;
            if (ox > KR_SCREEN_W - 60) ox = KR_SCREEN_W - 60;
            if (oy < 80) oy = 80;
            if (oy > 560 - 18) oy = 560 - 18;
            const KrSkinDef *rsk = kr_skin_get((i + 1) % KR_SKIN_COUNT);
            int rst = sim->remote_has_pos[i] ? sim->remote_state[i] : 0;
            if (rst == 3) {
                draw_rect(r, ox, oy + 54, 34, 16, 120, 120, 130, 200);
            } else if (rst == 2) {
                draw_rect(r, ox - 4, oy + 42, 42, 18, rsk->body_r, rsk->body_g, rsk->body_b, 200);
            } else {
                int sw = (int)(sinf(sim->current_x * 0.08f + (float)i * 1.4f) * 8.0f);
                draw_rect(r, ox + 6 + sw, oy + 48, 8, 24, 52, 56, 74, 255);
                draw_rect(r, ox + 20 - sw, oy + 48, 8, 24, 52, 56, 74, 255);
                draw_rect(r, ox + 4, oy + 22, 26, 26, rsk->body_r, rsk->body_g, rsk->body_b, 200);
                draw_rect(r, ox + 6, oy, 22, 20, 255, 224, 189, 220);
                draw_rect(r, ox + 4, oy + 4, 26, 4, rsk->band_r, rsk->band_g, rsk->band_b, 255);
            }
            draw_text(r, ox - 8, oy - 20, 2, sim->remote_names[i], 220, 235, 255);
        }
    }

    /* Shield / Dash aura rings */
    for (int i = 0; i < sim->active_players; i++) {
        const KrRunner *ru = &sim->runners[i];
        if (!ru->alive) continue;
        int rh = ru->sliding ? 34 : 72;
        if (ru->dash_timer > 0.0f) {
            draw_rect(r, (int)ru->x - 8, (int)ru->y - rh - 6, 52, rh + 12, 255, 235, 90, 255);
        } else if (ru->shield_charges > 0) {
            draw_rect(r, (int)ru->x - 6, (int)ru->y - rh - 4, 48, rh + 8, 90, 210, 255, 255);
        }
        draw_runner(r, ru, i, save);
    }

    /* Powerup hazard overlays (PHFog / PHBlind / PHTime) */
    if (sim->fog_timer > 0.0f) {
        draw_rect(r, 0, 180, KR_SCREEN_W, 380, 220, 230, 240, 110);
    }
    if (sim->blind_timer > 0.0f) {
        draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 255, 255, 255, 190);
    }
    if (sim->time_slow_timer > 0.0f) {
        draw_text(r, 540, 72, 2, "TIME SLOW!", 120, 225, 255);
    }

    /* Countdown overlay (3-2-1) */
    if (sim->countdown_timer > 0.0f && !sim->online_synced) {
        char cd[8];
        int sec = (int)ceilf(sim->countdown_timer);
        snprintf(cd, sizeof(cd), "%d", sec > 0 ? sec : 1);
        draw_rect(r, 560, 240, 160, 140, 18, 22, 42, 225);
        draw_text(r, 618, 275, 8, cd, 255, 220, 90);
    }

    /* HUD */
    draw_rect(r, 0, 0, KR_SCREEN_W, 60, 16, 20, 36, 225);
    char hud[160];
    snprintf(hud, sizeof(hud), "%s  SPD:%.1f  %s  P1:%dC  P2:%dC",
             kr_biome_name(sim->biome), sim->current_speed,
             sim->online_synced ? "ONLINE" : "LOCAL",
             sim->runners[0].coins, sim->runners[1].coins);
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

    char pfoot[128];
    snprintf(pfoot, sizeof(pfoot), "X/UP:JUMP  O/DOWN:SLIDE  START:PAUSE  P1:%s P2:%s",
             input->state[0].connected ? "ON" : "OFF",
             input->state[1].connected ? "ON" : "OFF");
    draw_text(r, 24, 682, 2, pfoot, 220, 230, 245);
}

static void render_online_lobby(SDL_Renderer *r, const KrInputSystem *input, const KrSfsClient *net) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);
    draw_rect(r, 90, 128, 1100, 490, 26, 30, 52, 255);
    draw_text(r, 130, 160, 3, "ONLINE MULTIPLAYER (SFS2X TCP)", 255, 220, 110);

    char l1[128], l2[128], l3[128];
    snprintf(l1, sizeof(l1), "SERVER: %s:%d  ZONE: %s", KR_SERVER_HOST, KR_SERVER_PORT, KR_SERVER_ZONE);
    snprintf(l2, sizeof(l2), "STATUS: %s", net->status);
    snprintf(l3, sizeof(l3), "USER: %s   ROOM: %s",
             net->username[0] ? net->username : "-",
             net->room_name[0] ? net->room_name : "-");
    draw_text(r, 130, 232, 2, l1, 180, 215, 255);
    draw_text(r, 130, 286, 2, l2, 120, 255, 170);
    draw_text(r, 130, 340, 2, l3, 255, 235, 180);

    draw_text(r, 130, 384, 2, "X: GUEST LOGIN   R2: LOGIN(OSK)   SELECT: SIGNUP(OSK)", 230, 235, 245);
    draw_text(r, 130, 418, 2, "[]: FIND 1V1     ^: FIND 2V2      L2: SYNC STATS/SAVE", 230, 235, 245);
    draw_text(r, 130, 452, 2, "L1: CREATE PRIV  R1: JOIN(OSK)    R3: GIVE 10 COINS", 230, 235, 245);
    draw_text(r, 130, 486, 2, "START: ADDREADY (START ONLINE RACE)", 120, 255, 170);
    draw_text(r, 130, 520, 2, "CIRCLE (O): DISCONNECT & BACK", 255, 195, 120);
}

static void render_skin_store(SDL_Renderer *r, const KrInputSystem *input, const KrSaveData *save, int sel) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);
    char hdr[96];
    snprintf(hdr, sizeof(hdr), "SKIN STORE   COINS: %d", save->total_coins);
    draw_text(r, 60, 100, 3, hdr, 255, 220, 90);
    for (int i = 0; i < KR_SKIN_COUNT; i++) {
        const KrSkinDef *sk = kr_skin_get(i);
        int y = 166 + i * 74;
        int is_sel = (i == sel);
        int owned = (save->unlocked_mask & (1u << (uint32_t)i)) != 0;
        int eq = (save->equipped_skin == i);
        draw_rect(r, 80, y - 6, 1120, 58, is_sel ? 62 : 28, is_sel ? 78 : 32, is_sel ? 128 : 54, 255);
        draw_rect(r, 104, y + 6, 36, 36, sk->body_r, sk->body_g, sk->body_b, 255);
        draw_rect(r, 104, y + 6, 36, 8, sk->band_r, sk->band_g, sk->band_b, 255);
        draw_text(r, 164, y + 14, 3, sk->name, 245, 245, 255);
        char st[48];
        if (eq) snprintf(st, sizeof(st), "EQUIPPED");
        else if (owned) snprintf(st, sizeof(st), "OWNED (X=EQUIP)");
        else snprintf(st, sizeof(st), "%d COINS (X=BUY)", sk->cost);
        draw_text(r, 820, y + 18, 2, st, eq ? 120 : (owned ? 180 : 255), eq ? 255 : (owned ? 235 : 210), 120);
    }
    static const char *hat_names[5] = { "NONE", "CAP", "CROWN", "NINJA", "HALO" };
    static const char *shoe_names[4] = { "DARK", "RED", "GOLD", "CYAN" };
    char parts_line[96];
    snprintf(parts_line, sizeof(parts_line), "HAT(L1/R1): %s   SHOES(L2/R2): %s",
             hat_names[save->part_hat % 5], shoe_names[save->part_shoes % 4]);
    draw_text(r, 60, 624, 2, parts_line, 180, 235, 255);
    draw_text(r, 60, 668, 2, "UP/DOWN: SKIN   X: BUY/EQUIP   L1/R1: HAT   L2/R2: SHOES   O: BACK", 190, 200, 225);
}

static void render_profile(SDL_Renderer *r, const KrInputSystem *input,
                           const KrSaveData *save, const char *save_msg) {
    draw_rect(r, 0, 0, KR_SCREEN_W, KR_SCREEN_H, 16, 18, 32, 255);
    render_header(r, input);
    draw_rect(r, 90, 120, 1100, 510, 26, 30, 52, 255);
    draw_text(r, 130, 148, 3, "PROFILE & PS3 HDD PROGRESS", 255, 220, 110);
    char buf[128];
    snprintf(buf, sizeof(buf), "PLAYER        : %s", save->username[0] ? save->username : "GUEST_PS3");
    draw_text(r, 130, 210, 2, buf, 225, 235, 250);
    snprintf(buf, sizeof(buf), "EQUIPPED SKIN : %s", kr_skin_get(save->equipped_skin)->name);
    draw_text(r, 130, 248, 2, buf, 180, 235, 255);
    snprintf(buf, sizeof(buf), "TOTAL COINS   : %d", save->total_coins);
    draw_text(r, 130, 286, 2, buf, 255, 220, 90);
    snprintf(buf, sizeof(buf), "BEST DISTANCE : %d M   HIGHEST BIOME: %s",
             save->best_distance, kr_biome_name((KrBiome)save->highest_biome));
    draw_text(r, 130, 324, 2, buf, 120, 255, 170);
    snprintf(buf, sizeof(buf), "MATCHES       : %d  (W:%d  L:%d)  JUMPS: %d",
             save->matches_played, save->wins, save->losses, save->total_jumps);
    draw_text(r, 130, 362, 2, buf, 225, 235, 250);
    snprintf(buf, sizeof(buf), "AUDIO SFX     : %s  (SQUARE=TOGGLE)",
             save->audio_muted ? "MUTED" : "ON");
    draw_text(r, 130, 400, 2, buf, 225, 235, 250);
    if (save_msg && save_msg[0]) {
        draw_text(r, 130, 456, 2, save_msg, 120, 255, 170);
    }
    draw_text(r, 130, 514, 2, "PATH: /DEV_HDD0/GAME/KR2P00001/USRDIR/SAVE.CFG (.BAK)", 170, 190, 220);
    draw_text(r, 130, 574, 2, "CROSS(X): SAVE NOW   SQUARE([]): MUTE   CIRCLE(O): BACK", 255, 195, 120);
}

static void render_osk_overlay(SDL_Renderer *r, const KrOsk *osk) {
    draw_rect(r, 140, 110, 1000, 500, 16, 20, 38, 245);
    draw_rect(r, 140, 110, 1000, 4, 255, 185, 64, 255);
    draw_text(r, 180, 138, 3, osk->title, 255, 220, 110);
    draw_rect(r, 180, 196, 920, 54, 34, 42, 72, 255);
    draw_text(r, 200, 212, 3, osk->text[0] ? osk->text : "_", 255, 255, 255);

    for (int row = 0; row < KR_OSK_ROWS; row++) {
        for (int col = 0; col < KR_OSK_COLS; col++) {
            int kx = 180 + col * 92;
            int ky = 282 + row * 68;
            int sel = (row == osk->row && col == osk->col);
            draw_rect(r, kx, ky, 80, 54, sel ? 96 : 36, sel ? 132 : 44, sel ? 205 : 74, 255);
            char ks[2] = { kr_osk_key_at(osk, row, col), '\0' };
            draw_text(r, kx + 30, ky + 14, 3, ks, sel ? 255 : 225, sel ? 245 : 230, sel ? 160 : 245);
        }
    }
    draw_text(r, 180, 566, 2, "X:TYPE  []:BKSP  ^:CAPS  START:OK  O:CANCEL", 190, 205, 230);
}

static void render_info_screen(SDL_Renderer *r, const KrInputSystem *input,
                               const char *title, const char *l1,
                               const char *l2, const char *l3) {
    if (g_assets.credits_board.loaded) {
        /* Real original Kawairun wooden Story & Credits board (bmp_686_j3.jpg) */
        kr_image_blit_scaled(&g_assets.credits_board, g_fb, KR_SCREEN_W, KR_SCREEN_H,
                             0, 0, KR_SCREEN_W, KR_SCREEN_H);
        draw_rect(r, 0, 668, KR_SCREEN_W, 52, 18, 16, 14, 255);
        draw_text(r, 36, 684, 2, "PRESS CIRCLE (O) TO GO BACK   -   KAWAIRUN 2 PS3 V2.0.0", 255, 224, 130);
        (void)input; (void)title; (void)l1; (void)l2; (void)l3;
        return;
    }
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

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
        log_msg("[KR2] SDL_Init failed");
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Window *win = SDL_CreateWindow("Kawairun 2 PS3",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       KR_SCREEN_W, KR_SCREEN_H, SDL_WINDOW_FULLSCREEN);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!win || !ren) {
        log_msg("[KR2] Window/Renderer creation failed");
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(ren, KR_SCREEN_W, KR_SCREEN_H);
    {
        int ww = 0, wh = 0, ow = 0, oh = 0;
        SDL_GetWindowSize(win, &ww, &wh);
        SDL_GetRendererOutputSize(ren, &ow, &oh);
        char dmsg[96];
        snprintf(dmsg, sizeof(dmsg), "[KR2] Display win=%dx%d out=%dx%d logical=%dx%d",
                 ww, wh, ow, oh, KR_SCREEN_W, KR_SCREEN_H);
        log_msg(dmsg);
    }
    SDL_Texture *fb_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                            SDL_TEXTUREACCESS_STREAMING,
                                            KR_SCREEN_W, KR_SCREEN_H);
    if (!fb_tex) {
        log_msg("[KR2] Framebuffer texture failed");
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    log_msg("[KR2] 720p SDL2 renderer & fb_tex ready");

    KrInputSystem input;
    KrMenu menu;
    KrSim sim;
    KrSfsClient sfs;
    KrAudioEngine audio;
    KrSaveData save;
    KrOsk osk;
    kr_input_init(&input);
    kr_input_load_cfg(&input, KR_CFG_PATH);
    kr_menu_init(&menu);
    kr_sim_init(&sim, 2);
    kr_sfs_client_init(&sfs);
    kr_audio_init(&audio);
    if (kr_audio_load_bgm_wav(&audio, KR_BGM_DIR "/bg.wav") == 0 ||
        kr_audio_load_bgm_wav(&audio, KR_BGM_DIR "/kr1-forest-hd.wav") == 0) {
        log_msg("[KR2] Official WAV BGM loaded from PS3 HDD");
    }
    {
        int gfx_n = kr_assets_load_all(&g_assets, KR_GFX_DIR);
        char gmsg[64];
        snprintf(gmsg, sizeof(gmsg), "[KR2] Loaded %d/9 real SWF artwork files", gfx_n);
        log_msg(gmsg);
    }
    {
        static const struct { KrSfxId id; const char *fn; } sfx_map[] = {
            { KR_SFX_JUMP,      "jump.wav" },
            { KR_SFX_SLIDE,     "slide.wav" },
            { KR_SFX_COIN,      "coin.wav" },
            { KR_SFX_POWERUP,   "powerup.wav" },
            { KR_SFX_HIT,       "hit.wav" },
            { KR_SFX_DASH,      "dash.wav" },
            { KR_SFX_COUNTDOWN, "countdown.wav" },
            { KR_SFX_GO,        "go.wav" },
            { KR_SFX_MENU_MOVE, "menu_move.wav" },
            { KR_SFX_MENU_OK,   "menu_ok.wav" },
            { KR_SFX_WIN,       "win.wav" },
            { KR_SFX_LOSE,      "lose.wav" }
        };
        int sfx_n = 0;
        char sp[160];
        for (size_t i = 0; i < sizeof(sfx_map) / sizeof(sfx_map[0]); i++) {
            snprintf(sp, sizeof(sp), "%s/%s", KR_SFX_DIR, sfx_map[i].fn);
            if (kr_audio_load_sfx_wav(&audio, sfx_map[i].id, sp) == 0) sfx_n++;
        }
        char smsg[64];
        snprintf(smsg, sizeof(smsg), "[KR2] Loaded %d/12 real SWF SFX WAVs", sfx_n);
        log_msg(smsg);
    }
    kr_audio_start_sdl(&audio);
    kr_save_init(&save);
    int load_rc = kr_save_load_safe(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
    kr_audio_set_muted(&audio, save.audio_muted);
    kr_osk_init(&osk);
    log_msg(load_rc == 1 ? "[KR2] Save recovered from .bak" :
            (load_rc == 0 ? "[KR2] Save loaded from PS3 HDD" : "[KR2] New save initialized"));

    KrScreen prev_screen = menu.screen;
    int last_bgm_group = 0; /* 0=forest, 1=graveyard, 2=snow */
    u32 last_ticks = SDL_GetTicks();
    u32 last_keepalive = last_ticks;
    u32 last_pos_send = last_ticks;
    int cur_x = KR_SCREEN_W / 2, cur_y = KR_SCREEN_H / 2;
    int skin_sel = 0;
    int match_recorded = 0;
    int death_sent = 0;
    int first_frame_logged = 0;
    char auth_user[32] = "";
    char save_msg[64] = "";
    if (load_rc == 1) snprintf(save_msg, sizeof(save_msg), "RECOVERED FROM BACKUP (.BAK)");

    while (g_running) {
        sysUtilCheckCallback();

        u32 now = SDL_GetTicks();
        float dt_ms = (float)(now - last_ticks);
        last_ticks = now;

        /* Periodic SFS2X keepalive (every 25s) */
        if (sfs.state >= KR_NET_LOBBY && sfs.state <= KR_NET_IN_ROOM &&
            (now - last_keepalive) > 25000) {
            kr_sfs_client_send_keepalive(&sfs);
            last_keepalive = now;
        }

        /* Poll live SFS2X TCP events whenever connected */
        KrSfsEvent sevt;
        while (kr_sfs_client_poll(&sfs, &sevt)) {
            if (sevt.type == KR_SFS_EVT_LOGIN_OK && sevt.str[0]) {
                snprintf(save.username, sizeof(save.username), "%.31s", sevt.str);
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
            } else if (sevt.type == KR_SFS_EVT_ADD_READY) {
                kr_sim_init(&sim, 1);
                if (sfs.has_randoms) {
                    kr_sim_seed_randoms(&sim, sfs.last_randoms, KR_RANDOMS_COUNT);
                }
                sim.online_synced = 1;
                sim.countdown_timer = 0.0f;
                match_recorded = 0;
                death_sent = 0;
                menu.screen = KR_SCREEN_LOCAL_2P;
                kr_audio_play(&audio, KR_SFX_GO);
                log_msg("[KR2] Online match started via AddReady");
            } else if (sevt.type == KR_SFS_EVT_BG_SYNC && sim.online_synced) {
                kr_sim_apply_server_sync(&sim, sevt.bg_x, sevt.bg_speed);
            } else if (sevt.type == KR_SFS_EVT_REMOTE_POS && sim.online_synced) {
                int slot = (sevt.id >= 0) ? (sevt.id % 4) : 1;
                sim.remote_x[slot] = sevt.remote_x;
                sim.remote_y[slot] = sevt.remote_y;
                sim.remote_state[slot] = sevt.remote_state;
                sim.remote_has_pos[slot] = 1;
            } else if (sevt.type == KR_SFS_EVT_COIN_SEND && sevt.coins_delta > 0) {
                save.total_coins += sevt.coins_delta;
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_audio_play(&audio, KR_SFX_COIN);
            } else if (sevt.type == KR_SFS_EVT_SAVE_RECIEVE && sevt.save_len > 0) {
                FILE *cf = fopen(KR_SAVE_DIR "/cloud_save.bin", "wb");
                if (cf) {
                    fwrite(sevt.save_bytes, 1, sevt.save_len, cf);
                    fclose(cf);
                }
                if (kr_save_import_cloud_bytes(&save, sevt.save_bytes, (int)sevt.save_len)) {
                    kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                }
                log_msg("[KR2] Cloud SaveRecieve persisted & merged");
            } else if (sevt.type == KR_SFS_EVT_USER_ORDER) {
                sim.remote_count = sevt.user_order_count;
                for (int i = 0; i < sevt.user_order_count && i < 4; i++) {
                    snprintf(sim.remote_names[i], sizeof(sim.remote_names[i]), "%s", sevt.user_order[i]);
                }
            } else if (sevt.type == KR_SFS_EVT_RESULTS && sim.online_synced) {
                snprintf(sim.online_result, sizeof(sim.online_result), "%s", sevt.str);
                sim.game_ended = 1;
                int won = (strcmp(sevt.str, "win") == 0) ? 1 : 0;
                if (!match_recorded) {
                    kr_save_record_match(&save, sim.runners[0].coins,
                                         (int)(sim.current_x / 10.0f),
                                         (int)sim.biome, sim.runners[0].jumps, won);
                    kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                    match_recorded = 1;
                }
                kr_audio_play(&audio, won ? KR_SFX_WIN : KR_SFX_LOSE);
            }
        }

        padInfo pinfo;
        memset(&pinfo, 0, sizeof(pinfo));
        ioPadGetInfo(&pinfo);

        KrRawPad r0, r1;
        poll_ps3_pad(0, &pinfo, &r0);
        poll_ps3_pad(1, &pinfo, &r1);
        kr_input_update(&input, 0, &r0);
        kr_input_update(&input, 1, &r1);

        /* Right-stick cursor update (ControllerConfig.cs) */
        if (input.state[0].pressed_btn & (1u << KR_BTN_L3)) {
            cur_x = KR_SCREEN_W / 2;
            cur_y = KR_SCREEN_H / 2;
        } else {
            cur_x += (int)(input.state[0].cursor_x * 9.0f);
            cur_y += (int)(input.state[0].cursor_y * 9.0f);
            if (cur_x < 0) cur_x = 0;
            if (cur_x > KR_SCREEN_W - 8) cur_x = KR_SCREEN_W - 8;
            if (cur_y < 0) cur_y = 0;
            if (cur_y > KR_SCREEN_H - 8) cur_y = KR_SCREEN_H - 8;
        }

        if (osk.open) {
            int ores = kr_osk_update(&osk, input.state[0].pressed_btn);
            if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_ROOM_CODE && osk.text[0]) {
                kr_sfs_client_join_room(&sfs, osk.text);
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_USERNAME && osk.text[0]) {
                snprintf(auth_user, sizeof(auth_user), "%.31s", osk.text);
                kr_osk_open(&osk, KR_OSK_PURPOSE_PASSWORD, "ACCOUNT PASSWORD", "");
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_PASSWORD) {
                kr_sfs_client_connect_auth(&sfs, KR_SERVER_HOST, KR_SERVER_PORT, auth_user, osk.text);
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_SIGNUP_USER && osk.text[0]) {
                snprintf(auth_user, sizeof(auth_user), "%.31s", osk.text);
                kr_osk_open(&osk, KR_OSK_PURPOSE_SIGNUP_PASS, "NEW ACCOUNT PASSWORD", "");
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_SIGNUP_PASS && osk.text[0]) {
                kr_sfs_client_create_account(&sfs, auth_user, osk.text);
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (ores == 1 && osk.purpose == KR_OSK_PURPOSE_GIFT_USER && osk.text[0]) {
                kr_save_add_friend(&save, osk.text);
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_sfs_client_give_coins(&sfs, osk.text, 10);
                kr_audio_play(&audio, KR_SFX_COIN);
            } else if (ores != 0) {
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            }
        } else if (menu.screen == KR_SCREEN_LOCAL_2P) {
            if (prev_screen != KR_SCREEN_LOCAL_2P && !sim.online_synced) {
                kr_sim_init(&sim, (menu.main_sel == KR_MAIN_PLAY_SOLO) ? 1 : 2);
                match_recorded = 0;
                death_sent = 0;
            }
            uint32_t p1_btn = input.state[0].pressed_btn;
            if (p1_btn & (1u << KR_BTN_START)) {
                sim.is_paused = !sim.is_paused;
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            }
            if ((sim.is_paused || sim.game_ended) && (p1_btn & (1u << KR_BTN_CIRCLE))) {
                sim.online_synced = 0;
                menu.screen = KR_SCREEN_MAIN_MENU;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (sim.game_ended && (p1_btn & (1u << KR_BTN_CROSS))) {
                if (sim.online_synced) {
                    kr_sfs_client_send_cmd(&sfs, "RestartGame");
                }
                kr_sim_reset_match(&sim);
                match_recorded = 0;
                death_sent = 0;
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else {
                uint32_t ev = kr_sim_update(&sim, dt_ms,
                                            input.state[0].pressed_act, input.state[0].held_act,
                                            input.state[1].pressed_act, input.state[1].held_act);
                if (sim.online_synced && (now - last_pos_send) >= 100) {
                    int pst = !sim.runners[0].alive ? 3 : (sim.runners[0].sliding ? 2 : (!sim.runners[0].on_ground ? 1 : 0));
                    kr_sfs_client_send_pos(&sfs, sim.runners[0].x, sim.runners[0].y, pst);
                    last_pos_send = now;
                }
                if (ev & KR_EVT_JUMP)      kr_audio_play(&audio, KR_SFX_JUMP);
                if (ev & KR_EVT_SLIDE)     kr_audio_play(&audio, KR_SFX_SLIDE);
                if (ev & KR_EVT_COIN)      kr_audio_play(&audio, KR_SFX_COIN);
                if (ev & KR_EVT_POWERUP)   kr_audio_play(&audio, KR_SFX_POWERUP);
                if (ev & KR_EVT_DASH)      kr_audio_play(&audio, KR_SFX_DASH);
                if (ev & KR_EVT_HIT)       kr_audio_play(&audio, KR_SFX_HIT);
                if (ev & KR_EVT_COUNTDOWN) kr_audio_play(&audio, KR_SFX_COUNTDOWN);
                if (ev & KR_EVT_GO)        kr_audio_play(&audio, KR_SFX_GO);
                if (ev & KR_EVT_END) {
                    if (sim.online_synced && !death_sent) {
                        kr_sfs_client_send_death(&sfs);
                        death_sent = 1;
                    }
                    if (!match_recorded) {
                        int won = (sim.active_players == 2) ? (sim.winner == 0 ? 1 : 0) : -1;
                        kr_save_record_match(&save, sim.runners[0].coins + sim.runners[1].coins,
                                             (int)(sim.current_x / 10.0f), (int)sim.biome,
                                             sim.runners[0].jumps + sim.runners[1].jumps, won);
                        kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                        match_recorded = 1;
                    }
                    kr_audio_play(&audio, sim.winner >= 0 ? KR_SFX_WIN : KR_SFX_LOSE);
                }
            }
            render_game(ren, &sim, &input, &save);
            {
                int bg_grp = (sim.biome == KR_BIOME_CASTLE || sim.biome == KR_BIOME_CAVES) ? 1 :
                             (sim.biome == KR_BIOME_FACTORY ? 2 : 0);
                if (bg_grp != last_bgm_group) {
                    const char *track = (bg_grp == 1) ? (KR_BGM_DIR "/graveyard.wav") :
                                        (bg_grp == 2 ? (KR_BGM_DIR "/snow.wav") : (KR_BGM_DIR "/bg.wav"));
                    kr_audio_load_bgm_wav(&audio, track);
                    last_bgm_group = bg_grp;
                }
            }
        } else if (menu.screen == KR_SCREEN_ONLINE_LOBBY) {
            uint32_t p1_btn = input.state[0].pressed_btn;
            if (p1_btn & (1u << KR_BTN_CIRCLE)) {
                kr_sfs_client_disconnect(&sfs);
                menu.screen = KR_SCREEN_MAIN_MENU;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_CROSS)) {
                if (sfs.state == KR_NET_DISCONNECTED || sfs.state == KR_NET_ERROR) {
                    kr_sfs_client_connect_auth(&sfs, KR_SERVER_HOST, KR_SERVER_PORT, "", "");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_R2)) {
                kr_osk_open(&osk, KR_OSK_PURPOSE_USERNAME, "ACCOUNT USERNAME", save.username);
                kr_audio_play(&audio, KR_SFX_MENU_OK);
            } else if (p1_btn & (1u << KR_BTN_SELECT)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_osk_open(&osk, KR_OSK_PURPOSE_SIGNUP_USER, "SIGNUP USERNAME", "");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_R3)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_osk_open(&osk, KR_OSK_PURPOSE_GIFT_USER, "GIVE 10 COINS TO USER", "");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_SQUARE)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_send_cmd(&sfs, "FindPartner");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                } else if (sfs.state == KR_NET_MATCHMAKING) {
                    kr_sfs_client_send_cmd(&sfs, "StopFindPartner");
                    kr_audio_play(&audio, KR_SFX_MENU_MOVE);
                }
            } else if (p1_btn & (1u << KR_BTN_TRIANGLE)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_send_cmd(&sfs, "FindPartnerTagTeam");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                } else if (sfs.state == KR_NET_MATCHMAKING) {
                    kr_sfs_client_send_cmd(&sfs, "StopFindPartner");
                    kr_audio_play(&audio, KR_SFX_MENU_MOVE);
                }
            } else if (p1_btn & (1u << KR_BTN_L1)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_send_cmd(&sfs, "CreatePrivateRoom");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_R1)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_osk_open(&osk, KR_OSK_PURPOSE_ROOM_CODE, "JOIN PRIVATE ROOM", "");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_L2)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_send_save_sync(&sfs);
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_START)) {
                if (sfs.state == KR_NET_IN_ROOM) {
                    kr_sfs_client_send_cmd(&sfs, "AddReady");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            }
            render_online_lobby(ren, &input, &sfs);
            draw_rect(ren, cur_x, cur_y, 8, 8, 255, 220, 90, 255);
        } else if (menu.screen == KR_SCREEN_SKIN_STORE) {
            uint32_t p1_btn = input.state[0].pressed_btn;
            if (p1_btn & (1u << KR_BTN_UP)) {
                skin_sel = (skin_sel + KR_SKIN_COUNT - 1) % KR_SKIN_COUNT;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_DOWN)) {
                skin_sel = (skin_sel + 1) % KR_SKIN_COUNT;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_CROSS)) {
                int res = kr_save_buy_or_equip_skin(&save, skin_sel);
                if (res > 0) {
                    kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                    kr_audio_play(&audio, KR_SFX_POWERUP);
                } else {
                    kr_audio_play(&audio, KR_SFX_HIT);
                }
            } else if (p1_btn & (1u << KR_BTN_SQUARE)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_send_cmd(&sfs, "SkinStoreMine");
                    kr_sfs_client_send_cmd(&sfs, "SkinEarningsClaim");
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_TRIANGLE)) {
                if (sfs.state == KR_NET_LOBBY) {
                    kr_sfs_client_skin_cmd(&sfs, "SkinStoreBuy", skin_sel);
                    kr_audio_play(&audio, KR_SFX_MENU_OK);
                }
            } else if (p1_btn & (1u << KR_BTN_L1)) {
                save.part_hat = (save.part_hat + 4) % 5;
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_R1)) {
                save.part_hat = (save.part_hat + 1) % 5;
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_L2)) {
                save.part_shoes = (save.part_shoes + 3) % 4;
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_R2)) {
                save.part_shoes = (save.part_shoes + 1) % 4;
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            } else if (p1_btn & (1u << KR_BTN_CIRCLE)) {
                menu.screen = KR_SCREEN_MAIN_MENU;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            }
            render_skin_store(ren, &input, &save, skin_sel);
        } else if (menu.screen == KR_SCREEN_PROFILE) {
            uint32_t p1_btn = input.state[0].pressed_btn;
            if (p1_btn & (1u << KR_BTN_CROSS)) {
                if (kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH) == 0) {
                    snprintf(save_msg, sizeof(save_msg), "SAVED OK TO PS3 HDD (+ BACKUP)!");
                    kr_audio_play(&audio, KR_SFX_COIN);
                } else {
                    snprintf(save_msg, sizeof(save_msg), "SAVE FAILED (CHECK PATH)");
                    kr_audio_play(&audio, KR_SFX_HIT);
                }
            } else if (p1_btn & (1u << KR_BTN_SQUARE)) {
                save.audio_muted = save.audio_muted ? 0 : 1;
                kr_audio_set_muted(&audio, save.audio_muted);
                kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
            } else if (p1_btn & (1u << KR_BTN_CIRCLE)) {
                menu.screen = KR_SCREEN_MAIN_MENU;
                kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            }
            render_profile(ren, &input, &save, save_msg);
        } else {
            int old_sel = menu.main_sel;
            KrScreen old_scr = menu.screen;
            kr_menu_update(&menu, &input);
            if (menu.main_sel != old_sel) kr_audio_play(&audio, KR_SFX_MENU_MOVE);
            if (menu.screen != old_scr)   kr_audio_play(&audio, KR_SFX_MENU_OK);
            if (menu.screen == KR_SCREEN_MAIN_MENU) {
                render_main_menu(ren, &menu, &input);
            } else if (menu.screen == KR_SCREEN_CONTROLS) {
                render_controls(ren, &menu, &input);
            } else {
                render_info_screen(ren, &input,
                    "KAWAIRUN 2 PS3 PORT - V1.4.0",
                    "FULLSCREEN 720P + 48KHZ THREAD-SAFE AUDIO ENGINE",
                    "ATOMIC PS3 HDD SAVE (.BAK + CHECKSUM) + SKIN STORE",
                    "ONLINE SFS2X + 5 BIOMES + LOCAL 2P GAMEPADS");
            }
            draw_rect(ren, cur_x, cur_y, 8, 8, 255, 220, 90, 255);
        }

        if (osk.open) {
            render_osk_overlay(ren, &osk);
        }
        prev_screen = menu.screen;

        if (!first_frame_logged) {
            log_msg("[KR2] Frame 1 uploading");
        }
        SDL_UpdateTexture(fb_tex, NULL, g_fb, KR_SCREEN_W * (int)sizeof(uint32_t));
        SDL_RenderCopy(ren, fb_tex, NULL, NULL);
        SDL_RenderPresent(ren);
        if (!first_frame_logged) {
            log_msg("[KR2] Frame 1 presented OK");
            first_frame_logged = 1;
        }
        SDL_Delay(16);
    }

    kr_save_write_atomic(&save, KR_SAVE_PATH, KR_SAVE_BAK_PATH);
    kr_audio_stop_sdl(&audio);
    kr_assets_free_all(&g_assets);
    kr_sfs_client_disconnect(&sfs);

    log_msg("[KR2] Clean exit");
    SDL_DestroyTexture(fb_tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    ioPadEnd();
    netDeinitialize();
    return 0;
}
