#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_CIV_FORM_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_CIV_FORM_H

#include <stddef.h>

#include "ui/ui_worldgen_layout.h"

int sdl_worldgen_civ_form_action(
    int apply, const char *name, char symbol,
    const int metrics[WORLDGEN_CORE_METRIC_COUNT]);
void sdl_worldgen_civ_form_randomize(
    char *name, size_t name_size, char *symbol, size_t symbol_size,
    int metrics[WORLDGEN_CORE_METRIC_COUNT]);

#endif
