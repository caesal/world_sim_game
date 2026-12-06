#ifdef _WIN32

int world_sim_sdl_render_map_texture_stub;

#else

#include "platform/sdl_render_map_texture.h"

#include "core/game_state.h"
#include "ui/ui_types.h"

#include <string.h>

static SdlRenderMapTextureDiagnostics diagnostics;
static int validation_fail_builds;

static Color32 color_blend(Color32 base, Color32 overlay, int percent) {
    int r = GetRValue(base) * (100 - percent) / 100 +
        GetRValue(overlay) * percent / 100;
    int g = GetGValue(base) * (100 - percent) / 100 +
        GetGValue(overlay) * percent / 100;
    int b = GetBValue(base) * (100 - percent) / 100 +
        GetBValue(overlay) * percent / 100;
    return RGB(r, g, b);
}

static Uint32 pixel_from_color(Color32 color) {
    return 0xff000000u | ((Uint32)GetRValue(color) << 16) |
           ((Uint32)GetGValue(color) << 8) | (Uint32)GetBValue(color);
}

static Color32 geography_color(Geography geography) {
    switch (geography) {
        case GEO_OCEAN: return RGB(74, 139, 201);
        case GEO_COAST: return RGB(199, 224, 201);
        case GEO_PLAIN: return RGB(189, 190, 157);
        case GEO_HILL: return RGB(140, 125, 88);
        case GEO_MOUNTAIN: return RGB(101, 92, 81);
        case GEO_PLATEAU: return RGB(154, 141, 106);
        case GEO_BASIN: return RGB(165, 166, 135);
        case GEO_CANYON: return RGB(158, 104, 74);
        case GEO_VOLCANO: return RGB(83, 71, 68);
        case GEO_LAKE: return RGB(87, 154, 207);
        case GEO_BAY: return RGB(98, 171, 215);
        case GEO_DELTA: return RGB(134, 177, 111);
        case GEO_WETLAND: return RGB(106, 154, 112);
        case GEO_OASIS: return RGB(118, 178, 118);
        case GEO_ISLAND: return RGB(154, 184, 112);
        default: return RGB(0, 0, 0);
    }
}

static Color32 climate_color(Climate climate) {
    switch (climate) {
        case CLIMATE_TROPICAL_RAINFOREST: return RGB(30, 126, 52);
        case CLIMATE_TROPICAL_MONSOON: return RGB(74, 164, 62);
        case CLIMATE_TROPICAL_SAVANNA: return RGB(170, 188, 75);
        case CLIMATE_DESERT: return RGB(224, 174, 74);
        case CLIMATE_SEMI_ARID: return RGB(194, 176, 94);
        case CLIMATE_MEDITERRANEAN: return RGB(151, 183, 93);
        case CLIMATE_OCEANIC: return RGB(83, 150, 93);
        case CLIMATE_TEMPERATE_MONSOON: return RGB(96, 170, 83);
        case CLIMATE_CONTINENTAL: return RGB(149, 176, 96);
        case CLIMATE_SUBARCTIC: return RGB(87, 137, 103);
        case CLIMATE_TUNDRA: return RGB(178, 185, 153);
        case CLIMATE_ICE_CAP: return RGB(233, 238, 233);
        case CLIMATE_ALPINE: return RGB(172, 168, 150);
        case CLIMATE_HIGHLAND_PLATEAU: return RGB(164, 154, 120);
        default: return RGB(0, 0, 0);
    }
}

static Color32 region_color(int region_id) {
    unsigned int h = (unsigned int)(region_id + 1) * 2654435761u;
    return RGB(96 + (h & 63), 104 + ((h >> 8) & 63),
               112 + ((h >> 16) & 63));
}

static int tile_is_land(const SnapshotTile *tile) {
    return tile && tile->geography != GEO_OCEAN &&
        tile->geography != GEO_COAST && tile->geography != GEO_LAKE &&
        tile->geography != GEO_BAY;
}

static Color32 overview_color(const SnapshotTile *tile) {
    Color32 base = geography_color((Geography)tile->geography);
    Color32 climate = climate_color((Climate)tile->climate);
    int blend = tile_is_land(tile) ? 48 : 18;
    Color32 color = color_blend(base, climate, blend);
    int elev = tile->elevation;
    if (!tile_is_land(tile)) return color;
    if (elev > 55) {
        return color_blend(color, RGB(38, 35, 32),
                           clamp((elev - 55) / 3, 0, 18));
    }
    return color_blend(color, RGB(236, 230, 198),
                       clamp((55 - elev) / 4, 0, 12));
}

static Color32 route_potential_color(const SnapshotTile *tile) {
    if (!tile) return RGB(0, 0, 0);
    if (tile_is_land(tile)) {
        if (tile->region_id >= 0) {
            return color_blend(region_color(tile->region_id),
                               RGB(35, 42, 38), 54);
        }
        return color_blend(overview_color(tile), RGB(35, 42, 38), 46);
    }
    if (tile->water_deep_percent > 62 || tile->water_depth > 150)
        return RGB(38, 92, 154);
    if (tile->water_deep_percent > 28 || tile->water_depth > 92)
        return RGB(54, 122, 184);
    return RGB(92, 177, 214);
}

static Color32 tile_color(const RenderSnapshot *snapshot,
                          int x, int y, int mode) {
    const SnapshotTile *tile = render_snapshot_tile_at(snapshot, x, y);
    if (!tile) return RGB(0, 0, 0);
    if (mode == DISPLAY_POLITICAL && tile->owner >= 0 &&
        tile->owner < snapshot->civ_count &&
        snapshot->civs[tile->owner].alive) {
        return snapshot->civs[tile->owner].color;
    }
    if (mode == DISPLAY_GEOGRAPHY)
        return geography_color((Geography)tile->geography);
    if (mode == DISPLAY_CLIMATE)
        return climate_color((Climate)tile->climate);
    if (mode == DISPLAY_REGIONS && tile->region_id >= 0)
        return region_color(tile->region_id);
    if (mode == DISPLAY_ROUTE_POTENTIAL) return route_potential_color(tile);
    return overview_color(tile);
}

static int owner_alive(const RenderSnapshot *snapshot, int owner) {
    return snapshot && owner >= 0 && owner < snapshot->civ_count &&
        snapshot->civs[owner].alive;
}

static int neighbor_edge(const RenderSnapshot *snapshot, int x, int y,
                         int nx, int ny, int mode) {
    const SnapshotTile *tile = render_snapshot_tile_at(snapshot, x, y);
    const SnapshotTile *next = render_snapshot_tile_at(snapshot, nx, ny);
    if (!tile || !next) return 0;
    if (tile_is_land(tile) != tile_is_land(next)) return 2;
    if (mode == DISPLAY_POLITICAL && owner_alive(snapshot, tile->owner) &&
        owner_alive(snapshot, next->owner) && tile->owner != next->owner)
        return 3;
    if ((mode == DISPLAY_REGIONS || mode == DISPLAY_ROUTE_POTENTIAL) &&
        tile->region_id >= 0 && next->region_id >= 0 &&
        tile->region_id != next->region_id) return 1;
    return 0;
}

static Color32 overlay_color(const RenderSnapshot *snapshot, int x, int y,
                             int mode, Color32 base) {
    const SnapshotTile *tile = render_snapshot_tile_at(snapshot, x, y);
    int edge = 0;
    if (!tile) return base;
    if (tile->river) {
        base = color_blend(base, RGB(64, 130, 190),
                           tile_is_land(tile) ? 60 : 28);
    }
    if (x + 1 < snapshot->map_w)
        edge = max(edge, neighbor_edge(snapshot, x, y, x + 1, y, mode));
    if (y + 1 < snapshot->map_h)
        edge = max(edge, neighbor_edge(snapshot, x, y, x, y + 1, mode));
    if (edge == 3) return color_blend(base, RGB(35, 28, 22), 72);
    if (edge == 2) return color_blend(base, RGB(230, 219, 178), 44);
    if (edge == 1) return color_blend(base, RGB(55, 50, 44), 36);
    return base;
}

void sdl_render_map_texture_init(SdlMapRenderer *map) {
    if (!map) return;
    memset(map, 0, sizeof(*map));
    map->dirty = 1;
}

void sdl_render_map_texture_shutdown(SdlMapRenderer *map) {
    if (!map) return;
    if (map->map_texture) SDL_DestroyTexture(map->map_texture);
    if (map->map_staging_texture &&
        map->map_staging_texture != map->map_texture) {
        SDL_DestroyTexture(map->map_staging_texture);
    }
    memset(map, 0, sizeof(*map));
}

void sdl_render_map_texture_invalidate(SdlMapRenderer *map) {
    if (map) map->dirty = 1;
}

int sdl_render_map_texture_is_current(
    const SdlMapRenderer *map, const RenderSnapshot *snapshot, int mode) {
    return map && snapshot && map->map_texture && !map->dirty &&
        map->texture_w == snapshot->map_w &&
        map->texture_h == snapshot->map_h && map->texture_mode == mode &&
        map->texture_revision == snapshot->revision;
}

static int prepare_staging(SdlMapRenderer *map, SDL_Renderer *renderer,
                           int width, int height) {
    SDL_Texture *texture;
    if (map->map_staging_texture && map->staging_w == width &&
        map->staging_h == height) return 1;
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!texture) return 0;
    if (!SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST)) {
        SDL_DestroyTexture(texture);
        return 0;
    }
    if (map->map_staging_texture) SDL_DestroyTexture(map->map_staging_texture);
    map->map_staging_texture = texture;
    map->staging_w = width;
    map->staging_h = height;
    return 1;
}

static void commit_staging(SdlMapRenderer *map,
                           const RenderSnapshot *snapshot, int mode) {
    SDL_Texture *previous = map->map_texture;
    int previous_w = map->texture_w;
    int previous_h = map->texture_h;
    map->map_texture = map->map_staging_texture;
    map->texture_w = snapshot->map_w;
    map->texture_h = snapshot->map_h;
    map->map_staging_texture = previous;
    map->staging_w = previous_w;
    map->staging_h = previous_h;
    map->texture_mode = mode;
    map->texture_revision = snapshot->revision;
    map->dirty = 0;
}

int sdl_render_map_texture_ensure(
    SdlMapRenderer *map, SDL_Renderer *renderer,
    const RenderSnapshot *snapshot, int mode) {
    void *pixels;
    int pitch;
    int x;
    int y;
    diagnostics.ensure_calls++;
    if (!map || !renderer || !snapshot || snapshot->map_w <= 0 ||
        snapshot->map_h <= 0) return 0;
    if (sdl_render_map_texture_is_current(map, snapshot, mode)) {
        diagnostics.cache_hits++;
        return 1;
    }
    diagnostics.build_attempts++;
    if (validation_fail_builds > 0) {
        validation_fail_builds--;
        diagnostics.validation_failures++;
        diagnostics.failed_builds++;
        return 0;
    }
    if (!prepare_staging(map, renderer, snapshot->map_w, snapshot->map_h) ||
        !SDL_LockTexture(map->map_staging_texture, NULL, &pixels, &pitch)) {
        diagnostics.failed_builds++;
        return 0;
    }
    for (y = 0; y < snapshot->map_h; y++) {
        Uint32 *row = (Uint32 *)((unsigned char *)pixels + y * pitch);
        for (x = 0; x < snapshot->map_w; x++) {
            Color32 base = tile_color(snapshot, x, y, mode);
            row[x] = pixel_from_color(
                overlay_color(snapshot, x, y, mode, base));
        }
    }
    SDL_UnlockTexture(map->map_staging_texture);
    diagnostics.tile_visits +=
        (uint64_t)snapshot->map_w * (uint64_t)snapshot->map_h;
    diagnostics.successful_builds++;
    commit_staging(map, snapshot, mode);
    return 1;
}

int sdl_render_map_texture_prewarm_published(
    SdlMapRenderer *map, SDL_Renderer *renderer, int mode) {
    const RenderSnapshot *snapshot = render_snapshot_acquire();
    int result;
    if (!snapshot) return 0;
    result = sdl_render_map_texture_ensure(map, renderer, snapshot, mode);
    render_snapshot_release(snapshot);
    return result;
}

void sdl_render_map_texture_get_diagnostics(
    SdlRenderMapTextureDiagnostics *out) {
    if (out) *out = diagnostics;
}

void sdl_render_map_texture_reset_diagnostics(void) {
    memset(&diagnostics, 0, sizeof(diagnostics));
    validation_fail_builds = 0;
}

void sdl_render_map_texture_validation_fail_next_builds(int count) {
    validation_fail_builds = count > 0 ? count : 0;
}

#endif
