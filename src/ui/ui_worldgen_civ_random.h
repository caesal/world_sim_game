#ifndef WORLD_SIM_UI_WORLDGEN_CIV_RANDOM_H
#define WORLD_SIM_UI_WORLDGEN_CIV_RANDOM_H

#include "core/constants.h"
#include "core/value_types.h"
#include "ui/ui_worldgen_layout.h"

typedef struct {
    int heritage;
    int name_id;
    char name[NAME_LEN];
    char symbol;
    int metrics[WORLDGEN_CORE_METRIC_COUNT];
    Color32 color;
    int selected_color_index;
} UiWorldgenCivRandomizedForm;

int ui_worldgen_civ_randomize_form(
    int language, Color32 previous_color,
    UiWorldgenCivRandomizedForm *out);

#endif
