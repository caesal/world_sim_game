#include "platform/sdl_worldgen_interaction_probe_events.h"

#ifdef _WIN32

void sdl_worldgen_interaction_probe_events_run(
    int *checks, int *failures) {
    (void)checks;
    (void)failures;
}

#else

#include "core/game_state.h"
#include "platform/sdl_single_line_editor.h"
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
    printf("check\tevent_%s\t%s\n", name, pass ? "PASS" : "FAIL");
}

static int probe_hook(void *context) {
    (void)context;
    hook_calls++;
    return 1;
}

static void reset_ui(SdlWorldgenProbeHarness *harness) {
    panel_tab = PANEL_WORLD;
    side_panel_collapsed = 0;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    pause_menu_open = 0;
    if (color_picker_active()) color_picker_close();
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    sdl_worldgen_input_set_generate_hook_for_tests(probe_hook);
}

static int focused_editor_count(void) {
    int count = 0;
    int index;
    if (sdl_worldgen_form_editor_state(SDL_FORM_INITIAL)) count++;
    if (sdl_worldgen_form_editor_state(SDL_FORM_REGION_CUSTOM)) count++;
    if (sdl_worldgen_form_editor_state(SDL_FORM_NAME)) count++;
    if (sdl_worldgen_form_editor_state(SDL_FORM_SYMBOL)) count++;
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++) {
        if (sdl_worldgen_form_editor_state(
                (SdlWorldgenField)(SDL_FORM_METRIC_BASE + index))) count++;
    }
    return count;
}

static int dispatch_control(SdlWorldgenProbeHarness *harness,
                            UiWorldgenControlTarget target,
                            const char *name,
                            int *checks, int *failures) {
    SdlWorldgenInputDiagnostics before;
    SdlWorldgenInputDiagnostics after;
    int ok;
    sdl_worldgen_input_get_diagnostics(&before);
    ok = sdl_worldgen_probe_dispatch_target(harness, target, NULL);
    sdl_worldgen_input_get_diagnostics(&after);
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_COLOR &&
        color_picker_active()) color_picker_close();
    record(name, ok && after.mouse_downs == before.mouse_downs + 1,
           checks, failures);
    return ok;
}

static void target_matrix(SdlWorldgenProbeHarness *harness,
                          const char *size_name,
                          int *checks, int *failures) {
    char name[96];
    int i;
#define CLICK(kind, index, suffix) do { \
    snprintf(name, sizeof(name), "%s_%s", size_name, suffix); \
    dispatch_control(harness, ui_worldgen_interaction_target(kind, index), \
                     name, checks, failures); \
} while (0)
    CLICK(UI_WORLDGEN_CONTROL_PRESET, 0, "preset");
    CLICK(UI_WORLDGEN_CONTROL_DICE, 0, "dice");
    CLICK(UI_WORLDGEN_CONTROL_RESET, 0, "reset");
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_tab_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_TAB, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0, "generate");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    for (i = 0; i < MAP_SIZE_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_map_size_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_MAP_SIZE, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0, "xy");
    for (i = 0; i < UI_WORLDGEN_PANEL_RELIEF_HANDLE_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_relief_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_RELIEF_HANDLE, i), name, checks, failures);
    }
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_CLIMATE);
    for (i = 0; i < UI_WORLDGEN_CLIMATE_CORNER_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_climate_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_CLIMATE_CORNER, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_VEGETATION, 0, "vegetation");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    for (i = 0; i < UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_river_slot_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_RIVER_DENSITY, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_RIVER_DENSITY,
          UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT, "river_slider");
    for (i = 0; i < UI_WORLDGEN_REGION_PRESET_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_region_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CATEGORY, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_REGION_CATEGORY, UI_WORLDGEN_REGION_CUSTOM,
          "region_custom");
    CLICK(UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0, "region_input");
    CLICK(UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0, "initial");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    for (i = 0; i < 3; i++) {
        snprintf(name, sizeof(name), "%s_legacy_random_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, i), name, checks, failures);
    }
    for (i = WORLD_SLIDER_OCEAN; i <= UI_SLIDER_REGION_SIZE; i++) {
        snprintf(name, sizeof(name), "%s_legacy_slider_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_SLIDER, i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_LEGACY_COLOR, 0, "legacy_color");
    CLICK(UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0, "legacy_initial");
    CLICK(UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME, "name");
    CLICK(UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_SYMBOL, "symbol");
    for (i = 0; i < WORLDGEN_CORE_METRIC_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_metric_%d", size_name, i);
        dispatch_control(harness, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD,
            SDL_FORM_METRIC_BASE + i), name, checks, failures);
    }
    CLICK(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
          SDL_WORLDGEN_FORM_ACTION_ADD, "add");
    CLICK(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
          SDL_WORLDGEN_FORM_ACTION_APPLY, "apply");
#undef CLICK
}

static void focus_and_ime(SdlWorldgenProbeHarness *harness,
                          int *checks, int *failures) {
    UiWorldgenControlTarget initial = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0);
    UiWorldgenControlTarget name = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME);
    const SdlSingleLineEditor *editor;
    size_t start;
    size_t end;
    reset_ui(harness);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, initial, NULL);
    record("focus_single_initial", focused_editor_count() == 1 &&
           sdl_worldgen_form_active_field() == SDL_FORM_INITIAL,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_TAB, SDL_KMOD_NONE, 0);
    record("tab_visual_next", focused_editor_count() == 1 &&
           sdl_worldgen_form_active_field() == SDL_FORM_NAME,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_TAB, SDL_KMOD_SHIFT, 0);
    record("shift_tab_visual_previous", focused_editor_count() == 1 &&
           sdl_worldgen_form_active_field() == SDL_FORM_INITIAL,
           checks, failures);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    sdl_worldgen_probe_dispatch_editing(harness, "zhongwen", 5, 3);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("preedit_separate", editor &&
           strcmp(editor->preedit, "zhongwen") == 0 &&
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "New Realm") == 0, checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_W, SDL_KMOD_NONE, 0);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("ordinary_key_preserves_composition", editor &&
           strcmp(editor->preedit, "zhongwen") == 0 &&
           editor->preedit_start == 5 && editor->preedit_length == 3 &&
           editor->caret == 9 && editor->anchor == 0 &&
           focused_editor_count() == 1 &&
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "New Realm") == 0, checks, failures);
    sdl_worldgen_probe_dispatch_text(
        harness, "A\xE4\xB8\xAD\xE6\x96\x87" "B");
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("committed_chinese_utf8", editor && !editor->preedit[0] &&
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "A\xE4\xB8\xAD\xE6\x96\x87" "B") == 0,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_HOME, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_RIGHT, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_RIGHT, SDL_KMOD_SHIFT, 0);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    sdl_single_line_editor_selection(editor, &start, &end);
    record("caret_utf8_selection", editor && start == 1 && end == 4,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_DELETE, SDL_KMOD_NONE, 0);
    record("delete_utf8_codepoint",
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "A\xE6\x96\x87" "B") == 0, checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_END, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_BACKSPACE, SDL_KMOD_NONE, 0);
    record("backspace_utf8_boundary",
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "A\xE6\x96\x87") == 0, checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_A, SDL_KMOD_GUI, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_C, SDL_KMOD_GUI, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_X, SDL_KMOD_GUI, 0);
    record("command_cut_selection",
           !sdl_worldgen_form_field_text(SDL_FORM_NAME)[0],
           checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_V, SDL_KMOD_GUI, 0);
    record("command_copy_paste",
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME),
                  "A\xE6\x96\x87") == 0, checks, failures);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    sdl_worldgen_probe_dispatch_editing(harness, "cancel", 2, 2);
    sdl_worldgen_probe_dispatch_window(harness, SDL_EVENT_WINDOW_FOCUS_LOST);
    record("focus_loss_cleanup", !sdl_worldgen_form_active() && editor &&
           !editor->preedit[0] && focused_editor_count() == 0,
           checks, failures);
}

static void pointer_and_modal_cleanup(SdlWorldgenProbeHarness *harness,
                                      int *checks, int *failures) {
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget preset = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PRESET, 0);
    UiWorldgenControlTarget name = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME);
    RECT rect;
    RECT handle;
    SdlWorldgenInputDiagnostics before;
    SdlWorldgenInputDiagnostics after;
    reset_ui(harness);
    sdl_worldgen_probe_reveal_target(harness->client, preset, &panel, &rect);
    sdl_worldgen_probe_dispatch_motion(
        harness, (rect.left + rect.right) / 2,
        (rect.top + rect.bottom) / 2);
    sdl_worldgen_probe_dispatch_window(harness, SDL_EVENT_WINDOW_MOUSE_LEAVE);
    record("mouse_leave_hover_cleanup",
           ui_worldgen_control_state_get()->interaction.hovered.kind ==
               UI_WORLDGEN_CONTROL_NONE, checks, failures);
    sdl_worldgen_input_get_diagnostics(&before);
    sdl_worldgen_probe_dispatch_button(harness,
        SDL_EVENT_MOUSE_BUTTON_DOWN, (rect.left + rect.right) / 2,
        (rect.top + rect.bottom) / 2);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_UP, 20, 100);
    sdl_worldgen_input_get_diagnostics(&after);
    record("release_outside_cleanup",
           after.release_outside_cancels ==
               before.release_outside_cancels + 1 &&
           ui_worldgen_control_state_get()->interaction.pressed.kind ==
               UI_WORLDGEN_CONTROL_NONE, checks, failures);
    sdl_worldgen_probe_dispatch_button(harness,
        SDL_EVENT_MOUSE_BUTTON_DOWN, (rect.left + rect.right) / 2,
        (rect.top + rect.bottom) / 2);
    SDL_CaptureMouse(false);
    sdl_worldgen_focus_validation_set_capture_result(-1);
    sdl_worldgen_focus_validation_set_capture_owned(1);
    sdl_worldgen_probe_dispatch_motion(harness, 20, 100);
    record("capture_loss_reconciled",
           ui_worldgen_control_state_get()->interaction.pressed.kind ==
               UI_WORLDGEN_CONTROL_NONE &&
           ui_worldgen_control_state_get()->interaction.dragging.kind ==
               UI_WORLDGEN_CONTROL_NONE, checks, failures);
    sdl_worldgen_focus_validation_set_capture_result(1);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    handle = get_side_panel_handle_hit_rect(harness->client);
    sdl_worldgen_probe_dispatch_button(harness,
        SDL_EVENT_MOUSE_BUTTON_DOWN, (handle.left + handle.right) / 2,
        (handle.top + handle.bottom) / 2);
    record("panel_collapse_focus_cleanup",
           side_panel_collapsed && !sdl_worldgen_form_active(),
           checks, failures);
    handle = get_side_panel_handle_hit_rect(harness->client);
    sdl_worldgen_probe_dispatch_button(harness,
        SDL_EVENT_MOUSE_BUTTON_DOWN, (handle.left + handle.right) / 2,
        (handle.top + handle.bottom) / 2);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_ESCAPE, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_ESCAPE, SDL_KMOD_NONE, 0);
    record("pause_focus_cleanup", pause_menu_open &&
           !sdl_worldgen_form_active(), checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_ESCAPE, SDL_KMOD_NONE, 0);
    reset_ui(harness);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_COLOR, 0), NULL);
    record("color_picker_focus_cleanup", color_picker_active() &&
           !sdl_worldgen_form_active(), checks, failures);
    color_picker_close();
    reset_ui(harness);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    sdl_worldgen_probe_dispatch_window(
        harness, SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    record("close_quit_cleanup", harness->quit &&
           !sdl_worldgen_form_active() && focused_editor_count() == 0,
           checks, failures);
    harness->quit = 0;
}

static void scrolling(SdlWorldgenProbeHarness *harness,
                      int *checks, int *failures) {
    UiWorldgenPanelLayout panel;
    int tab;
    reset_ui(harness);
    for (tab = 0; tab < UI_WORLDGEN_TAB_COUNT; tab++) {
        int step;
        ui_worldgen_control_state_set_tab((UiWorldgenControlTab)tab);
        ui_worldgen_control_state_set_scroll((UiWorldgenControlTab)tab, 0);
        ui_worldgen_view_build(harness->client, side_panel_w, &panel);
        for (step = 0; step < 100; step++)
            sdl_worldgen_probe_dispatch_wheel(
                harness, (panel.content_viewport.left +
                          panel.content_viewport.right) / 2,
                         (panel.content_viewport.top +
                          panel.content_viewport.bottom) / 2, -1.0f);
        ui_worldgen_view_build(harness->client, side_panel_w, &panel);
        record("scroll_clamps_max",
               panel.scroll_offset == panel.max_scroll,
               checks, failures);
        for (step = 0; step < 100; step++)
            sdl_worldgen_probe_dispatch_wheel(
                harness, (panel.content_viewport.left +
                          panel.content_viewport.right) / 2,
                         (panel.content_viewport.top +
                          panel.content_viewport.bottom) / 2, 1.0f);
        ui_worldgen_view_build(harness->client, side_panel_w, &panel);
        record("scroll_clamps_zero", panel.scroll_offset == 0,
               checks, failures);
    }
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME), NULL);
    ui_worldgen_view_build(harness->client, side_panel_w, &panel);
    while (sdl_worldgen_form_active() &&
           ui_worldgen_control_state_get()->scroll_offsets[
               UI_WORLDGEN_TAB_LEGACY] < panel.max_scroll) {
        sdl_worldgen_probe_dispatch_wheel(
            harness, (panel.content_viewport.left +
                      panel.content_viewport.right) / 2,
                     (panel.content_viewport.top +
                      panel.content_viewport.bottom) / 2, -1.0f);
        ui_worldgen_view_build(harness->client, side_panel_w, &panel);
    }
    record("scroll_out_clears_focus", !sdl_worldgen_form_active(),
           checks, failures);
}

static void dispatch_button(SdlWorldgenProbeHarness *harness, Uint32 type,
                            Uint8 button, int x, int y) {
    SDL_Event event = {0};
    event.type = type;
    event.button.windowID = SDL_GetWindowID(harness->window);
    event.button.button = button;
    event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.x = (float)x;
    event.button.y = (float)y;
    sdl_input_handle_event(&event, harness->window, &harness->map, &harness->quit);
}

static void button_release_ownership(SdlWorldgenProbeHarness *harness,
                                     int *checks, int *failures) {
    UiWorldgenControlTarget target =
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0);
    UiWorldgenPanelLayout panel;
    UiWorldgenCommandDiagnostics command;
    SdlWorldgenInputDiagnostics input;
    RECT rect;
    int x;
    int y;
    Uint8 button;
    reset_ui(harness);
    if (!sdl_worldgen_probe_reveal_target(harness->client, target, &panel, &rect)) {
        record("release_ownership_target_visible", 0, checks, failures);
        return;
    }
    x = (rect.left + rect.right) / 2;
    y = (rect.top + rect.bottom) / 2;
    for (button = SDL_BUTTON_MIDDLE; button <= SDL_BUTTON_RIGHT; button++) {
        hook_calls = 0;
        ui_worldgen_command_core_reset_diagnostics();
        sdl_worldgen_input_reset_diagnostics();
        dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
        dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, button, x, y);
        ui_worldgen_command_core_get_diagnostics(&command);
        record(button == SDL_BUTTON_RIGHT ? "right_up_preserves_left_generate" :
               "middle_up_preserves_left_generate",
               !hook_calls && !command.generate_commands && !command.generator_calls &&
               sdl_worldgen_focus_capture_owned() &&
               ui_worldgen_interaction_target_equal(
                   ui_worldgen_control_state_get()->interaction.pressed, target),
               checks, failures);
        dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 100);
        sdl_worldgen_input_get_diagnostics(&input);
        record("matching_left_up_outside_cancels", !hook_calls &&
               !sdl_worldgen_focus_capture_owned() &&
               input.release_outside_cancels == 1 && !input.activations,
               checks, failures);
    }
    hook_calls = 0;
    dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y);
    dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y);
    record("matching_left_up_inside_generates_once", hook_calls == 1,
           checks, failures);
    dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT, 20, 100);
    dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 100);
    record("left_up_preserves_right_map_drag", dragging_map && map_interaction_preview,
           checks, failures);
    dispatch_button(harness, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT, 20, 100);
    record("right_up_ends_map_drag", !dragging_map && !map_interaction_preview,
           checks, failures);
}

void sdl_worldgen_interaction_probe_events_run(
    int *checks, int *failures) {
    SdlWorldgenProbeHarness harness;
    int width;
    int height;
    if (!checks || !failures) return;
    if (!sdl_worldgen_probe_harness_init(&harness, 1280, 820)) {
        record("harness_init", 0, checks, failures);
        return;
    }
    reset_ui(&harness);
    hook_calls = 0;
    target_matrix(&harness, "1280x820", checks, failures);
    SDL_GetWindowSize(harness.window, &width, &height);
    record("wide_exact_client", width == 1280 && height == 820,
           checks, failures);
    sdl_worldgen_probe_harness_resize(&harness, 853, 768);
    reset_ui(&harness);
    target_matrix(&harness, "853x768", checks, failures);
    SDL_GetWindowSize(harness.window, &width, &height);
    record("narrow_exact_client", width == 853 && height == 768,
           checks, failures);
    record("hook_generate_labeled", hook_calls == 2,
           checks, failures);
    sdl_worldgen_probe_harness_resize(&harness, 1280, 820);
    focus_and_ime(&harness, checks, failures);
    pointer_and_modal_cleanup(&harness, checks, failures);
    button_release_ownership(&harness, checks, failures);
    sdl_worldgen_probe_harness_resize(&harness, 853, 768);
    scrolling(&harness, checks, failures);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    sdl_worldgen_probe_harness_shutdown(&harness);
}

#endif
