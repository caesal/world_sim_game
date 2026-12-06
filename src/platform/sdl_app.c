#include "platform/sdl_app.h"

#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "core/version.h"
#include "game/game_loop.h"
#include "game/game_worldgen.h"
#include "platform/platform_resource.h"
#include "platform/sdl_input.h"
#include "platform/sdl_render.h"
#include "platform/sdl_world.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_progress_host.h"
#include "render/icons.h"
#include "render/worldgen_ui_assets.h"
#include "sim/simulation_worker.h"
#include "ui/ui_layout.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string.h>

static int init_runtime_resources(void) {
    char error[256];
    if (platform_resource_init(error, sizeof(error))) return 1;
    fprintf(stderr, "resource root: %s\n", error);
    return 0;
}

int sdl_app_service_worldgen_presentation(SdlWorldgenProgressHost *host) {
    return sdl_worldgen_progress_host_service_presentation(host);
}

int run_sdl_game(void) {
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SdlText text;
    SdlMapRenderer map;
    SdlWorldgenProgressHost progress_host;
    char error[256];
    int quit = 0;
    int running = 0;
    int months_per_tick = speed_index + 1;

    memset(&text, 0, sizeof(text));
    sdl_render_init(&map);
    if (!init_runtime_resources()) return 1;
    if (!SDL_SetAppMetadata("World Sim", WORLD_SIM_VERSION,
                            "local.world-sim")) {
        fprintf(stderr, "SDL_SetAppMetadata: %s\n", SDL_GetError());
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (!sdl_text_init(&text, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        SDL_Quit();
        return 1;
    }
    window = SDL_CreateWindow("World Sim Game", WINDOW_W, WINDOW_H, SDL_WINDOW_RESIZABLE);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        sdl_text_shutdown(&text);
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        sdl_text_shutdown(&text);
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window);
    SDL_RaiseWindow(window);

    sdl_world_reset_blank();
    sdl_worldgen_input_initialize();
    sdl_worldgen_progress_host_init(
        &progress_host, window, renderer, &text, &map, &quit);
    sdl_worldgen_input_bind_runtime(&progress_host, &text);
    {
        RECT client = {0, 0, WINDOW_W, WINDOW_H};
        ui_side_panel_apply_state(client);
    }
    sdl_render_invalidate_map(&map);
    while (!quit) {
        SDL_Event event;
        int window_w;
        int window_h;
        int redraw;
        SdlRenderDrawResult draw_result;

        while (SDL_PollEvent(&event)) {
            sdl_input_handle_event(&event, window, &map, &quit);
        }
        if (quit) break;

        running = auto_run;
        months_per_tick = speed_index + 1;
        sdl_app_service_worldgen_presentation(&progress_host);
        if (sdl_worldgen_progress_host_presentation_pending(&progress_host)) {
            SDL_Delay(16);
            continue;
        }
        redraw = game_loop_tick_frame();
        if (redraw != GAME_REDRAW_NONE) sdl_render_invalidate_map(&map);
        SDL_GetWindowSize(window, &window_w, &window_h);
        draw_result = sdl_render_draw(
            &map, renderer, &text, window_w, window_h,
            display_mode, running, months_per_tick);
        if (draw_result == SDL_RENDER_DRAW_RETRYABLE_MAP) {
            SDL_Delay(16);
            continue;
        }
        if (draw_result == SDL_RENDER_DRAW_FATAL) {
            fprintf(stderr, "SDL render failed: %s\n", SDL_GetError());
            break;
        }
        SDL_Delay(16);
    }

    sdl_render_shutdown(&map);
    worldgen_ui_assets_release();
    icon_assets_release();
    simulation_worker_shutdown();
    render_snapshot_shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    sdl_text_shutdown(&text);
    SDL_Quit();
    return 0;
}

int run_sdl_render_smoke(const char *path) {
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Surface *surface = NULL;
    SdlText text;
    SdlMapRenderer map;
    char error[256];
    int ok = 0;
    const char *out_path = path && path[0] ? path : "world_sim_render_smoke.bmp";

    memset(&text, 0, sizeof(text));
    sdl_render_init(&map);
    if (!init_runtime_resources()) return 1;
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    if (!sdl_text_init(&text, error, sizeof(error))) goto done;
    window = SDL_CreateWindow("World Sim Render Smoke", 1280, 820, SDL_WINDOW_HIDDEN);
    if (!window) goto done;
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) goto done;
    sdl_world_generate_default(25, MAP_SIZE_SMALL);
    {
        RECT client = {0, 0, 1280, 820};
        ui_side_panel_apply_state(client);
    }
    if (sdl_render_draw_backbuffer(
            &map, renderer, &text, 1280, 820, display_mode,
            auto_run, speed_index + 1) != SDL_RENDER_DRAW_PRESENTED) {
        goto done;
    }
    surface = SDL_RenderReadPixels(renderer, NULL);
    if (!surface) goto done;
    ok = SDL_SaveBMP(surface, out_path) ? 1 : 0;
done:
    if (surface) SDL_DestroySurface(surface);
    sdl_render_shutdown(&map);
    worldgen_ui_assets_release();
    icon_assets_release();
    simulation_worker_shutdown();
    render_snapshot_shutdown();
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    sdl_text_shutdown(&text);
    SDL_Quit();
    return ok ? 0 : 1;
}
