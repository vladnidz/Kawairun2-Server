#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "kr_audio.h"
#include "kr_input.h"
#include "kr_menu.h"
#include "kr_osk.h"
#include "kr_save.h"
#include "kr_sfs2x.h"
#include "kr_sim.h"

static void test_server_sync_and_biomes(void) {
    KrSim sim;
    kr_sim_init(&sim, 2);
    assert(sim.current_x == 0.0f);
    assert(sim.current_speed == 0.0f);
    assert(sim.biome == KR_BIOME_VILLAGE);

    kr_sim_server_tick(&sim);
    assert(fabsf(sim.current_speed - 0.2f) < 1e-5f);
    assert(fabsf(sim.current_x - 0.45f) < 1e-5f);

    for (int i = 1; i < 40; i++) {
        kr_sim_server_tick(&sim);
    }
    assert(fabsf(sim.current_speed - 8.0f) < 1e-4f);
    assert(sim.tick_count == 40);

    while (sim.completed_bgs < 1) {
        kr_sim_server_tick(&sim);
    }
    assert(sim.biome == KR_BIOME_CASTLE);

    for (int i = 0; i < 10000; i++) {
        kr_sim_server_tick(&sim);
    }
    assert(fabsf(sim.current_speed - 30.0f) < 1e-4f);

    /* Test live server SetNewBackgroundX override */
    kr_sim_apply_server_sync(&sim, -3050.0f, 8.3f);
    assert(sim.online_synced == 1);
    assert(fabsf(sim.current_x - 3050.0f) < 1e-3f);
    assert(sim.completed_bgs == 2);
    assert(sim.biome == KR_BIOME_CAVES);
    printf("PASS: test_server_sync_and_biomes\n");
}

static void test_input_defaults_and_swap(void) {
    KrInputSystem sys;
    kr_input_init(&sys);

    assert(kr_input_get_binding(&sys, 0, KR_BTN_CROSS, 0) == KR_TOK_ARROW_UP);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CROSS, 1) == KR_TOK_CURSOR_CLICK);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CIRCLE, 0) == KR_TOK_ARROW_DOWN);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CIRCLE, 1) == KR_TOK_SPACE);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_START, 0) == KR_TOK_P);

    assert(kr_input_get_binding(&sys, 1, KR_BTN_CROSS, 0) == KR_TOK_W);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_CIRCLE, 0) == KR_TOK_S);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_LEFT, 0) == KR_TOK_A);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_RIGHT, 0) == KR_TOK_D);

    KrRawPad raw = { .connected = 1, .buttons_mask = 0u, .lx = 0.10f, .ly = 0.0f };
    kr_input_update(&sys, 0, &raw);
    assert(sys.state[0].move_x == 0.0f);

    raw.buttons_mask = (1u << KR_BTN_CROSS);
    kr_input_update(&sys, 0, &raw);
    assert(sys.state[0].pressed_act & (1u << KR_ACT_JUMP));

    kr_input_swap_ab(&sys, 0, 1);
    raw.buttons_mask = 0u;
    kr_input_update(&sys, 0, &raw);
    raw.buttons_mask = (1u << KR_BTN_CROSS);
    kr_input_update(&sys, 0, &raw);
    assert(sys.state[0].pressed_act & (1u << KR_ACT_SLIDE));
    assert(!(sys.state[0].pressed_act & (1u << KR_ACT_JUMP)));

    printf("PASS: test_input_defaults_and_swap\n");
}

static void test_menu_and_remapper(void) {
    KrInputSystem sys;
    KrMenu menu;
    kr_input_init(&sys);
    kr_menu_init(&menu);

    for (int i = 0; i < KR_MAIN_CONTROLS; i++) {
        KrRawPad p = { .connected = 1, .buttons_mask = (1u << KR_BTN_DOWN) };
        kr_input_update(&sys, 0, &p);
        kr_menu_update(&menu, &sys);
        p.buttons_mask = 0u;
        kr_input_update(&sys, 0, &p);
    }
    assert(menu.main_sel == KR_MAIN_CONTROLS);

    KrRawPad p = { .connected = 1, .buttons_mask = (1u << KR_BTN_CROSS) };
    kr_input_update(&sys, 0, &p);
    kr_menu_update(&menu, &sys);
    assert(menu.screen == KR_SCREEN_CONTROLS);

    p.buttons_mask = (1u << KR_BTN_R1);
    kr_input_update(&sys, 0, &p);
    kr_menu_update(&menu, &sys);
    assert(menu.remap_player == 1);

    printf("PASS: test_menu_and_remapper\n");
}

static void test_sfs2x_codec(void) {
    uint8_t buf[512];
    size_t n = kr_sfs_build_handshake(buf, sizeof(buf));
    assert(n > 10 && buf[0] == 0x80 && buf[3] == SFS_TYPE_SFS_OBJECT);

    KrSfsEvent evt;
    assert(kr_sfs_decode_frame(buf, n, &evt) == 0);
    assert(evt.type == KR_SFS_EVT_HANDSHAKE);

    /* Build Login with KawaiZone + CVer=2.0.1 */
    n = kr_sfs_build_login(buf, sizeof(buf), "", "", KR_SERVER_ZONE, KR_CLIENT_VERSION);
    assert(n > 20 && buf[0] == 0x80);
    assert(kr_sfs_decode_frame(buf, n, &evt) == 0);
    assert(evt.type == KR_SFS_EVT_LOGIN_OK);

    /* Encode synthetic SetNewBackgroundX response and decode it */
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 2);
    kr_sfs_write_key_str(&w, "c", "SetNewBackgroundX");
    kr_sfs_write_key_obj_header(&w, "p", 2);

    float fx = -1520.5f, fsp = 8.15f;
    uint32_t ux, usp;
    memcpy(&ux, &fx, 4);
    memcpy(&usp, &fsp, 4);
    kr_sfs_write_str(&w, "x");
    kr_sfs_write_u8(&w, SFS_TYPE_FLOAT);
    kr_sfs_write_i32(&w, (int32_t)ux);
    kr_sfs_write_str(&w, "speed");
    kr_sfs_write_u8(&w, SFS_TYPE_FLOAT);
    kr_sfs_write_i32(&w, (int32_t)usp);

    n = kr_sfs_build_frame(buf, sizeof(buf), body, w.len);
    assert(n > 0);
    assert(kr_sfs_decode_frame(buf, n, &evt) == 0);
    assert(evt.type == KR_SFS_EVT_BG_SYNC);
    assert(fabsf(evt.bg_x - (-1520.5f)) < 1e-3f);
    assert(fabsf(evt.bg_speed - 8.15f) < 1e-3f);

    /* Build FindPartner extension request */
    n = kr_sfs_build_ext_req(buf, sizeof(buf), "FindPartner", 0);
    assert(n > 15 && buf[0] == 0x80);
    assert(kr_sfs_decode_frame(buf, n, &evt) == 0);
    assert(evt.type == KR_SFS_EVT_FIND_PARTNER);

    printf("PASS: test_sfs2x_codec\n");
}

static void test_audio_and_uservars(void) {
    KrAudioEngine audio;
    kr_audio_init(&audio);
    kr_audio_play(&audio, KR_SFX_JUMP);
    int16_t pcm[256];
    kr_audio_mix_s16(&audio, pcm, 256);
    int nonzero = 0;
    for (int i = 0; i < 256; i++) {
        if (pcm[i] != 0) nonzero = 1;
    }
    assert(nonzero == 1);

    uint8_t buf[256];
    size_t n1 = kr_sfs_build_death_status(buf, sizeof(buf), "respawnScreenFail");
    assert(n1 > 20 && buf[0] == 0x80);
    size_t n2 = kr_sfs_build_msg_var(buf, sizeof(buf), "killPlayer");
    assert(n2 > 20 && buf[0] == 0x80);
    size_t n3 = kr_sfs_build_pos_var(buf, sizeof(buf), 260.0f, 512.5f, 1);
    assert(n3 > 25 && buf[0] == 0x80);

    /* Synthetic AskStats -> Stats response decode test */
    uint8_t body[256];
    KrSfsWriter w;
    kr_sfs_writer_init(&w, body, sizeof(body));
    kr_sfs_write_i16(&w, 3);
    kr_sfs_write_key_byte(&w, "c", SFS_CTRL_EXTENSION);
    kr_sfs_write_key_short(&w, "a", SFS_ACT_EXT_REQ);
    kr_sfs_write_key_obj_header(&w, "p", 2);
    kr_sfs_write_key_str(&w, "c", "Stats");
    kr_sfs_write_key_obj_header(&w, "p", 3);
    kr_sfs_write_key_int(&w, "users", 42);
    kr_sfs_write_key_int(&w, "versus", 12);
    kr_sfs_write_key_int(&w, "tagteam", 8);
    size_t ns = kr_sfs_build_frame(buf, sizeof(buf), body, w.len);
    KrSfsEvent se;
    assert(kr_sfs_decode_frame(buf, ns, &se) == 0);
    assert(se.type == KR_SFS_EVT_STATS && se.stat_users == 42 && se.stat_versus == 12 && se.stat_tagteam == 8);

    /* CreateAccount, SkinStoreBuy, GiveCoins builders */
    size_t n_ca = kr_sfs_build_create_account(buf, sizeof(buf), "ps3hero", "secret123");
    assert(n_ca > 30 && buf[0] == 0x80);
    size_t n_sk = kr_sfs_build_skin_req(buf, sizeof(buf), "SkinStoreBuy", 3);
    assert(n_sk > 25 && buf[0] == 0x80);
    size_t n_gc = kr_sfs_build_give_coins(buf, sizeof(buf), "friend1", 50);
    assert(n_gc > 25 && buf[0] == 0x80);
    size_t n_ev = kr_sfs_build_email_verify(buf, sizeof(buf), "RequestEmailVerify", "test@example.com");
    assert(n_ev > 30 && buf[0] == 0x80);

    KrSim sim;
    kr_sim_init(&sim, 1);
    assert(sim.countdown_timer > 2.5f);
    uint32_t ev = kr_sim_update(&sim, 50.0f, 0, 0, 0, 0);
    assert(ev & KR_EVT_COUNTDOWN);

    /* Test exact PlayerMultiplayer physics: jump_push=22, hoverTime=150ms, floatInAir, roll combo */
    sim.countdown_timer = 0.0f;
    uint32_t jev = kr_sim_update(&sim, 22.222f, (1u << KR_ACT_JUMP), (1u << KR_ACT_JUMP), 0, 0);
    assert((jev & KR_EVT_JUMP) && sim.runners[0].on_ground == 0);
    assert(fabsf(sim.runners[0].jump_push - 20.5f) < 0.2f);
    /* Advance until jump_push drops < 10 to trigger hover plateau (gravity=0 for 150ms) */
    for (int k = 0; k < 10; k++) {
        kr_sim_update(&sim, 22.222f, 0, (1u << KR_ACT_JUMP), 0, 0);
    }
    assert(sim.runners[0].hover_avail == 0);
    /* Trigger air-float freeze */
    kr_sim_update(&sim, 22.222f, (1u << KR_ACT_JUMP), (1u << KR_ACT_JUMP), 0, 0);
    assert(sim.runners[0].float_in_air == 1 && sim.runners[0].can_float == 0);
    /* Release slide combo test */
    kr_sim_reset_match(&sim);
    sim.countdown_timer = 0.0f;
    kr_sim_update(&sim, 22.222f, (1u << KR_ACT_SLIDE), (1u << KR_ACT_SLIDE), 0, 0);
    assert(sim.runners[0].sliding == 1);
    kr_sim_update(&sim, 22.222f, 0, 0, 0, 0);
    assert(sim.runners[0].can_roll == 1 && sim.runners[0].sliding == 0);
    kr_sim_update(&sim, 22.222f, (1u << KR_ACT_SLIDE), (1u << KR_ACT_SLIDE), 0, 0);
    assert(sim.runners[0].rolling == 1);
    /* Test WAV BGM loader with a tiny synthetic 16-bit mono PCM WAV */
    const char *wpath = "/tmp/kr_test_bgm.wav";
    FILE *wf = fopen(wpath, "wb");
    assert(wf != NULL);
    uint8_t whdr[44] = {
        'R','I','F','F', 36+8,0,0,0, 'W','A','V','E',
        'f','m','t',' ', 16,0,0,0, 1,0, 1,0,
        0x22,0x56,0,0, 0x44,0xAC,0,0, 2,0, 16,0,
        'd','a','t','a', 8,0,0,0
    };
    int16_t wsmp[4] = { 1000, -1000, 2000, -2000 };
    fwrite(whdr, 1, 44, wf);
    fwrite(wsmp, 2, 4, wf);
    fclose(wf);
    assert(kr_audio_load_bgm_wav(&audio, wpath) == 0);
    assert(audio.bgm.loaded == 1 && audio.bgm.num_samples == 4 && audio.bgm.sample_rate == 22050);
    /* Verify exact resampling speed: at 48000 Hz output, 4 samples of 22050 Hz BGM advances by ~1.8375 samples */
    audio.sample_rate = 48000;
    audio.bgm.cursor_f = 0.0;
    int16_t rbuf[4];
    kr_audio_mix_s16(&audio, rbuf, 4);
    assert(fabs(audio.bgm.cursor_f - (4.0 * 22050.0 / 48000.0)) < 0.01);
    kr_audio_unload_bgm(&audio);
    remove(wpath);

    printf("PASS: test_audio_and_uservars\n");
}

static void test_osk_and_save(void) {
    KrOsk osk;
    kr_osk_init(&osk);
    kr_osk_open(&osk, KR_OSK_PURPOSE_ROOM_CODE, "ROOM", NULL);
    assert(osk.open == 1);
    kr_osk_update(&osk, (1u << KR_BTN_CROSS)); /* 'q' */
    kr_osk_update(&osk, (1u << KR_BTN_RIGHT));
    kr_osk_update(&osk, (1u << KR_BTN_CROSS)); /* 'w' */
    assert(strcmp(osk.text, "qw") == 0);
    kr_osk_update(&osk, (1u << KR_BTN_SQUARE)); /* backspace */
    assert(strcmp(osk.text, "q") == 0);
    assert(kr_osk_update(&osk, (1u << KR_BTN_START)) == 1);
    assert(osk.accepted == 1 && osk.open == 0);

    KrSaveData sv;
    kr_save_init(&sv);
    kr_save_record_match(&sv, 30, 1800, 2, 14, 1);
    assert(sv.total_coins == 30 && sv.best_distance == 1800 && sv.wins == 1);
    assert(sv.highest_biome == 2 && sv.total_jumps == 14);
    /* Buy skin 1 (cost 25) */
    assert(kr_save_buy_or_equip_skin(&sv, 1) == 2);
    assert(sv.total_coins == 5 && sv.equipped_skin == 1);
    /* Re-equip skin 0 (owned) */
    assert(kr_save_buy_or_equip_skin(&sv, 0) == 1);
    /* Cannot afford skin 2 (cost 50) */
    assert(kr_save_buy_or_equip_skin(&sv, 2) == 0);

    /* Atomic save + backup + checksum corruption recovery test */
    const char *p_main = "/tmp/kr_test_save.cfg";
    const char *p_bak  = "/tmp/kr_test_save.cfg.bak";
    remove(p_main); remove(p_bak);
    assert(kr_save_write_atomic(&sv, p_main, p_bak) == 0);
    /* Second write creates .bak backup of first save */
    sv.total_coins = 99;
    sv.checksum = kr_save_compute_checksum(&sv);
    assert(kr_save_write_atomic(&sv, p_main, p_bak) == 0);

    KrSaveData ld;
    kr_save_init(&ld);
    assert(kr_save_load_safe(&ld, p_main, p_bak) == 0);
    assert(ld.total_coins == 99 && ld.best_distance == 1800 && ld.highest_biome == 2);

    /* Corrupt primary file -> must auto-recover from .bak (coins == 5) */
    FILE *cf = fopen(p_main, "w");
    assert(cf != NULL);
    fprintf(cf, "coins=999999\nchecksum=12345\n");
    fclose(cf);
    kr_save_init(&ld);
    assert(kr_save_load_safe(&ld, p_main, p_bak) == 1);
    assert(ld.recovered_from_bak == 1 && ld.total_coins == 5);
    remove(p_main); remove(p_bak);

    /* Friends list + cloud_save.bin merge */
    assert(kr_save_add_friend(&sv, "alice") == 1);
    assert(kr_save_add_friend(&sv, "alice") == 0); /* duplicate rejected */
    const char *cloud_kv = "coins=250\nbest=4200\nwins=7\n";
    assert(kr_save_import_cloud_bytes(&sv, (const uint8_t *)cloud_kv, (int)strlen(cloud_kv)) == 1);
    assert(sv.total_coins == 250 && sv.best_distance == 4200 && sv.wins == 7);
    printf("PASS: test_osk_and_save\n");
}

int main(void) {
    test_server_sync_and_biomes();
    test_input_defaults_and_swap();
    test_menu_and_remapper();
    test_sfs2x_codec();
    test_audio_and_uservars();
    test_osk_and_save();
    printf("ALL KR2 PS3 v0.5.0 TESTS PASSED\n");
    return 0;
}
