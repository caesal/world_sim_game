#include "platform/sdl_worldgen_interaction_probe.h"

#ifdef _WIN32

int sdl_worldgen_interaction_probe_run(void) { return 0; }

#else

#include "core/game_state.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_interaction_probe_events.h"
#include "platform/sdl_worldgen_interaction_probe_corrections.h"
#include "platform/sdl_worldgen_interaction_probe_followup.h"
#include "platform/sdl_worldgen_interaction_probe_render_followup.h"
#include "platform/sdl_worldgen_interaction_probe_runtime.h"
#include "platform/sdl_worldgen_interaction_probe_targets.h"
#include "ui/ui_layout.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_random.h"
#include "ui/ui_worldgen_view.h"

#include <stdio.h>
#include <string.h>

static int failures;
static int checks;
static int generator_result = 1;
static int generator_hook_calls;

static void check_value(const char *name, int condition) {
    checks++;
    if (!condition) failures++;
    printf("check\t%s\t%s\n", name, condition ? "PASS" : "FAIL");
}

static int same_target(UiWorldgenControlTarget left,
                       UiWorldgenControlTarget right) {
    return ui_worldgen_interaction_target_equal(left, right);
}

static int center_x(RECT rect) { return (rect.left + rect.right) / 2; }
static int center_y(RECT rect) { return (rect.top + rect.bottom) / 2; }

static void build(RECT client, UiWorldgenPanelLayout *panel) {
    ui_worldgen_view_build(client, side_panel_w, panel);
}

static void lifecycle_and_visibility(RECT client) {
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget preset = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PRESET, 0);
    SdlWorldgenInputDiagnostics input_diag;
    RECT rect;
    int i;
    sdl_worldgen_input_initialize();
    build(client, &panel);
    rect = panel.preset_selector;
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  center_x(rect), center_y(rect));
    check_value("mouse_hover", same_target(
        ui_worldgen_control_state_get()->interaction.hovered, preset));
    sdl_worldgen_input_mouse_down(NULL, NULL, client,
                                  center_x(rect), center_y(rect));
    check_value("mouse_pressed", same_target(
        ui_worldgen_control_state_get()->interaction.pressed, preset));
    sdl_worldgen_input_mouse_up(NULL, NULL, client,
                                panel.panel.left - 20, panel.panel.top + 10);
    check_value("release_outside_clears", ui_worldgen_control_state_get()->
        interaction.pressed.kind == UI_WORLDGEN_CONTROL_NONE);
    sdl_worldgen_input_get_diagnostics(&input_diag);
    check_value("release_outside_counted",
                input_diag.release_outside_cancels == 1);
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        sdl_worldgen_probe_click_target(
            client, NULL, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_TAB, i));
        check_value("tab_click_dispatch",
                    ui_worldgen_control_state_get()->tab ==
                        (UiWorldgenControlTab)i);
    }
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        int wheel;
        ui_worldgen_control_state_set_tab((UiWorldgenControlTab)i);
        ui_worldgen_control_state_set_scroll((UiWorldgenControlTab)i, 0);
        build(client, &panel);
        for (wheel = 0; wheel <= i; wheel++) {
            sdl_worldgen_input_wheel(NULL, client,
                center_x(panel.content_viewport),
                center_y(panel.content_viewport), -1);
        }
    }
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        check_value("independent_tab_scroll",
            ui_worldgen_control_state_get()->scroll_offsets[i] > 0);
    }
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    ui_worldgen_control_state_set_region_category(UI_WORLDGEN_REGION_MEDIUM);
    build(client, &panel);
    rect = panel.hydrology.region_custom_input;
    check_value("hidden_custom_input_inactive",
        sdl_worldgen_input_hit_test(client, center_x(rect), center_y(rect)).kind !=
            UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT);
    rect = (RECT){panel.status.left, panel.footer.top + 1,
                  panel.status.right, panel.footer.top + 4};
    check_value("footer_blocks_content_hit",
        sdl_worldgen_input_hit_test(client, center_x(rect), center_y(rect)).kind ==
            UI_WORLDGEN_CONTROL_NONE);
    panel_tab = PANEL_COUNTRY;
    check_value("inactive_panel_blocks_worldgen",
        sdl_worldgen_input_hit_test(client, center_x(panel.generate_button),
                                    center_y(panel.generate_button)).kind ==
            UI_WORLDGEN_CONTROL_NONE);
    panel_tab = PANEL_WORLD;
}

static void drag_linear(RECT client, UiWorldgenControlTarget target,
                        UiWorldgenConfigField field, const char *name) {
    UiWorldgenPanelLayout panel;
    UiWorldgenCommandDiagnostics before;
    UiWorldgenCommandDiagnostics after;
    RECT hit_rect;
    RECT track;
    char row[96];
    sdl_worldgen_probe_reveal_target(
        client, target, &panel, &hit_rect);
    if (target.kind == UI_WORLDGEN_CONTROL_RELIEF_HANDLE)
        track = panel.physical.relief_baseline;
    else if (target.kind == UI_WORLDGEN_CONTROL_VEGETATION)
        track = panel.climate.vegetation_track;
    else track = panel.hydrology.river_track;
    ui_worldgen_command_core_get_diagnostics(&before);
    sdl_worldgen_input_mouse_down(NULL, NULL, client,
                                  center_x(hit_rect), center_y(hit_rect));
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  track.left, center_y(track));
    snprintf(row, sizeof(row), "%s_left", name);
    check_value(row, ui_worldgen_config_get_field(field) == 0);
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
        (track.left + track.right - 1) / 2, center_y(track));
    snprintf(row, sizeof(row), "%s_mid", name);
    check_value(row, ui_worldgen_config_get_field(field) >= 49 &&
                     ui_worldgen_config_get_field(field) <= 51);
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  track.right - 1, center_y(track));
    snprintf(row, sizeof(row), "%s_right", name);
    check_value(row, ui_worldgen_config_get_field(field) == 100);
    sdl_worldgen_input_mouse_up(NULL, NULL, client, -20, -20);
    snprintf(row, sizeof(row), "%s_release_clears", name);
    check_value(row, ui_worldgen_control_state_get()->interaction.dragging.kind ==
                         UI_WORLDGEN_CONTROL_NONE &&
                     ui_worldgen_control_state_get()->interaction.pressed.kind ==
                         UI_WORLDGEN_CONTROL_NONE);
    ui_worldgen_command_core_get_diagnostics(&after);
    snprintf(row, sizeof(row), "%s_no_generate", name);
    check_value(row, after.generator_calls == before.generator_calls);
}

static UiWorldgenPoint corner_value(int index) {
    const UiWorldgenClimateCorners *corners =
        &ui_worldgen_control_state_get()->climate_corners;
    if (index == 0) return corners->top_left;
    if (index == 1) return corners->top_right;
    if (index == 2) return corners->bottom_right;
    return corners->bottom_left;
}

static void drag_controls(RECT client) {
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget target;
    UiWorldgenPoint point;
    RECT hit_rect;
    RECT plot;
    int i;
    sdl_worldgen_input_initialize();
    ui_worldgen_command_core_reset_diagnostics();
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    target = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0);
    sdl_worldgen_probe_reveal_target(
        client, target, &panel, &hit_rect);
    plot = panel.physical.xy_plot;
    sdl_worldgen_input_mouse_down(NULL, NULL, client,
                                  center_x(hit_rect), center_y(hit_rect));
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  plot.left, plot.bottom - 1);
    check_value("xy_min", ui_worldgen_config_get_field(
                    UI_WORLDGEN_FIELD_CONTINENT) == 0 &&
                ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_OCEAN) == 0);
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  center_x(plot), center_y(plot));
    check_value("xy_mid", ui_worldgen_config_get_field(
                    UI_WORLDGEN_FIELD_CONTINENT) >= 49 &&
                ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_OCEAN) >= 49);
    sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                  plot.right - 1, plot.top);
    check_value("xy_max", ui_worldgen_config_get_field(
                    UI_WORLDGEN_FIELD_CONTINENT) == 100 &&
                ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_OCEAN) == 100);
    sdl_worldgen_input_mouse_up(NULL, NULL, client, -20, -20);
    check_value("xy_release_clears",
        ui_worldgen_control_state_get()->interaction.dragging.kind ==
            UI_WORLDGEN_CONTROL_NONE);
    drag_linear(client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_RELIEF_HANDLE, 0), UI_WORLDGEN_FIELD_RELIEF,
        "relief");
    drag_linear(client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_RELIEF_HANDLE, 1),
        UI_WORLDGEN_FIELD_BIAS_MOUNTAIN, "mountain");
    ui_worldgen_control_state_apply_balanced();
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_CLIMATE);
    for (i = 0; i < UI_WORLDGEN_CLIMATE_CORNER_COUNT; i++) {
        int sx = (i == 0 || i == 3) ? -1 : 1;
        int sy = (i == 0 || i == 1) ? 1 : -1;
        target = ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_CLIMATE_CORNER, i);
        sdl_worldgen_probe_reveal_target(
            client, target, &panel, &hit_rect);
        plot = panel.climate.plot;
        sdl_worldgen_input_mouse_down(NULL, NULL, client,
                                      center_x(hit_rect), center_y(hit_rect));
        sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                      center_x(plot), center_y(plot));
        point = corner_value(i);
        check_value("climate_mid", point.x >= -1 && point.x <= 1 &&
                                      point.y >= -1 && point.y <= 1);
        sdl_worldgen_input_mouse_move(NULL, NULL, client,
            sx < 0 ? plot.left : plot.right - 1,
            sy > 0 ? plot.top : plot.bottom - 1);
        point = corner_value(i);
        check_value("climate_endpoint", point.x == sx * 50 &&
                                           point.y == sy * 50);
        sdl_worldgen_input_mouse_up(NULL, NULL, client, -20, -20);
        check_value("climate_release_clears",
            ui_worldgen_control_state_get()->interaction.dragging.kind ==
                UI_WORLDGEN_CONTROL_NONE);
        ui_worldgen_control_state_apply_balanced();
    }
    drag_linear(client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_VEGETATION, 0), UI_WORLDGEN_FIELD_VEGETATION,
        "vegetation");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    drag_linear(client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_RIVER_DENSITY,
        UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT),
        UI_WORLDGEN_FIELD_BIAS_WETLAND, "river");
}

static int probe_generator(void *context) {
    (void)context;
    generator_hook_calls++;
    return generator_result;
}

static void command_checks(RECT client) {
    UiWorldgenCommandDiagnostics diag;
    UiWorldgenEffectiveConfig random_before;
    UiWorldgenEffectiveConfig random_after;
    SdlMapRenderer map;
    int original_size;
    int target_size;
    memset(&map, 0, sizeof(map));
    sdl_worldgen_input_initialize();
    ui_worldgen_command_core_reset_diagnostics();
    sdl_worldgen_input_set_generate_hook_for_tests(probe_generator);
    generator_hook_calls = 0;
    generator_result = 1;
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0));
    sdl_worldgen_input_text(NULL, client, "31");
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0));
    ui_worldgen_command_core_get_diagnostics(&diag);
    check_value("generate_click_once", diag.generate_commands == 1 &&
        diag.generator_calls == 1 && diag.successful_generations == 1 &&
        generator_hook_calls == 1 && map.dirty == 1 &&
        ui_worldgen_config_get_field(
            UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 31 &&
        !sdl_worldgen_form_active());
    map.dirty = 0;
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0));
    sdl_worldgen_input_text(NULL, client, "26");
    sdl_worldgen_input_key(
        NULL, &map, client, SDLK_F5, SDL_KMOD_NONE);
    ui_worldgen_command_core_get_diagnostics(&diag);
    check_value("f5_same_lifecycle_once", diag.generate_commands == 2 &&
        diag.generator_calls == 2 && diag.successful_generations == 2 &&
        generator_hook_calls == 2 && map.dirty == 1 &&
        ui_worldgen_config_get_field(
            UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 26);
    generator_result = 0;
    sdl_worldgen_input_key(
        NULL, &map, client, SDLK_F5, SDL_KMOD_NONE);
    ui_worldgen_command_core_get_diagnostics(&diag);
    check_value("generate_failure_state", diag.generate_commands == 3 &&
        diag.generator_calls == 3 && generator_hook_calls == 3 &&
        ui_worldgen_control_state_get()->generation_failed);
    original_size = ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_PENDING_MAP_SIZE);
    target_size = (original_size + 1) % MAP_SIZE_COUNT;
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_MAP_SIZE, target_size));
    check_value("map_size_deferred_config",
        ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_PENDING_MAP_SIZE) ==
            target_size);
    ui_worldgen_config_read(&random_before);
    ui_worldgen_random_validation_set_state(0xabcdef01u);
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_DICE, 0));
    ui_worldgen_config_read(&random_after);
    check_value("dice_changes_config",
        ui_worldgen_config_signature(&random_before) !=
            ui_worldgen_config_signature(&random_after));
    sdl_worldgen_probe_click_target(
        client, &map, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_RESET, 0));
    ui_worldgen_config_read(&random_after);
    check_value("reset_restores_balanced",
                ui_worldgen_config_is_balanced(&random_after));
    ui_worldgen_command_core_get_diagnostics(&diag);
    check_value("config_commands_deferred", diag.generator_calls == 3 &&
        generator_hook_calls == 3 && diag.dice_commands == 1 &&
        diag.reset_commands == 1);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
}

static void focus_target(RECT client, UiWorldgenControlTarget target) {
    check_value("focus_click", sdl_worldgen_probe_click_target(
        client, NULL, target) &&
        sdl_worldgen_form_active());
}

static void text_checks(RECT client) {
    UiWorldgenControlTarget initial = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0);
    UiWorldgenControlTarget custom = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0);
    UiWorldgenControlTarget name = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME);
    UiWorldgenControlTarget symbol = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_SYMBOL);
    sdl_worldgen_input_initialize();
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    focus_target(client, initial);
    sdl_worldgen_input_text(NULL, client, "0");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    check_value("initial_zero", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 0);
    focus_target(client, initial);
    sdl_worldgen_input_text(NULL, client, "31");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_BACKSPACE, SDL_KMOD_NONE);
    sdl_worldgen_input_text(NULL, client, "1");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_TAB, SDL_KMOD_NONE);
    check_value("initial_31_backspace_tab", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 31);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    focus_target(client, initial);
    sdl_worldgen_input_text(NULL, client, "200");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    check_value("initial_200", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 200);
    focus_target(client, initial);
    sdl_worldgen_input_text(NULL, client, "invalid");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    check_value("initial_invalid_fallback", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 200);
    focus_target(client, initial);
    sdl_worldgen_input_text(NULL, client, "9999");
    check_value("initial_overflow_truncated",
        strcmp(sdl_worldgen_form_field_text(SDL_FORM_INITIAL), "999") == 0);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    check_value("initial_overflow_clamped", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == MAX_CIVS);
    ui_worldgen_control_state_set_region_category(UI_WORLDGEN_REGION_CUSTOM);
    focus_target(client, custom);
    sdl_worldgen_input_text(NULL, client, "49");
    check_value("custom_stays_focused_while_editing",
        sdl_worldgen_form_active_field() == SDL_FORM_REGION_CUSTOM);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    check_value("custom_region_commit", ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_REGION_SIZE) == 49);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    focus_target(client, name);
    sdl_worldgen_input_text(NULL, client, "Realm");
    sdl_worldgen_input_text(NULL, client, "中文");
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_BACKSPACE, SDL_KMOD_NONE);
    check_value("utf8_text_and_backspace",
        strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME), "Realm中") == 0);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_RETURN, SDL_KMOD_NONE);
    focus_target(client, symbol);
    sdl_worldgen_input_text(NULL, client, "Z");
    sdl_worldgen_input_text(NULL, client, "Q");
    check_value("symbol_one_character_limit",
        strcmp(sdl_worldgen_form_field_text(SDL_FORM_SYMBOL), "Z") == 0);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_BACKSPACE, SDL_KMOD_NONE);
    sdl_worldgen_input_text(NULL, client, "Q");
    check_value("symbol_replace_after_backspace",
        strcmp(sdl_worldgen_form_field_text(SDL_FORM_SYMBOL), "Q") == 0);
    sdl_worldgen_input_key(
        NULL, NULL, client, SDLK_ESCAPE, SDL_KMOD_NONE);
    check_value("escape_clears_focus", !sdl_worldgen_form_active());
}

int sdl_worldgen_interaction_probe_run(void) {
    RECT large = {0, 0, 1280, 820};
    RECT compact = {0, 0, 853, 768};
    failures = 0;
    checks = 0;
    panel_tab = PANEL_WORLD;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    side_panel_collapsed = 0;
    pause_menu_open = 0;
    ui_side_panel_apply_state(large);
    sdl_worldgen_probe_clip(&checks, &failures);
    sdl_worldgen_input_initialize();
    sdl_worldgen_probe_target_matrix(
        large, "1280x820", &checks, &failures);
    sdl_worldgen_input_initialize();
    sdl_worldgen_probe_target_matrix(
        compact, "853x768", &checks, &failures);
    sdl_worldgen_probe_action_matrix(large, &checks, &failures);
    lifecycle_and_visibility(large);
    drag_controls(large);
    command_checks(large);
    text_checks(large);
    sdl_worldgen_interaction_probe_events_run(&checks, &failures);
    sdl_worldgen_interaction_probe_corrections_run(&checks, &failures);
    sdl_worldgen_interaction_probe_followup_run(&checks, &failures);
    sdl_worldgen_interaction_probe_render_followup_run(&checks, &failures);
    sdl_worldgen_interaction_probe_runtime_run(&checks, &failures);
    printf("worldgen_interaction_probe\tchecks=%d\tfailures=%d\tresult=%s\n",
           checks, failures, failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

#endif
