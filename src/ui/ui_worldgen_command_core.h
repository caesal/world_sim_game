#ifndef WORLD_SIM_UI_WORLDGEN_COMMAND_CORE_H
#define WORLD_SIM_UI_WORLDGEN_COMMAND_CORE_H

typedef enum {
    UI_WORLDGEN_COMMAND_GENERATE = 0,
    UI_WORLDGEN_COMMAND_DICE,
    UI_WORLDGEN_COMMAND_RESET
} UiWorldgenCommandKind;

typedef struct {
    unsigned int generate_commands;
    unsigned int generator_calls;
    unsigned int successful_generations;
    unsigned int failed_generations;
    unsigned int blocked_commands;
    unsigned int dice_commands;
    unsigned int reset_commands;
} UiWorldgenCommandDiagnostics;

typedef struct {
    void *context;
    void (*commit_inputs)(void *context);
    int (*run_generator)(void *context);
    void (*refresh_controls)(void *context, int full_refresh);
} UiWorldgenCommandHost;

void ui_worldgen_command_core_initialize(void);
int ui_worldgen_command_core_execute(UiWorldgenCommandKind command,
                                     const UiWorldgenCommandHost *host);
int ui_worldgen_command_core_busy(void);
void ui_worldgen_command_core_get_diagnostics(
    UiWorldgenCommandDiagnostics *out);
void ui_worldgen_command_core_reset_diagnostics(void);

#endif
