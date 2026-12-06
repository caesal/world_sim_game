#ifndef WORLD_SIM_PLATFORM_SDL_WORLDGEN_FORM_H
#define WORLD_SIM_PLATFORM_SDL_WORLDGEN_FORM_H

#include "core/render_snapshot.h"
#include "platform/sdl_single_line_editor.h"
#include "platform/sdl_text.h"
#include "ui/ui_worldgen_layout.h"
#include "ui/ui_worldgen_panel_layout.h"

#include <SDL3/SDL.h>

typedef enum {
    SDL_FORM_NONE = -1,
    SDL_FORM_INITIAL = 0,
    SDL_FORM_REGION_CUSTOM,
    SDL_FORM_NAME,
    SDL_FORM_SYMBOL,
    SDL_FORM_METRIC_BASE
} SdlWorldgenField;

#define SDL_WORLDGEN_FORM_ACTION_ADD 0
#define SDL_WORLDGEN_FORM_ACTION_APPLY 1

typedef struct {
    RECT viewport;
    RECT initial_input;
    RECT region_custom_input;
    RECT name_input;
    RECT symbol_input;
    RECT metric_input[WORLDGEN_CORE_METRIC_COUNT];
    RECT add_button;
    RECT apply_button;
} SdlWorldgenFormLayout;

void sdl_worldgen_form_init(void);
void sdl_worldgen_form_reset_civ_draft(void);
void sdl_worldgen_form_sync_selected(const RenderSnapshot *snapshot);
void sdl_worldgen_form_sync_config(void);
void sdl_worldgen_form_draw_overlay(SDL_Renderer *renderer, SdlText *text,
                                    const UiWorldgenPanelLayout *layout);
UiWorldgenControlTarget sdl_worldgen_form_hit_test(
    const UiWorldgenPanelLayout *layout, int x, int y);
int sdl_worldgen_form_focus_target(UiWorldgenControlTarget target);
int sdl_worldgen_form_focus_target_at(
    UiWorldgenControlTarget target, TTF_Font *font,
    int x_from_text_origin);
int sdl_worldgen_form_activate_target(UiWorldgenControlTarget target);
int sdl_worldgen_form_text_input(const char *value);
int sdl_worldgen_form_text_editing(
    const char *value, int start, int length);
int sdl_worldgen_form_key(const UiWorldgenPanelLayout *layout,
                          SDL_Keycode key, SDL_Keymod modifiers);
int sdl_worldgen_form_active(void);
int sdl_worldgen_form_active_rect(const UiWorldgenPanelLayout *layout, RECT *out);
void sdl_worldgen_form_reveal_active(
    const UiWorldgenPanelLayout *layout);
int sdl_worldgen_form_caret_offset(TTF_Font *font, int field_width);
const SdlSingleLineEditor *sdl_worldgen_form_editor_state(
    SdlWorldgenField field);
void sdl_worldgen_form_deactivate(void);
void sdl_worldgen_form_cancel_composition(void);
void sdl_worldgen_form_randomize(void);
void sdl_worldgen_form_apply_initial_count(void);
void sdl_worldgen_form_commit_worldgen_inputs(void);
const char *sdl_worldgen_form_field_text(SdlWorldgenField field);
SdlWorldgenField sdl_worldgen_form_active_field(void);
void sdl_worldgen_form_layout_build(const UiWorldgenPanelLayout *panel,
                                    SdlWorldgenFormLayout *layout);

#endif
