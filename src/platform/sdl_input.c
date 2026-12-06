#include "platform/sdl_input.h"

#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "game/game.h"
#include "game/game_loop.h"
#include "platform/sdl_country_input.h"
#include "platform/sdl_worldgen_input.h"
#include "ui/color_picker.h"
#include "ui/ui_l10n.h"
#include "ui/ui_layout.h"
#include "ui/pause_menu.h"

#include <string.h>

static RECT client_rect(SDL_Window *window) {
    int w = WINDOW_W;
    int h = WINDOW_H;
    RECT client;
    if (window) SDL_GetWindowSize(window, &w, &h);
    client.left = 0;
    client.top = 0;
    client.right = w;
    client.bottom = h;
    return client;
}

static int inside(RECT rect, int x, int y) {
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

static void set_display_mode_index(int index, SdlMapRenderer *map) {
    if (index < 0 || index >= MAP_DISPLAY_MODE_COUNT) return;
    display_mode = MAP_DISPLAY_MODES[index];
    sdl_render_invalidate_map(map);
}

static void toggle_run(void) {
    if (!world_generated) return;
    auto_run = !auto_run;
    game_loop_reset();
}

static int debug_subtab_hit(RECT client, int x, int y) {
    int panel_x = client.right - side_panel_w + 18;
    int width = side_panel_w - 36;
    int tab_y = TOP_BAR_H + 94;
    int gap = 6;
    int tab_w = (width - gap) / DEBUG_SUBTAB_COUNT;
    int i;
    for (i = 0; i < DEBUG_SUBTAB_COUNT; i++) {
        RECT tab = {panel_x + i * (tab_w + gap), tab_y,
                    i == DEBUG_SUBTAB_COUNT - 1 ? panel_x + width : panel_x + i * (tab_w + gap) + tab_w,
                    tab_y + 28};
        if (inside(tab, x, y)) return i;
    }
    return -1;
}

static int debug_filter_hit(RECT client, int x, int y) {
    int panel_x = client.right - side_panel_w + 18;
    int width = side_panel_w - 36;
    int filter_y = TOP_BAR_H + 174;
    int gap = 4;
    int filter_w = (width - (DEBUG_EVENT_FILTER_COUNT - 1) * gap) / DEBUG_EVENT_FILTER_COUNT;
    int i;
    for (i = 0; i < DEBUG_EVENT_FILTER_COUNT; i++) {
        RECT button = {panel_x + i * (filter_w + gap), filter_y,
                       i == DEBUG_EVENT_FILTER_COUNT - 1 ? panel_x + width :
                       panel_x + i * (filter_w + gap) + filter_w, filter_y + 24};
        if (inside(button, x, y)) return i;
    }
    return -1;
}

static void select_tile(RECT client, int mouse_x, int mouse_y) {
    const RenderSnapshot *snapshot;
    const SnapshotTile *tile;
    MapLayout layout;
    int x;
    int y;
    int owner = -1;

    if (!world_generated) return;
    layout = get_map_layout(client);
    if (mouse_x < layout.map_x || mouse_y < layout.map_y ||
        mouse_x >= layout.map_x + layout.draw_w || mouse_y >= layout.map_y + layout.draw_h) return;
    x = (mouse_x - layout.map_x) * MAP_W / max(1, layout.draw_w);
    y = (mouse_y - layout.map_y) * MAP_H / max(1, layout.draw_h);
    snapshot = render_snapshot_acquire();
    tile = render_snapshot_tile_at(snapshot, x, y);
    if (tile) owner = tile->owner;
    selected_x = x;
    selected_y = y;
    if (snapshot && owner >= 0 && owner < snapshot->civ_count && snapshot->civs[owner].alive) {
        selected_civ = owner;
        country_detail_subtab = COUNTRY_DETAIL_OVERVIEW;
    } else {
        selected_civ = -1;
    }
    render_snapshot_release(snapshot);
}

static void handle_left_down(SDL_Window *window, SdlMapRenderer *map, int x, int y, int *quit) {
    RECT client = client_rect(window);
    RECT legend = get_map_legend_toggle_rect(client);
    int i;

    if (pause_menu_open) {
        int hit = pause_menu_hit_test(client, x, y);
        if (hit == PAUSE_MENU_RESUME_GAME) {
            pause_menu_open = 0;
        } else if (hit == PAUSE_MENU_VERSION_LOG) {
            pause_menu_show_version_log(NULL);
        } else if (hit == PAUSE_MENU_EXIT_GAME && quit) {
            *quit = 1;
        }
        return;
    }
    if (color_picker_active()) {
        color_picker_mouse_down(NULL, client, x, y);
        return;
    }
    if (!IsRectEmpty(&legend) && inside(legend, x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        map_legend_collapsed = !map_legend_collapsed;
        return;
    }
    if (inside(get_language_button_rect(client), x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        ui_language = ui_language == UI_LANG_EN ? UI_LANG_ZH : UI_LANG_EN;
        return;
    }
    if (inside(get_reset_view_button_rect(client), x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        ui_map_view_reset();
        ui_map_view_clamp(client);
        return;
    }
    if (inside(get_play_button_rect(client), x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        toggle_run();
        return;
    }
    for (i = 0; i < SPEED_COUNT; i++) {
        if (inside(get_speed_button_rect(client, i), x, y)) {
            sdl_worldgen_input_deactivate(window, client);
            speed_index = i;
            return;
        }
    }
    if (side_panel_handle_hit_test(client, x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        ui_toggle_side_panel(client);
        return;
    }
    if (!side_panel_collapsed) {
        for (i = 0; i < PANEL_TAB_COUNT; i++) {
            if (inside(get_panel_tab_rect(client, i), x, y)) {
                sdl_worldgen_input_deactivate(window, client);
                panel_tab = i;
                return;
            }
        }
    }
    if (!side_panel_collapsed && panel_tab == PANEL_WORLD) {
        for (i = 0; i < MAP_DISPLAY_MODE_COUNT; i++) {
            if (inside(get_mode_button_rect(client, i), x, y)) {
                sdl_worldgen_input_deactivate(window, client);
                set_display_mode_index(i, map);
                return;
            }
        }
        if (sdl_worldgen_input_mouse_down(
                window, map, client, x, y)) return;
    }
    if (!side_panel_collapsed && panel_tab == PANEL_DEBUG && x >= client.right - side_panel_w) {
        int hit = debug_subtab_hit(client, x, y);
        if (hit >= 0) {
            debug_subtab = hit;
            return;
        }
        if (debug_subtab == DEBUG_SUBTAB_MAP_LOG) {
            int filter = debug_filter_hit(client, x, y);
            for (i = 0; i < MAP_DISPLAY_MODE_COUNT; i++) {
                if (inside(get_mode_button_rect(client, i), x, y)) {
                    set_display_mode_index(i, map);
                    return;
                }
            }
            if (filter >= 0) {
                debug_event_filter = filter;
                debug_event_log_scroll_offset = 0;
                return;
            }
        }
    }
    if (sdl_country_panel_click(client, x, y)) {
        sdl_worldgen_input_deactivate(window, client);
        return;
    }
    if (x >= client.right - side_panel_w - 4 && x <= client.right - side_panel_w + 4) {
        sdl_worldgen_input_deactivate(window, client);
        dragging_panel = 1;
        return;
    }
    select_tile(client, x, y);
    sdl_worldgen_input_deactivate(window, client);
}

static void handle_right_down(SDL_Window *window, int x, int y) {
    RECT client = client_rect(window);
    if (pause_menu_open || x >= client.right - side_panel_w ||
        y < TOP_BAR_H || y > client.bottom - BOTTOM_BAR_H) return;
    sdl_worldgen_input_deactivate(window, client);
    dragging_map = 1;
    map_interaction_preview = 1;
    last_mouse_x = x;
    last_mouse_y = y;
}

static void handle_motion(SDL_Window *window, SdlMapRenderer *map, int x, int y) {
    RECT client = client_rect(window);
    hover_x = x;
    hover_y = y;
    if (color_picker_active()) {
        color_picker_mouse_move(NULL, client, x, y);
        return;
    }
    if (dragging_map) {
        map_offset_x += x - last_mouse_x;
        map_offset_y += y - last_mouse_y;
        map_view_auto_centered = 0;
        last_mouse_x = x;
        last_mouse_y = y;
        ui_map_view_clamp(client);
    } else if (dragging_panel) {
        side_panel_w = clamp(client.right - x, MIN_SIDE_PANEL_W, MAX_SIDE_PANEL_W);
        side_panel_expanded_w = side_panel_w;
        ui_map_view_clamp(client);
        sdl_worldgen_input_sync_text(window, client);
    } else if (dragging_slider >= 0) {
        return;
    } else if (sdl_worldgen_input_mouse_move(
                   window, map, client, x, y)) {
        return;
    }
}

static void handle_wheel(SDL_Window *window, SdlMapRenderer *map, float wheel_y, int mouse_x, int mouse_y) {
    RECT client = client_rect(window);
    MapLayout before;
    int old_zoom = map_zoom_percent;
    int steps = wheel_y > 0.0f ? 1 : -1;
    int tile_x_scaled;
    int tile_y_scaled;
    (void)map;

    if (mouse_x >= client.right - side_panel_w) {
        if (panel_tab == PANEL_WORLD) {
            sdl_worldgen_input_wheel(
                window, client, mouse_x, mouse_y, steps);
        }
        return;
    }
    if (mouse_y < TOP_BAR_H || mouse_y > client.bottom - BOTTOM_BAR_H) return;
    before = get_map_layout(client);
    tile_x_scaled = (mouse_x - before.map_x) * 100000 / max(1, before.draw_w);
    tile_y_scaled = (mouse_y - before.map_y) * 100000 / max(1, before.draw_h);
    map_zoom_percent = clamp(map_zoom_percent + steps * 5, 25, 700);
    if (map_zoom_percent == old_zoom) return;
    {
        MapLayout after = get_map_layout(client);
        map_offset_x += mouse_x - (after.map_x + tile_x_scaled * after.draw_w / 100000);
        map_offset_y += mouse_y - (after.map_y + tile_y_scaled * after.draw_h / 100000);
        map_view_auto_centered = 0;
        ui_map_view_clamp(client);
    }
    map_interaction_preview = 1;
}

static void handle_key(SDL_Window *window, SDL_Keycode key,
                       SDL_Keymod modifiers, int repeat, int *quit,
                       SdlMapRenderer *map) {
    RECT client = client_rect(window);
    if (repeat && key == SDLK_F5) return;
    if (sdl_worldgen_input_key(
            window, map, client, key, modifiers)) return;
    if (repeat) return;
    if (key == SDLK_Q) {
        *quit = 1;
    } else if (key == SDLK_ESCAPE) {
        if (color_picker_active()) {
            color_picker_close();
            return;
        }
        sdl_worldgen_input_deactivate(window, client);
        pause_menu_open = !pause_menu_open;
        auto_run = 0;
    } else if (!pause_menu_open && key == SDLK_SPACE) {
        toggle_run();
    } else if (!pause_menu_open && key == SDLK_L) {
        sdl_worldgen_input_deactivate(window, client);
        ui_language = ui_language == UI_LANG_ZH ? UI_LANG_EN : UI_LANG_ZH;
    } else if (!pause_menu_open && key >= SDLK_1 &&
               key < SDLK_1 + MAP_DISPLAY_MODE_COUNT) {
        set_display_mode_index((int)(key - SDLK_1), map);
    }
}

static void clear_global_pointer_state(int clear_hover) {
    dragging_map = 0;
    dragging_panel = 0;
    dragging_slider = -1;
    map_interaction_preview = 0;
    if (clear_hover) {
        hover_x = -1;
        hover_y = -1;
    }
}

static void cancel_color_picker_pointer(RECT client, int clear_hover) {
    if (!color_picker_active()) return;
    color_picker_mouse_up(NULL);
    if (clear_hover) {
        color_picker_mouse_move(
            NULL, client, client.left - 1, client.top - 1);
    }
}

static void cancel_pointer_state(
    SDL_Window *window, RECT client, int clear_hover) {
    cancel_color_picker_pointer(client, clear_hover);
    sdl_worldgen_input_cancel_pointer(window, clear_hover);
    clear_global_pointer_state(clear_hover);
}

static void cleanup_input_state(SDL_Window *window) {
    RECT client = client_rect(window);
    sdl_worldgen_input_window_focus_lost(window, client);
    cancel_color_picker_pointer(client, 1);
    clear_global_pointer_state(1);
}

void sdl_input_generation_lifecycle_reset(
    SdlInputGenerationLifecycle *lifecycle) {
    if (lifecycle) memset(lifecycle, 0, sizeof(*lifecycle));
}

int sdl_input_generation_lifecycle_note(
    SdlInputGenerationLifecycle *lifecycle, SDL_Window *window,
    const SDL_Event *event) {
    RECT client;
    if (!lifecycle || !event) return 0;
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        lifecycle->focus_lost = 1;
    } else if (event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        lifecycle->mouse_leave = 1;
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        lifecycle->mouse_up = 1;
    } else if (event->type == SDL_EVENT_WINDOW_RESIZED ||
               event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        client = client_rect(window);
        lifecycle->resized = 1;
        lifecycle->width = client.right - client.left;
        lifecycle->height = client.bottom - client.top;
    } else {
        return 0;
    }
    return 1;
}

void sdl_input_generation_lifecycle_reconcile(
    SDL_Window *window, SdlMapRenderer *map,
    SdlInputGenerationLifecycle *lifecycle) {
    RECT client;
    (void)map;
    if (!lifecycle) return;
    client = client_rect(window);
    if (lifecycle->resized && lifecycle->width > 0 &&
        lifecycle->height > 0) {
        client.right = lifecycle->width;
        client.bottom = lifecycle->height;
    }
    if (lifecycle->focus_lost) {
        cleanup_input_state(window);
    } else {
        if (lifecycle->mouse_leave) {
            sdl_worldgen_input_mouse_leave(window, client);
            cancel_pointer_state(window, client, 1);
        }
        if (lifecycle->mouse_up) {
            cancel_pointer_state(window, client, 0);
        }
    }
    if (lifecycle->resized) {
        ui_side_panel_apply_state(client);
        ui_map_view_clamp(client);
        sdl_worldgen_input_resize(window, client);
    }
    sdl_input_generation_lifecycle_reset(lifecycle);
}

void sdl_input_handle_event(const SDL_Event *event, SDL_Window *window,
                            SdlMapRenderer *map, int *quit) {
    if (!event || !quit) return;
    sdl_worldgen_input_reconcile_capture(window);
    if (event->type == SDL_EVENT_QUIT ||
        event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        cleanup_input_state(window);
        *quit = 1;
    } else if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        cleanup_input_state(window);
    } else if (event->type == SDL_EVENT_WINDOW_RESIZED) {
        RECT client = client_rect(window);
        ui_side_panel_apply_state(client);
        sdl_worldgen_input_resize(window, client);
    } else if (event->type == SDL_EVENT_KEY_DOWN) {
        handle_key(window, event->key.key, event->key.mod,
                   event->key.repeat, quit, map);
    } else if (event->type == SDL_EVENT_TEXT_EDITING) {
        sdl_worldgen_input_text_editing(
            window, client_rect(window), event->edit.text,
            event->edit.start, event->edit.length);
    } else if (event->type == SDL_EVENT_TEXT_INPUT) {
        sdl_worldgen_input_text(
            window, client_rect(window), event->text.text);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_LEFT) {
        handle_left_down(window, map, (int)event->button.x, (int)event->button.y, quit);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_RIGHT) {
        handle_right_down(window, (int)event->button.x, (int)event->button.y);
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
               event->button.button == SDL_BUTTON_LEFT) {
        int handled = 0;
        if (color_picker_active()) {
            color_picker_mouse_up(NULL);
            handled = 1;
        } else {
            handled = sdl_worldgen_input_mouse_up(
                window, map, client_rect(window),
                (int)event->button.x, (int)event->button.y);
        }
        if (!handled) {
            dragging_panel = 0;
            dragging_slider = -1;
            if (!dragging_map) map_interaction_preview = 0;
        }
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
               event->button.button == SDL_BUTTON_RIGHT && dragging_map) {
        dragging_map = 0;
        map_interaction_preview = 0;
    } else if (event->type == SDL_EVENT_MOUSE_MOTION) {
        handle_motion(window, map, (int)event->motion.x, (int)event->motion.y);
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        handle_wheel(window, map, event->wheel.y,
                     (int)event->wheel.mouse_x, (int)event->wheel.mouse_y);
    } else if (event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        hover_x = -1;
        hover_y = -1;
        sdl_worldgen_input_mouse_leave(window, client_rect(window));
    }
    if (*quit) cleanup_input_state(window);
}
