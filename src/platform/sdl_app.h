#ifndef WORLD_SIM_SDL_APP_H
#define WORLD_SIM_SDL_APP_H

#include "platform/sdl_worldgen_progress_host.h"

int run_sdl_game(void);
int run_sdl_render_smoke(const char *path);
int sdl_app_service_worldgen_presentation(SdlWorldgenProgressHost *host);

#endif
