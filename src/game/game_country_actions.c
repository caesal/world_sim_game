#include "game/game.h"

#include "core/dirty_flags.h"
#include "core/game_types.h"
#include "core/render_snapshot.h"
#include "core/render_snapshot_cache.h"
#include "core/state_lock.h"
#include "sim/decision_snapshot_cache.h"
#include "sim/collapse.h"
#include "sim/diplomacy.h"
#include "sim/disorder.h"
#include "sim/maritime.h"
#include "sim/ports.h"
#include "sim/regions.h"
#include "sim/simulation.h"

int game_request_trigger_civil_unrest(int civ_id) {
    int collapsed;
    game_pause_for_modal_or_action();
    if (!world_generated || civ_id < 0 || civ_id >= civ_count || !civs[civ_id].alive) {
        event_log_push_structured(EVENT_TYPE_DEBUG_NOTICE, EVENT_SEVERITY_WARNING,
                                  -1, -1, -1, -1, 0, 0, "Civil unrest failed: invalid country.");
        return 0;
    }
    state_write_lock();
    disorder_set_civil_unrest(civ_id);
    event_log_push_structured(EVENT_TYPE_CIVIL_UNREST_TRIGGERED, EVENT_SEVERITY_DANGER,
                              civ_id, -1, -1, -1, 100, 0, "");
    collapsed = collapse_check_immediate(civ_id, COLLAPSE_CAUSE_CIVIL_UNREST);
    (void)collapsed;
    world_invalidate_region_cache();
    ports_refresh_city_regions();
    maritime_mark_routes_dirty();
    diplomacy_mark_contacts_dirty();
    diplomacy_update_contacts();
    dirty_mark_territory();
    decision_snapshot_cache_mark_all_dirty();
    world_visual_revision++;
    render_snapshot_cache_update_all();
    state_write_unlock();
    render_snapshot_publish_from_live_state();
    return 1;
}
