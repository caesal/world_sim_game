#include "platform/sdl_worldgen_interaction_probe_targets.h"

#ifdef _WIN32

int world_sim_sdl_worldgen_interaction_probe_targets_stub;

#else

#include "core/game_state.h"
#include "platform/sdl_gdi_compat.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_input.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_random.h"
#include "ui/ui_worldgen_view.h"

#include <stdio.h>
#include <string.h>

static int center_x(RECT rect) { return (rect.left + rect.right) / 2; }
static int center_y(RECT rect) { return (rect.top + rect.bottom) / 2; }

static void record_result(const char *name, int pass,
                          int *checks, int *failures) {
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\t%s\t%s\n", name, pass ? "PASS" : "FAIL");
}

static int contained(RECT outer, RECT inner) {
    return inner.right > inner.left && inner.bottom > inner.top &&
           inner.left >= outer.left && inner.right <= outer.right &&
           inner.top >= outer.top && inner.bottom <= outer.bottom;
}

static int target_visible(RECT viewport, RECT rect,
                          UiWorldgenControlTarget target) {
    if (target.kind == UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT ||
        target.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT ||
        target.kind == UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD ||
        target.kind == UI_WORLDGEN_CONTROL_LEGACY_ACTION) {
        return contained(viewport, rect);
    }
    return center_x(rect) >= viewport.left &&
           center_x(rect) < viewport.right &&
           center_y(rect) >= viewport.top &&
           center_y(rect) < viewport.bottom;
}

static int target_rect(const UiWorldgenPanelLayout *panel,
                       UiWorldgenControlTarget target, RECT *out) {
    SdlWorldgenFormLayout form;
    WorldgenLayout legacy;
    if (!panel || !out) return 0;
    if (target.kind == UI_WORLDGEN_CONTROL_PRESET) *out = panel->preset_selector;
    else if (target.kind == UI_WORLDGEN_CONTROL_DICE) *out = panel->dice_button;
    else if (target.kind == UI_WORLDGEN_CONTROL_RESET) *out = panel->reset_button;
    else if (target.kind == UI_WORLDGEN_CONTROL_TAB && target.index >= 0 &&
             target.index < UI_WORLDGEN_TAB_COUNT)
        *out = panel->tab_button[target.index];
    else if (target.kind == UI_WORLDGEN_CONTROL_FOOTER_GENERATE)
        *out = panel->generate_button;
    else if (target.kind == UI_WORLDGEN_CONTROL_MAP_SIZE &&
             target.index >= 0 && target.index < MAP_SIZE_COUNT) {
        if (panel->tab == UI_WORLDGEN_TAB_PHYSICAL)
            *out = panel->physical.map_size_button[target.index];
        else {
            ui_worldgen_view_build_legacy_layout(&panel->legacy, &legacy);
            *out = legacy.map_size_buttons[target.index];
        }
    } else if (target.kind == UI_WORLDGEN_CONTROL_PHYSICAL_XY)
        *out = panel->physical.xy_handle_hit;
    else if (target.kind == UI_WORLDGEN_CONTROL_RELIEF_HANDLE &&
             target.index >= 0 &&
             target.index < UI_WORLDGEN_PANEL_RELIEF_HANDLE_COUNT)
        *out = panel->physical.relief_handle_hit[target.index];
    else if (target.kind == UI_WORLDGEN_CONTROL_CLIMATE_CORNER &&
             target.index >= 0 &&
             target.index < UI_WORLDGEN_CLIMATE_CORNER_COUNT)
        *out = panel->climate.corner_handle_hit[target.index];
    else if (target.kind == UI_WORLDGEN_CONTROL_VEGETATION)
        *out = panel->climate.vegetation_handle_hit;
    else if (target.kind == UI_WORLDGEN_CONTROL_RIVER_DENSITY &&
             target.index == UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT)
        *out = panel->hydrology.river_handle_hit;
    else if (target.kind == UI_WORLDGEN_CONTROL_RIVER_DENSITY &&
             target.index >= 0 &&
             target.index < UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT)
        *out = panel->hydrology.river_slot[target.index];
    else if (target.kind == UI_WORLDGEN_CONTROL_REGION_CATEGORY &&
             target.index >= 0 &&
             target.index < UI_WORLDGEN_REGION_PRESET_COUNT)
        *out = panel->hydrology.region_slot[target.index];
    else if (target.kind == UI_WORLDGEN_CONTROL_REGION_CATEGORY &&
             target.index == UI_WORLDGEN_REGION_CUSTOM)
        *out = panel->hydrology.region_custom_label;
    else if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_RANDOM ||
             target.kind == UI_WORLDGEN_CONTROL_LEGACY_SLIDER ||
             target.kind == UI_WORLDGEN_CONTROL_LEGACY_COLOR) {
        ui_worldgen_view_build_legacy_layout(&panel->legacy, &legacy);
        if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_RANDOM)
            *out = target.index == 0 ? legacy.physical_random_button :
                   target.index == 1 ? legacy.terrain_random_button :
                                       legacy.civ_random_button;
        else if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_COLOR)
            *out = legacy.civ_color_preview;
        else if (target.index >= 0 && target.index < UI_SLIDER_COUNT)
            *out = legacy.sliders[target.index].hit;
        else return 0;
    } else {
        sdl_worldgen_form_layout_build(panel, &form);
        if (target.kind == UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT)
            *out = form.initial_input;
        else if (target.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT)
            *out = form.region_custom_input;
        else if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD) {
            if (target.index == SDL_FORM_NAME) *out = form.name_input;
            else if (target.index == SDL_FORM_SYMBOL) *out = form.symbol_input;
            else if (target.index >= SDL_FORM_METRIC_BASE &&
                     target.index < SDL_FORM_METRIC_BASE +
                                        WORLDGEN_CORE_METRIC_COUNT)
                *out = form.metric_input[target.index - SDL_FORM_METRIC_BASE];
            else return 0;
        } else if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_ACTION)
            *out = target.index == SDL_WORLDGEN_FORM_ACTION_ADD ?
                form.add_button : form.apply_button;
        else return 0;
    }
    return out->right > out->left && out->bottom > out->top;
}

int sdl_worldgen_probe_reveal_target(
    RECT client, UiWorldgenControlTarget target,
    UiWorldgenPanelLayout *panel, RECT *rect) {
    int attempt;
    for (attempt = 0; attempt < 3; attempt++) {
        int next;
        ui_worldgen_view_build(client, side_panel_w, panel);
        if (!target_rect(panel, target, rect)) return 0;
        if (target.kind <= UI_WORLDGEN_CONTROL_TAB ||
            target.kind == UI_WORLDGEN_CONTROL_FOOTER_GENERATE ||
            target_visible(panel->content_viewport, *rect, target)) return 1;
        next = panel->scroll_offset;
        if (rect->top < panel->content_viewport.top)
            next -= panel->content_viewport.top - rect->top;
        if (rect->bottom > panel->content_viewport.bottom)
            next += rect->bottom - panel->content_viewport.bottom;
        ui_worldgen_control_state_set_scroll(
            panel->tab, clamp(next, 0, panel->max_scroll));
    }
    ui_worldgen_view_build(client, side_panel_w, panel);
    return target_rect(panel, target, rect) &&
           target_visible(panel->content_viewport, *rect, target);
}

int sdl_worldgen_probe_click_target(
    RECT client, SdlMapRenderer *map, UiWorldgenControlTarget target) {
    UiWorldgenPanelLayout panel;
    RECT rect;
    if (!sdl_worldgen_probe_reveal_target(
            client, target, &panel, &rect)) return 0;
    return sdl_worldgen_input_mouse_down(
               NULL, map, client, center_x(rect), center_y(rect)) &&
           sdl_worldgen_input_mouse_up(
               NULL, map, client, center_x(rect), center_y(rect));
}

static void hit_check(RECT client, UiWorldgenControlTarget target,
                      const char *name, int *checks, int *failures) {
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget actual;
    RECT rect;
    int visible = sdl_worldgen_probe_reveal_target(
        client, target, &panel, &rect);
    int pass;
    actual = visible ? sdl_worldgen_input_hit_test(
                           client, center_x(rect), center_y(rect)) :
                       ui_worldgen_interaction_no_target();
    pass = visible && ui_worldgen_interaction_target_equal(actual, target);
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\t%s\t%s\texpected=%d:%d\tactual=%d:%d"
           "\tvisible=%d\trect=%d,%d,%d,%d\ttab=%d\tscroll=%d\n",
           name, pass ? "PASS" : "FAIL", target.kind, target.index,
           actual.kind, actual.index, visible, rect.left, rect.top,
           rect.right, rect.bottom, panel.tab, panel.scroll_offset);
}

void sdl_worldgen_probe_target_matrix(
    RECT client, const char *size_name, int *checks, int *failures) {
    char name[96];
    int i;
#define HIT(kind, index, suffix) do { \
    snprintf(name, sizeof(name), "%s_%s", size_name, suffix); \
    hit_check(client, ui_worldgen_interaction_target(kind, index), name, \
              checks, failures); \
} while (0)
    HIT(UI_WORLDGEN_CONTROL_PRESET, 0, "preset");
    HIT(UI_WORLDGEN_CONTROL_DICE, 0, "dice");
    HIT(UI_WORLDGEN_CONTROL_RESET, 0, "reset");
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_tab_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_TAB, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0, "generate");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    for (i = 0; i < MAP_SIZE_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_physical_map_size_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_MAP_SIZE, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0, "physical_xy");
    for (i = 0; i < UI_WORLDGEN_PANEL_RELIEF_HANDLE_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_relief_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_RELIEF_HANDLE, i), name, checks, failures);
    }
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_CLIMATE);
    for (i = 0; i < UI_WORLDGEN_CLIMATE_CORNER_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_climate_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_CLIMATE_CORNER, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_VEGETATION, 0, "vegetation");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    for (i = 0; i < UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_river_slot_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_RIVER_DENSITY, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_RIVER_DENSITY,
        UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT, "river_slider");
    for (i = 0; i < UI_WORLDGEN_REGION_PRESET_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_region_slot_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CATEGORY, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_REGION_CATEGORY, UI_WORLDGEN_REGION_CUSTOM,
        "region_custom_selector");
    ui_worldgen_control_state_set_region_category(UI_WORLDGEN_REGION_CUSTOM);
    HIT(UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0, "region_custom_input");
    HIT(UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0, "initial_civs");
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    for (i = 0; i < MAP_SIZE_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_legacy_map_size_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_MAP_SIZE, i), name, checks, failures);
    }
    for (i = 0; i < 3; i++) {
        snprintf(name, sizeof(name), "%s_legacy_random_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, i), name, checks, failures);
    }
    for (i = WORLD_SLIDER_OCEAN; i <= UI_SLIDER_REGION_SIZE; i++) {
        snprintf(name, sizeof(name), "%s_legacy_slider_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_SLIDER, i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_LEGACY_COLOR, 0, "legacy_color");
    HIT(UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0, "legacy_initial");
    HIT(UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME, "legacy_name");
    HIT(UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_SYMBOL,
        "legacy_symbol");
    for (i = 0; i < WORLDGEN_CORE_METRIC_COUNT; i++) {
        snprintf(name, sizeof(name), "%s_legacy_metric_%d", size_name, i);
        hit_check(client, ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD,
            SDL_FORM_METRIC_BASE + i), name, checks, failures);
    }
    HIT(UI_WORLDGEN_CONTROL_LEGACY_ACTION, SDL_WORLDGEN_FORM_ACTION_ADD,
        "legacy_add");
    HIT(UI_WORLDGEN_CONTROL_LEGACY_ACTION, SDL_WORLDGEN_FORM_ACTION_APPLY,
        "legacy_apply");
#undef HIT
}

void sdl_worldgen_probe_action_matrix(
    RECT client, int *checks, int *failures) {
    UiWorldgenCommandDiagnostics command_before;
    UiWorldgenCommandDiagnostics command_after;
    SdlWorldgenInputDiagnostics input_before;
    SdlWorldgenInputDiagnostics input_after;
    UiWorldgenEffectiveConfig before;
    UiWorldgenEffectiveConfig after;
    UiWorldgenPanelLayout panel;
    WorldgenLayout legacy;
    char old_name[NAME_LEN];
    char row[64];
    RECT hit_rect;
    UiWorldgenControlTarget target;
    int i;
    sdl_worldgen_input_initialize();
    ui_worldgen_command_core_reset_diagnostics();
    ui_worldgen_random_validation_set_state(0x12345678u);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_PHYSICAL);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_MAP_SIZE,
                                       MAP_SIZE_LARGE));
    record_result("map_size_action",
        ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_PENDING_MAP_SIZE) ==
            MAP_SIZE_LARGE, checks, failures);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_HYDROLOGY_REGIONS);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_RIVER_DENSITY, 4));
    record_result("river_slot_action",
        ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_BIAS_WETLAND) == 100,
        checks, failures);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_REGION_CATEGORY,
                                       UI_WORLDGEN_REGION_LARGE));
    record_result("region_slot_action",
        ui_worldgen_control_state_get()->region_category ==
            UI_WORLDGEN_REGION_LARGE, checks, failures);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_PRESET, 0));
    ui_worldgen_config_read(&after);
    record_result("preset_action", ui_worldgen_config_is_balanced(&after),
                  checks, failures);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    ui_worldgen_config_read(&before);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 0));
    ui_worldgen_config_read(&after);
    record_result("legacy_physical_random_action",
        ui_worldgen_config_signature(&before) !=
            ui_worldgen_config_signature(&after), checks, failures);
    before = after;
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 1));
    ui_worldgen_config_read(&after);
    record_result("legacy_terrain_random_action",
        ui_worldgen_config_signature(&before) !=
            ui_worldgen_config_signature(&after), checks, failures);
    snprintf(old_name, sizeof(old_name), "%s",
             sdl_worldgen_form_field_text(SDL_FORM_NAME));
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2));
    record_result("legacy_civ_random_action",
        strcmp(old_name, sdl_worldgen_form_field_text(SDL_FORM_NAME)) != 0,
        checks, failures);
    for (i = WORLD_SLIDER_OCEAN; i <= UI_SLIDER_REGION_SIZE; i++) {
        UiWorldgenConfigField field =
            ui_worldgen_interaction_legacy_slider_field(i);
        target = ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_SLIDER, i);
        sdl_worldgen_probe_reveal_target(
            client, target, &panel, &hit_rect);
        ui_worldgen_view_build_legacy_layout(&panel.legacy, &legacy);
        sdl_worldgen_input_mouse_down(NULL, NULL, client,
                                      center_x(hit_rect), center_y(hit_rect));
        sdl_worldgen_input_mouse_move(NULL, NULL, client,
                                      legacy.sliders[i].track.right - 1,
                                      center_y(legacy.sliders[i].track));
        snprintf(row, sizeof(row), "legacy_slider_%d_action", i);
        record_result(row, field != UI_WORLDGEN_FIELD_COUNT &&
            ui_worldgen_config_get_field(field) == 100, checks, failures);
        sdl_worldgen_input_mouse_up(NULL, NULL, client,
                                    legacy.sliders[i].track.right - 1,
                                    center_y(legacy.sliders[i].track));
    }
    sdl_worldgen_input_get_diagnostics(&input_before);
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
                                       SDL_WORLDGEN_FORM_ACTION_ADD));
    sdl_worldgen_probe_click_target(client, NULL,
        ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_LEGACY_ACTION,
                                       SDL_WORLDGEN_FORM_ACTION_APPLY));
    sdl_worldgen_input_get_diagnostics(&input_after);
    record_result("legacy_add_apply_single_activation",
        input_after.activations == input_before.activations + 2,
        checks, failures);
    ui_worldgen_command_core_get_diagnostics(&command_before);
    ui_worldgen_command_core_get_diagnostics(&command_after);
    record_result("config_actions_no_generation",
        command_before.generator_calls == 0 &&
        command_after.generator_calls == 0, checks, failures);
}

static int surface_pixel_is(SDL_Surface *surface, int x, int y,
                            int red, int green, int blue) {
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    Uint8 a = 0;
    return SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &a) &&
           r == red && g == green && b == blue;
}

void sdl_worldgen_probe_clip(int *checks, int *failures) {
    SDL_Surface *surface = SDL_CreateSurface(
        16, 16, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    HDC hdc;
    HBRUSH white;
    RECT client = {0, 0, 16, 16};
    RECT fill = client;
    int saved;
    if (!renderer) {
        record_result("gdi_clip_setup", 0, checks, failures);
        if (surface) SDL_DestroySurface(surface);
        return;
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    hdc = sdl_gdi_begin(renderer, NULL, client);
    white = CreateSolidBrush(RGB(255, 255, 255));
    saved = SaveDC(hdc);
    IntersectClipRect(hdc, 20, 20, 24, 24);
    FillRect(hdc, &fill, white);
    RestoreDC(hdc, saved);
    SDL_RenderPresent(renderer);
    record_result("gdi_empty_clip_blocks_draw",
        surface_pixel_is(surface, 2, 2, 0, 0, 0), checks, failures);
    saved = SaveDC(hdc);
    IntersectClipRect(hdc, 4, 4, 8, 8);
    FillRect(hdc, &fill, white);
    RestoreDC(hdc, saved);
    SDL_RenderPresent(renderer);
    record_result("gdi_nonempty_clip_bounds_draw",
        surface_pixel_is(surface, 5, 5, 255, 255, 255) &&
        surface_pixel_is(surface, 2, 2, 0, 0, 0), checks, failures);
    DeleteObject((HGDIOBJ)white);
    sdl_gdi_end(hdc);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
}

#endif
