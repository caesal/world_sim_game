#include "icons.h"

#include <string.h>

#ifdef _WIN32

typedef struct {
    unsigned int GdiplusVersion;
    void *DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} GdiplusStartupInputLocal;

typedef int (WINAPI *GdiplusStartupProc)(ULONG_PTR *, const GdiplusStartupInputLocal *, void *);
typedef int (WINAPI *GdipCreateBitmapFromFileProc)(const WCHAR *, void **);
typedef int (WINAPI *GdipCreateFromHDCProc)(HDC, void **);
typedef int (WINAPI *GdipDrawImageRectIProc)(void *, void *, int, int, int, int);
typedef int (WINAPI *GdipDeleteGraphicsProc)(void *);
typedef int (WINAPI *GdipDisposeImageProc)(void *);
typedef int (WINAPI *GdipGetImageDimensionProc)(void *, unsigned int *);

static const char *ICON_PATHS[ICON_COUNT] = {
    "assets\\icons\\metric_battle.png",
    "assets\\icons\\metric_expansion.png",
    "assets\\icons\\resource_population.png",
    "assets\\icons\\metric_defense.png",
    "assets\\icons\\metric_culture.png",
    "assets\\icons\\resource_water.png",
    "assets\\icons\\map_geography.png",
    "assets\\icons\\map_climate.png",
    "assets\\icons\\metric_habitability.png",
    "assets\\icons\\metric_defense.png",
    "assets\\icons\\metric_attack.png",
    "assets\\icons\\resource_food.png",
    "assets\\icons\\resource_livestock.png",
    "assets\\icons\\resource_wood.png",
    "assets\\icons\\resource_ore.png",
    "assets\\icons\\resource_stone.png",
    "assets\\icons\\city_capital.png",
    "assets\\icons\\metric_disorder.png",
    "assets\\icons\\metric_territory.png",
    "assets\\icons\\metric_expansion.png",
    "assets\\icons\\metric_economy.png",
    "assets\\icons\\metric_production.png",
    "assets\\icons\\metric_innovation.png",
    "assets\\icons\\metric_governance.png",
    "assets\\icons\\metric_cohesion.png",
    "assets\\icons\\metric_logistics.png",
    "assets\\icons\\metric_adaptation.png",
    "assets\\icons\\resource_money.png",
    "assets\\icons\\metric_military.png",
    "assets\\icons\\metric_economy.png",
    "assets\\icons\\city_stage_outpost.png",
    "assets\\icons\\city_stage_village.png",
    "assets\\icons\\city_stage_town.png",
    "assets\\icons\\city_stage_city.png",
    "assets\\icons\\city_harbor.png"
};

static HMODULE gdiplus_module;
static ULONG_PTR gdiplus_token;
static GdiplusStartupProc gdiplus_startup;
static GdipCreateBitmapFromFileProc gdip_create_bitmap_from_file;
static GdipCreateFromHDCProc gdip_create_from_hdc;
static GdipDrawImageRectIProc gdip_draw_image_rect_i;
static GdipDeleteGraphicsProc gdip_delete_graphics;
static GdipDisposeImageProc gdip_dispose_image;
static GdipGetImageDimensionProc gdip_get_image_width;
static GdipGetImageDimensionProc gdip_get_image_height;
static void *icon_images[ICON_COUNT];
static int icon_load_attempted[ICON_COUNT];

static void fill_icon_fallback(HDC hdc, RECT rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(hdc, &rect, brush);
    DeleteObject(brush);
}

static int ensure_gdiplus(void) {
    GdiplusStartupInputLocal input;
    union { FARPROC raw; GdiplusStartupProc typed; } startup_proc;
    union { FARPROC raw; GdipCreateBitmapFromFileProc typed; } create_bitmap_proc;
    union { FARPROC raw; GdipCreateFromHDCProc typed; } create_graphics_proc;
    union { FARPROC raw; GdipDrawImageRectIProc typed; } draw_image_proc;
    union { FARPROC raw; GdipDeleteGraphicsProc typed; } delete_graphics_proc;
    union { FARPROC raw; GdipDisposeImageProc typed; } dispose_proc;
    union { FARPROC raw; GdipGetImageDimensionProc typed; } width_proc;
    union { FARPROC raw; GdipGetImageDimensionProc typed; } height_proc;

    if (gdiplus_token) return 1;
    if (!gdiplus_module) {
        gdiplus_module = LoadLibraryA("gdiplus.dll");
        if (!gdiplus_module) return 0;
        startup_proc.raw = GetProcAddress(gdiplus_module, "GdiplusStartup");
        create_bitmap_proc.raw = GetProcAddress(gdiplus_module, "GdipCreateBitmapFromFile");
        create_graphics_proc.raw = GetProcAddress(gdiplus_module, "GdipCreateFromHDC");
        draw_image_proc.raw = GetProcAddress(gdiplus_module, "GdipDrawImageRectI");
        delete_graphics_proc.raw = GetProcAddress(gdiplus_module, "GdipDeleteGraphics");
        dispose_proc.raw = GetProcAddress(gdiplus_module, "GdipDisposeImage");
        width_proc.raw = GetProcAddress(gdiplus_module, "GdipGetImageWidth");
        height_proc.raw = GetProcAddress(gdiplus_module, "GdipGetImageHeight");
        gdiplus_startup = startup_proc.typed;
        gdip_create_bitmap_from_file = create_bitmap_proc.typed;
        gdip_create_from_hdc = create_graphics_proc.typed;
        gdip_draw_image_rect_i = draw_image_proc.typed;
        gdip_delete_graphics = delete_graphics_proc.typed;
        gdip_dispose_image = dispose_proc.typed;
        gdip_get_image_width = width_proc.typed;
        gdip_get_image_height = height_proc.typed;
    }
    if (!gdiplus_startup || !gdip_create_bitmap_from_file || !gdip_create_from_hdc ||
        !gdip_draw_image_rect_i || !gdip_delete_graphics || !gdip_dispose_image) {
        return 0;
    }
    input.GdiplusVersion = 1;
    input.DebugEventCallback = NULL;
    input.SuppressBackgroundThread = FALSE;
    input.SuppressExternalCodecs = FALSE;
    return gdiplus_startup(&gdiplus_token, &input, NULL) == 0;
}

static void *load_png_icon(const char *path) {
    WCHAR wide_path[MAX_PATH];
    void *image = NULL;

    if (!ensure_gdiplus()) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, MAX_PATH);
    if (gdip_create_bitmap_from_file(wide_path, &image) != 0 || !image) return NULL;
    return image;
}

static void *icon_image(IconId icon) {
    if (icon < 0 || icon >= ICON_COUNT) return NULL;
    if (!icon_load_attempted[icon]) {
        icon_images[icon] = load_png_icon(ICON_PATHS[icon]);
        icon_load_attempted[icon] = 1;
    }
    return icon_images[icon];
}

void preload_icon(IconId icon) {
    (void)icon_image(icon);
}

void draw_icon(HDC hdc, IconId icon, RECT rect, COLORREF fallback) {
    void *image = icon_image(icon);
    void *graphics = NULL;

    if (!image || !gdip_create_from_hdc || gdip_create_from_hdc(hdc, &graphics) != 0 || !graphics) {
        RECT fallback_rect = {rect.left + 4, rect.top + 4, rect.right - 4, rect.bottom - 4};
        fill_icon_fallback(hdc, fallback_rect, fallback);
        return;
    }
    gdip_draw_image_rect_i(graphics, image, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
    gdip_delete_graphics(graphics);
}

void draw_icon_fit(HDC hdc, IconId icon, RECT rect, COLORREF fallback) {
    void *image = icon_image(icon);
    void *graphics = NULL;
    unsigned int image_w = 0, image_h = 0;
    RECT fit = rect;
    int box_w = rect.right - rect.left;
    int box_h = rect.bottom - rect.top;
    int draw_w, draw_h;

    if (!image || !gdip_create_from_hdc || gdip_create_from_hdc(hdc, &graphics) != 0 || !graphics) {
        int size = min(box_w, box_h);
        RECT fallback_rect = {rect.left + (box_w - size) / 2 + 2, rect.top + (box_h - size) / 2 + 2,
                              rect.left + (box_w + size) / 2 - 2, rect.top + (box_h + size) / 2 - 2};
        fill_icon_fallback(hdc, fallback_rect, fallback);
        return;
    }
    if (gdip_get_image_width && gdip_get_image_height) {
        gdip_get_image_width(image, &image_w);
        gdip_get_image_height(image, &image_h);
    }
    if (image_w == 0 || image_h == 0 || box_w <= 0 || box_h <= 0) {
        image_w = image_h = 1;
    }
    draw_w = box_w;
    draw_h = (int)((long long)box_w * image_h / image_w);
    if (draw_h > box_h) {
        draw_h = box_h;
        draw_w = (int)((long long)box_h * image_w / image_h);
    }
    fit.left = rect.left + (box_w - draw_w) / 2;
    fit.top = rect.top + (box_h - draw_h) / 2;
    fit.right = fit.left + draw_w;
    fit.bottom = fit.top + draw_h;
    gdip_draw_image_rect_i(graphics, image, fit.left, fit.top,
                           fit.right - fit.left, fit.bottom - fit.top);
    gdip_delete_graphics(graphics);
}

const char *icon_asset_path(IconId icon) {
    return icon >= 0 && icon < ICON_COUNT ? ICON_PATHS[icon] : "";
}

int icon_asset_get_diagnostics(IconId icon, IconAssetDiagnostics *out) {
    if (icon < 0 || icon >= ICON_COUNT || !out) return 0;
    memset(out, 0, sizeof(*out));
    out->attempts = icon_load_attempted[icon] != 0;
    out->decodes = icon_images[icon] != NULL;
    out->image_allocations = out->decodes;
    out->loaded = out->decodes;
    return 1;
}

void icon_assets_get_totals(IconAssetDiagnostics *out) {
    int icon;
    if (!out) return;
    memset(out, 0, sizeof(*out));
    for (icon = 0; icon < ICON_COUNT; icon++) {
        IconAssetDiagnostics item;
        icon_asset_get_diagnostics((IconId)icon, &item);
        out->attempts += item.attempts;
        out->decodes += item.decodes;
        out->image_allocations += item.image_allocations;
        out->loaded += item.loaded;
    }
}

void icon_assets_release(void) {}
void icon_assets_reset_for_tests(void) {}
void icon_asset_validation_force_missing(IconId icon, int force_missing) {
    (void)icon;
    (void)force_missing;
}

#else

#include "platform/platform_image.h"

static const char *ICON_PATHS[ICON_COUNT] = {
    "assets/icons/metric_battle.png",
    "assets/icons/metric_expansion.png",
    "assets/icons/resource_population.png",
    "assets/icons/metric_defense.png",
    "assets/icons/metric_culture.png",
    "assets/icons/resource_water.png",
    "assets/icons/map_geography.png",
    "assets/icons/map_climate.png",
    "assets/icons/metric_habitability.png",
    "assets/icons/metric_defense.png",
    "assets/icons/metric_attack.png",
    "assets/icons/resource_food.png",
    "assets/icons/resource_livestock.png",
    "assets/icons/resource_wood.png",
    "assets/icons/resource_ore.png",
    "assets/icons/resource_stone.png",
    "assets/icons/city_capital.png",
    "assets/icons/metric_disorder.png",
    "assets/icons/metric_territory.png",
    "assets/icons/metric_expansion.png",
    "assets/icons/metric_economy.png",
    "assets/icons/metric_production.png",
    "assets/icons/metric_innovation.png",
    "assets/icons/metric_governance.png",
    "assets/icons/metric_cohesion.png",
    "assets/icons/metric_logistics.png",
    "assets/icons/metric_adaptation.png",
    "assets/icons/resource_money.png",
    "assets/icons/metric_military.png",
    "assets/icons/metric_economy.png",
    "assets/icons/city_stage_outpost.png",
    "assets/icons/city_stage_village.png",
    "assets/icons/city_stage_town.png",
    "assets/icons/city_stage_city.png",
    "assets/icons/city_harbor.png"
};

static PlatformImage *icon_images[ICON_COUNT];
static IconAssetDiagnostics diagnostics[ICON_COUNT];
static PlatformImageDiagnostics released_platform[ICON_COUNT];
static int load_attempted[ICON_COUNT];
static int forced_missing[ICON_COUNT];

static void fill_icon_fallback(HDC hdc, RECT rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(hdc, &rect, brush);
    DeleteObject(brush);
}

static int icon_valid(IconId icon) {
    return icon >= 0 && icon < ICON_COUNT;
}

static IconId canonical_icon(IconId icon) {
    int candidate;
    if (!icon_valid(icon)) return icon;
    for (candidate = 0; candidate < (int)icon; candidate++) {
        if (strcmp(ICON_PATHS[candidate], ICON_PATHS[icon]) == 0) {
            return (IconId)candidate;
        }
    }
    return icon;
}

static PlatformImage *icon_image(IconId icon) {
    IconId owner;
    char error[256];
    int width;
    int height;
    if (!icon_valid(icon)) return NULL;
    if (forced_missing[icon]) return NULL;
    if (load_attempted[icon]) return icon_images[icon];
    load_attempted[icon] = 1;
    diagnostics[icon].attempts++;
    owner = canonical_icon(icon);
    if (icon != owner) {
        icon_images[icon] = icon_image(owner);
        return icon_images[icon];
    }
    icon_images[owner] = platform_image_load(ICON_PATHS[owner], error,
                                             sizeof(error));
    if (!icon_images[icon]) return NULL;
    diagnostics[icon].decodes++;
    diagnostics[icon].image_allocations++;
    platform_image_dimensions(icon_images[icon], &width, &height);
    diagnostics[icon].width = width;
    diagnostics[icon].height = height;
    diagnostics[icon].has_alpha = platform_image_has_alpha(icon_images[icon]);
    return icon_images[icon];
}

void preload_icon(IconId icon) {
    (void)icon_image(icon);
}

void draw_icon(HDC hdc, IconId icon, RECT rect, COLORREF fallback) {
    RECT fallback_rect = {rect.left + 4, rect.top + 4, rect.right - 4, rect.bottom - 4};
    if (icon_valid(icon)) diagnostics[icon].draw_calls++;
    if (platform_image_draw(hdc, icon_image(icon), NULL, rect, 0)) return;
    if (icon_valid(icon)) diagnostics[icon].fallback_draws++;
    fill_icon_fallback(hdc, fallback_rect, fallback);
}

void draw_icon_fit(HDC hdc, IconId icon, RECT rect, COLORREF fallback) {
    int box_w = rect.right - rect.left;
    int box_h = rect.bottom - rect.top;
    int size = min(box_w, box_h);
    RECT fallback_rect = {rect.left + (box_w - size) / 2 + 2,
                          rect.top + (box_h - size) / 2 + 2,
                          rect.left + (box_w + size) / 2 - 2,
                          rect.top + (box_h + size) / 2 - 2};
    if (icon_valid(icon)) diagnostics[icon].draw_calls++;
    if (platform_image_draw(hdc, icon_image(icon), NULL, rect, 1)) return;
    if (icon_valid(icon)) diagnostics[icon].fallback_draws++;
    fill_icon_fallback(hdc, fallback_rect, fallback);
}

const char *icon_asset_path(IconId icon) {
    return icon_valid(icon) ? ICON_PATHS[icon] : "";
}

static void add_platform_diagnostics(IconAssetDiagnostics *out,
                                     const PlatformImageDiagnostics *value) {
    out->texture_uploads += (unsigned int)value->texture_uploads;
    out->texture_hits += (unsigned int)value->texture_hits;
    out->texture_allocations += (unsigned int)value->texture_allocations;
    out->texture_releases += (unsigned int)value->texture_releases;
}

int icon_asset_get_diagnostics(IconId icon, IconAssetDiagnostics *out) {
    IconId owner;
    PlatformImageDiagnostics current;
    if (!icon_valid(icon) || !out) return 0;
    owner = canonical_icon(icon);
    *out = diagnostics[icon];
    if (icon == owner) add_platform_diagnostics(out, &released_platform[owner]);
    if (icon == owner && icon_images[owner]) {
        platform_image_get_diagnostics(icon_images[owner], &current);
        add_platform_diagnostics(out, &current);
    }
    out->loaded = icon_images[icon] != NULL;
    if (out->loaded && (out->width == 0 || out->height == 0)) {
        platform_image_dimensions(icon_images[icon], &out->width, &out->height);
        out->has_alpha = platform_image_has_alpha(icon_images[icon]);
    }
    return 1;
}

void icon_assets_get_totals(IconAssetDiagnostics *out) {
    int icon;
    if (!out) return;
    memset(out, 0, sizeof(*out));
    for (icon = 0; icon < ICON_COUNT; icon++) {
        IconAssetDiagnostics item;
        icon_asset_get_diagnostics((IconId)icon, &item);
        out->attempts += item.attempts;
        out->decodes += item.decodes;
        out->draw_calls += item.draw_calls;
        out->fallback_draws += item.fallback_draws;
        out->image_allocations += item.image_allocations;
        out->image_releases += item.image_releases;
        out->texture_uploads += item.texture_uploads;
        out->texture_hits += item.texture_hits;
        out->texture_allocations += item.texture_allocations;
        out->texture_releases += item.texture_releases;
        out->loaded += item.loaded;
    }
}

static void release_icon(IconId icon) {
    PlatformImageDiagnostics current;
    if (canonical_icon(icon) != icon) {
        icon_images[icon] = NULL;
        return;
    }
    if (!icon_images[icon]) return;
    platform_image_get_diagnostics(icon_images[icon], &current);
    released_platform[icon].texture_uploads += current.texture_uploads;
    released_platform[icon].texture_hits += current.texture_hits;
    released_platform[icon].texture_allocations += current.texture_allocations;
    released_platform[icon].texture_releases += current.texture_allocations;
    platform_image_release(icon_images[icon]);
    icon_images[icon] = NULL;
    diagnostics[icon].image_releases++;
}

void icon_assets_release(void) {
    int icon;
    for (icon = 0; icon < ICON_COUNT; icon++) release_icon((IconId)icon);
}

void icon_assets_reset_for_tests(void) {
    icon_assets_release();
    memset(icon_images, 0, sizeof(icon_images));
    memset(diagnostics, 0, sizeof(diagnostics));
    memset(released_platform, 0, sizeof(released_platform));
    memset(load_attempted, 0, sizeof(load_attempted));
    memset(forced_missing, 0, sizeof(forced_missing));
}

void icon_asset_validation_force_missing(IconId icon, int force_missing) {
    if (!icon_valid(icon)) return;
    force_missing = force_missing != 0;
    if (forced_missing[icon] == force_missing) return;
    forced_missing[icon] = force_missing;
}

#endif
