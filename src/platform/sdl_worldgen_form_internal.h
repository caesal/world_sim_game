#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_FORM_INTERNAL_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_FORM_INTERNAL_H

#include "platform/sdl_worldgen_form.h"

char *sdl_worldgen_form_model_buffer(
    SdlWorldgenField field, size_t *capacity,
    int *numeric_only, int *symbol_only);
void sdl_worldgen_form_model_normalize(SdlWorldgenField field);
void sdl_worldgen_form_model_update_live(SdlWorldgenField field);
SdlWorldgenField sdl_worldgen_form_field_from_target(
    UiWorldgenControlTarget target);
UiWorldgenControlTarget sdl_worldgen_form_target_from_field(
    SdlWorldgenField field);
void sdl_worldgen_form_editor_init(void);

#endif
