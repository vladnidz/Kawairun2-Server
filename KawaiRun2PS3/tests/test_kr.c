#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "kr_input.h"
#include "kr_menu.h"
#include "kr_sim.h"

static void test_server_sync_math(void) {
    KrSim sim;
    kr_sim_init(&sim, 2);
    assert(sim.current_x == 0.0f);
    assert(sim.current_speed == 0.0f);

    /* First tick: speed 0 -> 0.2, x += 0.2 * 2.25 = 0.45 */
    kr_sim_server_tick(&sim);
    assert(fabsf(sim.current_speed - 0.2f) < 1e-5f);
    assert(fabsf(sim.current_x - 0.45f) < 1e-5f);

    /* Reach startupSpeedTarget (8.0) after 40 ticks */
    for (int i = 1; i < 40; i++) {
        kr_sim_server_tick(&sim);
    }
    assert(fabsf(sim.current_speed - 8.0f) < 1e-4f);
    assert(sim.tick_count == 40);

    /* Advance past 1500px to verify BG speed scaling */
    while (sim.completed_bgs < 2) {
        kr_sim_server_tick(&sim);
    }
    assert(sim.current_speed >= 8.29f && sim.current_speed <= 30.0f);

    /* Advance many ticks and verify cap at 30.0 */
    for (int i = 0; i < 10000; i++) {
        kr_sim_server_tick(&sim);
    }
    assert(fabsf(sim.current_speed - 30.0f) < 1e-4f);
    printf("PASS: test_server_sync_math\n");
}

static void test_input_defaults_and_swap(void) {
    KrInputSystem sys;
    kr_input_init(&sys);

    /* Verify exact ControllerConfig.cs defaults */
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CROSS, 0) == KR_TOK_ARROW_UP);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CROSS, 1) == KR_TOK_CURSOR_CLICK);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CIRCLE, 0) == KR_TOK_ARROW_DOWN);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_CIRCLE, 1) == KR_TOK_SPACE);
    assert(kr_input_get_binding(&sys, 0, KR_BTN_START, 0) == KR_TOK_P);

    assert(kr_input_get_binding(&sys, 1, KR_BTN_CROSS, 0) == KR_TOK_W);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_CIRCLE, 0) == KR_TOK_S);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_LEFT, 0) == KR_TOK_A);
    assert(kr_input_get_binding(&sys, 1, KR_BTN_RIGHT, 0) == KR_TOK_D);

    /* Deadzone test */
    KrRawPad raw = { .connected = 1, .buttons_mask = 0u, .lx = 0.10f, .ly = 0.0f };
    kr_input_update(&sys, 0, &raw);
    assert(sys.state[0].move_x == 0.0f);

    /* P1 jump edge trigger via Cross */
    raw.buttons_mask = (1u << KR_BTN_CROSS);
    kr_input_update(&sys, 0, &raw);
    assert(sys.state[0].pressed_act & (1u << KR_ACT_JUMP));

    /* Swap A/B: Cross becomes Circle (SLIDE) */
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

    /* Navigate down 3 times to Controls */
    for (int i = 0; i < 3; i++) {
        KrRawPad p = { .connected = 1, .buttons_mask = (1u << KR_BTN_DOWN) };
        kr_input_update(&sys, 0, &p);
        kr_menu_update(&menu, &sys);
        p.buttons_mask = 0u;
        kr_input_update(&sys, 0, &p);
    }
    assert(menu.main_sel == KR_MAIN_CONTROLS);

    /* Enter Controls */
    KrRawPad p = { .connected = 1, .buttons_mask = (1u << KR_BTN_CROSS) };
    kr_input_update(&sys, 0, &p);
    kr_menu_update(&menu, &sys);
    assert(menu.screen == KR_SCREEN_CONTROLS);

    /* Switch to P2 via R1 */
    p.buttons_mask = (1u << KR_BTN_R1);
    kr_input_update(&sys, 0, &p);
    kr_menu_update(&menu, &sys);
    assert(menu.remap_player == 1);

    printf("PASS: test_menu_and_remapper\n");
}

int main(void) {
    test_server_sync_math();
    test_input_defaults_and_swap();
    test_menu_and_remapper();
    printf("ALL KR2 PS3 TESTS PASSED\n");
    return 0;
}
