#include "game/game.h"

#include "core/country_focus.h"
#include "core/dirty_flags.h"
#include "core/game_types.h"
#include "core/render_snapshot.h"
#include "core/render_snapshot_cache.h"
#include "core/state_lock.h"
#include "sim/civ_colors.h"
#include "sim/decision_snapshot_cache.h"
#include "sim/regions.h"
#include "sim/regions_port_policy.h"
#include "sim/regions_settlement.h"
#include "sim/ports.h"
#include "sim/route_potential.h"
#include "sim/simulation.h"
#include "world/terrain_query.h"

void game_request_regenerate_regions(void) {
    if (!world_generated || civ_count > 0) return;
    regions_generate(region_size_slider);
    ports_ensure_island_ports();
    regions_repair_local_city_slots(1);
    regions_port_policy_apply_all();
    regions_refresh_province_ids_from_regions();
    route_potential_rebuild();
    selected_x = -1;
    selected_y = -1;
    selected_civ = -1;
    render_snapshot_cache_update_all();
    render_snapshot_publish_from_live_state();
}

static int game_request_add_civilization_from_selection_internal(const char *name, char symbol,
                                                                 int military, int logistics,
                                                                 int governance, int cohesion,
                                                                 int production, int commerce,
                                                                 int innovation,
                                                                 int use_color, Color32 color) {
    int x = -1;
    int y = -1;
    int before_count = civ_count;

    if (!world_generated) return -1;
    state_write_lock();
    if (selected_x >= 0 && selected_y >= 0 &&
        is_land(world[selected_y][selected_x].geography) &&
        world[selected_y][selected_x].owner == -1) {
        x = selected_x;
        y = selected_y;
    }
    if (!add_civilization_at(name, symbol, military, logistics, governance, cohesion,
                             production, commerce, innovation, x, y)) {
        state_write_unlock();
        return -1;
    }
    selected_civ = simulation_last_created_civ_id();
    if (selected_civ < 0) selected_civ = before_count;
    if (use_color && selected_civ >= 0 && selected_civ < civ_count) {
        civs[selected_civ].color = color;
        civilization_color_mark_manual(selected_civ);
    }
    event_log_push_structured(EVENT_TYPE_CIV_CREATED, EVENT_SEVERITY_INFO,
                              selected_civ, -1, -1, civs[selected_civ].capital_city, 0, 0, NULL);
    dirty_mark_territory();
    dirty_mark_civ();
    country_focus_invalidate();
    world_visual_revision++;
    decision_snapshot_cache_seed_complete();
    render_snapshot_cache_update_all();
    state_write_unlock();
    render_snapshot_publish_from_live_state();
    return selected_civ;
}

int game_request_add_civilization_from_selection(const char *name, char symbol,
                                                int military, int logistics,
                                                int governance, int cohesion,
                                                int production, int commerce,
                                                int innovation) {
    return game_request_add_civilization_from_selection_internal(
        name, symbol, military, logistics, governance, cohesion, production, commerce, innovation, 0, 0);
}

int game_request_add_civilization_from_selection_with_color(const char *name, char symbol,
                                                           int military, int logistics,
                                                           int governance, int cohesion,
                                                           int production, int commerce,
                                                           int innovation,
                                                           Color32 color) {
    return game_request_add_civilization_from_selection_internal(
        name, symbol, military, logistics, governance, cohesion, production, commerce, innovation, 1, color);
}

int game_request_edit_selected_civilization(const char *name, char symbol,
                                            int military, int logistics,
                                            int governance, int cohesion,
                                            int production, int commerce,
                                            int innovation) {
    int civ_id = selected_civ;

    if (civ_id < 0 || civ_id >= civ_count) {
        if (selected_x >= 0 && selected_y >= 0) civ_id = world[selected_y][selected_x].owner;
    }
    if (civ_id < 0 || civ_id >= civ_count) return 0;
    state_write_lock();
    simulation_apply_civilization_edit(civ_id, name, symbol, military, logistics, governance,
                                       cohesion, production, commerce, innovation);
    selected_civ = civ_id;
    dirty_mark_civ();
    render_snapshot_cache_update_all();
    state_write_unlock();
    render_snapshot_publish_from_live_state();
    return 1;
}
