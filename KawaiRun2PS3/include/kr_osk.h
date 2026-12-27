#ifndef KR_OSK_H
#define KR_OSK_H

#include <stdint.h>

#define KR_OSK_MAX_LEN 48
#define KR_OSK_ROWS    4
#define KR_OSK_COLS    10

typedef enum {
    KR_OSK_PURPOSE_NONE = 0,
    KR_OSK_PURPOSE_USERNAME,
    KR_OSK_PURPOSE_PASSWORD,
    KR_OSK_PURPOSE_ROOM_CODE,
    KR_OSK_PURPOSE_SIGNUP_USER,
    KR_OSK_PURPOSE_SIGNUP_PASS,
    KR_OSK_PURPOSE_GIFT_USER
} KrOskPurpose;

typedef struct {
    int open;
    KrOskPurpose purpose;
    char title[48];
    char text[KR_OSK_MAX_LEN + 1];
    int len;
    int row;
    int col;
    int caps;
    int accepted; /* 1 when submitted via START */
} KrOsk;

void kr_osk_init(KrOsk *osk);
void kr_osk_open(KrOsk *osk, KrOskPurpose purpose, const char *title, const char *initial);
void kr_osk_close(KrOsk *osk);
/* Returns 1 if text was submitted (START), -1 if cancelled (CIRCLE), 0 otherwise */
int  kr_osk_update(KrOsk *osk, uint32_t pressed_btn);
char kr_osk_key_at(const KrOsk *osk, int row, int col);

#endif /* KR_OSK_H */
