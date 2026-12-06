#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_INPUT_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_INPUT_H

#include "platform/platform_types.h"
#include "platform/sdl_render.h"
#include "platform/sdl_worldgen_progress_host.h"
#include "ui/ui_worldgen_control_state.h"

typedef struct {
    unsigned int mouse_downs;
    unsigned int mouse_moves;
    unsigned int mouse_ups;
    unsigned int drag_updates;
    unsigned int activations;
    unsigned int release_outside_cancels;
    unsigned int wheel_changes;
    unsigned int capture_failures;
} SdlWorldgenInputDiagnostics;

void sdl_worldgen_input_initialize(void);
void sdl_worldgen_input_bind_runtime(
    SdlWorldgenProgressHost *host, void *text_context);
UiWorldgenControlTarget sdl_worldgen_input_hit_test(
    RECT client, int x, int y);
int sdl_worldgen_input_mouse_down(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y);
int sdl_worldgen_input_mouse_move(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y);
int sdl_worldgen_input_mouse_up(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y);
int sdl_worldgen_input_wheel(
    SDL_Window *window, RECT client, int x, int y, int steps);
int sdl_worldgen_input_key(
    SDL_Window *window, SdlMapRenderer *map, RECT client, SDL_Keycode key,
    SDL_Keymod modifiers);
int sdl_worldgen_input_text(
    SDL_Window *window, RECT client, const char *text);
int sdl_worldgen_input_text_editing(
    SDL_Window *window, RECT client, const char *text,
    int start, int length);
int sdl_worldgen_input_generate(
    SDL_Window *window, SdlMapRenderer *map, RECT client);
void sdl_worldgen_input_sync_text(SDL_Window *window, RECT client);
void sdl_worldgen_input_resize(SDL_Window *window, RECT client);
void sdl_worldgen_input_deactivate(SDL_Window *window, RECT client);
void sdl_worldgen_input_window_focus_lost(
    SDL_Window *window, RECT client);
void sdl_worldgen_input_mouse_leave(
    SDL_Window *window, RECT client);
void sdl_worldgen_input_cancel_pointer(
    SDL_Window *window, int clear_hover);
void sdl_worldgen_input_reconcile_capture(SDL_Window *window);

void sdl_worldgen_input_get_diagnostics(
    SdlWorldgenInputDiagnostics *out);
void sdl_worldgen_input_reset_diagnostics(void);
void sdl_worldgen_input_set_generate_hook_for_tests(
    int (*hook)(void *context));

#endif
