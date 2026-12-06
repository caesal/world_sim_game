#include "ui/ui_worldgen_civ_random.h"

#include "core/game_state.h"
#include "data/country_names.h"
#include "game/game.h"
#include "sim/simulation.h"
#include "ui/ui_worldgen_random.h"

#include <stdio.h>
#include <string.h>

static int alive_symbol_used(char symbol) {
    int civ_id;
    for (civ_id = 0; civ_id < civ_count; civ_id++) {
        if (civs[civ_id].alive && civs[civ_id].symbol == symbol) return 1;
    }
    return 0;
}

static char random_unused_symbol(void) {
    int start = rnd(26);
    int offset;
    for (offset = 0; offset < 26; offset++) {
        char symbol = (char)('A' + (start + offset) % 26);
        if (!alive_symbol_used(symbol)) return symbol;
    }
    return (char)('A' + rnd(26));
}

static int random_metric_value(void) {
    int roll = rnd(100);
    if (roll < 75) return 3 + rnd(6);
    if (roll < 88) return rnd(3);
    return 9 + rnd(2);
}

static Color32 random_preview_color(Color32 previous_color) {
    Color32 color = previous_color;
    int attempt;
    for (attempt = 0; attempt < 8; attempt++) {
        Color32 preferred = COLOR32_RGB(
            ui_worldgen_random_range(42, 238),
            ui_worldgen_random_range(42, 238),
            ui_worldgen_random_range(42, 238));
        color = game_preview_civilization_color_auto_avoid(-1, preferred);
        if (color != previous_color) return color;
    }
    color = game_preview_civilization_color_auto_avoid(-1, 0);
    if (color != previous_color) return color;
    return COLOR32_RGB(
        (int)((previous_color & 0xff) + 73) & 0xff,
        (int)(((previous_color >> 8) & 0xff) + 127) & 0xff,
        (int)(((previous_color >> 16) & 0xff) + 191) & 0xff);
}

int ui_worldgen_civ_randomize_form(
    int language, Color32 previous_color,
    UiWorldgenCivRandomizedForm *out) {
    int metric;
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    out->heritage = civilization_heritage_or_default(
        rnd(CIV_HERITAGE_COUNT));
    out->name_id = civilization_pick_unused_name_id_for_heritage(
        out->heritage);
    snprintf(out->name, sizeof(out->name), "%s",
        country_name_localized_for_heritage(
            out->heritage, out->name_id, language));
    out->symbol = random_unused_symbol();
    for (metric = 0; metric < WORLDGEN_CORE_METRIC_COUNT; metric++)
        out->metrics[metric] = random_metric_value();
    out->color = random_preview_color(previous_color);
    out->selected_color_index = -1;
    return 1;
}
