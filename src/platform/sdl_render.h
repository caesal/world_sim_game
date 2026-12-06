#ifndef WORLD_SIM_SDL_RENDER_H
#define WORLD_SIM_SDL_RENDER_H

#include "platform/sdl_text.h"

typedef struct {
    SDL_Texture *map_texture;
    SDL_Texture *map_staging_texture;
    int texture_w;
    int texture_h;
    int staging_w;
    int staging_h;
    int texture_mode;
    int dirty;
    unsigned int texture_revision;
} SdlMapRenderer;

typedef enum {
    SDL_RENDER_DRAW_FATAL = 0,
    SDL_RENDER_DRAW_PRESENTED = 1,
    SDL_RENDER_DRAW_RETRYABLE_MAP = 2
} SdlRenderDrawResult;

void sdl_render_init(SdlMapRenderer *map);
void sdl_render_shutdown(SdlMapRenderer *map);
void sdl_render_invalidate_map(SdlMapRenderer *map);
SdlRenderDrawResult sdl_render_draw(
    SdlMapRenderer *map, SDL_Renderer *renderer, SdlText *text,
    int window_w, int window_h, int mode, int running,
    int months_per_tick);
SdlRenderDrawResult sdl_render_draw_backbuffer(
    SdlMapRenderer *map, SDL_Renderer *renderer, SdlText *text,
    int window_w, int window_h, int mode, int running,
    int months_per_tick);

#endif
