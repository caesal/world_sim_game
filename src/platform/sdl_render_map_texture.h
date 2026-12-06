#ifndef WORLD_SIM_PLATFORM_SDL_RENDER_MAP_TEXTURE_H
#define WORLD_SIM_PLATFORM_SDL_RENDER_MAP_TEXTURE_H

#ifdef _WIN32

typedef struct { int unused; } SdlRenderMapTextureDiagnostics;

#else

#include <stdint.h>

#include "core/render_snapshot.h"
#include "platform/sdl_render.h"

typedef struct {
    unsigned int ensure_calls;
    unsigned int cache_hits;
    unsigned int build_attempts;
    unsigned int successful_builds;
    unsigned int failed_builds;
    unsigned int validation_failures;
    uint64_t tile_visits;
} SdlRenderMapTextureDiagnostics;

void sdl_render_map_texture_init(SdlMapRenderer *map);
void sdl_render_map_texture_shutdown(SdlMapRenderer *map);
void sdl_render_map_texture_invalidate(SdlMapRenderer *map);
int sdl_render_map_texture_ensure(
    SdlMapRenderer *map, SDL_Renderer *renderer,
    const RenderSnapshot *snapshot, int mode);
int sdl_render_map_texture_prewarm_published(
    SdlMapRenderer *map, SDL_Renderer *renderer, int mode);
int sdl_render_map_texture_is_current(
    const SdlMapRenderer *map, const RenderSnapshot *snapshot, int mode);
void sdl_render_map_texture_get_diagnostics(
    SdlRenderMapTextureDiagnostics *out);
void sdl_render_map_texture_reset_diagnostics(void);
void sdl_render_map_texture_validation_fail_next_builds(int count);

#endif

#endif
