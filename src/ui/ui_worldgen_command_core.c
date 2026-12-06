#include "ui/ui_worldgen_command_core.h"

#include <string.h>

#include "ui/ui_worldgen_control_state.h"
#include "ui/ui_worldgen_random.h"

static UiWorldgenCommandDiagnostics diagnostics;
static int command_busy;

void ui_worldgen_command_core_initialize(void) {
    command_busy = 0;
    ui_worldgen_control_state_init_fresh();
}

int ui_worldgen_command_core_busy(void) {
    return command_busy;
}

static void refresh(const UiWorldgenCommandHost *host, int full_refresh) {
    if (host && host->refresh_controls) {
        host->refresh_controls(host->context, full_refresh);
    }
}

static int execute_generate(const UiWorldgenCommandHost *host) {
    int success = 0;
    command_busy = 1;
    diagnostics.generate_commands++;
    if (host && host->commit_inputs) host->commit_inputs(host->context);
    ui_worldgen_control_state_resync(UI_WORLDGEN_RESYNC_KEEP_APPLIED);
    if (host && host->run_generator) {
        diagnostics.generator_calls++;
        success = host->run_generator(host->context);
    }
    if (success) {
        diagnostics.successful_generations++;
        ui_worldgen_control_state_mark_applied();
    } else {
        diagnostics.failed_generations++;
        ui_worldgen_control_state_mark_generation_failed();
    }
    refresh(host, 1);
    command_busy = 0;
    return success;
}

int ui_worldgen_command_core_execute(UiWorldgenCommandKind command,
                                     const UiWorldgenCommandHost *host) {
    if (command_busy) {
        diagnostics.blocked_commands++;
        return 0;
    }
    if (command == UI_WORLDGEN_COMMAND_GENERATE) {
        return execute_generate(host);
    }
    if (command == UI_WORLDGEN_COMMAND_DICE) {
        diagnostics.dice_commands++;
        ui_worldgen_randomize_all();
        ui_worldgen_control_state_resync(UI_WORLDGEN_RESYNC_KEEP_APPLIED);
        refresh(host, 0);
        return 1;
    }
    if (command == UI_WORLDGEN_COMMAND_RESET) {
        diagnostics.reset_commands++;
        ui_worldgen_control_state_apply_balanced();
        refresh(host, 0);
        return 1;
    }
    return 0;
}

void ui_worldgen_command_core_get_diagnostics(
    UiWorldgenCommandDiagnostics *out) {
    if (out) *out = diagnostics;
}

void ui_worldgen_command_core_reset_diagnostics(void) {
    memset(&diagnostics, 0, sizeof(diagnostics));
}
