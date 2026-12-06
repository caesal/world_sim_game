#include "ui/ui_worldgen_input.h"

#include <string.h>

#include "ui/ui_forms.h"
#include "ui/ui_invalidation.h"
#include "ui/ui_worldgen_command.h"
#include "ui/ui_worldgen_control_state.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_view.h"

static UiWorldgenInputDiagnostics diagnostics;

int ui_worldgen_input_owns_panel_point(RECT client, int panel_width,
                                       int mouse_x, int mouse_y) {
    UiWorldgenPanelLayout layout;
    ui_worldgen_view_build(client, panel_width, &layout);
    return mouse_x > layout.panel.left && mouse_x < layout.panel.right &&
           mouse_y >= layout.panel.top && mouse_y < layout.panel.bottom;
}

static int update_drag(UiWorldgenControlTarget value,
                       const UiWorldgenPanelLayout *layout, int x, int y) {
    int changed = ui_worldgen_interaction_update_drag(
        value, layout, x, y);
    if (changed) {
        diagnostics.value_writes++;
        diagnostics.drag_updates++;
    }
    return changed;
}

static int activate(HWND hwnd, UiWorldgenControlTarget value) {
    UiWorldgenInteractionResult result =
        ui_worldgen_interaction_activate(value);
    if (!result.handled) return 0;
    if (result.action == UI_WORLDGEN_INTERACTION_DICE)
        return ui_worldgen_command_dice(hwnd);
    if (result.action == UI_WORLDGEN_INTERACTION_RESET)
        return ui_worldgen_command_reset(hwnd);
    if (result.action == UI_WORLDGEN_INTERACTION_GENERATE)
        return ui_worldgen_command_generate(hwnd) || 1;
    if (result.changed) diagnostics.value_writes++;
    ui_forms_write_world_setup_controls();
    ui_forms_layout(hwnd);
    ui_invalidate_side_panel(hwnd);
    return 1;
}

int ui_worldgen_input_mouse_down(HWND hwnd, RECT client, int panel_width,
                                 int mouse_x, int mouse_y) {
    UiWorldgenPanelLayout layout;
    UiWorldgenControlTarget value;
    diagnostics.mouse_downs++;
    ui_worldgen_view_build(client, panel_width, &layout);
    value = ui_worldgen_interaction_hit_test(&layout, mouse_x, mouse_y);
    if (value.kind == UI_WORLDGEN_CONTROL_NONE) return 0;
    if (ui_forms_commit_focused_worldgen_numeric()) SetFocus(hwnd);
    ui_worldgen_control_state_set_focused(value);
    if (ui_worldgen_interaction_is_draggable(value)) {
        ui_worldgen_control_state_begin_drag(value);
        update_drag(value, &layout, mouse_x, mouse_y);
    } else {
        ui_worldgen_control_state_set_pressed(value);
    }
    SetCapture(hwnd);
    ui_invalidate_side_panel(hwnd);
    return 1;
}

int ui_worldgen_input_mouse_move(HWND hwnd, RECT client, int panel_width,
                                 int mouse_x, int mouse_y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget dragging = state->interaction.dragging;
    UiWorldgenPanelLayout layout;
    diagnostics.mouse_moves++;
    ui_worldgen_view_build(client, panel_width, &layout);
    if (dragging.kind != UI_WORLDGEN_CONTROL_NONE) {
        if (update_drag(dragging, &layout, mouse_x, mouse_y))
            ui_invalidate_side_panel(hwnd);
        return 1;
    }
    if (ui_worldgen_control_state_set_hovered(
            ui_worldgen_interaction_hit_test(&layout, mouse_x, mouse_y))) {
        ui_invalidate_side_panel_hover(hwnd);
    }
    return 0;
}

int ui_worldgen_input_mouse_up(HWND hwnd, RECT client, int panel_width,
                               int mouse_x, int mouse_y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget pressed = state->interaction.pressed;
    UiWorldgenControlTarget dragging = state->interaction.dragging;
    UiWorldgenPanelLayout layout;
    UiWorldgenControlTarget released;
    diagnostics.mouse_ups++;
    if (pressed.kind == UI_WORLDGEN_CONTROL_NONE &&
        dragging.kind == UI_WORLDGEN_CONTROL_NONE) return 0;
    ui_worldgen_view_build(client, panel_width, &layout);
    released = ui_worldgen_interaction_hit_test(&layout, mouse_x, mouse_y);
    if (dragging.kind != UI_WORLDGEN_CONTROL_NONE) {
        update_drag(dragging, &layout, mouse_x, mouse_y);
        ui_worldgen_control_state_end_drag();
        ui_forms_write_world_setup_controls();
        ui_forms_layout(hwnd);
        ReleaseCapture();
        ui_invalidate_side_panel(hwnd);
        return 1;
    }
    ui_worldgen_control_state_end_drag();
    ReleaseCapture();
    if (ui_worldgen_interaction_target_equal(pressed, released))
        return activate(hwnd, pressed);
    diagnostics.release_outside_cancels++;
    ui_invalidate_side_panel(hwnd);
    return 1;
}

int ui_worldgen_input_mouse_leave(HWND hwnd) {
    UiWorldgenControlTarget none = ui_worldgen_interaction_no_target();
    if (ui_worldgen_control_state_set_hovered(none)) {
        ui_invalidate_side_panel_hover(hwnd);
        return 1;
    }
    return 0;
}

int ui_worldgen_input_wheel(HWND hwnd, RECT client, int panel_width,
                            int mouse_x, int mouse_y, int steps) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenPanelLayout layout;
    int next;
    if (steps == 0) return 0;
    if (ui_forms_commit_focused_worldgen_numeric()) SetFocus(hwnd);
    ui_worldgen_view_build(client, panel_width, &layout);
    if (!ui_worldgen_panel_point_in_viewport(layout.content_viewport,
                                             mouse_x, mouse_y)) return 0;
    next = layout.scroll_offset - steps * 72;
    if (next < 0) next = 0;
    if (next > layout.max_scroll) next = layout.max_scroll;
    if (!ui_worldgen_control_state_set_scroll(state->tab, next)) return 1;
    diagnostics.wheel_changes++;
    ui_forms_layout(hwnd);
    ui_invalidate_side_panel(hwnd);
    return 1;
}

int ui_worldgen_input_key_down(HWND hwnd, WPARAM key) {
    if (key != VK_RETURN ||
        !ui_forms_commit_focused_worldgen_numeric()) return 0;
    ui_forms_write_world_setup_controls();
    ui_forms_layout(hwnd);
    ui_invalidate_side_panel(hwnd);
    return 1;
}

void ui_worldgen_input_get_diagnostics(UiWorldgenInputDiagnostics *out) {
    if (out) *out = diagnostics;
}

void ui_worldgen_input_reset_diagnostics(void) {
    memset(&diagnostics, 0, sizeof(diagnostics));
}
