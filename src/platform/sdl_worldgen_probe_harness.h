#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_PROBE_HARNESS_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_PROBE_HARNESS_H

#ifndef _WIN32

#include "platform/sdl_render.h"
#include "platform/sdl_worldgen_progress_host.h"
#include "ui/ui_worldgen_panel_layout.h"

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SdlText text;
    SdlMapRenderer map;
    SdlWorldgenProgressHost progress;
    RECT client;
    int quit;
} SdlWorldgenProbeHarness;

int sdl_worldgen_probe_harness_init(
    SdlWorldgenProbeHarness *harness, int width, int height);
void sdl_worldgen_probe_harness_resize(
    SdlWorldgenProbeHarness *harness, int width, int height);
void sdl_worldgen_probe_harness_shutdown(
    SdlWorldgenProbeHarness *harness);
void sdl_worldgen_probe_dispatch_motion(
    SdlWorldgenProbeHarness *harness, int x, int y);
void sdl_worldgen_probe_dispatch_button(
    SdlWorldgenProbeHarness *harness, Uint32 type, int x, int y);
void sdl_worldgen_probe_dispatch_wheel(
    SdlWorldgenProbeHarness *harness, int x, int y, float amount);
void sdl_worldgen_probe_dispatch_key(
    SdlWorldgenProbeHarness *harness, SDL_Keycode key,
    SDL_Keymod modifiers, int repeat);
void sdl_worldgen_probe_dispatch_text(
    SdlWorldgenProbeHarness *harness, const char *text);
void sdl_worldgen_probe_dispatch_editing(
    SdlWorldgenProbeHarness *harness, const char *text,
    int start, int length);
void sdl_worldgen_probe_dispatch_window(
    SdlWorldgenProbeHarness *harness, Uint32 type);
int sdl_worldgen_probe_dispatch_target(
    SdlWorldgenProbeHarness *harness, UiWorldgenControlTarget target,
    RECT *out_rect);

#endif

#endif
