#ifdef _WIN32

int world_sim_sdl_worldgen_input_stub;

#else

#include "platform/sdl_worldgen_input.h"

#include "core/game_state.h"
#include "game/game_worldgen.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_focus.h"
#include "platform/sdl_worldgen_progress_host.h"
#include "ui/color_picker.h"
#include "ui/pause_menu.h"
#include "ui/ui_layout.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_control_state.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_random.h"
#include "ui/ui_worldgen_view.h"

#include <string.h>

static SdlWorldgenInputDiagnostics diagnostics;
static int (*validation_generate_hook)(void *context);
static SdlWorldgenProgressHost *progress_host;

typedef struct {
    SDL_Window *window;
    SdlMapRenderer *map;
    RECT client;
} SdlWorldgenCommandContext;

static int input_point_in_rect(RECT rect, int x, int y) {
    return x >= rect.left && x < rect.right &&
           y >= rect.top && y < rect.bottom;
}

static void commit_inputs(void *context) {
    SdlWorldgenCommandContext *command =
        (SdlWorldgenCommandContext *)context;
    sdl_worldgen_form_commit_worldgen_inputs();
    if (command)
        sdl_worldgen_focus_sync(command->window, command->client);
}

static int run_generator(void *context) {
    SdlWorldgenCommandContext *command =
        (SdlWorldgenCommandContext *)context;
    int generated;
    if (validation_generate_hook)
        generated = validation_generate_hook(command ? command->map : NULL);
    else if (progress_host)
        generated = sdl_worldgen_progress_host_generate(progress_host);
    else
        generated = game_request_new_world_with_host(NULL);
    if (generated) sdl_worldgen_form_reset_civ_draft();
    return generated;
}

static void refresh_controls(void *context, int full_refresh) {
    SdlWorldgenCommandContext *command =
        (SdlWorldgenCommandContext *)context;
    sdl_worldgen_form_sync_config();
    if (full_refresh && command && !progress_host)
        sdl_render_invalidate_map(command->map);
    if (command)
        sdl_worldgen_focus_sync(command->window, command->client);
}

static UiWorldgenCommandHost command_host(
    SdlWorldgenCommandContext *context) {
    UiWorldgenCommandHost host;
    host.context = context;
    host.commit_inputs = commit_inputs;
    host.run_generator = run_generator;
    host.refresh_controls = refresh_controls;
    return host;
}

void sdl_worldgen_input_initialize(void) {
    ui_worldgen_command_core_initialize();
    sdl_worldgen_form_init();
    memset(&diagnostics, 0, sizeof(diagnostics));
}

void sdl_worldgen_input_bind_runtime(
    SdlWorldgenProgressHost *host, void *text_context) {
    progress_host = host;
    sdl_worldgen_focus_bind_text((SdlText *)text_context);
}

int sdl_worldgen_input_generate(
    SDL_Window *window, SdlMapRenderer *map, RECT client) {
    SdlWorldgenCommandContext context = {window, map, client};
    UiWorldgenCommandHost host = command_host(&context);
    return ui_worldgen_command_core_execute(
        UI_WORLDGEN_COMMAND_GENERATE, &host);
}

static UiWorldgenControlTarget legacy_hit_test(
    const UiWorldgenPanelLayout *panel, int x, int y) {
    WorldgenLayout layout;
    int i;
    if (!panel || panel->tab != UI_WORLDGEN_TAB_LEGACY ||
        !ui_worldgen_panel_point_in_viewport(
            panel->content_viewport, x, y)) {
        return ui_worldgen_interaction_no_target();
    }
    ui_worldgen_view_build_legacy_layout(&panel->legacy, &layout);
    for (i = 0; i < MAP_SIZE_COUNT; i++) {
        if (ui_worldgen_panel_hit_test(
                layout.viewport, layout.map_size_buttons[i], x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_MAP_SIZE, i);
        }
    }
    if (ui_worldgen_panel_hit_test(
            layout.viewport, layout.physical_random_button, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 0);
    }
    if (ui_worldgen_panel_hit_test(
            layout.viewport, layout.terrain_random_button, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 1);
    }
    if (ui_worldgen_panel_hit_test(
            layout.viewport, layout.civ_random_button, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    }
    if (ui_worldgen_panel_hit_test(
            layout.viewport, layout.civ_color_preview, x, y)) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_COLOR, 0);
    }
    for (i = WORLD_SLIDER_OCEAN; i <= UI_SLIDER_REGION_SIZE; i++) {
        if (ui_worldgen_panel_hit_test(
                layout.viewport, layout.sliders[i].hit, x, y)) {
            return ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_LEGACY_SLIDER, i);
        }
    }
    return ui_worldgen_interaction_no_target();
}

static UiWorldgenControlTarget layout_hit_test(
    const UiWorldgenPanelLayout *panel, int x, int y) {
    UiWorldgenControlTarget target =
        ui_worldgen_interaction_hit_test(panel, x, y);
    if (target.kind != UI_WORLDGEN_CONTROL_NONE) return target;
    target = sdl_worldgen_form_hit_test(panel, x, y);
    if (target.kind != UI_WORLDGEN_CONTROL_NONE) return target;
    return legacy_hit_test(panel, x, y);
}

UiWorldgenControlTarget sdl_worldgen_input_hit_test(
    RECT client, int x, int y) {
    UiWorldgenPanelLayout panel;
    if (side_panel_collapsed || panel_tab != PANEL_WORLD ||
        pause_menu_open || color_picker_active()) {
        return ui_worldgen_interaction_no_target();
    }
    ui_worldgen_view_build(client, side_panel_w, &panel);
    return layout_hit_test(&panel, x, y);
}

static int text_target(UiWorldgenControlTarget target) {
    return target.kind == UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT ||
           target.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT ||
           target.kind == UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD;
}

static int update_drag(UiWorldgenControlTarget target,
                       const UiWorldgenPanelLayout *panel, int x, int y) {
    int changed;
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_SLIDER) {
        WorldgenLayout legacy;
        ui_worldgen_view_build_legacy_layout(&panel->legacy, &legacy);
        changed = ui_worldgen_interaction_update_legacy_slider(
            target.index, legacy.sliders[target.index].track, x);
    } else {
        changed = ui_worldgen_interaction_update_drag(target, panel, x, y);
    }
    if (changed) diagnostics.drag_updates++;
    return changed;
}

void sdl_worldgen_input_sync_text(SDL_Window *window, RECT client) {
    sdl_worldgen_focus_sync(window, client);
}

void sdl_worldgen_input_resize(SDL_Window *window, RECT client) {
    UiWorldgenPanelLayout panel;
    if (sdl_worldgen_form_active()) {
        ui_worldgen_view_build(client, side_panel_w, &panel);
        sdl_worldgen_form_reveal_active(&panel);
    }
    sdl_worldgen_focus_sync(window, client);
}

void sdl_worldgen_input_deactivate(SDL_Window *window, RECT client) {
    sdl_worldgen_focus_cleanup(window, client);
}

int sdl_worldgen_input_mouse_down(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y) {
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget target;
    (void)map;
    if (side_panel_collapsed || panel_tab != PANEL_WORLD ||
        pause_menu_open || color_picker_active()) return 0;
    if (ui_worldgen_command_core_busy()) return 1;
    diagnostics.mouse_downs++;
    ui_worldgen_view_build(client, side_panel_w, &panel);
    target = layout_hit_test(&panel, x, y);
    if (target.kind == UI_WORLDGEN_CONTROL_NONE) {
        if (input_point_in_rect(panel.panel, x, y)) {
            sdl_worldgen_focus_clear_text(window, client);
            ui_worldgen_control_state_set_focused(target);
            return 1;
        }
        return 0;
    }
    if (text_target(target)) {
        sdl_worldgen_focus_text_target(
            window, client, &panel, target, x);
    } else {
        sdl_worldgen_focus_clear_text(window, client);
        ui_worldgen_control_state_set_focused(target);
    }
    if (ui_worldgen_interaction_is_draggable(target)) {
        ui_worldgen_control_state_begin_drag(target);
        update_drag(target, &panel, x, y);
    } else {
        ui_worldgen_control_state_set_pressed(target);
    }
    if (window && !sdl_worldgen_focus_capture_pointer(window)) {
        diagnostics.capture_failures++;
        sdl_worldgen_focus_release_pointer(window, 1);
    }
    sdl_worldgen_focus_sync(window, client);
    return 1;
}

int sdl_worldgen_input_mouse_move(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget dragging = state->interaction.dragging;
    UiWorldgenPanelLayout panel;
    (void)window;
    (void)map;
    if (panel_tab != PANEL_WORLD &&
        dragging.kind == UI_WORLDGEN_CONTROL_NONE) return 0;
    diagnostics.mouse_moves++;
    ui_worldgen_view_build(client, side_panel_w, &panel);
    if (dragging.kind != UI_WORLDGEN_CONTROL_NONE) {
        update_drag(dragging, &panel, x, y);
        return 1;
    }
    ui_worldgen_control_state_set_hovered(layout_hit_test(&panel, x, y));
    return input_point_in_rect(panel.panel, x, y);
}

static int activate_target(UiWorldgenControlTarget target,
                           SDL_Window *window, SdlMapRenderer *map,
                           RECT client) {
    UiWorldgenInteractionResult result;
    SdlWorldgenCommandContext context = {window, map, client};
    UiWorldgenCommandHost host;
    if (ui_worldgen_command_core_busy()) return 1;
    if (text_target(target)) return 1;
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_ACTION) {
        if (sdl_worldgen_form_activate_target(target))
            sdl_render_invalidate_map(map);
        return 1;
    }
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_RANDOM) {
        if (target.index == 0) ui_worldgen_randomize_physical();
        else if (target.index == 1) ui_worldgen_randomize_advanced();
        else sdl_worldgen_form_randomize();
        if (target.index < 2) {
            ui_worldgen_control_state_resync(
                UI_WORLDGEN_RESYNC_KEEP_APPLIED);
        }
        sdl_worldgen_form_sync_config();
        return 1;
    }
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_COLOR) {
        sdl_worldgen_focus_cleanup(window, client);
        color_picker_open_setup(selected_civ_color);
        return 1;
    }
    result = ui_worldgen_interaction_activate(target);
    if (!result.handled) return 0;
    host = command_host(&context);
    if (result.action == UI_WORLDGEN_INTERACTION_DICE) {
        return ui_worldgen_command_core_execute(
            UI_WORLDGEN_COMMAND_DICE, &host);
    }
    if (result.action == UI_WORLDGEN_INTERACTION_RESET) {
        return ui_worldgen_command_core_execute(
            UI_WORLDGEN_COMMAND_RESET, &host);
    }
    if (result.action == UI_WORLDGEN_INTERACTION_GENERATE) {
        return sdl_worldgen_input_generate(window, map, client) || 1;
    }
    if (result.action == UI_WORLDGEN_INTERACTION_FOCUS_TEXT) {
        return sdl_worldgen_focus_text_target(
            window, client, NULL, target, 0);
    }
    sdl_worldgen_form_sync_config();
    return 1;
}

int sdl_worldgen_input_mouse_up(
    SDL_Window *window, SdlMapRenderer *map, RECT client, int x, int y) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget pressed = state->interaction.pressed;
    UiWorldgenControlTarget dragging = state->interaction.dragging;
    UiWorldgenPanelLayout panel;
    UiWorldgenControlTarget released;
    if (pressed.kind == UI_WORLDGEN_CONTROL_NONE &&
        dragging.kind == UI_WORLDGEN_CONTROL_NONE) return 0;
    diagnostics.mouse_ups++;
    ui_worldgen_view_build(client, side_panel_w, &panel);
    released = layout_hit_test(&panel, x, y);
    if (dragging.kind != UI_WORLDGEN_CONTROL_NONE) {
        update_drag(dragging, &panel, x, y);
        sdl_worldgen_focus_release_pointer(window, 0);
        sdl_worldgen_form_sync_config();
        return 1;
    }
    sdl_worldgen_focus_release_pointer(window, 0);
    if (ui_worldgen_interaction_target_equal(pressed, released)) {
        diagnostics.activations++;
        return activate_target(pressed, window, map, client);
    }
    diagnostics.release_outside_cancels++;
    if (!text_target(pressed))
        ui_worldgen_control_state_set_focused(
            ui_worldgen_interaction_no_target());
    return 1;
}

int sdl_worldgen_input_wheel(
    SDL_Window *window, RECT client, int x, int y, int steps) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenPanelLayout panel;
    int next;
    if (side_panel_collapsed || panel_tab != PANEL_WORLD || steps == 0)
        return 0;
    ui_worldgen_view_build(client, side_panel_w, &panel);
    if (!ui_worldgen_panel_point_in_viewport(
            panel.content_viewport, x, y)) return 0;
    next = clamp(panel.scroll_offset - steps * 72, 0, panel.max_scroll);
    if (ui_worldgen_control_state_set_scroll(state->tab, next))
        diagnostics.wheel_changes++;
    ui_worldgen_control_state_set_hovered(
        ui_worldgen_interaction_no_target());
    sdl_worldgen_focus_sync(window, client);
    return 1;
}

int sdl_worldgen_input_key(
    SDL_Window *window, SdlMapRenderer *map, RECT client, SDL_Keycode key,
    SDL_Keymod modifiers) {
    UiWorldgenPanelLayout panel;
    if (!pause_menu_open && !color_picker_active() && key == SDLK_F5) {
        sdl_worldgen_input_generate(window, map, client);
        sdl_worldgen_focus_sync(window, client);
        return 1;
    }
    if (sdl_worldgen_form_active()) {
        /* Let text and IME events handle R without cancelling preedit. */
        if (key == SDLK_R) return 1;
        ui_worldgen_view_build(client, side_panel_w, &panel);
        sdl_worldgen_form_key(&panel, key, modifiers);
        sdl_worldgen_focus_sync(window, client);
        return 1;
    }
    return 0;
}

int sdl_worldgen_input_text(
    SDL_Window *window, RECT client, const char *text_value) {
    int handled = sdl_worldgen_form_text_input(text_value);
    if (handled) sdl_worldgen_focus_sync(window, client);
    return handled;
}

int sdl_worldgen_input_text_editing(
    SDL_Window *window, RECT client, const char *text_value,
    int start, int length) {
    int handled = sdl_worldgen_form_text_editing(
        text_value, start, length);
    if (handled) sdl_worldgen_focus_sync(window, client);
    return handled;
}

void sdl_worldgen_input_window_focus_lost(
    SDL_Window *window, RECT client) {
    sdl_worldgen_focus_cleanup(window, client);
}

void sdl_worldgen_input_mouse_leave(
    SDL_Window *window, RECT client) {
    sdl_worldgen_focus_mouse_leave(window, client);
}

void sdl_worldgen_input_cancel_pointer(
    SDL_Window *window, int clear_hover) {
    sdl_worldgen_focus_release_pointer(window, clear_hover);
}

void sdl_worldgen_input_reconcile_capture(SDL_Window *window) {
    sdl_worldgen_focus_reconcile_capture(window);
}

void sdl_worldgen_input_get_diagnostics(
    SdlWorldgenInputDiagnostics *out) {
    if (out) *out = diagnostics;
}

void sdl_worldgen_input_reset_diagnostics(void) {
    memset(&diagnostics, 0, sizeof(diagnostics));
}

void sdl_worldgen_input_set_generate_hook_for_tests(
    int (*hook)(void *context)) {
    validation_generate_hook = hook;
}

#endif
