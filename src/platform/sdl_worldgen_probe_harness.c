#ifdef _WIN32

int world_sim_sdl_worldgen_probe_harness_stub;

#else

#include "platform/sdl_worldgen_probe_harness.h"

#include "core/game_state.h"
#include "platform/platform_resource.h"
#include "platform/sdl_input.h"
#include "platform/sdl_worldgen_focus.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_interaction_probe_targets.h"
#include "ui/ui_layout.h"

#include <stdio.h>
#include <string.h>

static void dispatch(SdlWorldgenProbeHarness *harness, SDL_Event *event) {
    if (!harness || !event) return;
    sdl_input_handle_event(
        event, harness->window, &harness->map, &harness->quit);
}

int sdl_worldgen_probe_harness_init(
    SdlWorldgenProbeHarness *harness, int width, int height) {
    char error[256];
    if (!harness) return 0;
    memset(harness, 0, sizeof(*harness));
    sdl_render_init(&harness->map);
    if (!platform_resource_init(error, sizeof(error))) {
        fprintf(stderr, "worldgen probe resource init: %s\n", error);
        return 0;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "worldgen probe SDL_Init: %s\n", SDL_GetError());
        return 0;
    }
    if (!sdl_text_init(&harness->text, error, sizeof(error))) {
        fprintf(stderr, "worldgen probe text init: %s\n", error);
        SDL_Quit();
        return 0;
    }
    harness->window = SDL_CreateWindow(
        "World Sim Interaction Probe", width, height, SDL_WINDOW_HIDDEN);
    if (!harness->window) {
        fprintf(stderr, "worldgen probe window: %s\n", SDL_GetError());
        sdl_text_shutdown(&harness->text);
        SDL_Quit();
        return 0;
    }
    harness->renderer = SDL_CreateRenderer(harness->window, NULL);
    if (!harness->renderer) {
        fprintf(stderr, "worldgen probe renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(harness->window);
        sdl_text_shutdown(&harness->text);
        SDL_Quit();
        return 0;
    }
    harness->client = (RECT){0, 0, width, height};
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_focus_validation_set_capture_result(1);
    sdl_worldgen_progress_host_init(
        &harness->progress, harness->window, harness->renderer,
        &harness->text, &harness->map, &harness->quit);
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    return 1;
}

void sdl_worldgen_probe_harness_resize(
    SdlWorldgenProbeHarness *harness, int width, int height) {
    SDL_Event event;
    if (!harness || !harness->window) return;
    SDL_SetWindowSize(harness->window, width, height);
    harness->client = (RECT){0, 0, width, height};
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_RESIZED;
    event.window.windowID = SDL_GetWindowID(harness->window);
    event.window.data1 = width;
    event.window.data2 = height;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_harness_shutdown(
    SdlWorldgenProbeHarness *harness) {
    if (!harness) return;
    sdl_worldgen_input_deactivate(harness->window, harness->client);
    sdl_worldgen_focus_validation_set_capture_result(-1);
    sdl_worldgen_input_bind_runtime(NULL, NULL);
    sdl_render_shutdown(&harness->map);
    if (harness->renderer) SDL_DestroyRenderer(harness->renderer);
    if (harness->window) SDL_DestroyWindow(harness->window);
    sdl_text_shutdown(&harness->text);
    SDL_Quit();
    memset(harness, 0, sizeof(*harness));
}

void sdl_worldgen_probe_dispatch_motion(
    SdlWorldgenProbeHarness *harness, int x, int y) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(harness->window);
    event.motion.x = (float)x;
    event.motion.y = (float)y;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_button(
    SdlWorldgenProbeHarness *harness, Uint32 type, int x, int y) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.button.windowID = SDL_GetWindowID(harness->window);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.clicks = 1;
    event.button.x = (float)x;
    event.button.y = (float)y;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_wheel(
    SdlWorldgenProbeHarness *harness, int x, int y, float amount) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = SDL_GetWindowID(harness->window);
    event.wheel.y = amount;
    event.wheel.mouse_x = (float)x;
    event.wheel.mouse_y = (float)y;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_key(
    SdlWorldgenProbeHarness *harness, SDL_Keycode key,
    SDL_Keymod modifiers, int repeat) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(harness->window);
    event.key.key = key;
    event.key.mod = modifiers;
    event.key.down = true;
    event.key.repeat = !!repeat;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_text(
    SdlWorldgenProbeHarness *harness, const char *text) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID(harness->window);
    event.text.text = text;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_editing(
    SdlWorldgenProbeHarness *harness, const char *text,
    int start, int length) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_EDITING;
    event.edit.windowID = SDL_GetWindowID(harness->window);
    event.edit.text = text;
    event.edit.start = start;
    event.edit.length = length;
    dispatch(harness, &event);
}

void sdl_worldgen_probe_dispatch_window(
    SdlWorldgenProbeHarness *harness, Uint32 type) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.window.windowID = SDL_GetWindowID(harness->window);
    dispatch(harness, &event);
}

int sdl_worldgen_probe_dispatch_target(
    SdlWorldgenProbeHarness *harness, UiWorldgenControlTarget target,
    RECT *out_rect) {
    UiWorldgenPanelLayout panel;
    RECT rect;
    if (!harness || !sdl_worldgen_probe_reveal_target(
            harness->client, target, &panel, &rect)) return 0;
    sdl_worldgen_probe_dispatch_motion(
        harness, (rect.left + rect.right) / 2,
        (rect.top + rect.bottom) / 2);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_DOWN,
        (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    sdl_worldgen_probe_dispatch_button(
        harness, SDL_EVENT_MOUSE_BUTTON_UP,
        (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    if (out_rect) *out_rect = rect;
    return 1;
}

#endif
