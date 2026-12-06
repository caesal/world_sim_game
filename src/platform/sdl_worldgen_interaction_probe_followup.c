#include "platform/sdl_worldgen_interaction_probe_followup.h"

#ifdef _WIN32

void sdl_worldgen_interaction_probe_followup_run(
    int *checks, int *failures) {
    (void)checks;
    (void)failures;
}

#else

#include "core/game_state.h"
#include "platform/sdl_input.h"
#include "platform/sdl_worldgen_focus.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_interaction_probe_targets.h"
#include "platform/sdl_worldgen_probe_harness.h"
#include "ui/color_picker.h"
#include "ui/pause_menu.h"
#include "ui/ui_layout.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_view.h"

#include <stdio.h>
#include <string.h>

static int hook_calls;

static void record(const char *name, int pass,
                   int *checks, int *failures) {
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\tfollowup_%s\t%s\n", name, pass ? "PASS" : "FAIL");
}

static int generate_hook(void *context) {
    (void)context;
    hook_calls++;
    return 1;
}

static void reset_ui(SdlWorldgenProbeHarness *harness, int use_hook) {
    panel_tab = PANEL_WORLD;
    side_panel_collapsed = 0;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    pause_menu_open = 0;
    if (color_picker_active()) color_picker_close();
    ui_map_view_reset();
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_input_bind_runtime(
        use_hook ? NULL : &harness->progress, &harness->text);
    sdl_worldgen_input_set_generate_hook_for_tests(
        use_hook ? generate_hook : NULL);
    ui_worldgen_command_core_reset_diagnostics();
    hook_calls = 0;
}

static void focus_name(SdlWorldgenProbeHarness *harness) {
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME), NULL);
}

static void shortcut_case(SdlWorldgenProbeHarness *harness,
                          SDL_Keycode key, int active, int repeat,
                          const char *name, int *checks, int *failures) {
    UiWorldgenCommandDiagnostics command;
    reset_ui(harness, 1);
    harness->map.dirty = 0;
    if (active) {
        focus_name(harness);
        sdl_worldgen_probe_dispatch_text(harness, "Shortcut");
    }
    sdl_worldgen_probe_dispatch_key(
        harness, key, SDL_KMOD_NONE, repeat);
    ui_worldgen_command_core_get_diagnostics(&command);
    if (repeat || key == SDLK_R) {
        record(name, hook_calls == 0 && command.generate_commands == 0 &&
               command.generator_calls == 0 && !harness->map.dirty &&
               sdl_worldgen_form_active() == active,
               checks, failures);
    } else {
        record(name, hook_calls == 1 && command.generate_commands == 1 &&
               command.generator_calls == 1 &&
               command.successful_generations == 1 &&
               harness->map.dirty && !sdl_worldgen_form_active(),
               checks, failures);
    }
}

static void prepare_editor(SdlWorldgenProbeHarness *harness) {
    reset_ui(harness, 1);
    focus_name(harness);
    sdl_worldgen_probe_dispatch_text(harness, "ABCD");
}

static void r_text_case(SdlWorldgenProbeHarness *harness,
                        int *checks, int *failures) {
    const SdlSingleLineEditor *editor;
    UiWorldgenCommandDiagnostics command;
    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_LEFT, SDL_KMOD_SHIFT, 0);
    sdl_worldgen_probe_dispatch_editing(harness, "compose", 2, 3);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_R, SDL_KMOD_NONE, 0);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("r_keydown_preserves_name_editor",
           sdl_worldgen_form_active_field() == SDL_FORM_NAME &&
           SDL_TextInputActive(harness->window) && editor &&
           editor->caret == 3 && editor->anchor == 4 &&
           strcmp(editor->preedit, "compose") == 0 &&
           editor->preedit_start == 2 && editor->preedit_length == 3 &&
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME), "ABCD") == 0,
           checks, failures);
    sdl_worldgen_probe_dispatch_text(harness, "r");
    record("r_text_replaces_selection",
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME), "ABCr") == 0,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_R, SDL_KMOD_NONE, 1);
    sdl_worldgen_probe_dispatch_text(harness, "r");
    ui_worldgen_command_core_get_diagnostics(&command);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("r_repeat_inserts_text_without_generation",
           sdl_worldgen_form_active_field() == SDL_FORM_NAME && editor &&
           editor->caret == 5 && editor->anchor == 5 && !editor->preedit[0] &&
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME), "ABCrr") == 0 &&
           !hook_calls && !command.generate_commands && !command.generator_calls,
           checks, failures);
}

static void generate_release_outside(SdlWorldgenProbeHarness *harness,
                                     int *checks, int *failures) {
    UiWorldgenPanelLayout panel;
    UiWorldgenCommandDiagnostics command;
    SdlWorldgenInputDiagnostics before;
    SdlWorldgenInputDiagnostics after;
    RECT generate;
    reset_ui(harness, 1);
    if (!sdl_worldgen_probe_reveal_target(harness->client,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0),
        &panel, &generate)) {
        record("generate_release_outside_visible_target", 0, checks, failures);
        return;
    }
    sdl_worldgen_input_get_diagnostics(&before);
    sdl_worldgen_probe_dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_DOWN,
        (generate.left + generate.right) / 2,
        (generate.top + generate.bottom) / 2);
    sdl_worldgen_probe_dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, 20, 100);
    sdl_worldgen_input_get_diagnostics(&after);
    ui_worldgen_command_core_get_diagnostics(&command);
    record("generate_release_outside_no_command",
           after.release_outside_cancels == before.release_outside_cancels + 1 &&
           !hook_calls && !command.generate_commands && !command.generator_calls,
           checks, failures);
}

static void editor_repeat_cases(SdlWorldgenProbeHarness *harness,
                                int *checks, int *failures) {
    const SdlSingleLineEditor *editor;
    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_HOME, SDL_KMOD_NONE, 1);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("repeat_home", editor && editor->caret == 0,
           checks, failures);

    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_HOME, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_END, SDL_KMOD_NONE, 1);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("repeat_end", editor && editor->caret == 4,
           checks, failures);

    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_LEFT, SDL_KMOD_NONE, 1);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("repeat_left", editor && editor->caret == 3,
           checks, failures);

    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_HOME, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_RIGHT, SDL_KMOD_NONE, 1);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("repeat_right", editor && editor->caret == 1,
           checks, failures);

    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_BACKSPACE, SDL_KMOD_NONE, 1);
    record("repeat_backspace", strcmp(
               sdl_worldgen_form_field_text(SDL_FORM_NAME), "ABC") == 0,
           checks, failures);

    prepare_editor(harness);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_HOME, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_DELETE, SDL_KMOD_NONE, 1);
    record("repeat_delete", strcmp(
               sdl_worldgen_form_field_text(SDL_FORM_NAME), "BCD") == 0,
           checks, failures);
}

static void shortcut_matrix(SdlWorldgenProbeHarness *harness,
                            int *checks, int *failures) {
    shortcut_case(harness, SDLK_F5, 0, 0, "inactive_f5_once",
                  checks, failures);
    shortcut_case(harness, SDLK_R, 0, 0, "inactive_r_no_generate",
                  checks, failures);
    shortcut_case(harness, SDLK_F5, 1, 0, "active_f5_once",
                  checks, failures);
    shortcut_case(harness, SDLK_R, 1, 0, "active_r_no_generate",
                  checks, failures);
    shortcut_case(harness, SDLK_F5, 0, 1, "inactive_repeat_f5_blocked",
                  checks, failures);
    shortcut_case(harness, SDLK_R, 0, 1, "inactive_repeat_r_no_generate",
                  checks, failures);
    shortcut_case(harness, SDLK_F5, 1, 1, "active_repeat_f5_blocked",
                  checks, failures);
    shortcut_case(harness, SDLK_R, 1, 1, "active_repeat_r_no_generate",
                  checks, failures);
    editor_repeat_cases(harness, checks, failures);
    r_text_case(harness, checks, failures);
    generate_release_outside(harness, checks, failures);
}

static void prepare_lifecycle(SdlWorldgenProbeHarness *harness) {
    reset_ui(harness, 1);
    focus_name(harness);
    sdl_worldgen_probe_dispatch_editing(harness, "compose", 2, 3);
}

static void prime_pointer_state(void) {
    UiWorldgenControlTarget target = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0);
    ui_worldgen_control_state_set_hovered(target);
    ui_worldgen_control_state_begin_drag(target);
    sdl_worldgen_focus_validation_set_capture_owned(1);
    dragging_map = 1;
    dragging_panel = 1;
    dragging_slider = 0;
    map_interaction_preview = 1;
    hover_x = 400;
    hover_y = 300;
}

static int pointer_state_clear(int hover_clear) {
    const UiWorldgenInteractionState *state =
        &ui_worldgen_control_state_get()->interaction;
    int clear = state->pressed.kind == UI_WORLDGEN_CONTROL_NONE &&
        state->dragging.kind == UI_WORLDGEN_CONTROL_NONE &&
        !sdl_worldgen_focus_capture_owned() && !dragging_map &&
        !dragging_panel && dragging_slider < 0 &&
        !map_interaction_preview;
    if (hover_clear) {
        clear = clear && state->hovered.kind == UI_WORLDGEN_CONTROL_NONE &&
            hover_x < 0 && hover_y < 0;
    }
    return clear;
}

static void reconcile_one(SdlWorldgenProbeHarness *harness, Uint32 type,
                          int data1, int data2,
                          SdlInputGenerationLifecycle *lifecycle) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.window.windowID = SDL_GetWindowID(harness->window);
    event.window.data1 = data1;
    event.window.data2 = data2;
    sdl_input_generation_lifecycle_reset(lifecycle);
    sdl_input_generation_lifecycle_note(
        lifecycle, harness->window, &event);
    sdl_input_generation_lifecycle_reconcile(
        harness->window, &harness->map, lifecycle);
}

static void lifecycle_cases(SdlWorldgenProbeHarness *harness,
                            int *checks, int *failures) {
    SdlInputGenerationLifecycle lifecycle;
    const SdlSingleLineEditor *editor;
    UiWorldgenPanelLayout panel;
    SDL_Rect text_area;
    RECT active = {0, 0, 0, 0};
    RECT client;
    RECT viewport;
    MapLayout map_layout;
    int active_ok;
    int area_ok;
    int cursor = 0;
    int logical_w;
    int logical_h;

    prepare_lifecycle(harness);
    prime_pointer_state();
    color_picker_open_setup(selected_civ_color);
    color_picker_mouse_down(NULL, harness->client, 540, 360);
    reconcile_one(harness, SDL_EVENT_WINDOW_FOCUS_LOST, 0, 0, &lifecycle);
    record("focus_loss_full_cleanup", pointer_state_clear(1) &&
           !sdl_worldgen_form_active() &&
           !SDL_TextInputActive(harness->window) &&
           !color_picker_mouse_up(NULL), checks, failures);
    color_picker_close();

    prepare_lifecycle(harness);
    prime_pointer_state();
    reconcile_one(harness, SDL_EVENT_WINDOW_MOUSE_LEAVE, 0, 0, &lifecycle);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("mouse_leave_retains_editor", pointer_state_clear(1) &&
           editor && strcmp(editor->preedit, "compose") == 0 &&
           SDL_TextInputActive(harness->window), checks, failures);

    prepare_lifecycle(harness);
    prime_pointer_state();
    hook_calls = 0;
    reconcile_one(harness, SDL_EVENT_MOUSE_BUTTON_UP, 0, 0, &lifecycle);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("mouse_up_cancels_without_activation", pointer_state_clear(0) &&
           editor && strcmp(editor->preedit, "compose") == 0 &&
           SDL_TextInputActive(harness->window) && hook_calls == 0,
           checks, failures);

    prepare_lifecycle(harness);
    map_zoom_percent = 200;
    map_view_auto_centered = 0;
    map_offset_x = 100000;
    map_offset_y = -100000;
    SDL_SetWindowSize(harness->window, 853, 768);
    SDL_FlushEvents(SDL_EVENT_WINDOW_FIRST, SDL_EVENT_WINDOW_LAST);
    memset(&lifecycle, 0, sizeof(lifecycle));
    {
        SDL_Event event;
        memset(&event, 0, sizeof(event));
        event.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
        event.window.windowID = SDL_GetWindowID(harness->window);
        event.window.data1 = 1706;
        event.window.data2 = 1536;
        sdl_input_generation_lifecycle_note(
            &lifecycle, harness->window, &event);
    }
    logical_w = lifecycle.width;
    logical_h = lifecycle.height;
    sdl_input_generation_lifecycle_reconcile(
        harness->window, &harness->map, &lifecycle);
    client = (RECT){0, 0, logical_w, logical_h};
    ui_worldgen_view_build(client, side_panel_w, &panel);
    memset(&text_area, 0, sizeof(text_area));
    map_layout = get_map_layout(client);
    viewport = get_map_viewport_rect(client);
    active_ok = sdl_worldgen_form_active_rect(&panel, &active);
    area_ok = SDL_GetTextInputArea(
        harness->window, &text_area, &cursor);
    printf("metric\tfollowup_resize\tlogical=%dx%d active=%d "
           "area=%d rect=%d,%d,%d,%d input=%d,%d,%d,%d\n",
           logical_w, logical_h, active_ok, area_ok,
           active.left, active.top, active.right, active.bottom,
           text_area.x, text_area.y, text_area.w, text_area.h);
    record("pixel_resize_uses_logical_dimensions",
           logical_w == 853 && logical_h == 768,
           checks, failures);
    record("pixel_resize_updates_text_geometry",
           active_ok && area_ok &&
           text_area.x == active.left && text_area.y == active.top &&
           text_area.w == active.right - active.left &&
           text_area.h == active.bottom - active.top,
           checks, failures);
    record("pixel_resize_clamps_map",
           map_layout.map_x + map_layout.draw_w >= viewport.left + 48 &&
           map_layout.map_x <= viewport.right - 48 &&
           map_layout.map_y + map_layout.draw_h >= viewport.top + 48 &&
           map_layout.map_y <= viewport.bottom - 48,
           checks, failures);
    harness->client = client;
    sdl_worldgen_probe_harness_resize(harness, 1280, 820);
}

static void observe_toolbar_routes(SdlWorldgenProbeHarness *harness) {
    const struct {
        const char *name;
        int panel;
        int debug;
        int collapsed;
    } states[] = {
        {"world", PANEL_WORLD, DEBUG_SUBTAB_MAP_LOG, 0},
        {"country", PANEL_COUNTRY, DEBUG_SUBTAB_MAP_LOG, 0},
        {"debug_map_log", PANEL_DEBUG, DEBUG_SUBTAB_MAP_LOG, 0},
        {"debug_performance", PANEL_DEBUG, DEBUG_SUBTAB_PERFORMANCE_SYSTEM, 0},
        {"collapsed_world", PANEL_WORLD, DEBUG_SUBTAB_MAP_LOG, 1},
    };
    int initial_mode = display_mode;
    int initial_debug = debug_subtab;
    size_t state;
    int mode;
    for (state = 0; state < sizeof(states) / sizeof(states[0]); state++) {
        reset_ui(harness, 1);
        panel_tab = states[state].panel;
        debug_subtab = states[state].debug;
        side_panel_collapsed = states[state].collapsed;
        ui_side_panel_apply_state(harness->client);
        for (mode = 0; mode < MAP_DISPLAY_MODE_COUNT; mode++) {
            RECT button = get_mode_button_rect(harness->client, mode);
            int x = (button.left + button.right) / 2;
            int y = (button.top + button.bottom) / 2;
            display_mode = MAP_DISPLAY_MODES[(mode + 1) % MAP_DISPLAY_MODE_COUNT];
            sdl_worldgen_probe_dispatch_button(
                harness, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
            sdl_worldgen_probe_dispatch_button(
                harness, SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            printf("observation\ttoolbar\t%s\t%s\t%d,%d\t%s\n",
                   states[state].name, MAP_DISPLAY_NAMES[mode], x, y,
                   display_mode == MAP_DISPLAY_MODES[mode] ? "changed" : "ignored");
        }
    }
    reset_ui(harness, 0);
    debug_subtab = initial_debug;
    display_mode = initial_mode;
}

void sdl_worldgen_interaction_probe_followup_run(
    int *checks, int *failures) {
    SdlWorldgenProbeHarness harness;
    if (!checks || !failures) return;
    if (!sdl_worldgen_probe_harness_init(&harness, 1280, 820)) {
        record("harness_init", 0, checks, failures);
        return;
    }
    shortcut_matrix(&harness, checks, failures);
    lifecycle_cases(&harness, checks, failures);
    observe_toolbar_routes(&harness);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    sdl_worldgen_probe_harness_shutdown(&harness);
}

#endif
