#include "kr_sfs2x.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef KR_ENABLE_NET
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

/* --- Big-endian binary helpers --- */
static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static int32_t rd_i32(const uint8_t *p) {
    return (int32_t)(((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                     ((uint32_t)p[2] << 8)  | (uint32_t)p[3]);
}

static float rd_f32(const uint8_t *p) {
    uint32_t u = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                 ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static double rd_f64(const uint8_t *p) {
    uint64_t u = 0;
    for (int i = 0; i < 8; i++) {
        u = (u << 8) | (uint64_t)p[i];
    }
    double d;
    memcpy(&d, &u, sizeof(d));
    return d;
}

/* --- Writer --- */
void kr_sfs_writer_init(KrSfsWriter *w, uint8_t *buf, size_t cap) {
    w->buf = buf;
    w->cap = cap;
    w->len = 0;
    w->overflow = 0;
}

void kr_sfs_write_u8(KrSfsWriter *w, uint8_t v) {
    if (w->len + 1 > w->cap) { w->overflow = 1; return; }
    w->buf[w->len++] = v;
}

void kr_sfs_write_i16(KrSfsWriter *w, int16_t v) {
    uint16_t u = (uint16_t)v;
    kr_sfs_write_u8(w, (uint8_t)((u >> 8) & 0xFF));
    kr_sfs_write_u8(w, (uint8_t)(u & 0xFF));
}

void kr_sfs_write_i32(KrSfsWriter *w, int32_t v) {
    uint32_t u = (uint32_t)v;
    kr_sfs_write_u8(w, (uint8_t)((u >> 24) & 0xFF));
    kr_sfs_write_u8(w, (uint8_t)((u >> 16) & 0xFF));
    kr_sfs_write_u8(w, (uint8_t)((u >> 8) & 0xFF));
    kr_sfs_write_u8(w, (uint8_t)(u & 0xFF));
}

void kr_sfs_write_str(KrSfsWriter *w, const char *s) {
    size_t n = s ? strlen(s) : 0;
    if (n > 65535) n = 65535;
    kr_sfs_write_i16(w, (int16_t)n);
    if (w->len + n > w->cap) { w->overflow = 1; return; }
    if (n > 0) {
        memcpy(w->buf + w->len, s, n);
        w->len += n;
    }
}

void kr_sfs_write_key_byte(KrSfsWriter *w, const char *k, int8_t v) {
    kr_sfs_write_str(w, k);
    kr_sfs_write_u8(w, SFS_TYPE_BYTE);
    kr_sfs_write_u8(w, (uint8_t)v);
}

void kr_sfs_write_key_short(KrSfsWriter *w, const char *k, int16_t v) {
    kr_sfs_write_str(w, k);
    kr_sfs_write_u8(w, SFS_TYPE_SHORT);
    kr_sfs_write_i16(w, v);
}

void kr_sfs_write_key_int(KrSfsWriter *w, const char *k, int32_t v) {
    kr_sfs_write_str(w, k);
    kr_sfs_write_u8(w, SFS_TYPE_INT);
    kr_sfs_write_i32(w, v);
}

void kr_sfs_write_key_str(KrSfsWriter *w, const char *k, const char *v) {
    kr_sfs_write_str(w, k);
    kr_sfs_write_u8(w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_str(w, v);
}

void kr_sfs_write_key_obj_header(KrSfsWriter *w, const char *k, uint16_t num_fields) {
    kr_sfs_write_str(w, k);
    kr_sfs_write_u8(w, SFS_TYPE_SFS_OBJECT);
    kr_sfs_write_i16(w, (int16_t)num_fields);
}

size_t kr_sfs_build_frame(uint8_t *out, size_t out_cap, const uint8_t *body, size_t body_len) {
    if (!out || !body || body_len > 65534) return 0;
    size_t total = 3 + 1 + body_len; /* 0x80 + len16 + 0x12 + body */
    if (total > out_cap) return 0;
    size_t payload_len = 1 + body_len;
    out[0] = 0x80;
    out[1] = (uint8_t)((payload_len >> 8) & 0xFF);
    out[2] = (uint8_t)(payload_len & 0xFF);
    out[3] = SFS_TYPE_SFS_OBJECT;
    memcpy(out + 4, body, body_len);
    return total;
}

size_t kr_sfs_build_handshake(uint8_t *out, size_t out_cap) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_HANDSHAKE);
    kr_sfs_write_key_obj_header(&w, "p", 2);
    kr_sfs_write_key_str(&w, "api", KR_SFS_API_VERSION);
    kr_sfs_write_key_str(&w, "cl", "PS3");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_login(uint8_t *out, size_t out_cap,
                          const char *user, const char *pass,
                          const char *zone, const char *cver) {
    uint8_t body[512];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_LOGIN);
    kr_sfs_write_key_obj_header(&w, "p", 4);
    kr_sfs_write_key_str(&w, "un", user ? user : "");
    kr_sfs_write_key_str(&w, "pw", pass ? pass : "");
    kr_sfs_write_key_str(&w, "zn", zone ? zone : KR_SERVER_ZONE);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_key_str(&w, "CVer", cver ? cver : KR_CLIENT_VERSION);
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_join_room(uint8_t *out, size_t out_cap, const char *room_name) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_JOIN_ROOM);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_key_str(&w, "n", room_name ? room_name : "Matchmaking");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_ext_req(uint8_t *out, size_t out_cap, const char *cmd, int room_id) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_str(&w, "c", cmd ? cmd : "");
    kr_sfs_write_key_int(&w, "r", room_id);
    kr_sfs_write_key_obj_header(&w, "p", 0);
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_create_account(uint8_t *out, size_t out_cap, const char *user, const char *pass) {
    uint8_t body[384];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_str(&w, "c", "CreateAccount");
    kr_sfs_write_key_int(&w, "r", -1);
    kr_sfs_write_key_obj_header(&w, "p", 2);
    kr_sfs_write_key_str(&w, "user", user ? user : "");
    kr_sfs_write_key_str(&w, "pass", pass ? pass : "");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_skin_req(uint8_t *out, size_t out_cap, const char *cmd, int skin_id) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_str(&w, "c", cmd ? cmd : "SkinStoreMine");
    kr_sfs_write_key_int(&w, "r", -1);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_key_int(&w, "skinId", skin_id);
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_give_coins(uint8_t *out, size_t out_cap, const char *target_user, int amount) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_str(&w, "c", "GiveCoins");
    kr_sfs_write_key_int(&w, "r", -1);
    kr_sfs_write_key_obj_header(&w, "p", 2);
    kr_sfs_write_key_str(&w, "user", target_user ? target_user : "");
    kr_sfs_write_key_int(&w, "amount", amount);
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

size_t kr_sfs_build_email_verify(uint8_t *out, size_t out_cap, const char *cmd, const char *value) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_str(&w, "c", cmd ? cmd : "RequestEmailVerify");
    kr_sfs_write_key_int(&w, "r", -1);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_key_str(&w, "value", value ? value : "");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

/* Exact GameRoomExtension.java UserVariable: deathStatus = "respawnScreenFail" */
size_t kr_sfs_build_death_status(uint8_t *out, size_t out_cap, const char *status) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_SET_USER_VARS);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    /* vl = SFSArray of [name, type(8=UTF_STRING), value] */
    kr_sfs_write_str(&w, "vl");
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 1);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_u8(&w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_str(&w, "deathStatus");
    kr_sfs_write_u8(&w, SFS_TYPE_BYTE);
    kr_sfs_write_u8(&w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_u8(&w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_str(&w, status ? status : "respawnScreenFail");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

/* Exact GameRoomExtension.java UserVariable: messageString = { message: "killPlayer"|"respawn" } */
size_t kr_sfs_build_msg_var(uint8_t *out, size_t out_cap, const char *message) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_SET_USER_VARS);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_str(&w, "vl");
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 1);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_u8(&w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_str(&w, "messageString");
    kr_sfs_write_u8(&w, SFS_TYPE_BYTE);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_OBJECT);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_OBJECT);
    kr_sfs_write_i16(&w, 1);
    kr_sfs_write_key_str(&w, "message", message ? message : "killPlayer");
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

/* Broadcast live player position/state (x, y, s) to opponents */
size_t kr_sfs_build_pos_var(uint8_t *out, size_t out_cap, float x, float y, int state) {
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_SYSTEM);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_SET_USER_VARS);
    kr_sfs_write_key_obj_header(&w, "p", 1);
    kr_sfs_write_str(&w, "vl");
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 1);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_ARRAY);
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_u8(&w, SFS_TYPE_UTF_STRING);
    kr_sfs_write_str(&w, "kr_pos");
    kr_sfs_write_u8(&w, SFS_TYPE_BYTE);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_OBJECT);
    kr_sfs_write_u8(&w, SFS_TYPE_SFS_OBJECT);
    kr_sfs_write_i16(&w, 3);
    uint32_t ux, uy;
    memcpy(&ux, &x, 4);
    memcpy(&uy, &y, 4);
    kr_sfs_write_str(&w, "x");
    kr_sfs_write_u8(&w, SFS_TYPE_FLOAT);
    kr_sfs_write_i32(&w, (int32_t)ux);
    kr_sfs_write_str(&w, "y");
    kr_sfs_write_u8(&w, SFS_TYPE_FLOAT);
    kr_sfs_write_i32(&w, (int32_t)uy);
    kr_sfs_write_key_int(&w, "s", state);
    if (w.overflow) return 0;
    return kr_sfs_build_frame(out, out_cap, body, w.len);
}

/* --- Recursive skipper & targeted extractor for SFSObject --- */
typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
    int err;
} KrSfsReader;

static uint8_t r_u8(KrSfsReader *r) {
    if (r->pos + 1 > r->len) { r->err = 1; return 0; }
    return r->data[r->pos++];
}

static uint16_t r_u16(KrSfsReader *r) {
    if (r->pos + 2 > r->len) { r->err = 1; return 0; }
    uint16_t v = rd_u16(r->data + r->pos);
    r->pos += 2;
    return v;
}

static int32_t r_i32(KrSfsReader *r) {
    if (r->pos + 4 > r->len) { r->err = 1; return 0; }
    int32_t v = rd_i32(r->data + r->pos);
    r->pos += 4;
    return v;
}

static float r_f32(KrSfsReader *r) {
    if (r->pos + 4 > r->len) { r->err = 1; return 0.0f; }
    float v = rd_f32(r->data + r->pos);
    r->pos += 4;
    return v;
}

static double r_f64(KrSfsReader *r) {
    if (r->pos + 8 > r->len) { r->err = 1; return 0.0; }
    double v = rd_f64(r->data + r->pos);
    r->pos += 8;
    return v;
}

static void r_str(KrSfsReader *r, char *dst, size_t dst_cap) {
    uint16_t n = r_u16(r);
    if (r->err || r->pos + n > r->len) { r->err = 1; if (dst && dst_cap) dst[0] = '\0'; return; }
    if (dst && dst_cap > 0) {
        size_t copy = (n < dst_cap - 1) ? n : dst_cap - 1;
        memcpy(dst, r->data + r->pos, copy);
        dst[copy] = '\0';
    }
    r->pos += n;
}

static void r_skip_value(KrSfsReader *r, uint8_t type);

static void r_skip_value(KrSfsReader *r, uint8_t type) {
    if (r->err) return;
    switch (type) {
        case SFS_TYPE_NULL:       break;
        case SFS_TYPE_BOOL:
        case SFS_TYPE_BYTE:       r->pos += 1; break;
        case SFS_TYPE_SHORT:      r->pos += 2; break;
        case SFS_TYPE_INT:
        case SFS_TYPE_FLOAT:      r->pos += 4; break;
        case SFS_TYPE_LONG:
        case SFS_TYPE_DOUBLE:     r->pos += 8; break;
        case SFS_TYPE_UTF_STRING: {
            uint16_t n = r_u16(r);
            r->pos += n;
            break;
        }
        case SFS_TYPE_BOOL_ARRAY:
        case SFS_TYPE_SHORT_ARRAY: {
            uint16_t n = r_u16(r);
            r->pos += (size_t)n * (type == SFS_TYPE_BOOL_ARRAY ? 1 : 2);
            break;
        }
        case SFS_TYPE_BYTE_ARRAY: {
            int32_t n = r_i32(r);
            if (n < 0) { r->err = 1; return; }
            r->pos += (size_t)n;
            break;
        }
        case SFS_TYPE_INT_ARRAY:
        case SFS_TYPE_FLOAT_ARRAY: {
            uint16_t n = r_u16(r);
            r->pos += (size_t)n * 4;
            break;
        }
        case SFS_TYPE_LONG_ARRAY:
        case SFS_TYPE_DOUBLE_ARR: {
            uint16_t n = r_u16(r);
            r->pos += (size_t)n * 8;
            break;
        }
        case SFS_TYPE_STR_ARRAY: {
            uint16_t n = r_u16(r);
            for (uint16_t i = 0; i < n && !r->err; i++) {
                uint16_t sl = r_u16(r);
                r->pos += sl;
            }
            break;
        }
        case SFS_TYPE_SFS_ARRAY: {
            uint16_t n = r_u16(r);
            for (uint16_t i = 0; i < n && !r->err; i++) {
                uint8_t et = r_u8(r);
                r_skip_value(r, et);
            }
            break;
        }
        case SFS_TYPE_SFS_OBJECT: {
            uint16_t n = r_u16(r);
            for (uint16_t i = 0; i < n && !r->err; i++) {
                r_str(r, NULL, 0);
                uint8_t et = r_u8(r);
                r_skip_value(r, et);
            }
            break;
        }
        default:
            r->err = 1;
            return;
    }
    if (r->pos > r->len) r->err = 1;
}

static void parse_ext_payload(KrSfsReader *r, KrSfsEvent *evt) {
    uint16_t n = r_u16(r);
    for (uint16_t i = 0; i < n && !r->err; i++) {
        char k[32];
        r_str(r, k, sizeof(k));
        uint8_t t = r_u8(r);
        if (strcmp(k, "x") == 0 && t == SFS_TYPE_FLOAT) {
            evt->bg_x = r_f32(r);
        } else if (strcmp(k, "speed") == 0 && t == SFS_TYPE_FLOAT) {
            evt->bg_speed = r_f32(r);
        } else if (strcmp(k, "roomName") == 0 && t == SFS_TYPE_UTF_STRING) {
            r_str(r, evt->str, sizeof(evt->str));
        } else if (strcmp(k, "result") == 0 && t == SFS_TYPE_UTF_STRING) {
            r_str(r, evt->str, sizeof(evt->str));
        } else if (strcmp(k, "users") == 0 && t == SFS_TYPE_INT) {
            evt->stat_users = r_i32(r);
        } else if (strcmp(k, "versus") == 0 && t == SFS_TYPE_INT) {
            evt->stat_versus = r_i32(r);
        } else if (strcmp(k, "tagteam") == 0 && t == SFS_TYPE_INT) {
            evt->stat_tagteam = r_i32(r);
        } else if (strcmp(k, "amount") == 0 && t == SFS_TYPE_INT) {
            evt->coins_delta = r_i32(r);
        } else if (strcmp(k, "save") == 0 && t == SFS_TYPE_BYTE_ARRAY) {
            int32_t blen = r_i32(r);
            if (blen < 0 || r->pos + (size_t)blen > r->len) { r->err = 1; return; }
            size_t copy = ((size_t)blen < sizeof(evt->save_bytes)) ? (size_t)blen : sizeof(evt->save_bytes);
            if (copy > 0) memcpy(evt->save_bytes, r->data + r->pos, copy);
            evt->save_len = copy;
            r->pos += (size_t)blen;
        } else if (strcmp(k, "data") == 0 && t == SFS_TYPE_STR_ARRAY) {
            uint16_t cnt = r_u16(r);
            evt->user_order_count = (cnt < 4) ? cnt : 4;
            for (uint16_t j = 0; j < cnt && !r->err; j++) {
                if (j < 4) r_str(r, evt->user_order[j], sizeof(evt->user_order[j]));
                else r_str(r, NULL, 0);
            }
        } else if (strcmp(k, "randoms") == 0 && t == SFS_TYPE_DOUBLE_ARR) {
            uint16_t cnt = r_u16(r);
            evt->randoms_count = (cnt < KR_RANDOMS_COUNT) ? cnt : KR_RANDOMS_COUNT;
            for (uint16_t j = 0; j < cnt && !r->err; j++) {
                double d = r_f64(r);
                if (j < KR_RANDOMS_COUNT) evt->randoms[j] = (float)d;
            }
        } else {
            r_skip_value(r, t);
        }
    }
}

static void parse_sys_payload(KrSfsReader *r, int ctrl, int act, KrSfsEvent *evt) {
    uint16_t n = r_u16(r);
    int has_ec = 0;
    for (uint16_t i = 0; i < n && !r->err; i++) {
        char k[32];
        r_str(r, k, sizeof(k));
        uint8_t t = r_u8(r);
        if (ctrl == SFS_CTRL_EXTENSION && act == SFS_ACT_EXT_REQ) {
            if (strcmp(k, "c") == 0 && t == SFS_TYPE_UTF_STRING) {
                r_str(r, evt->cmd, sizeof(evt->cmd));
            } else if (strcmp(k, "p") == 0 && t == SFS_TYPE_SFS_OBJECT) {
                parse_ext_payload(r, evt);
            } else {
                r_skip_value(r, t);
            }
        } else if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_HANDSHAKE) {
            if (strcmp(k, "tk") == 0 && t == SFS_TYPE_UTF_STRING) {
                r_str(r, evt->str, sizeof(evt->str));
            } else {
                r_skip_value(r, t);
            }
        } else if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_LOGIN) {
            if (strcmp(k, "ec") == 0 && t == SFS_TYPE_SHORT) {
                has_ec = 1;
                evt->id = (int)r_u16(r);
            } else if (strcmp(k, "un") == 0 && t == SFS_TYPE_UTF_STRING) {
                r_str(r, evt->str, sizeof(evt->str));
            } else if (strcmp(k, "id") == 0 && t == SFS_TYPE_INT) {
                evt->id = r_i32(r);
            } else {
                r_skip_value(r, t);
            }
        } else if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_USER_VARS_UPD) {
            if (strcmp(k, "u") == 0 && t == SFS_TYPE_INT) {
                evt->id = r_i32(r);
            } else if (strcmp(k, "vl") == 0 && t == SFS_TYPE_SFS_ARRAY) {
                uint16_t cnt = r_u16(r);
                for (uint16_t j = 0; j < cnt && !r->err; j++) {
                    uint8_t et = r_u8(r);
                    if (et != SFS_TYPE_SFS_ARRAY) { r_skip_value(r, et); continue; }
                    uint16_t flen = r_u16(r);
                    char vname[32] = "";
                    int found_pos = 0;
                    for (uint16_t f = 0; f < flen && !r->err; f++) {
                        uint8_t ft = r_u8(r);
                        if (f == 0 && ft == SFS_TYPE_UTF_STRING) {
                            r_str(r, vname, sizeof(vname));
                            if (strcmp(vname, "kr_pos") == 0) found_pos = 1;
                        } else if (f == 2 && found_pos && ft == SFS_TYPE_SFS_OBJECT) {
                            uint16_t pn = r_u16(r);
                            for (uint16_t pi = 0; pi < pn && !r->err; pi++) {
                                char pk[16]; r_str(r, pk, sizeof(pk));
                                uint8_t pt = r_u8(r);
                                if (strcmp(pk, "x") == 0 && pt == SFS_TYPE_FLOAT) evt->remote_x = r_f32(r);
                                else if (strcmp(pk, "y") == 0 && pt == SFS_TYPE_FLOAT) evt->remote_y = r_f32(r);
                                else if (strcmp(pk, "s") == 0 && pt == SFS_TYPE_INT) evt->remote_state = r_i32(r);
                                else r_skip_value(r, pt);
                            }
                            evt->type = KR_SFS_EVT_REMOTE_POS;
                        } else {
                            r_skip_value(r, ft);
                        }
                    }
                }
            } else {
                r_skip_value(r, t);
            }
        } else {
            r_skip_value(r, t);
        }
    }

    if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_HANDSHAKE) {
        evt->type = KR_SFS_EVT_HANDSHAKE;
    } else if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_LOGIN) {
        evt->type = has_ec ? KR_SFS_EVT_LOGIN_ERR : KR_SFS_EVT_LOGIN_OK;
    } else if (ctrl == SFS_CTRL_SYSTEM && act == SFS_ACT_JOIN_ROOM) {
        evt->type = KR_SFS_EVT_JOIN_ROOM;
    } else if (ctrl == SFS_CTRL_EXTENSION && act == SFS_ACT_EXT_REQ) {
        if (strcmp(evt->cmd, "SetNewBackgroundX") == 0) evt->type = KR_SFS_EVT_BG_SYNC;
        else if (strcmp(evt->cmd, "FindPartner") == 0)  evt->type = KR_SFS_EVT_FIND_PARTNER;
        else if (strcmp(evt->cmd, "CreatePrivateRoom") == 0) evt->type = KR_SFS_EVT_PRIVATE_ROOM;
        else if (strcmp(evt->cmd, "AddReady") == 0)     evt->type = KR_SFS_EVT_ADD_READY;
        else if (strcmp(evt->cmd, "Results") == 0)      evt->type = KR_SFS_EVT_RESULTS;
        else if (strcmp(evt->cmd, "UserOrder") == 0)    evt->type = KR_SFS_EVT_USER_ORDER;
        else if (strcmp(evt->cmd, "Stats") == 0)        evt->type = KR_SFS_EVT_STATS;
        else if (strcmp(evt->cmd, "SaveRecieve") == 0)  evt->type = KR_SFS_EVT_SAVE_RECIEVE;
        else if (strcmp(evt->cmd, "CoinSend") == 0)     evt->type = KR_SFS_EVT_COIN_SEND;
    }
}

int kr_sfs_decode_frame(const uint8_t *frame, size_t frame_len, KrSfsEvent *evt) {
    if (!frame || !evt || frame_len < 6) return -1;
    memset(evt, 0, sizeof(*evt));

    uint8_t hdr = frame[0];
    size_t off = 0;
    size_t payload_len = 0;
    if (hdr & 0x08) {
        if (frame_len < 5) return -1;
        payload_len = ((size_t)frame[1] << 24) | ((size_t)frame[2] << 16) |
                      ((size_t)frame[3] << 8)  | (size_t)frame[4];
        off = 5;
    } else {
        payload_len = rd_u16(frame + 1);
        off = 3;
    }
    if (off + payload_len > frame_len) return -1;

    KrSfsReader r = { frame + off, payload_len, 0, 0 };
    if (r_u8(&r) != SFS_TYPE_SFS_OBJECT) return -1;

    /* First pass: read c and a, remember p offset */
    uint16_t n = r_u16(&r);
    int ctrl = -1, act = -1;
    size_t p_pos = 0;
    int has_p = 0;

    for (uint16_t i = 0; i < n && !r.err; i++) {
        char k[16];
        r_str(&r, k, sizeof(k));
        uint8_t t = r_u8(&r);
        if (strcmp(k, "c") == 0 && t == SFS_TYPE_BYTE) {
            ctrl = (int)r_u8(&r);
        } else if (strcmp(k, "a") == 0 && t == SFS_TYPE_SHORT) {
            act = (int)r_u16(&r);
        } else if (strcmp(k, "p") == 0 && t == SFS_TYPE_SFS_OBJECT) {
            has_p = 1;
            p_pos = r.pos;
            r_skip_value(&r, t);
        } else {
            r_skip_value(&r, t);
        }
    }
    if (r.err || ctrl < 0 || act < 0) return -1;

    if (has_p) {
        r.pos = p_pos;
        r.err = 0;
        parse_sys_payload(&r, ctrl, act, evt);
    }
    return r.err ? -1 : 0;
}

/* --- Live TCP client --- */
void kr_sfs_client_init(KrSfsClient *c) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->sock = -1;
    c->state = KR_NET_DISCONNECTED;
    snprintf(c->status, sizeof(c->status), "OFFLINE - PRESS X TO CONNECT");
}

void kr_sfs_client_disconnect(KrSfsClient *c) {
    if (!c) return;
#ifdef KR_ENABLE_NET
    if (c->sock >= 0) {
        close(c->sock);
    }
#endif
    c->sock = -1;
    c->rx_len = 0;
    c->match_ready = 0;
    c->state = KR_NET_DISCONNECTED;
    snprintf(c->status, sizeof(c->status), "DISCONNECTED");
}

#ifdef KR_ENABLE_NET
static int send_all(int sock, const uint8_t *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(sock, buf + sent, len - sent, 0);
        if (n <= 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}
#endif

int kr_sfs_client_connect(KrSfsClient *c, const char *host, int port) {
    if (!c || !host) return -1;
#ifdef KR_ENABLE_NET
    kr_sfs_client_disconnect(c);
    snprintf(c->status, sizeof(c->status), "CONNECTING %s:%d...", host, port);

    struct hostent *he = gethostbyname(host);
    if (!he) {
        c->state = KR_NET_ERROR;
        snprintf(c->status, sizeof(c->status), "DNS FAILED: %s", host);
        return -1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        c->state = KR_NET_ERROR;
        snprintf(c->status, sizeof(c->status), "SOCKET ERROR");
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    memcpy(&addr.sin_addr, he->h_addr, (size_t)he->h_length);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(fd);
        c->state = KR_NET_ERROR;
        snprintf(c->status, sizeof(c->status), "TCP CONNECT FAILED");
        return -1;
    }

    /* Non-blocking reads after connect */
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    c->sock = fd;
    c->state = KR_NET_HANDSHAKING;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_handshake(pkt, sizeof(pkt));
    if (n == 0 || send_all(fd, pkt, n) != 0) {
        kr_sfs_client_disconnect(c);
        c->state = KR_NET_ERROR;
        snprintf(c->status, sizeof(c->status), "HANDSHAKE SEND FAILED");
        return -1;
    }
    snprintf(c->status, sizeof(c->status), "HANDSHAKING...");
    return 0;
#else
    (void)port;
    c->state = KR_NET_ERROR;
    snprintf(c->status, sizeof(c->status), "NET DISABLED IN HOST BUILD");
    return -1;
#endif
}

int kr_sfs_client_send_cmd(KrSfsClient *c, const char *cmd) {
    if (!c || !cmd) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_ext_req(pkt, sizeof(pkt), cmd, c->room_id);
    if (n == 0 || send_all(c->sock, pkt, n) != 0) return -1;
    if (strcmp(cmd, "FindPartner") == 0 || strcmp(cmd, "FindPartnerTagTeam") == 0) {
        c->state = KR_NET_MATCHMAKING;
        snprintf(c->status, sizeof(c->status), "FINDING MATCH...");
    } else if (strcmp(cmd, "StopFindPartner") == 0) {
        c->state = KR_NET_LOBBY;
        snprintf(c->status, sizeof(c->status), "IN LOBBY (%s)", c->username);
    } else if (strcmp(cmd, "AddReady") == 0) {
        snprintf(c->status, sizeof(c->status), "READY! WAITING FOR OPPONENT...");
    }
    return 0;
#else
    return -1;
#endif
}

int kr_sfs_client_join_room(KrSfsClient *c, const char *room_name) {
    if (!c || !room_name) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_join_room(pkt, sizeof(pkt), room_name);
    if (n == 0 || send_all(c->sock, pkt, n) != 0) return -1;
    snprintf(c->room_name, sizeof(c->room_name), "%s", room_name);
    c->state = KR_NET_IN_ROOM;
    snprintf(c->status, sizeof(c->status), "ROOM: %s (START=READY)", room_name);
    return 0;
#else
    return -1;
#endif
}

int kr_sfs_client_send_death(KrSfsClient *c) {
    if (!c) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n1 = kr_sfs_build_msg_var(pkt, sizeof(pkt), "killPlayer");
    if (n1 > 0) send_all(c->sock, pkt, n1);
    size_t n2 = kr_sfs_build_death_status(pkt, sizeof(pkt), "respawnScreenFail");
    if (n2 > 0) send_all(c->sock, pkt, n2);
    return 0;
#else
    return -1;
#endif
}

int kr_sfs_client_connect_auth(KrSfsClient *c, const char *host, int port,
                               const char *user, const char *pass) {
    if (!c) return -1;
    snprintf(c->login_user, sizeof(c->login_user), "%.31s", user ? user : "");
    snprintf(c->login_pass, sizeof(c->login_pass), "%.47s", pass ? pass : "");
    return kr_sfs_client_connect(c, host, port);
}

int kr_sfs_client_send_save_sync(KrSfsClient *c) {
    int rc = kr_sfs_client_send_cmd(c, "AskStats");
    kr_sfs_client_send_cmd(c, "SaveRequest");
    kr_sfs_client_send_cmd(c, "CheckForCoins");
    kr_sfs_client_send_cmd(c, "SkinStoreMine");
    return rc;
}

int kr_sfs_client_create_account(KrSfsClient *c, const char *user, const char *pass) {
    if (!c) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[384];
    size_t n = kr_sfs_build_create_account(pkt, sizeof(pkt), user, pass);
    if (n == 0) return -1;
    return send_all(c->sock, pkt, n);
#else
    (void)user; (void)pass;
    return -1;
#endif
}

int kr_sfs_client_give_coins(KrSfsClient *c, const char *target_user, int amount) {
    if (!c) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_give_coins(pkt, sizeof(pkt), target_user, amount);
    if (n == 0) return -1;
    return send_all(c->sock, pkt, n);
#else
    (void)target_user; (void)amount;
    return -1;
#endif
}

int kr_sfs_client_skin_cmd(KrSfsClient *c, const char *cmd, int skin_id) {
    if (!c) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_skin_req(pkt, sizeof(pkt), cmd, skin_id);
    if (n == 0) return -1;
    return send_all(c->sock, pkt, n);
#else
    (void)cmd; (void)skin_id;
    return -1;
#endif
}

int kr_sfs_client_send_pos(KrSfsClient *c, float x, float y, int state) {
    if (!c) return -1;
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return -1;
    uint8_t pkt[256];
    size_t n = kr_sfs_build_pos_var(pkt, sizeof(pkt), x, y, state);
    if (n == 0) return -1;
    return send_all(c->sock, pkt, n);
#else
    (void)x; (void)y; (void)state;
    return -1;
#endif
}

int kr_sfs_client_send_keepalive(KrSfsClient *c) {
    return kr_sfs_client_send_cmd(c, "DONTKICKMEOUT");
}

int kr_sfs_client_poll(KrSfsClient *c, KrSfsEvent *out_evt) {
    if (!c || !out_evt) return 0;
    memset(out_evt, 0, sizeof(*out_evt));
#ifdef KR_ENABLE_NET
    if (c->sock < 0) return 0;

    if (c->rx_len < sizeof(c->rx_buf)) {
        ssize_t n = recv(c->sock, c->rx_buf + c->rx_len,
                         sizeof(c->rx_buf) - c->rx_len, 0);
        if (n > 0) {
            c->rx_len += (size_t)n;
        } else if (n == 0) {
            kr_sfs_client_disconnect(c);
            return 0;
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            kr_sfs_client_disconnect(c);
            c->state = KR_NET_ERROR;
            snprintf(c->status, sizeof(c->status), "CONNECTION LOST");
            return 0;
        }
    }

    if (c->rx_len < 3) return 0;
    size_t hdr_sz = (c->rx_buf[0] & 0x08) ? 5 : 3;
    if (c->rx_len < hdr_sz) return 0;
    size_t payload_len = (hdr_sz == 5)
        ? (((size_t)c->rx_buf[1] << 24) | ((size_t)c->rx_buf[2] << 16) |
           ((size_t)c->rx_buf[3] << 8)  | (size_t)c->rx_buf[4])
        : rd_u16(c->rx_buf + 1);
    size_t frame_len = hdr_sz + payload_len;
    if (frame_len > sizeof(c->rx_buf)) {
        c->rx_len = 0;
        return 0;
    }
    if (c->rx_len < frame_len) return 0;

    int rc = kr_sfs_decode_frame(c->rx_buf, frame_len, out_evt);
    size_t rem = c->rx_len - frame_len;
    if (rem > 0) memmove(c->rx_buf, c->rx_buf + frame_len, rem);
    c->rx_len = rem;

    if (rc != 0) return 0;

    switch (out_evt->type) {
        case KR_SFS_EVT_HANDSHAKE: {
            snprintf(c->session_token, sizeof(c->session_token), "%s", out_evt->str);
            c->state = KR_NET_LOGGING_IN;
            uint8_t pkt[512];
            size_t n = kr_sfs_build_login(pkt, sizeof(pkt),
                                          c->login_user, c->login_pass,
                                          KR_SERVER_ZONE, KR_CLIENT_VERSION);
            if (n > 0) send_all(c->sock, pkt, n);
            snprintf(c->status, sizeof(c->status), "LOGGING IN TO %s...", KR_SERVER_ZONE);
            break;
        }
        case KR_SFS_EVT_LOGIN_OK:
            snprintf(c->username, sizeof(c->username), "%s", out_evt->str);
            c->user_id = out_evt->id;
            c->state = KR_NET_LOBBY;
            snprintf(c->status, sizeof(c->status), "ONLINE: %s (SQ=FIND, TR=PRIV)", c->username);
            break;
        case KR_SFS_EVT_LOGIN_ERR:
            c->state = KR_NET_ERROR;
            snprintf(c->status, sizeof(c->status), "LOGIN ERR CODE %d", out_evt->id);
            break;
        case KR_SFS_EVT_FIND_PARTNER:
        case KR_SFS_EVT_PRIVATE_ROOM:
            if (out_evt->str[0]) {
                kr_sfs_client_join_room(c, out_evt->str);
            }
            break;
        case KR_SFS_EVT_ADD_READY:
            if (out_evt->randoms_count > 0) {
                memcpy(c->last_randoms, out_evt->randoms, sizeof(c->last_randoms));
                c->has_randoms = 1;
            }
            c->match_ready = 1;
            snprintf(c->status, sizeof(c->status), "MATCH STARTED!");
            break;
        case KR_SFS_EVT_BG_SYNC:
            c->last_bg_x = out_evt->bg_x;
            c->last_bg_speed = out_evt->bg_speed;
            break;
        case KR_SFS_EVT_STATS:
            c->stat_users = out_evt->stat_users;
            c->stat_versus = out_evt->stat_versus;
            c->stat_tagteam = out_evt->stat_tagteam;
            snprintf(c->status, sizeof(c->status), "LIVE: %d ONLINE (%d 1V1 / %d 2V2)",
                     c->stat_users, c->stat_versus, c->stat_tagteam);
            break;
        case KR_SFS_EVT_SAVE_RECIEVE:
            snprintf(c->status, sizeof(c->status), "CLOUD SAVE RECEIVED");
            break;
        case KR_SFS_EVT_REMOTE_POS:
            c->remote_x = out_evt->remote_x;
            c->remote_y = out_evt->remote_y;
            c->remote_state = out_evt->remote_state;
            break;
        default:
            break;
    }
    return 1;
#else
    return 0;
#endif
}
