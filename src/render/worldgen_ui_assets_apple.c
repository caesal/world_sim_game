#include "render/worldgen_ui_assets.h"

#ifndef _WIN32

#include "platform/platform_image.h"

#include <string.h>

typedef struct {
    PlatformImage *image;
    int attempted;
} WorldgenUiAppleCache;

static const WorldgenUiAssetInfo ASSET_INFO[WORLDGEN_UI_ASSET_COUNT] = {
    {"assets/worldgen_ui/landmass_ocean_xy.png", 1254, 1254, 1},
    {"assets/worldgen_ui/relief_profile.png", 2048, 768, 1},
    {"assets/worldgen_ui/climate_biome_envelope.png", 1536, 1024, 1},
    {"assets/worldgen_ui/river_density_atlas.png", 2172, 724,
     WORLDGEN_UI_ATLAS_SLOT_COUNT},
    {"assets/worldgen_ui/natural_region_scale_atlas.png", 2048, 768,
     WORLDGEN_UI_ATLAS_SLOT_COUNT}
};

static WorldgenUiAppleCache asset_cache[WORLDGEN_UI_ASSET_COUNT];
static WorldgenUiAssetDiagnostics diagnostics[WORLDGEN_UI_ASSET_COUNT];
static int forced_missing[WORLDGEN_UI_ASSET_COUNT];

static int asset_valid(WorldgenUiAssetId asset) {
    return asset >= 0 && asset < WORLDGEN_UI_ASSET_COUNT;
}

static PlatformImage *load_asset(WorldgenUiAssetId asset) {
    WorldgenUiAppleCache *cache;
    char error[256];
    int width;
    int height;
    if (!asset_valid(asset)) return NULL;
    cache = &asset_cache[asset];
    if (cache->attempted) return cache->image;
    cache->attempted = 1;
    diagnostics[asset].attempts++;
    if (forced_missing[asset]) return NULL;
    cache->image = platform_image_load(ASSET_INFO[asset].path, error,
                                       sizeof(error));
    if (!cache->image) return NULL;
    diagnostics[asset].decodes++;
    diagnostics[asset].bitmap_allocations++;
    platform_image_dimensions(cache->image, &width, &height);
    diagnostics[asset].width = width;
    diagnostics[asset].height = height;
    return cache->image;
}

static RECT aspect_fit_rect(RECT destination, int width, int height) {
    int box_width = destination.right - destination.left;
    int box_height = destination.bottom - destination.top;
    int draw_width;
    int draw_height;
    if (box_width <= 0 || box_height <= 0 || width <= 0 || height <= 0) {
        return (RECT){destination.left, destination.top,
                      destination.left, destination.top};
    }
    draw_width = box_width;
    draw_height = (int)((long long)box_width * height / width);
    if (draw_height > box_height) {
        draw_height = box_height;
        draw_width = (int)((long long)box_height * width / height);
    }
    destination.left += (box_width - draw_width) / 2;
    destination.top += (box_height - draw_height) / 2;
    destination.right = destination.left + draw_width;
    destination.bottom = destination.top + draw_height;
    return destination;
}

static void draw_fallback(HDC hdc, RECT destination, int width, int height) {
    RECT fit = aspect_fit_rect(destination, width, height);
    HGDIOBJ old_brush;
    HGDIOBJ old_pen;
    COLORREF old_brush_color;
    COLORREF old_pen_color;
    if (!hdc || IsRectEmpty(&fit)) return;
    old_brush = SelectObject(hdc, GetStockObject(DC_BRUSH));
    old_pen = SelectObject(hdc, GetStockObject(DC_PEN));
    old_brush_color = SetDCBrushColor(hdc, RGB(48, 56, 58));
    old_pen_color = SetDCPenColor(hdc, RGB(92, 104, 106));
    Rectangle(hdc, fit.left, fit.top, fit.right, fit.bottom);
    MoveToEx(hdc, fit.left + 4, fit.top + 4, NULL);
    LineTo(hdc, fit.right - 4, fit.bottom - 4);
    MoveToEx(hdc, fit.right - 4, fit.top + 4, NULL);
    LineTo(hdc, fit.left + 4, fit.bottom - 4);
    SetDCPenColor(hdc, old_pen_color);
    SetDCBrushColor(hdc, old_brush_color);
    SelectObject(hdc, old_pen);
    SelectObject(hdc, old_brush);
}

const WorldgenUiAssetInfo *worldgen_ui_assets_info(
    WorldgenUiAssetId asset) {
    return asset_valid(asset) ? &ASSET_INFO[asset] : NULL;
}

int worldgen_ui_assets_preload_all(void) {
    int asset;
    int loaded = 1;
    for (asset = 0; asset < WORLDGEN_UI_ASSET_COUNT; asset++) {
        if (!load_asset((WorldgenUiAssetId)asset)) loaded = 0;
    }
    return loaded;
}

int worldgen_ui_assets_is_loaded(WorldgenUiAssetId asset) {
    return asset_valid(asset) && asset_cache[asset].image != NULL;
}

int worldgen_ui_assets_dimensions(WorldgenUiAssetId asset,
                                  int *width, int *height) {
    if (!load_asset(asset)) return 0;
    return platform_image_dimensions(asset_cache[asset].image, width, height);
}

int worldgen_ui_assets_slot_source_rect(WorldgenUiAssetId asset, int slot,
                                        RECT *source) {
    const WorldgenUiAssetInfo *info = worldgen_ui_assets_info(asset);
    int width;
    int height;
    if (!info || !source || info->slot_count != WORLDGEN_UI_ATLAS_SLOT_COUNT ||
        slot < 0 || slot >= info->slot_count ||
        !worldgen_ui_assets_dimensions(asset, &width, &height)) return 0;
    source->left = (int)((long long)width * slot / info->slot_count);
    source->top = 0;
    source->right = (int)((long long)width * (slot + 1) /
                          info->slot_count);
    source->bottom = height;
    return platform_image_source_rect_valid(asset_cache[asset].image, source);
}

int worldgen_ui_assets_draw_fit(HDC hdc, WorldgenUiAssetId asset,
                                RECT destination) {
    const WorldgenUiAssetInfo *info = worldgen_ui_assets_info(asset);
    PlatformImage *image;
    if (!info || !hdc || IsRectEmpty(&destination)) return 0;
    diagnostics[asset].draw_calls++;
    image = load_asset(asset);
    if (image && platform_image_draw(hdc, image, NULL, destination, 1)) return 1;
    diagnostics[asset].fallback_draws++;
    draw_fallback(hdc, destination, info->expected_width,
                  info->expected_height);
    return 0;
}

int worldgen_ui_assets_draw_slot_fit(HDC hdc, WorldgenUiAssetId asset,
                                     int slot, RECT destination) {
    const WorldgenUiAssetInfo *info = worldgen_ui_assets_info(asset);
    RECT source;
    if (!info || !hdc || IsRectEmpty(&destination)) return 0;
    diagnostics[asset].draw_calls++;
    if (worldgen_ui_assets_slot_source_rect(asset, slot, &source) &&
        platform_image_draw(hdc, asset_cache[asset].image, &source,
                            destination, 1)) return 1;
    diagnostics[asset].fallback_draws++;
    draw_fallback(hdc, destination,
                  info->expected_width / max(1, info->slot_count),
                  info->expected_height);
    return 0;
}

static void add_platform_stats(WorldgenUiAssetDiagnostics *out,
                               const PlatformImageDiagnostics *image) {
    out->surface_builds += (unsigned int)image->texture_uploads;
    out->surface_hits += (unsigned int)image->texture_hits;
    out->surface_allocations += (unsigned int)image->texture_allocations;
    out->surface_releases += (unsigned int)image->texture_releases;
}

int worldgen_ui_assets_get_diagnostics(
    WorldgenUiAssetId asset, WorldgenUiAssetDiagnostics *out) {
    PlatformImageDiagnostics current;
    if (!asset_valid(asset) || !out) return 0;
    *out = diagnostics[asset];
    if (asset_cache[asset].image) {
        platform_image_get_diagnostics(asset_cache[asset].image, &current);
        add_platform_stats(out, &current);
    }
    out->loaded = asset_cache[asset].image != NULL;
    return 1;
}

void worldgen_ui_assets_get_totals(WorldgenUiAssetDiagnostics *out) {
    int asset;
    if (!out) return;
    memset(out, 0, sizeof(*out));
    for (asset = 0; asset < WORLDGEN_UI_ASSET_COUNT; asset++) {
        WorldgenUiAssetDiagnostics item;
        worldgen_ui_assets_get_diagnostics((WorldgenUiAssetId)asset, &item);
        out->attempts += item.attempts;
        out->decodes += item.decodes;
        out->draw_calls += item.draw_calls;
        out->fallback_draws += item.fallback_draws;
        out->bitmap_allocations += item.bitmap_allocations;
        out->bitmap_releases += item.bitmap_releases;
        out->surface_builds += item.surface_builds;
        out->surface_hits += item.surface_hits;
        out->surface_allocations += item.surface_allocations;
        out->surface_releases += item.surface_releases;
        out->loaded += item.loaded;
    }
}

static void release_asset(WorldgenUiAssetId asset) {
    PlatformImageDiagnostics current;
    if (!asset_cache[asset].image) return;
    platform_image_get_diagnostics(asset_cache[asset].image, &current);
    diagnostics[asset].surface_builds += (unsigned int)current.texture_uploads;
    diagnostics[asset].surface_hits += (unsigned int)current.texture_hits;
    diagnostics[asset].surface_allocations +=
        (unsigned int)current.texture_allocations;
    diagnostics[asset].surface_releases +=
        (unsigned int)current.texture_allocations;
    platform_image_release(asset_cache[asset].image);
    asset_cache[asset].image = NULL;
    diagnostics[asset].bitmap_releases++;
}

void worldgen_ui_assets_release(void) {
    int asset;
    for (asset = 0; asset < WORLDGEN_UI_ASSET_COUNT; asset++) {
        release_asset((WorldgenUiAssetId)asset);
        asset_cache[asset].attempted = 0;
    }
}

void worldgen_ui_assets_reset_for_tests(void) {
    worldgen_ui_assets_release();
    memset(asset_cache, 0, sizeof(asset_cache));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(forced_missing, 0, sizeof(forced_missing));
}

void worldgen_ui_assets_validation_force_missing(
    WorldgenUiAssetId asset, int force_missing) {
    if (!asset_valid(asset)) return;
    force_missing = force_missing != 0;
    if (forced_missing[asset] == force_missing) return;
    release_asset(asset);
    asset_cache[asset].attempted = 0;
    forced_missing[asset] = force_missing;
}

#endif
