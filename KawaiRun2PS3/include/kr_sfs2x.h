#ifndef KR_SFS2X_H
#define KR_SFS2X_H

#include <stddef.h>
#include <stdint.h>
#include "kr_config.h"

/* SmartFoxServer 2X binary data type IDs */
#define SFS_TYPE_NULL        0
#define SFS_TYPE_BOOL        1
#define SFS_TYPE_BYTE        2
#define SFS_TYPE_SHORT       3
#define SFS_TYPE_INT         4
#define SFS_TYPE_LONG        5
#define SFS_TYPE_FLOAT       6
#define SFS_TYPE_DOUBLE      7
#define SFS_TYPE_UTF_STRING  8
#define SFS_TYPE_BOOL_ARRAY  9
#define SFS_TYPE_BYTE_ARRAY  10
#define SFS_TYPE_SHORT_ARRAY 11
#define SFS_TYPE_INT_ARRAY   12
#define SFS_TYPE_LONG_ARRAY  13
#define SFS_TYPE_FLOAT_ARRAY 14
#define SFS_TYPE_DOUBLE_ARR  15
#define SFS_TYPE_STR_ARRAY   16
#define SFS_TYPE_SFS_ARRAY   17
#define SFS_TYPE_SFS_OBJECT  18

/* SFS2X Controller & Action IDs */
#define SFS_CTRL_SYSTEM    0
#define SFS_CTRL_EXTENSION 1

#define SFS_ACT_HANDSHAKE     0
#define SFS_ACT_LOGIN         1
#define SFS_ACT_LOGOUT        2
#define SFS_ACT_JOIN_ROOM     4
#define SFS_ACT_SET_USER_VARS 12
#define SFS_ACT_EXT_REQ       13
#define SFS_ACT_USER_VARS_UPD 1005

typedef enum {
    KR_NET_DISCONNECTED = 0,
    KR_NET_CONNECTING,
    KR_NET_HANDSHAKING,
    KR_NET_LOGGING_IN,
    KR_NET_LOBBY,
    KR_NET_MATCHMAKING,
    KR_NET_IN_ROOM,
    KR_NET_ERROR
} KrNetState;

/* Decoded packet summary for the game/lobby */
typedef enum {
    KR_SFS_EVT_NONE = 0,
    KR_SFS_EVT_HANDSHAKE,
    KR_SFS_EVT_LOGIN_OK,
    KR_SFS_EVT_LOGIN_ERR,
    KR_SFS_EVT_JOIN_ROOM,
    KR_SFS_EVT_FIND_PARTNER,
    KR_SFS_EVT_PRIVATE_ROOM,
    KR_SFS_EVT_ADD_READY,
    KR_SFS_EVT_BG_SYNC,
    KR_SFS_EVT_RESULTS,
    KR_SFS_EVT_USER_ORDER,
    KR_SFS_EVT_STATS,
    KR_SFS_EVT_SAVE_RECIEVE,
    KR_SFS_EVT_REMOTE_POS,
    KR_SFS_EVT_COIN_SEND
} KrSfsEventType;

typedef struct {
    KrSfsEventType type;
    char str[64];         /* username / roomName / session token / result ("win"/"lose"/"fail") */
    char cmd[32];         /* extension command name */
    int id;               /* user id / error code */
    float bg_x;           /* SetNewBackgroundX: x (negative) */
    float bg_speed;       /* SetNewBackgroundX / Results: speed */
    int stat_users;       /* AskStats -> Stats.users */
    int stat_versus;      /* AskStats -> Stats.versus */
    int stat_tagteam;     /* AskStats -> Stats.tagteam */
    int coins_delta;      /* CoinSend amount */
    float remote_x;       /* Live opponent pos.x */
    float remote_y;       /* Live opponent pos.y */
    int remote_state;     /* 0=run, 1=jump, 2=slide, 3=dead */
    uint8_t save_bytes[512];
    size_t save_len;
    char user_order[4][32];
    int user_order_count;
    float randoms[KR_RANDOMS_COUNT];
    int randoms_count;
} KrSfsEvent;

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t len;
    int overflow;
} KrSfsWriter;

/* Low-level binary SFS2X frame helpers (host-testable) */
void kr_sfs_writer_init(KrSfsWriter *w, uint8_t *buf, size_t cap);
void kr_sfs_write_u8(KrSfsWriter *w, uint8_t v);
void kr_sfs_write_i16(KrSfsWriter *w, int16_t v);
void kr_sfs_write_i32(KrSfsWriter *w, int32_t v);
void kr_sfs_write_str(KrSfsWriter *w, const char *s);
void kr_sfs_write_key_byte(KrSfsWriter *w, const char *k, int8_t v);
void kr_sfs_write_key_short(KrSfsWriter *w, const char *k, int16_t v);
void kr_sfs_write_key_int(KrSfsWriter *w, const char *k, int32_t v);
void kr_sfs_write_key_str(KrSfsWriter *w, const char *k, const char *v);
void kr_sfs_write_key_obj_header(KrSfsWriter *w, const char *k, uint16_t num_fields);

/* Wrap raw SFSObject body (without 0x12) into 0x80 binary TCP frame */
size_t kr_sfs_build_frame(uint8_t *out, size_t out_cap, const uint8_t *body, size_t body_len);

/* Exact protocol packet builders */
size_t kr_sfs_build_handshake(uint8_t *out, size_t out_cap);
size_t kr_sfs_build_login(uint8_t *out, size_t out_cap,
                          const char *user, const char *pass,
                          const char *zone, const char *cver);
size_t kr_sfs_build_join_room(uint8_t *out, size_t out_cap, const char *room_name);
size_t kr_sfs_build_ext_req(uint8_t *out, size_t out_cap, const char *cmd, int room_id);
size_t kr_sfs_build_create_account(uint8_t *out, size_t out_cap, const char *user, const char *pass);
size_t kr_sfs_build_skin_req(uint8_t *out, size_t out_cap, const char *cmd, int skin_id);
size_t kr_sfs_build_give_coins(uint8_t *out, size_t out_cap, const char *target_user, int amount);
size_t kr_sfs_build_email_verify(uint8_t *out, size_t out_cap, const char *cmd, const char *value);
/* Exact GameRoomExtension.java UserVariables: deathStatus="respawnScreenFail" / messageString={message:...} */
size_t kr_sfs_build_death_status(uint8_t *out, size_t out_cap, const char *status);
size_t kr_sfs_build_msg_var(uint8_t *out, size_t out_cap, const char *message);
size_t kr_sfs_build_pos_var(uint8_t *out, size_t out_cap, float x, float y, int state);

/* Decode one complete SFS2X frame (starting at 0x80 header) into event */
int kr_sfs_decode_frame(const uint8_t *frame, size_t frame_len, KrSfsEvent *evt);

/* Live non-blocking client state */
typedef struct {
    int sock;
    KrNetState state;
    char username[32];
    char login_user[32];
    char login_pass[48];
    char session_token[48];
    char room_name[48];
    char status[96];
    int user_id;
    int room_id;

    uint8_t rx_buf[8192];
    size_t rx_len;

    int match_ready;
    int stat_users;
    int stat_versus;
    int stat_tagteam;
    float remote_x;
    float remote_y;
    int remote_state;
    float last_bg_x;
    float last_bg_speed;
    float last_randoms[KR_RANDOMS_COUNT];
    int has_randoms;
} KrSfsClient;

void kr_sfs_client_init(KrSfsClient *c);
int  kr_sfs_client_connect(KrSfsClient *c, const char *host, int port);
int  kr_sfs_client_connect_auth(KrSfsClient *c, const char *host, int port,
                                const char *user, const char *pass);
void kr_sfs_client_disconnect(KrSfsClient *c);
int  kr_sfs_client_send_cmd(KrSfsClient *c, const char *cmd);
int  kr_sfs_client_create_account(KrSfsClient *c, const char *user, const char *pass);
int  kr_sfs_client_give_coins(KrSfsClient *c, const char *target_user, int amount);
int  kr_sfs_client_skin_cmd(KrSfsClient *c, const char *cmd, int skin_id);
int  kr_sfs_client_send_save_sync(KrSfsClient *c);
int  kr_sfs_client_send_pos(KrSfsClient *c, float x, float y, int state);
int  kr_sfs_client_send_death(KrSfsClient *c);
int  kr_sfs_client_send_keepalive(KrSfsClient *c);
int  kr_sfs_client_join_room(KrSfsClient *c, const char *room_name);
int  kr_sfs_client_poll(KrSfsClient *c, KrSfsEvent *out_evt);

#endif /* KR_SFS2X_H */
