#include "platform/sdl_worldgen_interaction_probe_corrections.h"
#ifdef _WIN32
void sdl_worldgen_interaction_probe_corrections_run(
    int *checks, int *failures) {
    (void)checks;
    (void)failures;
}
#else
#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "core/worldgen_attempt.h"
#include "game/game_worldgen.h"
#include "platform/sdl_app.h"
#include "platform/sdl_render_map_texture.h"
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
#include "world/terrain_query.h"
#include "world/world_physical_state.h"

#include <stdio.h>
#include <string.h>
static int hook_calls;

static void record(const char *name, int pass,
                   int *checks, int *failures) {
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\tcorrection_%s\t%s\n", name, pass ? "PASS" : "FAIL");
}
static int generate_hook(void *context) {
    (void)context;
    hook_calls++;
    return 1;
}
static void reset_harness(SdlWorldgenProbeHarness *harness) {
    panel_tab = PANEL_WORLD;
    side_panel_collapsed = 0;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    pause_menu_open = 0;
    if (color_picker_active()) color_picker_close();
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_focus_validation_set_capture_result(1);
    sdl_worldgen_progress_host_init(
        &harness->progress, harness->window, harness->renderer,
        &harness->text, &harness->map, &harness->quit);
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    ui_worldgen_command_core_reset_diagnostics();
}

static void set_small_world(SdlWorldgenProbeHarness *harness,
                            const char *civs_text) {
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_MAP_SIZE, MAP_SIZE_SMALL), NULL);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0), NULL);
    sdl_worldgen_probe_dispatch_text(harness, civs_text);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_RETURN, SDL_KMOD_NONE, 0);
}

static int service_until_ready(SdlWorldgenProbeHarness *harness) {
    int attempt;
    for (attempt = 0; attempt < 10; attempt++) {
        if (sdl_app_service_worldgen_presentation(&harness->progress))
            return 1;
        SDL_Delay(2);
    }
    return 0;
}

static void push_key(SDL_Window *window, SDL_Keycode key) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(window);
    event.key.key = key;
    event.key.down = true;
    SDL_PushEvent(&event);
}

static void push_event(SDL_Window *window, Uint32 type) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.window.windowID = SDL_GetWindowID(window);
    if (type == SDL_EVENT_MOUSE_BUTTON_UP) {
        event.button.windowID = SDL_GetWindowID(window);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = 10.0f;
        event.button.y = 10.0f;
    }
    SDL_PushEvent(&event);
}

static void push_resize(SDL_Window *window, int width, int height) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_RESIZED;
    event.window.windowID = SDL_GetWindowID(window);
    event.window.data1 = width;
    event.window.data2 = height;
    SDL_PushEvent(&event);
}

static void push_blocked_inputs(SDL_Window *window) {
    SDL_Event event;
    push_key(window, SDLK_R);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID(window);
    event.text.text = "blocked";
    SDL_PushEvent(&event);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID(window);
    event.button.button = SDL_BUTTON_LEFT;
    SDL_PushEvent(&event);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(window);
    SDL_PushEvent(&event);
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = SDL_GetWindowID(window);
    event.wheel.y = 1.0f;
    SDL_PushEvent(&event);
}

static int interactions_clear(void) {
    const UiWorldgenInteractionState *state =
        &ui_worldgen_control_state_get()->interaction;
    return state->hovered.kind == UI_WORLDGEN_CONTROL_NONE &&
        state->pressed.kind == UI_WORLDGEN_CONTROL_NONE &&
        state->focused.kind == UI_WORLDGEN_CONTROL_NONE &&
        state->dragging.kind == UI_WORLDGEN_CONTROL_NONE &&
        !sdl_worldgen_form_active() && !sdl_worldgen_focus_capture_owned() &&
        !dragging_map && !dragging_panel && dragging_slider < 0 &&
        !map_interaction_preview && hover_x < 0 && hover_y < 0;
}

static void real_prewarm_and_lifecycle(
    SdlWorldgenProbeHarness *harness, int *checks, int *failures) {
    const RenderSnapshot *snapshot;
    SdlRenderMapTextureDiagnostics texture;
    SdlRenderMapTextureDiagnostics after_draw;
    SdlWorldgenProgressDiagnostics progress;
    SdlWorldgenProgressDiagnostics progress_before;
    UiWorldgenCommandDiagnostics command;
    UiWorldgenEffectiveConfig config_before;
    UiWorldgenEffectiveConfig config_after;
    WorldGenAttemptDiagnostics attempt;
    SDL_Texture *old_texture;
    uint64_t retained_hash;
    unsigned int seed = 0x511a2bu;
    int physical_revision;
    int civs_before;
    int map_w;
    int map_h;

    reset_harness(harness);
    set_small_world(harness, "6");
    sdl_render_map_texture_reset_diagnostics();
    game_worldgen_validation_set_next_seed(&seed);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0), NULL);
    snapshot = render_snapshot_acquire();
    sdl_render_map_texture_get_diagnostics(&texture);
    map_w = snapshot ? snapshot->map_w : 0;
    map_h = snapshot ? snapshot->map_h : 0;
    ui_worldgen_command_core_get_diagnostics(&command);
    record("real_prewarm_current", snapshot &&
           sdl_render_map_texture_is_current(
               &harness->map, snapshot, DISPLAY_POLITICAL) &&
           texture.successful_builds == 1 && texture.failed_builds == 0 &&
           texture.tile_visits == (uint64_t)map_w * (uint64_t)map_h &&
           command.generator_calls == 1,
           checks, failures);
    render_snapshot_release(snapshot);
    sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_POLITICAL, 0, 1);
    sdl_render_map_texture_get_diagnostics(&after_draw);
    record("normal_draw_reuses_prewarm",
           after_draw.successful_builds == texture.successful_builds &&
           after_draw.tile_visits == texture.tile_visits &&
           after_draw.cache_hits == texture.cache_hits + 1,
           checks, failures);

    old_texture = harness->map.map_texture;
    set_small_world(harness, "7");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME), NULL);
    sdl_worldgen_probe_dispatch_editing(harness, "compose", 2, 3);
    ui_worldgen_control_state_set_hovered(ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PRESET, 0));
    ui_worldgen_control_state_begin_drag(ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0));
    sdl_worldgen_focus_validation_set_capture_owned(1);
    dragging_map = 1;
    dragging_panel = 1;
    dragging_slider = 0;
    map_interaction_preview = 1;
    hover_x = 400;
    hover_y = 300;
    ui_worldgen_config_read(&config_before);
    push_blocked_inputs(harness->window);
    push_event(harness->window, SDL_EVENT_MOUSE_BUTTON_UP);
    push_event(harness->window, SDL_EVENT_WINDOW_MOUSE_LEAVE);
    push_event(harness->window, SDL_EVENT_WINDOW_FOCUS_LOST);
    push_resize(harness->window, 853, 768);
    seed++;
    sdl_render_map_texture_reset_diagnostics();
    sdl_render_map_texture_validation_fail_next_builds(3);
    game_worldgen_validation_set_next_seed(&seed);
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &progress_before);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_F5, SDL_KMOD_NONE, 0);
    ui_worldgen_config_read(&config_after);
    worldgen_attempt_get(&attempt);
    sdl_render_map_texture_get_diagnostics(&texture);
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &progress);
    retained_hash = game_worldgen_retained_identity_hash();
    physical_revision = world_physical_state_revision();
    civs_before = civ_count;
    record("prewarm_failure_transactional", attempt.success &&
           attempt.snapshot_published && !attempt.prewarm_succeeded &&
           attempt.last_failure_reason == WORLDGEN_FAILURE_PREWARM_BUILD &&
           attempt.lazy_fallback_required && texture.failed_builds == 3 &&
           texture.successful_builds == 0 &&
           harness->map.map_texture == old_texture &&
           sdl_worldgen_progress_host_presentation_pending(
               &harness->progress) && !harness->quit,
           checks, failures);
    record("generation_lifecycle_events",
           progress.focus_loss_events > progress_before.focus_loss_events &&
           progress.mouse_leave_events > progress_before.mouse_leave_events &&
           progress.mouse_up_events > progress_before.mouse_up_events &&
           progress.resize_events > progress_before.resize_events &&
           progress.last_resize_width == 1280 &&
           progress.last_resize_height == 820 &&
           progress.blocked_input_events >=
               progress_before.blocked_input_events + 5 &&
           progress.lifecycle_reconciliations ==
               progress_before.lifecycle_reconciliations + 1,
           checks, failures);
    record("generation_lifecycle_cleanup", interactions_clear() &&
           !SDL_TextInputActive(harness->window) &&
           ui_worldgen_config_signature(&config_before) ==
               ui_worldgen_config_signature(&config_after),
           checks, failures);
    color_picker_close();
    record("prewarm_retry_delay",
           !sdl_app_service_worldgen_presentation(&harness->progress),
           checks, failures);
    SDL_Delay(520);
    record("prewarm_frame_retry", service_until_ready(harness),
           checks, failures);
    worldgen_attempt_get(&attempt);
    sdl_render_map_texture_get_diagnostics(&texture);
    snapshot = render_snapshot_acquire();
    record("prewarm_retry_same_world", snapshot &&
           attempt.prewarm_succeeded && !attempt.lazy_fallback_required &&
           !sdl_worldgen_progress_host_presentation_pending(
               &harness->progress) &&
           sdl_render_map_texture_is_current(
               &harness->map, snapshot, DISPLAY_POLITICAL) &&
           texture.failed_builds == 3 && texture.successful_builds == 1 &&
           texture.tile_visits ==
               (uint64_t)snapshot->map_w * (uint64_t)snapshot->map_h &&
           retained_hash == game_worldgen_retained_identity_hash() &&
           physical_revision == world_physical_state_revision() &&
           civs_before == civ_count && progress.generator_calls == 2,
           checks, failures);
    render_snapshot_release(snapshot);
}

static void repeat_and_capture(SdlWorldgenProbeHarness *harness,
                               int *checks, int *failures) {
    UiWorldgenCommandDiagnostics command;
    SdlWorldgenInputDiagnostics input;
    WorldGenAttemptDiagnostics attempt_before;
    WorldGenAttemptDiagnostics attempt_after;
    UiWorldgenEffectiveConfig before;
    UiWorldgenEffectiveConfig after;
    uint64_t identity_before;
    UiWorldgenControlTarget name = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME);
    UiWorldgenPanelLayout panel;
    RECT preset;

    reset_harness(harness);
    sdl_worldgen_input_bind_runtime(NULL, &harness->text);
    hook_calls = 0;
    sdl_worldgen_input_set_generate_hook_for_tests(generate_hook);
    harness->map.dirty = 0;
    worldgen_attempt_get(&attempt_before);
    ui_worldgen_config_read(&before);
    identity_before = game_worldgen_retained_identity_hash();
    sdl_worldgen_probe_dispatch_key(harness, SDLK_F5, SDL_KMOD_NONE, 1);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_R, SDL_KMOD_NONE, 1);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness, name, NULL);
    sdl_worldgen_probe_dispatch_text(harness, "AB");
    sdl_worldgen_probe_dispatch_key(harness, SDLK_F5, SDL_KMOD_NONE, 1);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_R, SDL_KMOD_NONE, 1);
    worldgen_attempt_get(&attempt_after);
    ui_worldgen_config_read(&after);
    record("repeat_generation_keys_blocked", hook_calls == 0 &&
           sdl_worldgen_form_active() && !harness->map.dirty &&
           attempt_after.attempt_id == attempt_before.attempt_id &&
           identity_before == game_worldgen_retained_identity_hash() &&
           ui_worldgen_config_signature(&before) ==
               ui_worldgen_config_signature(&after), checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_LEFT, SDL_KMOD_NONE, 1);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_BACKSPACE, SDL_KMOD_NONE, 1);
    record("repeat_editor_keys_preserved",
           strcmp(sdl_worldgen_form_field_text(SDL_FORM_NAME), "B") == 0,
           checks, failures);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_F5, SDL_KMOD_NONE, 0);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_R, SDL_KMOD_NONE, 0);
    ui_worldgen_command_core_get_diagnostics(&command);
    record("nonrepeat_f5_only", hook_calls == 1 &&
           command.generate_commands == 1 && command.generator_calls == 1 &&
           command.successful_generations == 1 && harness->map.dirty,
           checks, failures);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);

    sdl_worldgen_input_initialize();
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    sdl_worldgen_focus_validation_set_capture_result(0);
    ui_worldgen_config_read(&before);
    ui_worldgen_view_build(harness->client, side_panel_w, &panel);
    preset = panel.preset_selector;
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_DOWN,
        (preset.left + preset.right) / 2,
        (preset.top + preset.bottom) / 2);
    sdl_worldgen_input_get_diagnostics(&input);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_UP,
        (preset.left + preset.right) / 2,
        (preset.top + preset.bottom) / 2);
    ui_worldgen_config_read(&after);
    {
        const UiWorldgenInteractionState *interaction =
            &ui_worldgen_control_state_get()->interaction;
        int pointer_clear =
            interaction->pressed.kind == UI_WORLDGEN_CONTROL_NONE &&
            interaction->dragging.kind == UI_WORLDGEN_CONTROL_NONE &&
            !sdl_worldgen_focus_capture_owned();
        record("capture_failure_cancels_activation",
               input.capture_failures == 1 && pointer_clear &&
               input.activations == 0 &&
               ui_worldgen_config_signature(&before) ==
                   ui_worldgen_config_signature(&after),
               checks, failures);
    }
    sdl_worldgen_focus_validation_set_capture_result(1);
}

static int valid_repeated_chinese(const char *text, int *characters) {
    int count = 0;
    const unsigned char *scan = (const unsigned char *)text;
    while (*scan) {
        if (scan[0] != 0xe4 || scan[1] != 0xb8 || scan[2] != 0xad)
            return 0;
        scan += 3;
        count++;
    }
    if (characters) *characters = count;
    return 1;
}

static void ime_and_colors(SdlWorldgenProbeHarness *harness,
                           int *checks, int *failures) {
    const SdlSingleLineEditor *editor;
    const RenderSnapshot *snapshot;
    char oversized[181];
    Color32 add_color;
    Color32 apply_color;
    int characters = 0;
    int added;
    int x;
    int y;

    reset_harness(harness);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME), NULL);
    for (x = 0; x < 60; x++) memcpy(oversized + x * 3, "\xE4\xB8\xAD", 3);
    oversized[180] = '\0';
    sdl_worldgen_probe_dispatch_editing(harness, oversized, 999, 999);
    editor = sdl_worldgen_form_editor_state(SDL_FORM_NAME);
    record("oversized_preedit_valid_utf8", editor &&
           strlen(editor->preedit) < sizeof(editor->preedit) &&
           valid_repeated_chinese(editor->preedit, &characters) &&
           editor->preedit_start >= 0 &&
           editor->preedit_start <= characters &&
           editor->preedit_length >= 0 &&
           editor->preedit_start + editor->preedit_length <= characters,
           checks, failures);
    sdl_worldgen_input_deactivate(harness->window, harness->client);

    x = -1;
    y = -1;
    for (int row = 0; row < MAP_H && y < 0; row++) {
        for (int column = 0; column < MAP_W; column++) {
            if (is_land(world[row][column].geography) &&
                world[row][column].owner < 0) {
                x = column;
                y = row;
                break;
            }
        }
    }
    record("random_color_has_unowned_land", x >= 0 && y >= 0,
           checks, failures);
    if (x < 0 || y < 0) return;
    selected_x = x;
    selected_y = y;
    selected_civ = -1;
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2), NULL);
    add_color = selected_civ_color;
    record("random_add_preview_provenance",
           selected_civ_color_index == -1, checks, failures);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_ADD), NULL);
    added = selected_civ;
    snapshot = render_snapshot_acquire();
    record("random_add_exact_color", added >= 0 && added < civ_count &&
           civs[added].color == add_color && snapshot &&
           added < snapshot->civ_count &&
           snapshot->civs[added].color == add_color,
           checks, failures);
    render_snapshot_release(snapshot);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2), NULL);
    apply_color = selected_civ_color;
    record("random_apply_preview_provenance",
           selected_civ_color_index == -1, checks, failures);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_APPLY), NULL);
    snapshot = render_snapshot_acquire();
    record("random_apply_exact_color", civs[added].color == apply_color &&
           snapshot && added < snapshot->civ_count &&
           snapshot->civs[added].color == apply_color,
           checks, failures);
    render_snapshot_release(snapshot);
}

void sdl_worldgen_interaction_probe_corrections_run(
    int *checks, int *failures) {
    SdlWorldgenProbeHarness harness;
    if (!checks || !failures) return;
    if (!sdl_worldgen_probe_harness_init(&harness, 1280, 820)) {
        record("harness_init", 0, checks, failures);
        return;
    }
    real_prewarm_and_lifecycle(&harness, checks, failures);
    repeat_and_capture(&harness, checks, failures);
    ime_and_colors(&harness, checks, failures);
    sdl_render_map_texture_validation_fail_next_builds(0);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    sdl_worldgen_probe_harness_shutdown(&harness);
}

#endif
