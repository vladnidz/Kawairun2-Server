#ifndef KR_ASSETS_H
#define KR_ASSETS_H

#include <stdint.h>

#define KR_GFX_DIR "/dev_hdd0/game/KR2P00001/USRDIR/gfx"

typedef struct {
    int loaded;
    int w;
    int h;
    uint32_t *argb; /* 0xAARRGGBB pixels */
} KrImage;

typedef struct {
    KrImage menu_sky;      /* Real rainbow sky + smiling cloud (bmp_155.jpg) */
    KrImage bg_forest;     /* Real hand-drawn forest (bmp_258.jpg) */
    KrImage bg_graveyard;  /* Real hand-drawn graveyard (bmp_300.jpg) */
    KrImage bg_snow;       /* Real hand-drawn snow pines (bmp_373.jpg) */
    KrImage credits_board; /* Real wooden Story & Credits board (bmp_686_j3.jpg) */
    KrImage ai_bee_icon;   /* Real AIBeeIcon.bin PNG (ARGB->RGBA) */
    KrImage ai_ghost_icon; /* Real AIGhostIcon.bin PNG (ARGB->RGBA) */
    KrImage ai_bee_warn;   /* Real AIBeeWarning.bin PNG (ARGB->RGBA) */
    KrImage ai_ghost_warn; /* Real AIGhostWarning.bin PNG (ARGB->RGBA) */
} KrAssets;

int  kr_image_load(KrImage *img, const char *path);
void kr_image_free(KrImage *img);

/* Draw scaled to destination rect (handles opaque & alpha pixels) */
void kr_image_blit_scaled(const KrImage *img, uint32_t *fb, int fb_w, int fb_h,
                          int dx, int dy, int dw, int dh);

/* Draw seamlessly tiled horizontally with parallax scroll_x (in pixels) */
void kr_image_blit_scroll_x(const KrImage *img, uint32_t *fb, int fb_w, int fb_h,
                            int scroll_x, int dy, int dh);

int  kr_assets_load_all(KrAssets *a, const char *gfx_dir);
void kr_assets_free_all(KrAssets *a);

#endif /* KR_ASSETS_H */
