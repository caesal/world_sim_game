#ifdef _WIN32

int world_sim_sdl_worldgen_progress_host_stub;

#else

#include "platform/sdl_worldgen_progress_host.h"

#include "core/game_state.h"
#include "core/worldgen_attempt.h"
#include "core/worldgen_fault_injection.h"
#include "core/worldgen_progress.h"
#include "platform/sdl_gdi_compat.h"
#include "platform/sdl_render_map_texture.h"
#include "render/worldgen_progress_overlay.h"

#include <string.h>

static int progress_event_is_input(SDL_EventType type) {
    return type == SDL_EVENT_KEY_DOWN || type == SDL_EVENT_KEY_UP ||
           type == SDL_EVENT_TEXT_EDITING || type == SDL_EVENT_TEXT_INPUT ||
           type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
           type == SDL_EVENT_MOUSE_BUTTON_UP ||
           type == SDL_EVENT_MOUSE_MOTION || type == SDL_EVENT_MOUSE_WHEEL;
}

static void pump_safe_events(SdlWorldgenProgressHost *host) {
    SDL_Event event;
    if (!host || !host->window) return;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT ||
            event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            if (!host->deferred_quit)
                host->diagnostics.deferred_close_requests++;
            host->deferred_quit = 1;
        } else if (sdl_input_generation_lifecycle_note(
                       &host->lifecycle, host->window, &event)) {
            host->diagnostics.lifecycle_events++;
            if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
                host->diagnostics.focus_loss_events++;
            else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
                host->diagnostics.mouse_leave_events++;
            else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
                host->diagnostics.mouse_up_events++;
            else {
                host->diagnostics.resize_events++;
                host->diagnostics.last_resize_width = host->lifecycle.width;
                host->diagnostics.last_resize_height = host->lifecycle.height;
            }
        } else if (progress_event_is_input(event.type)) {
            host->diagnostics.blocked_input_events++;
        }
    }
}

static void draw_progress_only(SdlWorldgenProgressHost *host) {
    RECT client;
    HDC hdc;
    int width;
    int height;
    if (!host || !host->window || !host->renderer || !host->text ||
        host->presenting) return;
    host->presenting = 1;
    SDL_GetWindowSize(host->window, &width, &height);
    client = (RECT){0, 0, width, height};
    SDL_SetRenderDrawColor(host->renderer, 15, 20, 25, 255);
    SDL_RenderClear(host->renderer);
    hdc = sdl_gdi_begin(host->renderer, host->text, client);
    if (hdc) {
        draw_worldgen_progress_overlay(hdc, client);
        sdl_gdi_end(hdc);
    }
    SDL_RenderPresent(host->renderer);
    host->diagnostics.progress_frames++;
    host->presenting = 0;
}

static void present_progress(void *context) {
    SdlWorldgenProgressHost *host = (SdlWorldgenProgressHost *)context;
    WorldGenProgress progress;
    if (!host) return;
    worldgen_progress_get(&progress);
    host->diagnostics.progress_callbacks++;
    if (progress.stage >= 0 && progress.stage < 32) {
        unsigned int bit = 1u << (unsigned int)progress.stage;
        if (!(host->stage_mask & bit)) {
            host->stage_mask |= bit;
            host->diagnostics.distinct_stage_count++;
        }
    }
    pump_safe_events(host);
    draw_progress_only(host);
}

static void request_redraw(void *context) {
    SdlWorldgenProgressHost *host = (SdlWorldgenProgressHost *)context;
    if (!host) return;
    host->diagnostics.redraw_requests++;
}

static int prewarm_published(void *context) {
    SdlWorldgenProgressHost *host = (SdlWorldgenProgressHost *)context;
    int injected;
    int result;
    if (!host || !host->map || !host->renderer) return 0;
    host->diagnostics.prewarm_calls++;
    injected = worldgen_fault_injection_should_fail(
        WORLDGEN_FAULT_PREWARM_ALLOCATION);
    if (injected)
        sdl_render_map_texture_validation_fail_next_builds(1);
    result = sdl_render_map_texture_prewarm_published(
        host->map, host->renderer, display_mode);
    host->presentation_pending = !result;
    if (!result) {
        host->diagnostics.prewarm_failures++;
        worldgen_attempt_record_failure(injected ?
            WORLDGEN_FAILURE_PREWARM_ALLOCATION_INJECTED :
            WORLDGEN_FAILURE_PREWARM_BUILD);
    }
    return result;
}

static GameWorldgenPresentationHost game_host(
    SdlWorldgenProgressHost *host) {
    GameWorldgenPresentationHost result;
    result.context = host;
    result.present_progress = present_progress;
    result.request_redraw = request_redraw;
    result.prewarm_published = prewarm_published;
    result.after_worldgen_ready = NULL;
    return result;
}

void sdl_worldgen_progress_host_init(
    SdlWorldgenProgressHost *host, SDL_Window *window,
    SDL_Renderer *renderer, SdlText *text, SdlMapRenderer *map, int *quit) {
    if (!host) return;
    memset(host, 0, sizeof(*host));
    host->window = window;
    host->renderer = renderer;
    host->text = text;
    host->map = map;
    host->quit = quit;
}

int sdl_worldgen_progress_host_generate(SdlWorldgenProgressHost *host) {
    GameWorldgenPresentationHost presentation;
    int result;
    if (!host) return game_request_new_world_with_host(NULL);
    host->diagnostics.generator_calls++;
    host->stage_mask = 0;
    host->deferred_quit = 0;
    host->presentation_pending = 1;
    sdl_input_generation_lifecycle_reset(&host->lifecycle);
    presentation = game_host(host);
    result = game_request_new_world_with_host(&presentation);
    pump_safe_events(host);
    sdl_input_generation_lifecycle_reconcile(
        host->window, host->map, &host->lifecycle);
    host->diagnostics.lifecycle_reconciliations++;
    if (!result) host->presentation_pending = 0;
    if (host->deferred_quit && host->quit) *host->quit = 1;
    return result;
}

int sdl_worldgen_progress_host_presentation_pending(
    const SdlWorldgenProgressHost *host) {
    return host && host->presentation_pending;
}

int sdl_worldgen_progress_host_service_presentation(
    SdlWorldgenProgressHost *host) {
    (void)host;
    return game_worldgen_service_pending_presentation();
}

void sdl_worldgen_progress_host_get_diagnostics(
    const SdlWorldgenProgressHost *host,
    SdlWorldgenProgressDiagnostics *out) {
    if (host && out) *out = host->diagnostics;
}

#endif
