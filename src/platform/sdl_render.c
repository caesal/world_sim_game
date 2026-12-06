#include "platform/sdl_render.h"

#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "data/province_names.h"
#include "platform/sdl_render_map_texture.h"
#include "platform/sdl_render_ui.h"
#include "render/render_context.h"
#include "sim/diplomacy.h"
#include "ui/ui_l10n.h"
#include "ui/ui_layout.h"
#include "ui/ui_types.h"

void sdl_render_init(SdlMapRenderer *map) {
    sdl_render_map_texture_init(map);
}

void sdl_render_shutdown(SdlMapRenderer *map) {
    sdl_render_map_texture_shutdown(map);
}

void sdl_render_invalidate_map(SdlMapRenderer *map) {
    sdl_render_map_texture_invalidate(map);
}

static void draw_plague_overlay(SDL_Renderer *renderer, const MapLayout *layout,
                                const RenderSnapshot *snapshot) {
    int i;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (i = 0; i < snapshot->city_count; i++) {
        const SnapshotCity *city = &snapshot->cities[i];
        int severity = i < MAX_CITIES ? snapshot->plague_city_severity[i] : 0;
        int size = clamp(8 + severity / 8, 8, 46);
        SDL_FRect r;
        if (!city->alive || severity <= 0) continue;
        r.x = (float)layout->map_x + (float)city->x * (float)layout->draw_w / (float)max(1, snapshot->map_w) - (float)size * 0.5f;
        r.y = (float)layout->map_y + (float)city->y * (float)layout->draw_h / (float)max(1, snapshot->map_h) - (float)size * 0.5f;
        r.w = (float)size;
        r.h = (float)size;
        SDL_SetRenderDrawColor(renderer, 13, 80, 45, (Uint8)clamp(70 + severity / 2, 90, 190));
        SDL_RenderFillRect(renderer, &r);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

static void draw_cities(SDL_Renderer *renderer, SdlText *text, const MapLayout *layout,
                        const RenderSnapshot *snapshot) {
    int i;
    float label_threshold = map_zoom_percent >= 125 ? 1.0f : 0.0f;

    for (i = 0; i < snapshot->city_count; i++) {
        SDL_FRect r;
        const SnapshotCity *city = &snapshot->cities[i];
        float cx;
        float cy;
        if (!city->alive) continue;
        cx = (float)layout->map_x + (float)city->x * (float)layout->draw_w / (float)max(1, snapshot->map_w);
        cy = (float)layout->map_y + (float)city->y * (float)layout->draw_h / (float)max(1, snapshot->map_h);
        r.x = cx - 2.0f;
        r.y = cy - 2.0f;
        r.w = city->capital ? 6.0f : 4.0f;
        r.h = city->capital ? 6.0f : 4.0f;
        SDL_SetRenderDrawColor(renderer, city->port ? 145 : 245, city->port ? 205 : 243,
                               city->port ? 245 : 220, 255);
        SDL_RenderFillRect(renderer, &r);
        if (city->capital || label_threshold > 0.0f) {
            const char *name = city->name[0] ? city->name : ui_l10n("City", "城市");
            sdl_text_draw(renderer, text->small, (int)cx + 6, (int)cy - 8,
                          (SDL_Color){245, 241, 214, 255}, name);
        }
    }
}

static void draw_routes(SDL_Renderer *renderer, const MapLayout *layout,
                        const RenderSnapshot *snapshot) {
    int i;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (i = 0; i < snapshot->lane_count; i++) {
        int p;
        const SnapshotSeaLane *route = &snapshot->lanes[i];
        if (!route->active) continue;
        if (route->type == SEA_LANE_DEEP) SDL_SetRenderDrawColor(renderer, 146, 190, 255, 170);
        else SDL_SetRenderDrawColor(renderer, 224, 238, 255, 155);
        for (p = 1; p < route->point_count; p++) {
            float x1 = (float)layout->map_x + (float)route->points[p - 1].x * (float)layout->draw_w / (float)max(1, snapshot->map_w);
            float y1 = (float)layout->map_y + (float)route->points[p - 1].y * (float)layout->draw_h / (float)max(1, snapshot->map_h);
            float x2 = (float)layout->map_x + (float)route->points[p].x * (float)layout->draw_w / (float)max(1, snapshot->map_w);
            float y2 = (float)layout->map_y + (float)route->points[p].y * (float)layout->draw_h / (float)max(1, snapshot->map_h);
            SDL_RenderLine(renderer, x1, y1, x2, y2);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

static int valid_alive_civ_snapshot(const RenderSnapshot *snapshot, int civ_id) {
    return snapshot && civ_id >= 0 && civ_id < snapshot->civ_count && snapshot->civs[civ_id].alive;
}

static int screen_x_for_tile(const MapLayout *layout, const RenderSnapshot *snapshot, int x) {
    return layout->map_x + x * layout->draw_w / max(1, snapshot->map_w);
}

static int screen_y_for_tile(const MapLayout *layout, const RenderSnapshot *snapshot, int y) {
    return layout->map_y + y * layout->draw_h / max(1, snapshot->map_h);
}

static int tile_owner_snapshot(const RenderSnapshot *snapshot, int x, int y) {
    const SnapshotTile *tile = render_snapshot_tile_at(snapshot, x, y);
    return tile ? tile->owner : -1;
}

static int visible_tile_bounds(const RenderSnapshot *snapshot, const MapLayout *layout,
                               RECT client, int *min_x, int *max_x, int *min_y, int *max_y) {
    int left = max(client.left, layout->map_x);
    int top = max(TOP_BAR_H, layout->map_y);
    int right = min(client.right - side_panel_w, layout->map_x + layout->draw_w);
    int bottom = min(client.bottom - BOTTOM_BAR_H, layout->map_y + layout->draw_h);
    if (!snapshot || layout->draw_w <= 0 || layout->draw_h <= 0 || right <= left || bottom <= top) return 0;
    *min_x = clamp((left - layout->map_x) * snapshot->map_w / layout->draw_w - 1, 0, snapshot->map_w - 1);
    *max_x = clamp((right - layout->map_x) * snapshot->map_w / layout->draw_w + 1, 0, snapshot->map_w - 1);
    *min_y = clamp((top - layout->map_y) * snapshot->map_h / layout->draw_h - 1, 0, snapshot->map_h - 1);
    *max_y = clamp((bottom - layout->map_y) * snapshot->map_h / layout->draw_h + 1, 0, snapshot->map_h - 1);
    return 1;
}

static SDL_Color relation_highlight_color(const RenderSnapshot *snapshot, int civ_id) {
    if (!valid_alive_civ_snapshot(snapshot, selected_civ) || civ_id == selected_civ) {
        return (SDL_Color){255, 245, 166, 110};
    }
    if (snapshot->relations[selected_civ][civ_id].state == DIPLOMACY_WAR ||
        snapshot->wars[selected_civ][civ_id].active) return (SDL_Color){214, 70, 58, 100};
    if (snapshot->civs[civ_id].overlord == selected_civ) return (SDL_Color){232, 200, 86, 96};
    if (snapshot->civs[selected_civ].overlord == civ_id) return (SDL_Color){176, 112, 218, 96};
    return (SDL_Color){255, 245, 166, 70};
}

static void draw_country_overlay_one(SDL_Renderer *renderer, const RenderSnapshot *snapshot,
                                     const MapLayout *layout, RECT client, int civ_id, int strong) {
    int min_x;
    int max_x;
    int min_y;
    int max_y;
    int x;
    int y;
    SDL_Color fill_color = relation_highlight_color(snapshot, civ_id);
    SDL_Color edge_color = fill_color;
    if (!valid_alive_civ_snapshot(snapshot, civ_id)) return;
    if (!visible_tile_bounds(snapshot, layout, client, &min_x, &max_x, &min_y, &max_y)) return;
    fill_color.a = strong ? 80 : 44;
    edge_color.a = strong ? 220 : 150;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, fill_color.r, fill_color.g, fill_color.b, fill_color.a);
    for (y = min_y; y <= max_y; y++) {
        for (x = min_x; x <= max_x; x++) {
            SDL_FRect rect;
            if (tile_owner_snapshot(snapshot, x, y) != civ_id) continue;
            rect.x = (float)screen_x_for_tile(layout, snapshot, x);
            rect.y = (float)screen_y_for_tile(layout, snapshot, y);
            rect.w = (float)max(1, screen_x_for_tile(layout, snapshot, x + 1) - (int)rect.x);
            rect.h = (float)max(1, screen_y_for_tile(layout, snapshot, y + 1) - (int)rect.y);
            SDL_RenderFillRect(renderer, &rect);
        }
    }
    SDL_SetRenderDrawColor(renderer, edge_color.r, edge_color.g, edge_color.b, edge_color.a);
    for (y = min_y; y <= max_y; y++) {
        for (x = min_x; x <= max_x; x++) {
            int l;
            int r;
            int t;
            int b;
            if (tile_owner_snapshot(snapshot, x, y) != civ_id) continue;
            l = screen_x_for_tile(layout, snapshot, x);
            r = screen_x_for_tile(layout, snapshot, x + 1);
            t = screen_y_for_tile(layout, snapshot, y);
            b = screen_y_for_tile(layout, snapshot, y + 1);
            if (tile_owner_snapshot(snapshot, x, y - 1) != civ_id) SDL_RenderLine(renderer, (float)l, (float)t, (float)r, (float)t);
            if (tile_owner_snapshot(snapshot, x, y + 1) != civ_id) SDL_RenderLine(renderer, (float)l, (float)b, (float)r, (float)b);
            if (tile_owner_snapshot(snapshot, x - 1, y) != civ_id) SDL_RenderLine(renderer, (float)l, (float)t, (float)l, (float)b);
            if (tile_owner_snapshot(snapshot, x + 1, y) != civ_id) SDL_RenderLine(renderer, (float)r, (float)t, (float)r, (float)b);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

static void draw_selected_country_overlay(SDL_Renderer *renderer, const RenderSnapshot *snapshot,
                                          const MapLayout *layout, RECT client) {
    int i;
    int overlord;
    if (!valid_alive_civ_snapshot(snapshot, selected_civ)) return;
    overlord = snapshot->civs[selected_civ].overlord;
    if (valid_alive_civ_snapshot(snapshot, overlord)) draw_country_overlay_one(renderer, snapshot, layout, client, overlord, 0);
    for (i = 0; i < snapshot->civ_count; i++) {
        if (i == selected_civ || !snapshot->civs[i].alive) continue;
        if (snapshot->civs[i].overlord == selected_civ ||
            snapshot->relations[selected_civ][i].state == DIPLOMACY_WAR ||
            snapshot->wars[selected_civ][i].active) {
            draw_country_overlay_one(renderer, snapshot, layout, client, i, 0);
        }
    }
    draw_country_overlay_one(renderer, snapshot, layout, client, selected_civ, 1);
}

static int civ_screen_focus(const RenderSnapshot *snapshot, const MapLayout *layout,
                            int civ_id, float *out_x, float *out_y) {
    int city_id;
    const SnapshotCity *city;
    if (!valid_alive_civ_snapshot(snapshot, civ_id)) return 0;
    city_id = snapshot->civs[civ_id].capital_city;
    if (city_id < 0 || city_id >= snapshot->city_count) return 0;
    city = &snapshot->cities[city_id];
    if (!city->alive) return 0;
    *out_x = (float)layout->map_x + (float)city->x * (float)layout->draw_w / (float)max(1, snapshot->map_w);
    *out_y = (float)layout->map_y + (float)city->y * (float)layout->draw_h / (float)max(1, snapshot->map_h);
    return 1;
}

static void draw_wide_line(SDL_Renderer *renderer, float x1, float y1, float x2, float y2, int width) {
    int offset;
    for (offset = -width / 2; offset <= width / 2; offset++) {
        SDL_RenderLine(renderer, x1 + (float)offset, y1, x2 + (float)offset, y2);
        SDL_RenderLine(renderer, x1, y1 + (float)offset, x2, y2 + (float)offset);
    }
}

static void draw_relation_lines(SDL_Renderer *renderer, const RenderSnapshot *snapshot,
                                const MapLayout *layout) {
    int i;
    int j;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (i = 0; i < snapshot->civ_count; i++) {
        for (j = i + 1; j < snapshot->civ_count; j++) {
            int war;
            int vassal;
            int strong;
            float x1;
            float y1;
            float x2;
            float y2;
            if (!snapshot->civs[i].alive || !snapshot->civs[j].alive) continue;
            war = snapshot->relations[i][j].state == DIPLOMACY_WAR || snapshot->wars[i][j].active;
            vassal = snapshot->civs[i].overlord == j || snapshot->civs[j].overlord == i;
            if (!war && !vassal) continue;
            if (!civ_screen_focus(snapshot, layout, i, &x1, &y1) ||
                !civ_screen_focus(snapshot, layout, j, &x2, &y2)) continue;
            strong = (i == selected_civ || j == selected_civ);
            if (war) SDL_SetRenderDrawColor(renderer, 224, 58, 48, strong ? 220 : 120);
            else SDL_SetRenderDrawColor(renderer, 232, 200, 86, strong ? 210 : 110);
            draw_wide_line(renderer, x1, y1, x2, y2, strong ? 3 : 2);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

static SdlRenderDrawResult sdl_render_draw_internal(
    SdlMapRenderer *map, SDL_Renderer *renderer, SdlText *text,
    int window_w, int window_h, int mode, int running,
    int months_per_tick, int present) {
    const RenderSnapshot *snapshot;
    RECT client = {0, 0, window_w, window_h};
    MapLayout layout;
    SDL_FRect dst;

    if (!map || !renderer || !text || window_w <= 0 || window_h <= 0)
        return SDL_RENDER_DRAW_FATAL;
    snapshot = render_snapshot_acquire();
    if (!snapshot) return SDL_RENDER_DRAW_FATAL;
    (void)running;
    (void)months_per_tick;
    if (!sdl_render_map_texture_ensure(map, renderer, snapshot, mode)) {
        render_snapshot_release(snapshot);
        return SDL_RENDER_DRAW_RETRYABLE_MAP;
    }
    layout = get_map_layout(client);
    dst.x = (float)layout.map_x;
    dst.y = (float)layout.map_y;
    dst.w = (float)layout.draw_w;
    dst.h = (float)layout.draw_h;

    if (!SDL_SetRenderDrawColor(renderer, 15, 20, 25, 255) ||
        !SDL_RenderClear(renderer) ||
        !SDL_RenderTexture(renderer, map->map_texture, NULL, &dst)) {
        render_snapshot_release(snapshot);
        return SDL_RENDER_DRAW_FATAL;
    }
    draw_routes(renderer, &layout, snapshot);
    draw_selected_country_overlay(renderer, snapshot, &layout, client);
    draw_relation_lines(renderer, snapshot, &layout);
    draw_plague_overlay(renderer, &layout, snapshot);
    draw_cities(renderer, text, &layout, snapshot);
    if (selected_x >= 0 && selected_y >= 0) {
        SDL_FRect sel = {
            (float)layout.map_x + (float)selected_x * (float)layout.draw_w / (float)max(1, snapshot->map_w),
            (float)layout.map_y + (float)selected_y * (float)layout.draw_h / (float)max(1, snapshot->map_h),
            max(3.0f, (float)layout.draw_w / (float)max(1, snapshot->map_w)),
            max(3.0f, (float)layout.draw_h / (float)max(1, snapshot->map_h))
        };
        SDL_SetRenderDrawColor(renderer, 255, 245, 166, 255);
        SDL_RenderRect(renderer, &sel);
    }
    render_context_begin(snapshot);
    sdl_render_draw_ui(renderer, text, snapshot, client);
    render_context_end();
    if (present) SDL_RenderPresent(renderer);
    render_snapshot_release(snapshot);
    return SDL_RENDER_DRAW_PRESENTED;
}

SdlRenderDrawResult sdl_render_draw(
    SdlMapRenderer *map, SDL_Renderer *renderer, SdlText *text,
    int window_w, int window_h, int mode, int running,
    int months_per_tick) {
    return sdl_render_draw_internal(map, renderer, text, window_w, window_h, mode,
                                    running, months_per_tick, 1);
}

SdlRenderDrawResult sdl_render_draw_backbuffer(
    SdlMapRenderer *map, SDL_Renderer *renderer, SdlText *text,
    int window_w, int window_h, int mode, int running,
    int months_per_tick) {
    return sdl_render_draw_internal(map, renderer, text, window_w, window_h, mode,
                                    running, months_per_tick, 0);
}
