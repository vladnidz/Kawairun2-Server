#ifndef KR_CONFIG_H
#define KR_CONFIG_H

/*
 * Exact constants sourced from KawaiRunExtension/src/GameRoomExtension.java
 * and KawaiRun2Launcher/Controller/ControllerConfig.cs
 */

/* --- Display --- */
#define KR_SCREEN_W 1280
#define KR_SCREEN_H 720
#define KR_MAX_PLAYERS 2

/* --- Exact server sync constants (GameRoomExtension.java) --- */
#define KR_SYNC_TICK_MS         50
#define KR_ELAPSED_TICKS        2.25f
#define KR_STARTUP_SPEED_TARGET 8.0f
#define KR_STARTUP_SPEED_RAMP   0.2f
#define KR_BG_SEGMENT_PX        1500.0f
#define KR_SPEED_PER_BG         0.15f
#define KR_MAX_SPEED            30.0f
#define KR_RANDOMS_COUNT        100

/* --- Exact client physics constants (FlxKeyboard-r2 JS engine) --- */
#define KR_ORIG_STAGE_W         750.0f
#define KR_ORIG_STAGE_H         400.0f
#define KR_ORIG_GRAVITY         1.15f
#define KR_ORIG_SLIDE_TIME_MS   1200.0f
#define KR_ORIG_FLOAT_TIME_MS   1200.0f
#define KR_ORIG_ROLL_WINDOW_MS  500.0f

/* --- Online server (SmartFoxServer 2X TCP) --- */
#define KR_SERVER_HOST     "kawairun2.puzzlebest.tech"
#define KR_SERVER_PORT     9933
#define KR_SERVER_ZONE     "KawaiZone"
#define KR_CLIENT_VERSION  "2.0.1"
#define KR_SFS_API_VERSION "1.7.19"

/* --- Exact 5 Biomes (from definitions-BfcuxT8j.js) --- */
typedef enum {
    KR_BIOME_VILLAGE = 0,
    KR_BIOME_CASTLE,
    KR_BIOME_CAVES,
    KR_BIOME_FACTORY,
    KR_BIOME_RUINS,
    KR_BIOME_COUNT
} KrBiome;

/* --- Exact controller deadzones (ControllerConfig.cs) --- */
#define KR_MOVEMENT_DEADZONE_NORM  (7849.0f / 32767.0f)
#define KR_CURSOR_DEADZONE_NORM    (8689.0f / 32767.0f)
#define KR_PRECISION_MIN_SCALE     0.3f

/* --- PS3 Paths --- */
#define KR_APP_ID   "KR2P00001"
#define KR_LOG_PATH "/dev_hdd0/game/" KR_APP_ID "/USRDIR/kawairun2.log"
#define KR_CFG_PATH "/dev_hdd0/game/" KR_APP_ID "/USRDIR/controller.cfg"

/* --- Exact BindingTokens (ControllerConfig.cs) --- */
typedef enum {
    KR_TOK_NONE = 0,
    KR_TOK_ARROW_UP,
    KR_TOK_ARROW_DOWN,
    KR_TOK_ARROW_LEFT,
    KR_TOK_ARROW_RIGHT,
    KR_TOK_W,
    KR_TOK_A,
    KR_TOK_S,
    KR_TOK_D,
    KR_TOK_SPACE,
    KR_TOK_ENTER,
    KR_TOK_M,
    KR_TOK_P,
    KR_TOK_Z,
    KR_TOK_X,
    KR_TOK_C,
    KR_TOK_CURSOR_CLICK,
    KR_TOK_CURSOR_RECENTER,
    KR_TOK_TOGGLE_OSK,
    KR_TOK_CURSOR_MOVE,
    KR_TOK_MOVE_ARROWS,
    KR_TOK_MOVE_WASD,
    KR_TOK_PRECISION_MODIFIER,
    KR_TOK_COUNT
} KrBindingToken;

/* --- Logical DualShock 3 / Pad Buttons --- */
typedef enum {
    KR_BTN_UP = 0,
    KR_BTN_DOWN,
    KR_BTN_LEFT,
    KR_BTN_RIGHT,
    KR_BTN_CROSS,     /* South */
    KR_BTN_CIRCLE,    /* East */
    KR_BTN_SQUARE,    /* West */
    KR_BTN_TRIANGLE,  /* North */
    KR_BTN_L1,        /* LB */
    KR_BTN_R1,        /* RB */
    KR_BTN_L2,        /* LT */
    KR_BTN_R2,        /* RT */
    KR_BTN_START,
    KR_BTN_SELECT,    /* Back */
    KR_BTN_L3,
    KR_BTN_R3,
    KR_BTN_COUNT
} KrPadButton;

/* --- High-level Game/Menu Actions --- */
typedef enum {
    KR_ACT_NONE = 0,
    KR_ACT_JUMP,
    KR_ACT_SLIDE,
    KR_ACT_LEFT,
    KR_ACT_RIGHT,
    KR_ACT_CONFIRM,
    KR_ACT_CANCEL,
    KR_ACT_MENU,
    KR_ACT_PAUSE,
    KR_ACT_ABILITY_1, /* Z */
    KR_ACT_ABILITY_2, /* X */
    KR_ACT_ABILITY_3, /* C */
    KR_ACT_COUNT
} KrGameAction;

#endif /* KR_CONFIG_H */
