#ifndef WORLD_SIM_SDL_INPUT_H
#define WORLD_SIM_SDL_INPUT_H

#include "platform/sdl_render.h"

typedef struct {
    int focus_lost;
    int mouse_leave;
    int mouse_up;
    int resized;
    int width;
    int height;
} SdlInputGenerationLifecycle;

void sdl_input_handle_event(const SDL_Event *event, SDL_Window *window,
                            SdlMapRenderer *map, int *quit);
void sdl_input_generation_lifecycle_reset(
    SdlInputGenerationLifecycle *lifecycle);
int sdl_input_generation_lifecycle_note(
    SdlInputGenerationLifecycle *lifecycle, SDL_Window *window,
    const SDL_Event *event);
void sdl_input_generation_lifecycle_reconcile(
    SDL_Window *window, SdlMapRenderer *map,
    SdlInputGenerationLifecycle *lifecycle);

#endif
