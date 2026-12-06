#ifndef WORLD_SIM_PLATFORM_IMAGE_H
#define WORLD_SIM_PLATFORM_IMAGE_H

#include "platform/platform_types.h"

#include <stddef.h>
#include <stdint.h>

typedef struct PlatformImage PlatformImage;

typedef struct {
    uint64_t decode_attempts;
    uint64_t decodes;
    uint64_t image_allocations;
    uint64_t image_releases;
    uint64_t texture_uploads;
    uint64_t texture_hits;
    uint64_t texture_allocations;
    uint64_t texture_releases;
    uint64_t draw_calls;
    uint64_t draw_failures;
    uint64_t retained_images;
    uint64_t retained_textures;
} PlatformImageDiagnostics;

PlatformImage *platform_image_load(const char *relative_path, char *error,
                                   size_t error_size);
const char *platform_image_path(const PlatformImage *image);
int platform_image_dimensions(const PlatformImage *image, int *width,
                              int *height);
int platform_image_has_alpha(const PlatformImage *image);
int platform_image_is_premultiplied(const PlatformImage *image);
int platform_image_source_rect_valid(const PlatformImage *image,
                                     const RECT *source);
int platform_image_draw(HDC hdc, PlatformImage *image, const RECT *source,
                        RECT destination, int aspect_fit);
void platform_image_get_diagnostics(const PlatformImage *image,
                                    PlatformImageDiagnostics *out);
void platform_image_get_totals(PlatformImageDiagnostics *out);
int platform_image_reset_diagnostics_for_tests(void);
void platform_image_release(PlatformImage *image);

#endif
