#ifndef KR_MENU_H
#define KR_MENU_H

#include <stdint.h>
#include "kr_input.h"

typedef enum {
    KR_SCREEN_MAIN_MENU = 0,
    KR_SCREEN_LOCAL_2P,
    KR_SCREEN_ONLINE_LOBBY,
    KR_SCREEN_SKIN_STORE,
    KR_SCREEN_PROFILE,
    KR_SCREEN_CONTROLS,
    KR_SCREEN_ABOUT
} KrScreen;

typedef enum {
    KR_MAIN_PLAY_LOCAL_2P = 0,
    KR_MAIN_PLAY_SOLO,
    KR_MAIN_ONLINE_SFS2X,
    KR_MAIN_SKIN_STORE,
    KR_MAIN_PROFILE,
    KR_MAIN_CONTROLS,
    KR_MAIN_ABOUT,
    KR_MAIN_ITEM_COUNT
} KrMainMenuItem;

typedef struct {
    KrScreen screen;
    int main_sel;

    /* Controls / Remapper state */
    int remap_player;       /* 0 = P1, 1 = P2 */
    int remap_row;          /* 0..KR_BTN_COUNT-1 + special rows */
    int remap_slot;         /* 0 or 1 */
    int remap_editing;      /* 1 = cycling token with L/R */
    int status_timer;
    char status_msg[96];

    /* Online Lobby placeholder state (Milestone 3 connects TCP 9933) */
    int online_state;       /* 0 = idle, 1 = connecting, 2 = info */
    char online_status[96];
} KrMenu;

void kr_menu_init(KrMenu *m);
void kr_menu_update(KrMenu *m, KrInputSystem *input);
const char *kr_main_menu_label(int idx);

#endif /* KR_MENU_H */
