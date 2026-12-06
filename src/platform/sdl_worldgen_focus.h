#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_FOCUS_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_FOCUS_H

#ifndef _WIN32

#include "platform/sdl_text.h"
#include "ui/ui_worldgen_panel_layout.h"

void sdl_worldgen_focus_bind_text(SdlText *text);
void sdl_worldgen_focus_sync(SDL_Window *window, RECT client);
int sdl_worldgen_focus_text_target(
    SDL_Window *window, RECT client,
    const UiWorldgenPanelLayout *panel,
    UiWorldgenControlTarget target, int mouse_x);
void sdl_worldgen_focus_clear_text(SDL_Window *window, RECT client);
int sdl_worldgen_focus_capture_pointer(SDL_Window *window);
void sdl_worldgen_focus_release_pointer(SDL_Window *window, int clear_hover);
void sdl_worldgen_focus_cleanup(SDL_Window *window, RECT client);
void sdl_worldgen_focus_mouse_leave(SDL_Window *window, RECT client);
void sdl_worldgen_focus_reconcile_capture(SDL_Window *window);
int sdl_worldgen_focus_capture_owned(void);
void sdl_worldgen_focus_validation_set_capture_owned(int owned);
void sdl_worldgen_focus_validation_set_capture_result(int result);

#endif

#endif
