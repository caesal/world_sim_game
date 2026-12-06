#include "platform/sdl_asset_probe.h"

#ifndef _WIN32

#include "data/country_names.h"
#include "data/province_names.h"
#include "platform/platform_image.h"
#include "platform/platform_resource.h"
#include "platform/sdl_gdi_compat.h"
#include "platform/sdl_text.h"
#include "render/icons.h"
#include "render/worldgen_ui_assets.h"

#include <CommonCrypto/CommonDigest.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *WORLDGEN_HASHES[WORLDGEN_UI_ASSET_COUNT] = {
    "a899bf93ccd02c6ceef91e42d1149280d7009d300dd152649b49d743d5cadb31",
    "606b5ed532612a0ce2d93ac9b189b20c928d34d6f2a6ac625ebe952100764596",
    "69b287e46011218f0b8b967bd59d3222aaf57bb0abca75c942676c840975bb06",
    "d2dce9ca704c65d2d54301b92238b711169e22b821e58cd96f2945cb7b988535",
    "f67217dc3263478090df64923871faab68e63c3bd15399bc2f513bb02406cb0f"
};

static int resource_row(const char *kind, const char *relative) {
    char path[4096];
    int ok = platform_resource_path(relative, path, sizeof(path), NULL, 0);
    printf("resource\t%s\t%s\texists=%d\tpath=%s\n", kind, relative, ok,
           ok ? path : platform_resource_last_error());
    return ok;
}

static int verify_fixed_resources(void) {
    static const char *paths[] = {
        "data/country_names_eastern_200_bilingual.tsv",
        "data/country_names_northern_200_bilingual.tsv",
        "data/country_names_southern_200_bilingual.tsv",
        "data/country_names_western_200_bilingual.tsv",
        "data/province_names_1000_bilingual_v2.tsv",
        "data/province_names_eastern_1000_bilingual.tsv",
        "data/province_names_western_1000_bilingual.tsv",
        "assets/fonts/NotoSansCJKsc-Regular.otf",
        "assets/fonts/OFL.txt",
        "assets/fonts/SOURCE.md",
        "assets/ocean_decoration_reference/ocean_texture_reference.png",
        "assets/ocean_decoration_reference/motifs_manifest.tsv"
    };
    int ok = 1;
    size_t index;
    for (index = 0; index < sizeof(paths) / sizeof(paths[0]); index++) {
        ok &= resource_row("runtime", paths[index]);
    }
    return ok;
}

static int verify_motif_resources(void) {
    char manifest_path[4096];
    char line[512];
    FILE *file;
    int rows = 0;
    int ok = platform_resource_path(
        "assets/ocean_decoration_reference/motifs_manifest.tsv",
        manifest_path, sizeof(manifest_path), NULL, 0);
    if (!ok) return 0;
    file = fopen(manifest_path, "rb");
    if (!file) return 0;
    while (fgets(line, sizeof(line), file)) {
        char *id = strtok(line, "\t");
        char *path = strtok(NULL, "\t\r\n");
        char relative[512];
        if (!id || !path || strcmp(id, "id") == 0) continue;
        snprintf(relative, sizeof(relative),
                 "assets/ocean_decoration_reference/%s", path);
        ok &= resource_row("motif", relative);
        rows++;
    }
    fclose(file);
    printf("motif_manifest\trows=%d\tpass=%d\n", rows, ok && rows == 27);
    return ok && rows == 27;
}

static int sha256_file(const char *relative, char out[65]) {
    char path[4096];
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    unsigned char *bytes;
    FILE *file;
    long length;
    int index;
    if (!platform_resource_path(relative, path, sizeof(path), NULL, 0)) return 0;
    file = fopen(path, "rb");
    if (!file || fseek(file, 0, SEEK_END) != 0) {
        if (file) fclose(file);
        return 0;
    }
    length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    bytes = (unsigned char *)malloc((size_t)max(1, length));
    if (!bytes || (length > 0 && fread(bytes, 1, (size_t)length, file) !=
                                     (size_t)length)) {
        free(bytes);
        fclose(file);
        return 0;
    }
    fclose(file);
    CC_SHA256(bytes, (CC_LONG)length, digest);
    free(bytes);
    for (index = 0; index < CC_SHA256_DIGEST_LENGTH; index++) {
        snprintf(out + index * 2, 3, "%02x", digest[index]);
    }
    out[64] = '\0';
    return 1;
}

static int verify_data_loaders(void) {
    int heritage;
    int ok = 1;
    for (heritage = 0; heritage < CIV_HERITAGE_COUNT; heritage++) {
        int count = country_name_count_for_heritage(heritage);
        printf("data_loader\tcountry_heritage_%d\tcount=%d\n", heritage,
               count);
        ok &= count == 200;
    }
    printf("data_loader\tprovince_western\tcount=%d\n",
           province_name_count_for_heritage(CIV_HERITAGE_WESTERN));
    printf("data_loader\tprovince_eastern\tcount=%d\tlint=%d\n",
           province_name_count_for_heritage(CIV_HERITAGE_EASTERN),
           province_name_lint_warnings());
    ok &= province_name_count_for_heritage(CIV_HERITAGE_WESTERN) == 1000;
    ok &= province_name_count_for_heritage(CIV_HERITAGE_EASTERN) == 1000;
    ok &= province_name_lint_warnings() == 0;
    return ok;
}

static int draw_icons(HDC hdc, int repeated) {
    int icon;
    int ok = 1;
    for (icon = 0; icon < ICON_COUNT; icon++) {
        int column = icon % 12;
        int row = icon / 12;
        RECT destination = {12 + column * 52, 12 + row * 58,
                            56 + column * 52, 56 + row * 58};
        IconAssetDiagnostics value;
        draw_icon_fit(hdc, (IconId)icon, destination, RGB(220, 70, 90));
        if (repeated) continue;
        icon_asset_get_diagnostics((IconId)icon, &value);
        printf("icon\tid=%d\tpath=%s\tloaded=%d\tdim=%dx%d\talpha=%d\tdecodes=%u\tuploads=%u\tfallback=%u\n",
               icon, icon_asset_path((IconId)icon), value.loaded,
               value.width, value.height, value.has_alpha, value.decodes,
               value.texture_uploads, value.fallback_draws);
        ok &= resource_row("icon", icon_asset_path((IconId)icon));
        ok &= value.loaded && value.width > 0 && value.height > 0 &&
              value.has_alpha && value.fallback_draws == 0;
    }
    return ok;
}

static RECT worldgen_destination(int asset) {
    int column = asset % 3;
    int row = asset / 3;
    return (RECT){12 + column * 410, 205 + row * 205,
                  398 + column * 410, 397 + row * 205};
}

static int draw_worldgen(HDC hdc, int repeated) {
    int asset;
    int ok = 1;
    for (asset = 0; asset < WORLDGEN_UI_ASSET_COUNT; asset++) {
        const WorldgenUiAssetInfo *info = worldgen_ui_assets_info(
            (WorldgenUiAssetId)asset);
        WorldgenUiAssetDiagnostics value;
        char hash[65];
        int width = 0;
        int height = 0;
        int hash_ok;
        ok &= worldgen_ui_assets_draw_fit(
            hdc, (WorldgenUiAssetId)asset, worldgen_destination(asset));
        if (repeated) continue;
        worldgen_ui_assets_dimensions((WorldgenUiAssetId)asset, &width,
                                      &height);
        worldgen_ui_assets_get_diagnostics((WorldgenUiAssetId)asset, &value);
        hash_ok = sha256_file(info->path, hash) &&
                  strcmp(hash, WORLDGEN_HASHES[asset]) == 0;
        printf("worldgen\tid=%d\tpath=%s\tdim=%dx%d\thash=%s\thash_ok=%d\tdecodes=%u\tuploads=%u\tfallback=%u\n",
               asset, info->path, width, height, hash_ok ? hash : "missing",
               hash_ok, value.decodes, value.surface_builds,
               value.fallback_draws);
        ok &= resource_row("worldgen", info->path);
        ok &= width == info->expected_width &&
              height == info->expected_height && hash_ok &&
              value.loaded && value.decodes == 1 &&
              value.fallback_draws == 0;
    }
    return ok;
}

static int draw_atlas_slots(HDC hdc) {
    static const WorldgenUiAssetId atlases[] = {
        WORLDGEN_UI_ASSET_RIVER_DENSITY_ATLAS,
        WORLDGEN_UI_ASSET_NATURAL_REGION_SCALE_ATLAS
    };
    int atlas;
    int ok = 1;
    for (atlas = 0; atlas < 2; atlas++) {
        int width = 0;
        int height = 0;
        int previous_right = 0;
        int slot;
        worldgen_ui_assets_dimensions(atlases[atlas], &width, &height);
        for (slot = 0; slot < WORLDGEN_UI_ATLAS_SLOT_COUNT; slot++) {
            RECT source = {0, 0, 0, 0};
            RECT destination = {12 + slot * 248, 625 + atlas * 128,
                                244 + slot * 248, 741 + atlas * 128};
            int rect_ok = worldgen_ui_assets_slot_source_rect(
                atlases[atlas], slot, &source);
            rect_ok &= source.left == previous_right && source.top == 0 &&
                       source.bottom == height && source.right > source.left;
            if (slot == WORLDGEN_UI_ATLAS_SLOT_COUNT - 1)
                rect_ok &= source.right == width;
            printf("atlas\tasset=%d\tslot=%d\tsource=%d,%d,%d,%d\tpass=%d\n",
                   atlases[atlas], slot, source.left, source.top,
                   source.right, source.bottom, rect_ok);
            ok &= rect_ok;
            ok &= worldgen_ui_assets_draw_slot_fit(
                hdc, atlases[atlas], slot, destination);
            previous_right = source.right;
        }
    }
    return ok;
}

static int stable_repeated_draw(HDC hdc) {
    PlatformImageDiagnostics before;
    PlatformImageDiagnostics after;
    int frame;
    platform_image_get_totals(&before);
    for (frame = 0; frame < 300; frame++) {
        draw_icons(hdc, 1);
        draw_worldgen(hdc, 1);
    }
    platform_image_get_totals(&after);
    printf("cache\tframes=300\tdecodes_before=%llu\tdecodes_after=%llu\tuploads_before=%llu\tuploads_after=%llu\thits_delta=%llu\n",
           (unsigned long long)before.decodes,
           (unsigned long long)after.decodes,
           (unsigned long long)before.texture_uploads,
           (unsigned long long)after.texture_uploads,
           (unsigned long long)(after.texture_hits - before.texture_hits));
    return before.decodes == after.decodes &&
           before.texture_uploads == after.texture_uploads &&
           before.texture_allocations == after.texture_allocations &&
           after.texture_hits > before.texture_hits;
}

static int forced_missing_is_scoped(HDC hdc) {
    IconAssetDiagnostics attack_before;
    IconAssetDiagnostics food_before;
    IconAssetDiagnostics attack_after;
    IconAssetDiagnostics food_after;
    WorldgenUiAssetDiagnostics relief_before;
    WorldgenUiAssetDiagnostics land_before;
    WorldgenUiAssetDiagnostics relief_after;
    WorldgenUiAssetDiagnostics land_after;
    RECT icon_rect = {1120, 12, 1164, 56};
    RECT asset_rect = {820, 410, 1200, 590};
    icon_asset_get_diagnostics(ICON_ATTACK, &attack_before);
    icon_asset_get_diagnostics(ICON_FOOD, &food_before);
    icon_asset_validation_force_missing(ICON_ATTACK, 1);
    draw_icon_fit(hdc, ICON_ATTACK, icon_rect, RGB(220, 70, 90));
    icon_asset_get_diagnostics(ICON_ATTACK, &attack_after);
    icon_asset_get_diagnostics(ICON_FOOD, &food_after);
    icon_asset_validation_force_missing(ICON_ATTACK, 0);
    draw_icon_fit(hdc, ICON_ATTACK, icon_rect, RGB(220, 70, 90));
    worldgen_ui_assets_get_diagnostics(WORLDGEN_UI_ASSET_RELIEF_PROFILE,
                                       &relief_before);
    worldgen_ui_assets_get_diagnostics(WORLDGEN_UI_ASSET_LANDMASS_OCEAN_XY,
                                       &land_before);
    worldgen_ui_assets_validation_force_missing(
        WORLDGEN_UI_ASSET_RELIEF_PROFILE, 1);
    worldgen_ui_assets_draw_fit(hdc, WORLDGEN_UI_ASSET_RELIEF_PROFILE,
                                asset_rect);
    worldgen_ui_assets_get_diagnostics(WORLDGEN_UI_ASSET_RELIEF_PROFILE,
                                       &relief_after);
    worldgen_ui_assets_get_diagnostics(WORLDGEN_UI_ASSET_LANDMASS_OCEAN_XY,
                                       &land_after);
    worldgen_ui_assets_validation_force_missing(
        WORLDGEN_UI_ASSET_RELIEF_PROFILE, 0);
    worldgen_ui_assets_draw_fit(hdc, WORLDGEN_UI_ASSET_RELIEF_PROFILE,
                                asset_rect);
    printf("forced_missing\ticon_scoped=%d\tworldgen_scoped=%d\n",
           attack_after.fallback_draws == attack_before.fallback_draws + 1 &&
           food_after.fallback_draws == food_before.fallback_draws,
           relief_after.fallback_draws == relief_before.fallback_draws + 1 &&
           land_after.fallback_draws == land_before.fallback_draws);
    return attack_after.fallback_draws == attack_before.fallback_draws + 1 &&
           food_after.fallback_draws == food_before.fallback_draws &&
           relief_after.fallback_draws == relief_before.fallback_draws + 1 &&
           land_after.fallback_draws == land_before.fallback_draws;
}

static int save_artifact(SDL_Renderer *renderer, const char *path) {
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    int ok = surface && SDL_SaveBMP(surface, path);
    if (surface) SDL_DestroySurface(surface);
    printf("artifact\tpath=%s\tpass=%d\n", path, ok);
    return ok;
}

int sdl_asset_probe_run(const char *artifact_path) {
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SdlText text;
    HDC hdc = NULL;
    PlatformImageDiagnostics retained;
    char error[256];
    char cwd[4096];
    int ok = 1;
    memset(&text, 0, sizeof(text));
    if (!artifact_path || !artifact_path[0]) artifact_path = "/tmp/world_sim_asset_probe.bmp";
    ok &= platform_resource_init(error, sizeof(error));
    printf("root\texecutable=%s\tresource=%s\tcwd=%s\n",
           platform_resource_executable(), platform_resource_root(),
           getcwd(cwd, sizeof(cwd)) ? cwd : "unknown");
    ok &= platform_resource_root()[0] == '/';
    ok &= verify_fixed_resources();
    ok &= verify_motif_resources();
    ok &= verify_data_loaders();
    if (!SDL_Init(SDL_INIT_VIDEO)) return 2;
    if (!sdl_text_init(&text, error, sizeof(error))) goto failed;
    printf("font\tpath=%s\tbundled=%d\n", sdl_text_font_path(&text),
           sdl_text_uses_bundled_font(&text));
    ok &= sdl_text_uses_bundled_font(&text);
    window = SDL_CreateWindow("World Sim Asset Probe", 1280, 900,
                              SDL_WINDOW_HIDDEN);
    if (!window) goto failed;
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) goto failed;
    icon_assets_reset_for_tests();
    worldgen_ui_assets_reset_for_tests();
    ok &= platform_image_reset_diagnostics_for_tests();
    SDL_SetRenderDrawColor(renderer, 20, 27, 31, 255);
    SDL_RenderClear(renderer);
    hdc = sdl_gdi_begin(renderer, &text, (RECT){0, 0, 1280, 900});
    if (!hdc) goto failed;
    ok &= draw_icons(hdc, 0);
    ok &= draw_worldgen(hdc, 0);
    ok &= draw_atlas_slots(hdc);
    ok &= stable_repeated_draw(hdc);
    ok &= forced_missing_is_scoped(hdc);
    sdl_gdi_end(hdc);
    hdc = NULL;
    ok &= save_artifact(renderer, artifact_path);
    worldgen_ui_assets_release();
    icon_assets_release();
    platform_image_get_totals(&retained);
    printf("release\timages=%llu\ttextures=%llu\timage_alloc=%llu\timage_release=%llu\ttexture_alloc=%llu\ttexture_release=%llu\n",
           (unsigned long long)retained.retained_images,
           (unsigned long long)retained.retained_textures,
           (unsigned long long)retained.image_allocations,
           (unsigned long long)retained.image_releases,
           (unsigned long long)retained.texture_allocations,
           (unsigned long long)retained.texture_releases);
    ok &= retained.retained_images == 0 && retained.retained_textures == 0 &&
          retained.image_allocations == retained.image_releases &&
          retained.texture_allocations == retained.texture_releases;
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    sdl_text_shutdown(&text);
    SDL_Quit();
    printf("asset_probe\tpass=%d\n", ok);
    return ok ? 0 : 1;
failed:
    fprintf(stderr, "asset probe SDL failure: %s / %s\n", error,
            SDL_GetError());
    if (hdc) sdl_gdi_end(hdc);
    worldgen_ui_assets_release();
    icon_assets_release();
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    sdl_text_shutdown(&text);
    SDL_Quit();
    return 2;
}

#else

int sdl_asset_probe_run(const char *artifact_path) {
    (void)artifact_path;
    return 2;
}

#endif
