#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_PROGRESS_HOST_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_PROGRESS_HOST_H

#include "game/game_worldgen.h"

#ifdef _WIN32

typedef struct { int unused; } SdlWorldgenProgressHost;

#else

#include "platform/sdl_input.h"
#include "platform/sdl_render.h"
#include "platform/sdl_text.h"

typedef struct {
    unsigned int generator_calls;
    unsigned int progress_callbacks;
    unsigned int progress_frames;
    unsigned int distinct_stage_count;
    unsigned int redraw_requests;
    unsigned int prewarm_calls;
    unsigned int prewarm_failures;
    unsigned int blocked_input_events;
    unsigned int deferred_close_requests;
    unsigned int lifecycle_events;
    unsigned int lifecycle_reconciliations;
    unsigned int focus_loss_events;
    unsigned int mouse_leave_events;
    unsigned int mouse_up_events;
    unsigned int resize_events;
    int last_resize_width;
    int last_resize_height;
} SdlWorldgenProgressDiagnostics;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SdlText *text;
    SdlMapRenderer *map;
    int *quit;
    int deferred_quit;
    int presenting;
    int presentation_pending;
    unsigned int stage_mask;
    SdlInputGenerationLifecycle lifecycle;
    SdlWorldgenProgressDiagnostics diagnostics;
} SdlWorldgenProgressHost;

void sdl_worldgen_progress_host_init(
    SdlWorldgenProgressHost *host, SDL_Window *window,
    SDL_Renderer *renderer, SdlText *text, SdlMapRenderer *map, int *quit);
int sdl_worldgen_progress_host_generate(SdlWorldgenProgressHost *host);
int sdl_worldgen_progress_host_presentation_pending(
    const SdlWorldgenProgressHost *host);
int sdl_worldgen_progress_host_service_presentation(
    SdlWorldgenProgressHost *host);
void sdl_worldgen_progress_host_get_diagnostics(
    const SdlWorldgenProgressHost *host,
    SdlWorldgenProgressDiagnostics *out);

#endif

#endif
