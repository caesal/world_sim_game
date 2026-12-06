#include "platform/platform_image.h"

#include "platform/platform_resource.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__

#include "platform/sdl_gdi_compat_internal.h"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <SDL3/SDL.h>

typedef struct PlatformTextureEntry {
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    struct PlatformTextureEntry *next;
} PlatformTextureEntry;

struct PlatformImage {
    unsigned char *pixels;
    char path[4096];
    int width;
    int height;
    int has_alpha;
    PlatformTextureEntry *textures;
    PlatformImageDiagnostics diagnostics;
};

static PlatformImageDiagnostics totals;

static void set_error(char *error, size_t error_size, const char *message) {
    if (error && error_size > 0) {
        snprintf(error, error_size, "%s", message ? message : "image error");
    }
}

static void note(uint64_t *image_value, uint64_t *total_value) {
    (*image_value)++;
    (*total_value)++;
}

static int decode_png(PlatformImage *image, char *error, size_t error_size) {
    CFURLRef url = NULL;
    CGImageSourceRef source = NULL;
    CGImageRef decoded = NULL;
    CGColorSpaceRef color_space = NULL;
    CGContextRef context = NULL;
    size_t width;
    size_t height;
    size_t pixel_count;
    size_t i;
    int ok = 0;

    url = CFURLCreateFromFileSystemRepresentation(
        NULL, (const UInt8 *)image->path, (CFIndex)strlen(image->path), false);
    if (!url) {
        set_error(error, error_size, "ImageIO URL creation failed");
        goto done;
    }
    source = CGImageSourceCreateWithURL(url, NULL);
    if (!source) {
        set_error(error, error_size, "ImageIO PNG source creation failed");
        goto done;
    }
    decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    if (!decoded) {
        set_error(error, error_size, "ImageIO PNG decode failed");
        goto done;
    }
    width = CGImageGetWidth(decoded);
    height = CGImageGetHeight(decoded);
    if (!width || !height || width > 16384 || height > 16384 ||
        width > SIZE_MAX / height || width * height > SIZE_MAX / 4u) {
        set_error(error, error_size, "PNG dimensions are invalid or too large");
        goto done;
    }
    pixel_count = width * height;
    image->pixels = (unsigned char *)calloc(pixel_count, 4u);
    if (!image->pixels) {
        set_error(error, error_size, "PNG pixel allocation failed");
        goto done;
    }
    color_space = CGColorSpaceCreateDeviceRGB();
    if (!color_space) {
        set_error(error, error_size, "CoreGraphics color space creation failed");
        goto done;
    }
    context = CGBitmapContextCreate(
        image->pixels, width, height, 8, width * 4u, color_space,
        kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
    if (!context) {
        set_error(error, error_size, "CoreGraphics RGBA context creation failed");
        goto done;
    }
    CGContextTranslateCTM(context, 0.0, (CGFloat)height);
    CGContextScaleCTM(context, 1.0, -1.0);
    CGContextSetBlendMode(context, kCGBlendModeCopy);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), decoded);
    image->width = (int)width;
    image->height = (int)height;
    for (i = 0; i < pixel_count; i++) {
        if (image->pixels[i * 4u + 3u] < 255u) {
            image->has_alpha = 1;
            break;
        }
    }
    ok = 1;
done:
    if (context) CGContextRelease(context);
    if (color_space) CGColorSpaceRelease(color_space);
    if (decoded) CGImageRelease(decoded);
    if (source) CFRelease(source);
    if (url) CFRelease(url);
    if (!ok) {
        free(image->pixels);
        image->pixels = NULL;
    }
    return ok;
}

PlatformImage *platform_image_load(const char *relative_path, char *error,
                                   size_t error_size) {
    PlatformImage *image;
    char path[4096];
    totals.decode_attempts++;
    if (!platform_resource_path(relative_path, path, sizeof(path), error,
                                error_size)) return NULL;
    image = (PlatformImage *)calloc(1, sizeof(*image));
    if (!image) {
        set_error(error, error_size, "image allocation failed");
        return NULL;
    }
    snprintf(image->path, sizeof(image->path), "%s", path);
    image->diagnostics.decode_attempts = 1;
    if (!decode_png(image, error, error_size)) {
        free(image);
        return NULL;
    }
    image->diagnostics.decodes = 1;
    image->diagnostics.image_allocations = 1;
    image->diagnostics.retained_images = 1;
    totals.decodes++;
    totals.image_allocations++;
    totals.retained_images++;
    return image;
}

const char *platform_image_path(const PlatformImage *image) {
    return image ? image->path : "";
}

int platform_image_dimensions(const PlatformImage *image, int *width,
                              int *height) {
    if (!image) return 0;
    if (width) *width = image->width;
    if (height) *height = image->height;
    return image->width > 0 && image->height > 0;
}

int platform_image_has_alpha(const PlatformImage *image) {
    return image && image->has_alpha;
}

int platform_image_is_premultiplied(const PlatformImage *image) {
    return image != NULL;
}

int platform_image_source_rect_valid(const PlatformImage *image,
                                     const RECT *source) {
    if (!image) return 0;
    if (!source) return image->width > 0 && image->height > 0;
    return source->left >= 0 && source->top >= 0 &&
           source->right > source->left && source->bottom > source->top &&
           source->right <= image->width && source->bottom <= image->height;
}

static RECT fitted_rect(RECT destination, int width, int height,
                        int aspect_fit) {
    int box_width = destination.right - destination.left;
    int box_height = destination.bottom - destination.top;
    int draw_width;
    int draw_height;
    if (!aspect_fit || box_width <= 0 || box_height <= 0 ||
        width <= 0 || height <= 0) return destination;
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

static SDL_Texture *texture_for(PlatformImage *image, SDL_Renderer *renderer) {
    PlatformTextureEntry *entry;
    SDL_BlendMode premultiplied;
    for (entry = image->textures; entry; entry = entry->next) {
        if (entry->renderer == renderer) {
            note(&image->diagnostics.texture_hits, &totals.texture_hits);
            return entry->texture;
        }
    }
    entry = (PlatformTextureEntry *)calloc(1, sizeof(*entry));
    if (!entry) return NULL;
    entry->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC,
                                       image->width, image->height);
    if (!entry->texture || !SDL_UpdateTexture(entry->texture, NULL,
            image->pixels, image->width * 4)) {
        if (entry->texture) SDL_DestroyTexture(entry->texture);
        free(entry);
        return NULL;
    }
    premultiplied = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
        SDL_BLENDOPERATION_ADD, SDL_BLENDFACTOR_ONE,
        SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    SDL_SetTextureBlendMode(entry->texture, premultiplied);
    entry->renderer = renderer;
    entry->next = image->textures;
    image->textures = entry;
    note(&image->diagnostics.texture_uploads, &totals.texture_uploads);
    note(&image->diagnostics.texture_allocations,
         &totals.texture_allocations);
    image->diagnostics.retained_textures++;
    totals.retained_textures++;
    return entry->texture;
}

static unsigned int blend_pixel(unsigned int destination,
                                const unsigned char *source) {
    unsigned int alpha = source[3];
    unsigned int inverse = 255u - alpha;
    unsigned int red = source[0] + (((destination >> 16) & 255u) * inverse + 127u) / 255u;
    unsigned int green = source[1] + (((destination >> 8) & 255u) * inverse + 127u) / 255u;
    unsigned int blue = source[2] + ((destination & 255u) * inverse + 127u) / 255u;
    return (red > 255u ? 255u : red) << 16 |
           (green > 255u ? 255u : green) << 8 |
           (blue > 255u ? 255u : blue);
}

static int draw_memory(HDC hdc, PlatformImage *image, RECT source,
                       RECT destination) {
    RECT bounds = {0, 0, hdc->bitmap->width, hdc->bitmap->height};
    RECT clipped;
    int draw_width = destination.right - destination.left;
    int draw_height = destination.bottom - destination.top;
    int source_width = source.right - source.left;
    int source_height = source.bottom - source.top;
    int x;
    int y;
    if (!IntersectRect(&clipped, &destination, &hdc->clip) ||
        !IntersectRect(&clipped, &clipped, &bounds)) return 1;
    for (y = clipped.top; y < clipped.bottom; y++) {
        int source_y = source.top + (y - destination.top) * source_height /
                       draw_height;
        for (x = clipped.left; x < clipped.right; x++) {
            int source_x = source.left + (x - destination.left) * source_width /
                           draw_width;
            const unsigned char *pixel = &image->pixels[
                ((size_t)source_y * (size_t)image->width +
                 (size_t)source_x) * 4u];
            unsigned int *target = &hdc->bitmap->pixels[
                y * hdc->bitmap->width + x];
            *target = blend_pixel(*target, pixel);
        }
    }
    return 1;
}

static int draw_renderer(HDC hdc, PlatformImage *image, RECT source,
                         RECT destination) {
    SDL_Texture *texture = texture_for(image, hdc->renderer);
    SDL_FRect source_rect;
    SDL_FRect destination_rect;
    SDL_Rect clip;
    if (!texture) return 0;
    source_rect = (SDL_FRect){(float)source.left, (float)source.top,
                             (float)(source.right - source.left),
                             (float)(source.bottom - source.top)};
    destination_rect = (SDL_FRect){
        (float)destination.left, (float)destination.top,
        (float)(destination.right - destination.left),
        (float)(destination.bottom - destination.top)};
    clip = (SDL_Rect){hdc->clip.left, hdc->clip.top,
                      hdc->clip.right - hdc->clip.left,
                      hdc->clip.bottom - hdc->clip.top};
    if (clip.w < 0) clip.w = 0;
    if (clip.h < 0) clip.h = 0;
    SDL_SetRenderClipRect(hdc->renderer, &clip);
    return SDL_RenderTexture(hdc->renderer, texture, &source_rect,
                             &destination_rect);
}

int platform_image_draw(HDC hdc, PlatformImage *image, const RECT *source,
                        RECT destination, int aspect_fit) {
    RECT crop;
    int ok;
    if (image) note(&image->diagnostics.draw_calls, &totals.draw_calls);
    if (!hdc || !image || !platform_image_source_rect_valid(image, source) ||
        destination.right <= destination.left ||
        destination.bottom <= destination.top) {
        if (image) note(&image->diagnostics.draw_failures,
                        &totals.draw_failures);
        return 0;
    }
    crop = source ? *source : (RECT){0, 0, image->width, image->height};
    destination = fitted_rect(destination, crop.right - crop.left,
                              crop.bottom - crop.top, aspect_fit);
    ok = hdc->memory ?
         (hdc->bitmap && hdc->bitmap->pixels &&
          draw_memory(hdc, image, crop, destination)) :
         (hdc->renderer && draw_renderer(hdc, image, crop, destination));
    if (!ok) note(&image->diagnostics.draw_failures,
                  &totals.draw_failures);
    return ok;
}

void platform_image_get_diagnostics(const PlatformImage *image,
                                    PlatformImageDiagnostics *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (image) *out = image->diagnostics;
}

void platform_image_get_totals(PlatformImageDiagnostics *out) {
    if (out) *out = totals;
}

int platform_image_reset_diagnostics_for_tests(void) {
    if (totals.retained_images || totals.retained_textures) return 0;
    memset(&totals, 0, sizeof(totals));
    return 1;
}

void platform_image_release(PlatformImage *image) {
    PlatformTextureEntry *entry;
    if (!image) return;
    entry = image->textures;
    while (entry) {
        PlatformTextureEntry *next = entry->next;
        SDL_DestroyTexture(entry->texture);
        note(&image->diagnostics.texture_releases,
             &totals.texture_releases);
        image->diagnostics.retained_textures--;
        totals.retained_textures--;
        free(entry);
        entry = next;
    }
    free(image->pixels);
    image->pixels = NULL;
    note(&image->diagnostics.image_releases, &totals.image_releases);
    image->diagnostics.retained_images--;
    totals.retained_images--;
    free(image);
}

#else

struct PlatformImage { int unused; };

PlatformImage *platform_image_load(const char *relative_path, char *error,
                                   size_t error_size) {
    (void)relative_path;
    if (error && error_size > 0) snprintf(error, error_size, "platform image unavailable");
    return NULL;
}
const char *platform_image_path(const PlatformImage *image) { (void)image; return ""; }
int platform_image_dimensions(const PlatformImage *image, int *width, int *height) {
    (void)image; if (width) *width = 0; if (height) *height = 0; return 0;
}
int platform_image_has_alpha(const PlatformImage *image) { (void)image; return 0; }
int platform_image_is_premultiplied(const PlatformImage *image) { (void)image; return 0; }
int platform_image_source_rect_valid(const PlatformImage *image, const RECT *source) {
    (void)image; (void)source; return 0;
}
int platform_image_draw(HDC hdc, PlatformImage *image, const RECT *source,
                        RECT destination, int aspect_fit) {
    (void)hdc; (void)image; (void)source; (void)destination; (void)aspect_fit; return 0;
}
void platform_image_get_diagnostics(const PlatformImage *image,
                                    PlatformImageDiagnostics *out) {
    (void)image; if (out) memset(out, 0, sizeof(*out));
}
void platform_image_get_totals(PlatformImageDiagnostics *out) {
    if (out) memset(out, 0, sizeof(*out));
}
int platform_image_reset_diagnostics_for_tests(void) { return 1; }
void platform_image_release(PlatformImage *image) { (void)image; }

#endif
