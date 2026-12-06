#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_INTERACTION_PROBE_TARGETS_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_INTERACTION_PROBE_TARGETS_H

#include "platform/sdl_render.h"
#include "ui/ui_worldgen_panel_layout.h"

int sdl_worldgen_probe_reveal_target(
    RECT client, UiWorldgenControlTarget target,
    UiWorldgenPanelLayout *panel, RECT *rect);
int sdl_worldgen_probe_click_target(
    RECT client, SdlMapRenderer *map, UiWorldgenControlTarget target);
void sdl_worldgen_probe_target_matrix(
    RECT client, const char *size_name, int *checks, int *failures);
void sdl_worldgen_probe_action_matrix(
    RECT client, int *checks, int *failures);
void sdl_worldgen_probe_clip(int *checks, int *failures);

#endif
