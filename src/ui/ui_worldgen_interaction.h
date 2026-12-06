#ifndef WORLD_SIM_UI_WORLDGEN_INTERACTION_H
#define WORLD_SIM_UI_WORLDGEN_INTERACTION_H

#include "ui/ui_worldgen_control_state.h"
#include "ui/ui_worldgen_panel_layout.h"

typedef enum {
    UI_WORLDGEN_INTERACTION_NONE = 0,
    UI_WORLDGEN_INTERACTION_CONFIG,
    UI_WORLDGEN_INTERACTION_DICE,
    UI_WORLDGEN_INTERACTION_RESET,
    UI_WORLDGEN_INTERACTION_GENERATE,
    UI_WORLDGEN_INTERACTION_FOCUS_TEXT
} UiWorldgenInteractionAction;

typedef struct {
    int handled;
    int changed;
    UiWorldgenInteractionAction action;
} UiWorldgenInteractionResult;

UiWorldgenControlTarget ui_worldgen_interaction_target(
    UiWorldgenControlKind kind, int index);
UiWorldgenControlTarget ui_worldgen_interaction_no_target(void);
int ui_worldgen_interaction_target_equal(UiWorldgenControlTarget left,
                                         UiWorldgenControlTarget right);
UiWorldgenControlTarget ui_worldgen_interaction_hit_test(
    const UiWorldgenPanelLayout *layout, int x, int y);
int ui_worldgen_interaction_is_draggable(UiWorldgenControlTarget target);
int ui_worldgen_interaction_update_drag(
    UiWorldgenControlTarget target, const UiWorldgenPanelLayout *layout,
    int x, int y);
UiWorldgenInteractionResult ui_worldgen_interaction_activate(
    UiWorldgenControlTarget target);

UiWorldgenConfigField ui_worldgen_interaction_legacy_slider_field(
    int slider_index);
int ui_worldgen_interaction_update_legacy_slider(
    int slider_index, RECT track, int x);

#endif
