#include "ui/ui_worldgen_command.h"

#include "core/worldgen_attempt.h"
#include "game/game_worldgen.h"
#include "ui/ui_forms.h"
#include "ui/ui_invalidation.h"
#include "ui/ui_worldgen_control_state.h"

static UiWorldgenGenerateHook validation_generate_hook;

static void commit_inputs(void *context) {
    (void)context;
    ui_forms_read_world_setup_controls();
}

static int run_generator(void *context) {
    HWND hwnd = (HWND)context;
    WorldGenAttemptDiagnostics before;
    WorldGenAttemptDiagnostics after;
    if (validation_generate_hook) return validation_generate_hook(hwnd);
    worldgen_attempt_get(&before);
    game_request_new_world_with_progress(hwnd);
    worldgen_attempt_get(&after);
    return after.attempt_id != before.attempt_id && !after.active &&
           after.success && after.stage == WORLDGEN_ATTEMPT_COMPLETE;
}

static void refresh_controls(void *context, int full_refresh) {
    HWND hwnd = (HWND)context;
    ui_forms_write_world_setup_controls();
    ui_forms_layout(hwnd);
    if (full_refresh) ui_invalidate_full(hwnd);
    else ui_invalidate_side_panel(hwnd);
}

static UiWorldgenCommandHost command_host(HWND hwnd) {
    UiWorldgenCommandHost host;
    host.context = hwnd;
    host.commit_inputs = commit_inputs;
    host.run_generator = run_generator;
    host.refresh_controls = refresh_controls;
    return host;
}

void ui_worldgen_command_initialize(void) {
    ui_worldgen_command_core_initialize();
}

int ui_worldgen_command_generate(HWND hwnd) {
    UiWorldgenCommandHost host = command_host(hwnd);
    return ui_worldgen_command_core_execute(
        UI_WORLDGEN_COMMAND_GENERATE, &host);
}

int ui_worldgen_command_dice(HWND hwnd) {
    UiWorldgenCommandHost host = command_host(hwnd);
    return ui_worldgen_command_core_execute(UI_WORLDGEN_COMMAND_DICE, &host);
}

int ui_worldgen_command_reset(HWND hwnd) {
    UiWorldgenCommandHost host = command_host(hwnd);
    return ui_worldgen_command_core_execute(UI_WORLDGEN_COMMAND_RESET, &host);
}

void ui_worldgen_command_resync_after_load(HWND hwnd) {
    ui_worldgen_control_state_resync(UI_WORLDGEN_RESYNC_MARK_APPLIED);
    ui_forms_write_world_setup_controls();
    ui_forms_layout(hwnd);
    ui_invalidate_side_panel(hwnd);
}

void ui_worldgen_command_get_diagnostics(UiWorldgenCommandDiagnostics *out) {
    ui_worldgen_command_core_get_diagnostics(out);
}

void ui_worldgen_command_reset_diagnostics(void) {
    ui_worldgen_command_core_reset_diagnostics();
}

void ui_worldgen_command_set_generate_hook_for_tests(
    UiWorldgenGenerateHook hook) {
    validation_generate_hook = hook;
}
