#include "platform/sdl_worldgen_civ_form.h"

#include "core/game_state.h"
#include "game/game.h"
#include "ui/ui_worldgen_civ_random.h"

#include <stdio.h>
#include <string.h>

static int selected_edit_civ_id(void) {
    if (selected_civ >= 0 && selected_civ < civ_count) return selected_civ;
    return -1;
}

int sdl_worldgen_civ_form_action(
    int apply, const char *name, char symbol,
    const int metrics[WORLDGEN_CORE_METRIC_COUNT]) {
    int civ_id;
    if (!name || !metrics) return 0;
    if (apply) {
        civ_id = selected_edit_civ_id();
        if (civ_id < 0 || !game_request_edit_selected_civilization(
                name, symbol, metrics[WORLDGEN_METRIC_MILITARY],
                metrics[WORLDGEN_METRIC_LOGISTICS],
                metrics[WORLDGEN_METRIC_GOVERNANCE],
                metrics[WORLDGEN_METRIC_COHESION],
                metrics[WORLDGEN_METRIC_PRODUCTION],
                metrics[WORLDGEN_METRIC_COMMERCE],
                metrics[WORLDGEN_METRIC_INNOVATION])) return 0;
        game_request_set_civilization_color_exact(
            selected_civ, selected_civ_color);
        return 1;
    }
    civ_id = game_request_add_civilization_from_selection_with_color(
        name, symbol, metrics[WORLDGEN_METRIC_MILITARY],
        metrics[WORLDGEN_METRIC_LOGISTICS],
        metrics[WORLDGEN_METRIC_GOVERNANCE],
        metrics[WORLDGEN_METRIC_COHESION],
        metrics[WORLDGEN_METRIC_PRODUCTION],
        metrics[WORLDGEN_METRIC_COMMERCE],
        metrics[WORLDGEN_METRIC_INNOVATION], selected_civ_color);
    return civ_id >= 0;
}

void sdl_worldgen_civ_form_randomize(
    char *name, size_t name_size, char *symbol, size_t symbol_size,
    int metrics[WORLDGEN_CORE_METRIC_COUNT]) {
    UiWorldgenCivRandomizedForm randomized;
    int i;
    if (!name || name_size == 0 || !symbol || symbol_size < 2 || !metrics)
        return;
    if (!ui_worldgen_civ_randomize_form(
            ui_language, selected_civ_color, &randomized)) return;
    snprintf(name, name_size, "%s", randomized.name);
    snprintf(symbol, symbol_size, "%c", randomized.symbol);
    for (i = 0; i < WORLDGEN_CORE_METRIC_COUNT; i++)
        metrics[i] = randomized.metrics[i];
    selected_civ_color = randomized.color;
    selected_civ_color_index = randomized.selected_color_index;
}
