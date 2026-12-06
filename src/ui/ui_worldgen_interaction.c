#include "ui/ui_worldgen_interaction.h"

#include "ui/ui_types.h"

UiWorldgenControlTarget ui_worldgen_interaction_target(
    UiWorldgenControlKind kind, int index) {
    UiWorldgenControlTarget value = {kind, index};
    return value;
}

UiWorldgenControlTarget ui_worldgen_interaction_no_target(void) {
    return ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_NONE, -1);
}

int ui_worldgen_interaction_target_equal(UiWorldgenControlTarget left,
                                         UiWorldgenControlTarget right) {
    return left.kind == right.kind && left.index == right.index;
}

static int hit(RECT viewport, RECT rect, int x, int y) {
    return ui_worldgen_panel_hit_test(viewport, rect, x, y);
}

static UiWorldgenControlTarget hit_common(
    const UiWorldgenPanelLayout *layout, int x, int y) {
    int i;
    if (x < layout->panel.left || x >= layout->panel.right ||
        y < layout->panel.top || y >= layout->panel.bottom) {
        return ui_worldgen_interaction_no_target();
    }
    if (hit(layout->panel, layout->preset_selector, x, y))
        return ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_PRESET, 0);
    if (hit(layout->panel, layout->dice_button, x, y))
        return ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_DICE, 0);
    if (hit(layout->panel, layout->reset_button, x, y))
        return ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_RESET, 0);
    for (i = 0; i < UI_WORLDGEN_TAB_COUNT; i++) {
        if (hit(layout->panel, layout->tab_button[i], x, y))
            return ui_worldgen_interaction_target(UI_WORLDGEN_CONTROL_TAB, i);
    }
    if (hit(layout->panel, layout->generate_button, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_FOOTER_GENERATE, 0);
    }
    return ui_worldgen_interaction_no_target();
}

static UiWorldgenControlTarget hit_physical(
    const UiWorldgenPanelLayout *layout, int x, int y) {
    int i;
    for (i = 0; i < UI_WORLDGEN_PANEL_MAP_SIZE_COUNT; i++) {
        if (hit(layout->content_viewport,
                layout->physical.map_size_button[i], x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_MAP_SIZE, i);
        }
    }
    for (i = 0; i < UI_WORLDGEN_PANEL_RELIEF_HANDLE_COUNT; i++) {
        if (hit(layout->content_viewport,
                layout->physical.relief_handle_hit[i], x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_RELIEF_HANDLE, i);
        }
    }
    if (hit(layout->content_viewport, layout->physical.xy_handle_hit, x, y) ||
        hit(layout->content_viewport, layout->physical.xy_plot, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_PHYSICAL_XY, 0);
    }
    return ui_worldgen_interaction_no_target();
}

static UiWorldgenControlTarget hit_climate(
    const UiWorldgenPanelLayout *layout, int x, int y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    int matches[UI_WORLDGEN_CLIMATE_CORNER_COUNT] = {0};
    int first = -1;
    int count = 0;
    int i;
    for (i = 0; i < UI_WORLDGEN_CLIMATE_CORNER_COUNT; i++) {
        if (hit(layout->content_viewport,
                layout->climate.corner_handle_hit[i], x, y)) {
            matches[i] = 1;
            if (first < 0) first = i;
            count++;
        }
    }
    if (count > 1 && state->interaction.focused.kind ==
                         UI_WORLDGEN_CONTROL_CLIMATE_CORNER) {
        for (i = 1; i <= UI_WORLDGEN_CLIMATE_CORNER_COUNT; i++) {
            int candidate = (state->interaction.focused.index + i) %
                            UI_WORLDGEN_CLIMATE_CORNER_COUNT;
            if (matches[candidate]) {
                return ui_worldgen_interaction_target(
                    UI_WORLDGEN_CONTROL_CLIMATE_CORNER, candidate);
            }
        }
    }
    if (first >= 0) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_CLIMATE_CORNER, first);
    }
    if (hit(layout->content_viewport,
            layout->climate.vegetation_handle_hit, x, y) ||
        hit(layout->content_viewport,
            layout->climate.vegetation_track, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_VEGETATION, 0);
    }
    return ui_worldgen_interaction_no_target();
}

static UiWorldgenControlTarget hit_hydrology(
    const UiWorldgenPanelLayout *layout, int x, int y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    int i;
    if (hit(layout->content_viewport,
            layout->hydrology.river_handle_hit, x, y) ||
        hit(layout->content_viewport,
            layout->hydrology.river_track, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_RIVER_DENSITY,
            UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT);
    }
    for (i = 0; i < UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT; i++) {
        if (hit(layout->content_viewport,
                layout->hydrology.river_slot[i], x, y) ||
            hit(layout->content_viewport,
                layout->hydrology.river_slot_label[i], x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_RIVER_DENSITY, i);
        }
    }
    for (i = 0; i < UI_WORLDGEN_REGION_PRESET_COUNT; i++) {
        if (hit(layout->content_viewport,
                layout->hydrology.region_slot[i], x, y) ||
            hit(layout->content_viewport,
                layout->hydrology.region_slot_label[i], x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_REGION_CATEGORY, i);
        }
    }
    if (state->region_category == UI_WORLDGEN_REGION_CUSTOM &&
        hit(layout->content_viewport,
            layout->hydrology.region_custom_input, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0);
    }
    if (hit(layout->content_viewport,
            layout->hydrology.region_custom_label, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CATEGORY, UI_WORLDGEN_REGION_CUSTOM);
    }
    return ui_worldgen_interaction_no_target();
}

UiWorldgenControlTarget ui_worldgen_interaction_hit_test(
    const UiWorldgenPanelLayout *layout, int x, int y) {
    UiWorldgenControlTarget value;
    if (!layout) return ui_worldgen_interaction_no_target();
    value = hit_common(layout, x, y);
    if (value.kind != UI_WORLDGEN_CONTROL_NONE) return value;
    if (!ui_worldgen_panel_point_in_viewport(
            layout->content_viewport, x, y)) {
        return ui_worldgen_interaction_no_target();
    }
    if (layout->tab == UI_WORLDGEN_TAB_PHYSICAL)
        return hit_physical(layout, x, y);
    if (layout->tab == UI_WORLDGEN_TAB_CLIMATE)
        return hit_climate(layout, x, y);
    if (layout->tab == UI_WORLDGEN_TAB_HYDROLOGY_REGIONS)
        return hit_hydrology(layout, x, y);
    return ui_worldgen_interaction_no_target();
}

int ui_worldgen_interaction_is_draggable(UiWorldgenControlTarget value) {
    return value.kind == UI_WORLDGEN_CONTROL_PHYSICAL_XY ||
           value.kind == UI_WORLDGEN_CONTROL_RELIEF_HANDLE ||
           value.kind == UI_WORLDGEN_CONTROL_CLIMATE_CORNER ||
           value.kind == UI_WORLDGEN_CONTROL_VEGETATION ||
           value.kind == UI_WORLDGEN_CONTROL_LEGACY_SLIDER ||
           (value.kind == UI_WORLDGEN_CONTROL_RIVER_DENSITY &&
            value.index == UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT);
}

int ui_worldgen_interaction_update_drag(
    UiWorldgenControlTarget value, const UiWorldgenPanelLayout *layout,
    int x, int y) {
    int first;
    int second;
    int changed = 0;
    if (!layout) return 0;
    if (value.kind == UI_WORLDGEN_CONTROL_PHYSICAL_XY) {
        ui_worldgen_panel_point_to_values(
            layout->physical.xy_plot, (POINT){x, y},
            0, 100, 0, 100, &first, &second);
        changed |= ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_CONTINENT, first);
        changed |= ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_OCEAN, second);
    } else if (value.kind == UI_WORLDGEN_CONTROL_RELIEF_HANDLE) {
        first = ui_worldgen_panel_axis_to_value(
            x, layout->physical.relief_baseline.left,
            layout->physical.relief_baseline.right - 1, 0, 100);
        changed = ui_worldgen_control_state_set_field(
            value.index == 0 ? UI_WORLDGEN_FIELD_RELIEF :
                               UI_WORLDGEN_FIELD_BIAS_MOUNTAIN,
            first);
    } else if (value.kind == UI_WORLDGEN_CONTROL_CLIMATE_CORNER) {
        ui_worldgen_panel_point_to_values(
            layout->climate.plot, (POINT){x, y},
            -50, 50, -50, 50, &first, &second);
        changed = ui_worldgen_control_state_set_climate_corner(
            (UiWorldgenClimateCornerId)value.index, first, second);
    } else if (value.kind == UI_WORLDGEN_CONTROL_VEGETATION) {
        first = ui_worldgen_panel_axis_to_value(
            x, layout->climate.vegetation_track.left,
            layout->climate.vegetation_track.right - 1, 0, 100);
        changed = ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_VEGETATION, first);
    } else if (value.kind == UI_WORLDGEN_CONTROL_RIVER_DENSITY) {
        first = ui_worldgen_panel_axis_to_value(
            x, layout->hydrology.river_track.left,
            layout->hydrology.river_track.right - 1, 0, 100);
        changed = ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_BIAS_WETLAND, first);
    }
    return changed;
}

UiWorldgenInteractionResult ui_worldgen_interaction_activate(
    UiWorldgenControlTarget value) {
    UiWorldgenInteractionResult result = {1, 0,
                                          UI_WORLDGEN_INTERACTION_CONFIG};
    if (value.kind == UI_WORLDGEN_CONTROL_PRESET) {
        result.changed = ui_worldgen_control_state_apply_balanced();
    } else if (value.kind == UI_WORLDGEN_CONTROL_DICE) {
        result.action = UI_WORLDGEN_INTERACTION_DICE;
    } else if (value.kind == UI_WORLDGEN_CONTROL_RESET) {
        result.action = UI_WORLDGEN_INTERACTION_RESET;
    } else if (value.kind == UI_WORLDGEN_CONTROL_TAB) {
        result.changed = ui_worldgen_control_state_set_tab(
            (UiWorldgenControlTab)value.index);
    } else if (value.kind == UI_WORLDGEN_CONTROL_MAP_SIZE) {
        result.changed = ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_PENDING_MAP_SIZE, value.index);
    } else if (value.kind == UI_WORLDGEN_CONTROL_RIVER_DENSITY &&
               value.index >= 0 &&
               value.index < UI_WORLDGEN_PANEL_RIVER_SLOT_COUNT) {
        result.changed = ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_BIAS_WETLAND, value.index * 25);
    } else if (value.kind == UI_WORLDGEN_CONTROL_REGION_CATEGORY) {
        result.changed = ui_worldgen_control_state_set_region_category(
            (UiWorldgenRegionCategory)value.index);
    } else if (value.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT) {
        result.action = UI_WORLDGEN_INTERACTION_FOCUS_TEXT;
    } else if (value.kind == UI_WORLDGEN_CONTROL_FOOTER_GENERATE) {
        result.action = UI_WORLDGEN_INTERACTION_GENERATE;
    } else {
        result.handled = 0;
        result.action = UI_WORLDGEN_INTERACTION_NONE;
    }
    return result;
}

UiWorldgenConfigField ui_worldgen_interaction_legacy_slider_field(
    int slider_index) {
    switch (slider_index) {
        case WORLD_SLIDER_OCEAN: return UI_WORLDGEN_FIELD_OCEAN;
        case WORLD_SLIDER_CONTINENT: return UI_WORLDGEN_FIELD_CONTINENT;
        case WORLD_SLIDER_RELIEF: return UI_WORLDGEN_FIELD_RELIEF;
        case WORLD_SLIDER_MOISTURE: return UI_WORLDGEN_FIELD_MOISTURE;
        case WORLD_SLIDER_DROUGHT: return UI_WORLDGEN_FIELD_DROUGHT;
        case WORLD_SLIDER_VEGETATION: return UI_WORLDGEN_FIELD_VEGETATION;
        case WORLD_SLIDER_BIAS_FOREST: return UI_WORLDGEN_FIELD_BIAS_FOREST;
        case WORLD_SLIDER_BIAS_DESERT: return UI_WORLDGEN_FIELD_BIAS_DESERT;
        case WORLD_SLIDER_BIAS_MOUNTAIN:
            return UI_WORLDGEN_FIELD_BIAS_MOUNTAIN;
        case WORLD_SLIDER_BIAS_WETLAND: return UI_WORLDGEN_FIELD_BIAS_WETLAND;
        case UI_SLIDER_REGION_SIZE: return UI_WORLDGEN_FIELD_REGION_SIZE;
        default: return UI_WORLDGEN_FIELD_COUNT;
    }
}

int ui_worldgen_interaction_update_legacy_slider(
    int slider_index, RECT track, int x) {
    UiWorldgenConfigField field =
        ui_worldgen_interaction_legacy_slider_field(slider_index);
    int value;
    if (field == UI_WORLDGEN_FIELD_COUNT) return 0;
    value = ui_worldgen_panel_axis_to_value(
        x, track.left, track.right - 1, 0, 100);
    return ui_worldgen_control_state_set_field(field, value);
}
