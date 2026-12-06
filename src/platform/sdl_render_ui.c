#include "platform/sdl_render_ui.h"

#include "core/game_types.h"
#include "platform/sdl_gdi_compat.h"
#include "platform/sdl_worldgen_form.h"
#include "render/render_dynamic_overlay_cache.h"
#include "render/pause_menu_render.h"
#include "render/render_panel_internal.h"
#include "render/render_static_scene.h"
#include "ui/color_picker.h"
#include "ui/ui_map_display.h"
#include "ui/ui_world_announcement.h"
#include "ui/ui_worldgen_layout.h"
#include "ui/ui_worldgen_view.h"

#include <stdio.h>

const char *ui_map_display_label(int mode_index, int language) {
    static const char *names_en[MAP_DISPLAY_MODE_COUNT] = {
        "Country", "Alliance", "Geography", "Climate", "Province", "Routes"
    };
    static const char *names_zh[MAP_DISPLAY_MODE_COUNT] = {
        "国家", "联盟", "地理", "气候", "行省", "航道"
    };
    mode_index = clamp(mode_index, 0, MAP_DISPLAY_MODE_COUNT - 1);
    return language == UI_LANG_ZH ? names_zh[mode_index] : names_en[mode_index];
}

const char *ui_primary_panel_tab_label(int language) {
    return display_mode == DISPLAY_ALLIANCE ?
           (language == UI_LANG_ZH ? "联盟" : "Alliance") :
           (language == UI_LANG_ZH ? "国家" : "Country");
}

int ui_world_announcement_hover_control(RECT client, int x, int y) {
    (void)client;
    (void)x;
    (void)y;
    return -1;
}

const char *render_scene_cache_reason_summary(void) {
    static char text[160];
    snprintf(text, sizeof(text), "%s / %s", render_static_scene_status_summary(),
             render_dynamic_overlay_status_summary());
    return text;
}

void render_scene_cache_reset_debug(void) {
    render_static_scene_reset_debug();
    render_dynamic_overlay_reset_debug();
}

void sdl_render_draw_ui(SDL_Renderer *renderer, SdlText *text,
                        const RenderSnapshot *snapshot, RECT client) {
    HDC hdc;
    hdc = sdl_gdi_begin(renderer, text, client);
    if (!hdc) return;
    draw_top_bar(hdc, client);
    draw_bottom_bar(hdc, client);
    draw_side_panel(hdc, client);
    draw_map_legend(hdc, client);
    if (pause_menu_open) draw_pause_menu_overlay(hdc, client);
    color_picker_draw(hdc, client);
    sdl_gdi_end(hdc);
    if (!pause_menu_open && !color_picker_active() &&
        !side_panel_collapsed && panel_tab == PANEL_WORLD) {
        UiWorldgenPanelLayout layout;
        ui_worldgen_view_build(client, side_panel_w, &layout);
        sdl_worldgen_form_sync_selected(snapshot);
        sdl_worldgen_form_draw_overlay(renderer, text, &layout);
    }
}
