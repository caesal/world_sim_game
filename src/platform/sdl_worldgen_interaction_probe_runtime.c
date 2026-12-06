#include "platform/sdl_worldgen_interaction_probe_runtime.h"

#ifdef _WIN32

void sdl_worldgen_interaction_probe_runtime_run(
    int *checks, int *failures) {
    (void)checks;
    (void)failures;
}

#else

#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "core/worldgen_attempt.h"
#include "core/worldgen_fault_injection.h"
#include "game/game_worldgen.h"
#include "platform/sdl_app.h"
#include "platform/sdl_worldgen_civ_form.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_interaction_probe_targets.h"
#include "platform/sdl_worldgen_probe_harness.h"
#include "render/icons.h"
#include "render/worldgen_ui_assets.h"
#include "sim/simulation.h"
#include "sim/simulation_worker.h"
#include "ui/ui_layout.h"
#include "ui/ui_worldgen_civ_random.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_random.h"
#include "ui/ui_worldgen_view.h"
#include "world/terrain_query.h"
#include "world/world_physical_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SdlWorldgenProbeHarness *reentry_harness;
static int reentry_hook_calls;

static void record(const char *name, int pass,
                   int *checks, int *failures) {
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\truntime_%s\t%s\n", name, pass ? "PASS" : "FAIL");
}

static void reset_runtime(SdlWorldgenProbeHarness *harness) {
    panel_tab = PANEL_WORLD;
    side_panel_collapsed = 0;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    pause_menu_open = 0;
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    ui_worldgen_command_core_reset_diagnostics();
    worldgen_fault_injection_clear();
}

static int reentry_hook(void *context) {
    UiWorldgenEffectiveConfig before;
    UiWorldgenEffectiveConfig after;
    (void)context;
    reentry_hook_calls++;
    ui_worldgen_config_read(&before);
    sdl_worldgen_input_generate(
        reentry_harness->window, &reentry_harness->map,
        reentry_harness->client);
    ui_worldgen_command_core_execute(UI_WORLDGEN_COMMAND_DICE, NULL);
    ui_worldgen_command_core_execute(UI_WORLDGEN_COMMAND_RESET, NULL);
    ui_worldgen_config_read(&after);
    return ui_worldgen_config_signature(&before) ==
           ui_worldgen_config_signature(&after);
}

static void hook_reentry(SdlWorldgenProbeHarness *harness,
                         int *checks, int *failures) {
    UiWorldgenCommandDiagnostics diag;
    reset_runtime(harness);
    reentry_harness = harness;
    reentry_hook_calls = 0;
    sdl_worldgen_input_set_generate_hook_for_tests(reentry_hook);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0), NULL);
    ui_worldgen_command_core_get_diagnostics(&diag);
    record("hook_generator_once", reentry_hook_calls == 1 &&
           diag.generator_calls == 1 && diag.generate_commands == 1 &&
           diag.successful_generations == 1, checks, failures);
    record("hook_reentry_blocked", diag.blocked_commands == 3 &&
           diag.dice_commands == 0 && diag.reset_commands == 0,
           checks, failures);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    reentry_harness = NULL;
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

static void push_button(SDL_Window *window, Uint32 type, RECT rect) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.button.windowID = SDL_GetWindowID(window);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.clicks = 1;
    event.button.x = (float)((rect.left + rect.right) / 2);
    event.button.y = (float)((rect.top + rect.bottom) / 2);
    SDL_PushEvent(&event);
}

static void push_close(SDL_Window *window) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(window);
    SDL_PushEvent(&event);
}

static int target_rect(RECT client, UiWorldgenControlTarget target,
                       RECT *out) {
    UiWorldgenPanelLayout panel;
    return sdl_worldgen_probe_reveal_target(client, target, &panel, out);
}

static void set_initial_count(SdlWorldgenProbeHarness *harness,
                              const char *value) {
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0), NULL);
    sdl_worldgen_probe_dispatch_text(harness, value);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_RETURN, SDL_KMOD_NONE, 0);
}

static void select_small_map(SdlWorldgenProbeHarness *harness) {
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_MAP_SIZE, MAP_SIZE_SMALL), NULL);
}

static void natural_click(SdlWorldgenProbeHarness *harness,
                          int *checks, int *failures) {
    UiWorldgenCommandDiagnostics command;
    SdlWorldgenProgressDiagnostics progress;
    WorldGenAttemptDiagnostics before;
    WorldGenAttemptDiagnostics after;
    UiWorldgenEffectiveConfig config_before;
    UiWorldgenEffectiveConfig config_after;
    UiWorldgenPanelLayout panel;
    RECT generate;
    RECT dice;
    RECT reset;
    unsigned int seed = 0x511a17u;
    int gx;
    int gy;
    reset_runtime(harness);
    set_initial_count(harness, "8");
    select_small_map(harness);
    ui_worldgen_config_read(&config_before);
    worldgen_attempt_get(&before);
    game_worldgen_validation_set_next_seed(&seed);
    target_rect(harness->client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0), &generate);
    target_rect(harness->client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_DICE, 0), &dice);
    target_rect(harness->client, ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_RESET, 0), &reset);
    gx = (generate.left + generate.right) / 2;
    gy = (generate.top + generate.bottom) / 2;
    sdl_worldgen_probe_dispatch_motion(harness, gx, gy);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_DOWN, gx, gy);
    push_key(harness->window, SDLK_F5);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_DOWN, generate);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_UP, generate);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_DOWN, dice);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_UP, dice);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_DOWN, reset);
    push_button(harness->window, SDL_EVENT_MOUSE_BUTTON_UP, reset);
    push_close(harness->window);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_UP, gx, gy);
    worldgen_attempt_get(&after);
    ui_worldgen_command_core_get_diagnostics(&command);
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &progress);
    ui_worldgen_config_read(&config_after);
    ui_worldgen_view_build(harness->client, side_panel_w, &panel);
    record("natural_click_one_attempt", after.attempt_id ==
           before.attempt_id + 1 && command.generate_commands == 1 &&
           command.generator_calls == 1 &&
           harness->progress.diagnostics.generator_calls == 1,
           checks, failures);
    record("natural_click_applied", after.success &&
           after.world_committed && world_generated &&
           civ_count == 8 && !ui_worldgen_control_state_get()->generation_failed,
           checks, failures);
    record("natural_progress_real_stages", progress.progress_callbacks >= 2 &&
           progress.progress_frames >= 2 && progress.distinct_stage_count >= 2,
           checks, failures);
    record("natural_busy_input_blocked", progress.blocked_input_events >= 4 &&
           progress.lifecycle_events >= 3 &&
           ui_worldgen_config_signature(&config_before) ==
               ui_worldgen_config_signature(&config_after),
           checks, failures);
    record("natural_close_deferred", progress.deferred_close_requests == 1 &&
           harness->quit == 1, checks, failures);
    record("natural_immediate_presentation", harness->map.map_texture &&
           !harness->map.dirty &&
           harness->map.texture_mode == DISPLAY_POLITICAL &&
           harness->map.texture_revision == render_snapshot_revision() &&
           display_mode == DISPLAY_POLITICAL && panel.tab ==
               ui_worldgen_control_state_get()->tab,
           checks, failures);
    harness->quit = 0;
    sdl_worldgen_progress_host_init(
        &harness->progress, harness->window, harness->renderer,
        &harness->text, &harness->map, &harness->quit);
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
}

static void natural_f5(SdlWorldgenProbeHarness *harness,
                       int *checks, int *failures) {
    UiWorldgenCommandDiagnostics before_command;
    UiWorldgenCommandDiagnostics after_command;
    SdlWorldgenProgressDiagnostics progress;
    WorldGenAttemptDiagnostics before;
    WorldGenAttemptDiagnostics after;
    unsigned int seed = 0x511a18u;
    set_initial_count(harness, "9");
    worldgen_attempt_get(&before);
    ui_worldgen_command_core_get_diagnostics(&before_command);
    game_worldgen_validation_set_next_seed(&seed);
    sdl_worldgen_probe_dispatch_key(
        harness, SDLK_F5, SDL_KMOD_NONE, 0);
    worldgen_attempt_get(&after);
    ui_worldgen_command_core_get_diagnostics(&after_command);
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &progress);
    record("f5_same_production_lifecycle",
           after.attempt_id == before.attempt_id + 1 &&
           after_command.generate_commands ==
               before_command.generate_commands + 1 &&
           after_command.generator_calls ==
               before_command.generator_calls + 1 &&
           progress.generator_calls == 1 && progress.distinct_stage_count >= 2,
           checks, failures);
    record("f5_applied_initial_count", after.success && civ_count == 9 &&
           ui_worldgen_config_get_field(
               UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT) == 9,
           checks, failures);
}

static int service_until_ready(SdlWorldgenProbeHarness *harness,
                               int attempts, int delay_ms) {
    int index;
    for (index = 0; index < attempts; index++) {
        if (sdl_app_service_worldgen_presentation(&harness->progress)) return 1;
        if (delay_ms > 0) SDL_Delay((Uint32)delay_ms);
    }
    return 0;
}

static void snapshot_retry(SdlWorldgenProbeHarness *harness,
                           int *checks, int *failures) {
    WorldGenAttemptDiagnostics attempt;
    uint64_t hash;
    int revision;
    int civs_before;
    unsigned int seed = 0x511a19u;
    worldgen_fault_injection_clear();
    worldgen_fault_injection_arm(WORLDGEN_FAULT_SNAPSHOT_PUBLISH, 1, 3);
    game_worldgen_validation_set_next_seed(&seed);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0), NULL);
    worldgen_attempt_get(&attempt);
    hash = game_worldgen_retained_identity_hash();
    revision = world_physical_state_revision();
    civs_before = civ_count;
    record("snapshot_fault_pending", attempt.success &&
           attempt.world_committed && !attempt.snapshot_published &&
           attempt.deferred_snapshot_pending &&
           game_worldgen_snapshot_publish_pending() &&
           worldgen_fault_injection_was_triggered(
               WORLDGEN_FAULT_SNAPSHOT_PUBLISH), checks, failures);
    worldgen_fault_injection_clear();
    harness->map.dirty = 0;
    record("snapshot_frame_retry_runs",
           service_until_ready(harness, 10, 2), checks, failures);
    worldgen_attempt_get(&attempt);
    record("snapshot_retry_same_world", attempt.snapshot_published &&
           attempt.deferred_snapshot_succeeded &&
           !attempt.deferred_snapshot_pending &&
           harness->map.map_texture && !harness->map.dirty &&
           harness->map.texture_revision == render_snapshot_revision() &&
           hash == game_worldgen_retained_identity_hash() &&
           revision == world_physical_state_revision() &&
           civs_before == civ_count, checks, failures);
}

static void prewarm_retry(SdlWorldgenProbeHarness *harness,
                          int *checks, int *failures) {
    SdlWorldgenProgressDiagnostics before_progress;
    SdlWorldgenProgressDiagnostics after_progress;
    WorldGenAttemptDiagnostics attempt;
    uint64_t hash;
    int revision;
    int triggered;
    unsigned int seed = 0x511a1au;
    worldgen_fault_injection_clear();
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &before_progress);
    worldgen_fault_injection_arm(WORLDGEN_FAULT_PREWARM_ALLOCATION, 1, 3);
    game_worldgen_validation_set_next_seed(&seed);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0), NULL);
    triggered = worldgen_fault_injection_was_triggered(
        WORLDGEN_FAULT_PREWARM_ALLOCATION);
    worldgen_attempt_get(&attempt);
    hash = game_worldgen_retained_identity_hash();
    revision = world_physical_state_revision();
    sdl_worldgen_progress_host_get_diagnostics(
        &harness->progress, &after_progress);
    record("prewarm_fault_pending", attempt.success &&
           attempt.snapshot_published && !attempt.prewarm_succeeded &&
           attempt.lazy_fallback_required && attempt.prewarm_attempts == 3 &&
           triggered && after_progress.prewarm_failures ==
               before_progress.prewarm_failures + 3,
           checks, failures);
    worldgen_fault_injection_clear();
    record("prewarm_retry_delay_honored",
           !sdl_app_service_worldgen_presentation(&harness->progress),
           checks, failures);
    SDL_Delay(520);
    record("prewarm_frame_retry_runs",
           service_until_ready(harness, 10, 2), checks, failures);
    worldgen_attempt_get(&attempt);
    record("prewarm_retry_same_world", attempt.prewarm_succeeded &&
           !attempt.lazy_fallback_required && harness->map.map_texture &&
           !harness->map.dirty &&
           harness->map.texture_revision == render_snapshot_revision() &&
           hash == game_worldgen_retained_identity_hash() &&
           revision == world_physical_state_revision(),
           checks, failures);
}

static int find_unowned_land(int *out_x, int *out_y) {
    int x;
    int y;
    for (y = 0; y < MAP_H; y++) {
        for (x = 0; x < MAP_W; x++) {
            if (is_land(world[y][x].geography) &&
                world[y][x].owner < 0) {
                *out_x = x;
                *out_y = y;
                return 1;
            }
        }
    }
    return 0;
}

static char unused_symbol(void) {
    char symbol;
    for (symbol = 'A'; symbol <= 'Z'; symbol++) {
        int civ;
        for (civ = 0; civ < civ_count; civ++) {
            if (civs[civ].alive && civs[civ].symbol == symbol) break;
        }
        if (civ == civ_count) return symbol;
    }
    return 'Z';
}

static void replace_field(SdlWorldgenProbeHarness *harness,
                          SdlWorldgenField field, const char *value) {
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, field), NULL);
    sdl_worldgen_probe_dispatch_key(harness, SDLK_A, SDL_KMOD_GUI, 0);
    sdl_worldgen_probe_dispatch_text(harness, value);
}

static void real_add_apply(SdlWorldgenProbeHarness *harness,
                           int *checks, int *failures) {
    const RenderSnapshot *snapshot;
    char symbol_text[2];
    int x = -1;
    int y = -1;
    int before_count = civ_count;
    int added;
    int found = find_unowned_land(&x, &y);
    record("add_has_unowned_land", found, checks, failures);
    if (!found) return;
    selected_x = x;
    selected_y = y;
    selected_civ = -1;
    symbol_text[0] = unused_symbol();
    symbol_text[1] = '\0';
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    replace_field(harness, SDL_FORM_NAME, "Probe Added");
    replace_field(harness, SDL_FORM_SYMBOL, symbol_text);
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_ADD), NULL);
    added = selected_civ;
    record("add_real_state", civ_count == before_count + 1 &&
           added >= 0 && added < civ_count &&
           strcmp(civilization_display_name_for_language(added, 0),
                  "Probe Added") == 0, checks, failures);
    if (added < 0 || added >= civ_count) return;
    snapshot = render_snapshot_acquire();
    sdl_worldgen_form_sync_selected(snapshot);
    render_snapshot_release(snapshot);
    replace_field(harness, SDL_FORM_NAME, "Probe Edited");
    sdl_worldgen_probe_dispatch_target(harness,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_APPLY), NULL);
    record("apply_real_state", civ_count == before_count + 1 &&
           selected_civ == added &&
           strcmp(civilization_display_name_for_language(added, 0),
                  "Probe Edited") == 0, checks, failures);
}

static void randomizer_parity(int *checks, int *failures) {
    UiWorldgenCivRandomizedForm shared;
    char name[NAME_LEN];
    char symbol[8];
    int metrics[WORLDGEN_CORE_METRIC_COUNT];
    Color32 original_color = selected_civ_color;
    int original_index = selected_civ_color_index;
    int metric;
    int valid_metrics = 1;
    srand(0x71c0u);
    ui_worldgen_random_validation_set_state(0x28ab31u);
    ui_worldgen_civ_randomize_form(ui_language, original_color, &shared);
    srand(0x71c0u);
    ui_worldgen_random_validation_set_state(0x28ab31u);
    selected_civ_color = original_color;
    selected_civ_color_index = original_index;
    sdl_worldgen_civ_form_randomize(
        name, sizeof(name), symbol, sizeof(symbol), metrics);
    for (metric = 0; metric < WORLDGEN_CORE_METRIC_COUNT; metric++) {
        if (metrics[metric] < 0 || metrics[metric] > 10 ||
            metrics[metric] != shared.metrics[metric]) valid_metrics = 0;
    }
    record("shared_randomizer_exact_adapter", strcmp(name, shared.name) == 0 &&
           symbol[0] == shared.symbol && symbol[1] == '\0' &&
           selected_civ_color == shared.color &&
           selected_civ_color_index == shared.selected_color_index &&
           shared.selected_color_index == -1 && valid_metrics,
           checks, failures);
}

void sdl_worldgen_interaction_probe_runtime_run(
    int *checks, int *failures) {
    SdlWorldgenProbeHarness harness;
    if (!checks || !failures) return;
    if (!sdl_worldgen_probe_harness_init(&harness, 1280, 820)) {
        record("harness_init", 0, checks, failures);
        return;
    }
    hook_reentry(&harness, checks, failures);
    natural_click(&harness, checks, failures);
    natural_f5(&harness, checks, failures);
    snapshot_retry(&harness, checks, failures);
    prewarm_retry(&harness, checks, failures);
    real_add_apply(&harness, checks, failures);
    randomizer_parity(checks, failures);
    worldgen_fault_injection_clear();
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
    sdl_worldgen_probe_harness_shutdown(&harness);
    worldgen_ui_assets_release();
    icon_assets_release();
    simulation_worker_shutdown();
    render_snapshot_shutdown();
}

#endif
