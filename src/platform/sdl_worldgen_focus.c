#ifdef _WIN32

int world_sim_sdl_worldgen_focus_stub;

#else

#include "platform/sdl_worldgen_focus.h"

#include "core/game_state.h"
#include "platform/sdl_worldgen_form.h"
#include "ui/color_picker.h"
#include "ui/pause_menu.h"
#include "ui/ui_worldgen_control_state.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_view.h"

static SdlText *bound_text;
static int capture_owned;
static int validation_capture_result = -1;

static int text_target(UiWorldgenControlTarget target) {
    return target.kind == UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT ||
           target.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT ||
           target.kind == UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD;
}

static void stop_text_input(SDL_Window *window) {
    if (!window) return;
    SDL_SetTextInputArea(window, NULL, 0);
    SDL_StopTextInput(window);
}

void sdl_worldgen_focus_bind_text(SdlText *text) {
    bound_text = text;
}

void sdl_worldgen_focus_sync(SDL_Window *window, RECT client) {
    UiWorldgenPanelLayout panel;
    RECT active;
    SDL_Rect area;
    int cursor;
    if (!window) return;
    if (side_panel_collapsed || panel_tab != PANEL_WORLD ||
        pause_menu_open || color_picker_active() ||
        !sdl_worldgen_form_active()) {
        if (sdl_worldgen_form_active()) sdl_worldgen_form_deactivate();
        stop_text_input(window);
        return;
    }
    ui_worldgen_view_build(client, side_panel_w, &panel);
    if (!sdl_worldgen_form_active_rect(&panel, &active)) {
        sdl_worldgen_form_deactivate();
        stop_text_input(window);
        return;
    }
    area = (SDL_Rect){active.left, active.top,
        active.right - active.left, active.bottom - active.top};
    cursor = sdl_worldgen_form_caret_offset(
        bound_text ? bound_text->small : NULL, area.w);
    SDL_StartTextInput(window);
    SDL_SetTextInputArea(window, &area, cursor);
}

int sdl_worldgen_focus_text_target(
    SDL_Window *window, RECT client,
    const UiWorldgenPanelLayout *panel,
    UiWorldgenControlTarget target, int mouse_x) {
    RECT active;
    int was_focused = ui_worldgen_interaction_target_equal(
        ui_worldgen_control_state_get()->interaction.focused, target);
    if (!text_target(target)) return 0;
    if (!sdl_worldgen_form_focus_target(target)) return 0;
    if (was_focused && panel &&
        sdl_worldgen_form_active_rect(panel, &active)) {
        sdl_worldgen_form_focus_target_at(
            target, bound_text ? bound_text->small : NULL,
            mouse_x - active.left - 6);
    }
    sdl_worldgen_focus_sync(window, client);
    return 1;
}

void sdl_worldgen_focus_clear_text(SDL_Window *window, RECT client) {
    (void)client;
    sdl_worldgen_form_deactivate();
    sdl_worldgen_form_cancel_composition();
    stop_text_input(window);
}

int sdl_worldgen_focus_capture_pointer(SDL_Window *window) {
    int captured;
    if (!window) {
        capture_owned = 0;
        return 0;
    }
    captured = validation_capture_result >= 0 ? validation_capture_result :
        SDL_CaptureMouse(true);
    capture_owned = !!captured;
    return capture_owned;
}

void sdl_worldgen_focus_release_pointer(SDL_Window *window, int clear_hover) {
    ui_worldgen_control_state_end_drag();
    if (clear_hover) {
        ui_worldgen_control_state_set_hovered(
            ui_worldgen_interaction_no_target());
    }
    if (window && capture_owned) SDL_CaptureMouse(false);
    capture_owned = 0;
}

void sdl_worldgen_focus_cleanup(SDL_Window *window, RECT client) {
    sdl_worldgen_focus_clear_text(window, client);
    ui_worldgen_control_state_clear_interaction();
    if (window && capture_owned) SDL_CaptureMouse(false);
    capture_owned = 0;
}

void sdl_worldgen_focus_mouse_leave(SDL_Window *window, RECT client) {
    (void)client;
    ui_worldgen_control_state_set_hovered(
        ui_worldgen_interaction_no_target());
    if (window && capture_owned &&
        !(SDL_GetWindowFlags(window) & SDL_WINDOW_MOUSE_CAPTURE))
        sdl_worldgen_focus_release_pointer(window, 1);
}

void sdl_worldgen_focus_reconcile_capture(SDL_Window *window) {
    const UiWorldgenInteractionState *interaction;
    if (!window || !capture_owned || validation_capture_result >= 0) return;
    interaction = &ui_worldgen_control_state_get()->interaction;
    if ((interaction->pressed.kind != UI_WORLDGEN_CONTROL_NONE ||
         interaction->dragging.kind != UI_WORLDGEN_CONTROL_NONE) &&
        !(SDL_GetWindowFlags(window) & SDL_WINDOW_MOUSE_CAPTURE)) {
        sdl_worldgen_focus_release_pointer(window, 1);
    }
}

int sdl_worldgen_focus_capture_owned(void) {
    return capture_owned;
}

void sdl_worldgen_focus_validation_set_capture_owned(int owned) {
    capture_owned = !!owned;
}

void sdl_worldgen_focus_validation_set_capture_result(int result) {
    validation_capture_result = result < 0 ? -1 : !!result;
}

#endif
