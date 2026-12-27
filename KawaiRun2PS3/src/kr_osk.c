#include "kr_osk.h"
#include "kr_config.h"
#include <stdio.h>
#include <string.h>

static const char OSK_LOWER[KR_OSK_ROWS][KR_OSK_COLS + 1] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl_",
    "zxcvbnm-. "
};

static const char OSK_UPPER[KR_OSK_ROWS][KR_OSK_COLS + 1] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL_",
    "ZXCVBNM-. "
};

void kr_osk_init(KrOsk *osk) {
    if (!osk) return;
    memset(osk, 0, sizeof(*osk));
}

void kr_osk_open(KrOsk *osk, KrOskPurpose purpose, const char *title, const char *initial) {
    if (!osk) return;
    memset(osk, 0, sizeof(*osk));
    osk->open = 1;
    osk->purpose = purpose;
    snprintf(osk->title, sizeof(osk->title), "%s", title ? title : "ENTER TEXT");
    if (initial) {
        snprintf(osk->text, sizeof(osk->text), "%s", initial);
        osk->len = (int)strlen(osk->text);
    }
    osk->row = 1;
    osk->col = 0;
}

void kr_osk_close(KrOsk *osk) {
    if (!osk) return;
    osk->open = 0;
}

char kr_osk_key_at(const KrOsk *osk, int row, int col) {
    if (row < 0 || row >= KR_OSK_ROWS || col < 0 || col >= KR_OSK_COLS) return ' ';
    return (osk && osk->caps) ? OSK_UPPER[row][col] : OSK_LOWER[row][col];
}

int kr_osk_update(KrOsk *osk, uint32_t pressed_btn) {
    if (!osk || !osk->open) return 0;

    if (pressed_btn & (1u << KR_BTN_UP)) {
        osk->row = (osk->row + KR_OSK_ROWS - 1) % KR_OSK_ROWS;
    } else if (pressed_btn & (1u << KR_BTN_DOWN)) {
        osk->row = (osk->row + 1) % KR_OSK_ROWS;
    } else if (pressed_btn & (1u << KR_BTN_LEFT)) {
        osk->col = (osk->col + KR_OSK_COLS - 1) % KR_OSK_COLS;
    } else if (pressed_btn & (1u << KR_BTN_RIGHT)) {
        osk->col = (osk->col + 1) % KR_OSK_COLS;
    } else if (pressed_btn & (1u << KR_BTN_CROSS)) {
        if (osk->len < KR_OSK_MAX_LEN) {
            osk->text[osk->len++] = kr_osk_key_at(osk, osk->row, osk->col);
            osk->text[osk->len] = '\0';
        }
    } else if (pressed_btn & (1u << KR_BTN_SQUARE)) {
        if (osk->len > 0) {
            osk->text[--osk->len] = '\0';
        }
    } else if (pressed_btn & (1u << KR_BTN_TRIANGLE)) {
        osk->caps = osk->caps ? 0 : 1;
    } else if (pressed_btn & (1u << KR_BTN_START)) {
        osk->accepted = 1;
        osk->open = 0;
        return 1;
    } else if (pressed_btn & (1u << KR_BTN_CIRCLE)) {
        osk->accepted = 0;
        osk->open = 0;
        return -1;
    }
    return 0;
}
