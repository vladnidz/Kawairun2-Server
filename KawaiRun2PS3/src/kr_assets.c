#include "kr_assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_PIC
#define STBI_NO_PNM
#define STBI_NO_PSD
#define STBI_NO_TGA
#define STBI_NO_GIF
#include "stb_image.h"

int kr_image_load(KrImage *img, const char *path) {
    if (!img || !path) return -1;
    memset(img, 0, sizeof(*img));

    int w = 0, h = 0, comp = 0;
    unsigned char *rgba = stbi_load(path, &w, &h, &comp, 4);
    if (!rgba || w <= 0 || h <= 0) {
        if (rgba) stbi_image_free(rgba);
        return -1;
    }

    size_t count = (size_t)w * (size_t)h;
    uint32_t *argb = (uint32_t *)malloc(count * sizeof(uint32_t));
    if (!argb) {
        stbi_image_free(rgba);
        return -1;
    }

    for (size_t i = 0; i < count; i++) {
        uint32_t r = rgba[i * 4 + 0];
        uint32_t g = rgba[i * 4 + 1];
        uint32_t b = rgba[i * 4 + 2];
        uint32_t a = rgba[i * 4 + 3];
        argb[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }
    stbi_image_free(rgba);

    img->w = w;
    img->h = h;
    img->argb = argb;
    img->loaded = 1;
    return 0;
}

void kr_image_free(KrImage *img) {
    if (!img) return;
    if (img->argb) free(img->argb);
    memset(img, 0, sizeof(*img));
}

void kr_image_blit_scaled(const KrImage *img, uint32_t *fb, int fb_w, int fb_h,
                          int dx, int dy, int dw, int dh) {
    if (!img || !img->loaded || !img->argb || !fb || dw <= 0 || dh <= 0) return;

    int x0 = dx < 0 ? 0 : dx;
    int y0 = dy < 0 ? 0 : dy;
    int x1 = dx + dw; if (x1 > fb_w) x1 = fb_w;
    int y1 = dy + dh; if (y1 > fb_h) y1 = fb_h;
    if (x0 >= x1 || y0 >= y1) return;

    for (int py = y0; py < y1; py++) {
        int sy = (int)(((int64_t)(py - dy) * img->h) / dh);
        if (sy >= img->h) sy = img->h - 1;
        const uint32_t *srow = img->argb + (size_t)sy * (size_t)img->w;
        uint32_t *drow = fb + (size_t)py * (size_t)fb_w;
        for (int px = x0; px < x1; px++) {
            int sx = (int)(((int64_t)(px - dx) * img->w) / dw);
            if (sx >= img->w) sx = img->w - 1;
            uint32_t sp = srow[sx];
            uint32_t sa = sp >> 24;
            if (sa == 255) {
                drow[px] = sp;
            } else if (sa > 0) {
                uint32_t dp = drow[px];
                uint32_t inv = 255 - sa;
                uint32_t r = (((sp >> 16) & 0xFF) * sa + ((dp >> 16) & 0xFF) * inv) >> 8;
                uint32_t g = (((sp >> 8) & 0xFF) * sa + ((dp >> 8) & 0xFF) * inv) >> 8;
                uint32_t b = ((sp & 0xFF) * sa + (dp & 0xFF) * inv) >> 8;
                drow[px] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
}

void kr_image_blit_scroll_x(const KrImage *img, uint32_t *fb, int fb_w, int fb_h,
                            int scroll_x, int dy, int dh) {
    if (!img || !img->loaded || !img->argb || !fb || dh <= 0) return;

    int y0 = dy < 0 ? 0 : dy;
    int y1 = dy + dh; if (y1 > fb_h) y1 = fb_h;
    if (y0 >= y1) return;

    /* Preserve aspect ratio when tiling horizontally */
    int scaled_w = (int)(((int64_t)img->w * dh) / img->h);
    if (scaled_w <= 0) scaled_w = img->w;
    int off = scroll_x % scaled_w;
    if (off < 0) off += scaled_w;

    for (int py = y0; py < y1; py++) {
        int sy = (int)(((int64_t)(py - dy) * img->h) / dh);
        if (sy >= img->h) sy = img->h - 1;
        const uint32_t *srow = img->argb + (size_t)sy * (size_t)img->w;
        uint32_t *drow = fb + (size_t)py * (size_t)fb_w;
        for (int px = 0; px < fb_w; px++) {
            int tx = (px + off) % scaled_w;
            int sx = (int)(((int64_t)tx * img->w) / scaled_w);
            if (sx >= img->w) sx = img->w - 1;
            drow[px] = srow[sx];
        }
    }
}

int kr_assets_load_all(KrAssets *a, const char *gfx_dir) {
    if (!a || !gfx_dir) return 0;
    memset(a, 0, sizeof(*a));
    char path[256];
    int count = 0;

    snprintf(path, sizeof(path), "%s/menu_sky.jpg", gfx_dir);
    if (kr_image_load(&a->menu_sky, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/bg_forest.jpg", gfx_dir);
    if (kr_image_load(&a->bg_forest, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/bg_graveyard.jpg", gfx_dir);
    if (kr_image_load(&a->bg_graveyard, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/bg_snow.jpg", gfx_dir);
    if (kr_image_load(&a->bg_snow, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/credits_board.jpg", gfx_dir);
    if (kr_image_load(&a->credits_board, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/ai_bee_icon.png", gfx_dir);
    if (kr_image_load(&a->ai_bee_icon, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/ai_ghost_icon.png", gfx_dir);
    if (kr_image_load(&a->ai_ghost_icon, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/ai_bee_warn.png", gfx_dir);
    if (kr_image_load(&a->ai_bee_warn, path) == 0) count++;

    snprintf(path, sizeof(path), "%s/ai_ghost_warn.png", gfx_dir);
    if (kr_image_load(&a->ai_ghost_warn, path) == 0) count++;

    return count;
}

void kr_assets_free_all(KrAssets *a) {
    if (!a) return;
    kr_image_free(&a->menu_sky);
    kr_image_free(&a->bg_forest);
    kr_image_free(&a->bg_graveyard);
    kr_image_free(&a->bg_snow);
    kr_image_free(&a->credits_board);
    kr_image_free(&a->ai_bee_icon);
    kr_image_free(&a->ai_ghost_icon);
    kr_image_free(&a->ai_bee_warn);
    kr_image_free(&a->ai_ghost_warn);
}
