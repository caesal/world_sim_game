#ifdef _WIN32

int world_sim_sdl_worldgen_form_edit_stub;

#else

#include "platform/sdl_worldgen_form.h"

#include "platform/sdl_single_line_editor.h"
#include "platform/sdl_worldgen_form_internal.h"
#include "ui/ui_worldgen_interaction.h"

#include <string.h>

static SdlSingleLineEditor editor;

static int rect_contained(RECT viewport, RECT rect) {
    return rect.right > rect.left && rect.bottom > rect.top &&
           rect.left >= viewport.left && rect.right <= viewport.right &&
           rect.top >= viewport.top && rect.bottom <= viewport.bottom;
}

static RECT field_rect(const SdlWorldgenFormLayout *layout,
                       SdlWorldgenField field) {
    RECT empty = {0, 0, 0, 0};
    if (!layout) return empty;
    if (field == SDL_FORM_INITIAL) return layout->initial_input;
    if (field == SDL_FORM_REGION_CUSTOM) return layout->region_custom_input;
    if (field == SDL_FORM_NAME) return layout->name_input;
    if (field == SDL_FORM_SYMBOL) return layout->symbol_input;
    if (field >= SDL_FORM_METRIC_BASE &&
        field < SDL_FORM_METRIC_BASE + WORLDGEN_CORE_METRIC_COUNT)
        return layout->metric_input[field - SDL_FORM_METRIC_BASE];
    return empty;
}

SdlWorldgenField sdl_worldgen_form_active_field(void) {
    return sdl_worldgen_form_field_from_target(
        ui_worldgen_control_state_get()->interaction.focused);
}

int sdl_worldgen_form_active(void) {
    return sdl_worldgen_form_active_field() != SDL_FORM_NONE;
}

void sdl_worldgen_form_editor_init(void) {
    sdl_single_line_editor_reset(&editor, "", 0);
}

static void begin_field(SdlWorldgenField field, int select_all) {
    char *buffer = sdl_worldgen_form_model_buffer(
        field, NULL, NULL, NULL);
    sdl_single_line_editor_reset(&editor, buffer ? buffer : "", select_all);
}

int sdl_worldgen_form_focus_target(UiWorldgenControlTarget target) {
    SdlWorldgenField current = sdl_worldgen_form_active_field();
    SdlWorldgenField next = sdl_worldgen_form_field_from_target(target);
    if (next == SDL_FORM_NONE) return 0;
    if (current != next) {
        if (current != SDL_FORM_NONE)
            sdl_worldgen_form_model_normalize(current);
        ui_worldgen_control_state_set_focused(target);
        begin_field(next, 1);
    }
    return 1;
}

static int text_width(TTF_Font *font, const char *text, size_t bytes) {
    int width = 0;
    int height = 0;
    if (!font || !text || bytes == 0) return 0;
    if (!TTF_GetStringSize(font, text, bytes, &width, &height)) return 0;
    return width;
}

static size_t offset_for_x(TTF_Font *font, const char *buffer, int x) {
    size_t previous = 0;
    size_t next = 0;
    int previous_width = 0;
    if (!buffer || x <= 0) return 0;
    while (buffer[next]) {
        int next_width;
        next = sdl_single_line_editor_next(buffer, next);
        next_width = text_width(font, buffer, next);
        if (x < previous_width + (next_width - previous_width) / 2)
            return previous;
        previous = next;
        previous_width = next_width;
    }
    return strlen(buffer);
}

int sdl_worldgen_form_focus_target_at(
    UiWorldgenControlTarget target, TTF_Font *font,
    int x_from_text_origin) {
    SdlWorldgenField current = sdl_worldgen_form_active_field();
    SdlWorldgenField next = sdl_worldgen_form_field_from_target(target);
    char *buffer;
    int was_focused = current == next && next != SDL_FORM_NONE;
    if (!sdl_worldgen_form_focus_target(target)) return 0;
    if (!was_focused || !font) return 1;
    buffer = sdl_worldgen_form_model_buffer(next, NULL, NULL, NULL);
    sdl_single_line_editor_set_caret(
        &editor, buffer,
        offset_for_x(font, buffer, x_from_text_origin + editor.scroll_x), 0);
    return 1;
}

void sdl_worldgen_form_deactivate(void) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    if (field == SDL_FORM_NONE) {
        sdl_single_line_editor_cancel_composition(&editor);
        return;
    }
    sdl_worldgen_form_model_normalize(field);
    sdl_single_line_editor_cancel_composition(&editor);
    ui_worldgen_control_state_set_focused(
        ui_worldgen_interaction_no_target());
}

void sdl_worldgen_form_cancel_composition(void) {
    sdl_single_line_editor_cancel_composition(&editor);
}

int sdl_worldgen_form_text_input(const char *value) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    SdlSingleLineEditResult result;
    char *buffer;
    size_t capacity;
    int numeric_only;
    int symbol_only;
    if (field == SDL_FORM_NONE || !value) return 0;
    buffer = sdl_worldgen_form_model_buffer(
        field, &capacity, &numeric_only, &symbol_only);
    result = sdl_single_line_editor_text(
        &editor, buffer, capacity, value, numeric_only, symbol_only);
    if (result.changed) sdl_worldgen_form_model_update_live(field);
    return result.handled;
}

int sdl_worldgen_form_text_editing(
    const char *value, int start, int length) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    int numeric_only;
    int symbol_only;
    if (field == SDL_FORM_NONE) return 0;
    (void)sdl_worldgen_form_model_buffer(
        field, NULL, &numeric_only, &symbol_only);
    if (numeric_only || symbol_only)
        sdl_single_line_editor_cancel_composition(&editor);
    else sdl_single_line_editor_set_preedit(
        &editor, value, start, length);
    return 1;
}

static int field_cycle(const UiWorldgenPanelLayout *panel,
                       SdlWorldgenField *fields) {
    int count = 0;
    int index;
    if (!panel || !fields) return 0;
    if (panel->tab == UI_WORLDGEN_TAB_HYDROLOGY_REGIONS) {
        if (ui_worldgen_control_state_get()->region_category ==
            UI_WORLDGEN_REGION_CUSTOM)
            fields[count++] = SDL_FORM_REGION_CUSTOM;
        fields[count++] = SDL_FORM_INITIAL;
    } else if (panel->tab == UI_WORLDGEN_TAB_LEGACY) {
        fields[count++] = SDL_FORM_INITIAL;
        fields[count++] = SDL_FORM_NAME;
        fields[count++] = SDL_FORM_SYMBOL;
        for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
            fields[count++] =
                (SdlWorldgenField)(SDL_FORM_METRIC_BASE + index);
    }
    return count;
}

static void reveal_field(const UiWorldgenPanelLayout *panel,
                         SdlWorldgenField field) {
    SdlWorldgenFormLayout layout;
    RECT rect;
    int scroll;
    if (!panel) return;
    sdl_worldgen_form_layout_build(panel, &layout);
    rect = field_rect(&layout, field);
    scroll = panel->scroll_offset;
    if (rect.top < layout.viewport.top)
        scroll += rect.top - layout.viewport.top;
    else if (rect.bottom > layout.viewport.bottom)
        scroll += rect.bottom - layout.viewport.bottom;
    ui_worldgen_control_state_set_scroll(
        panel->tab, clamp(scroll, 0, panel->max_scroll));
}

void sdl_worldgen_form_reveal_active(
    const UiWorldgenPanelLayout *panel) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    if (field != SDL_FORM_NONE) reveal_field(panel, field);
}

static void transfer_focus(const UiWorldgenPanelLayout *panel, int reverse) {
    SdlWorldgenField fields[3 + WORLDGEN_CORE_METRIC_COUNT];
    SdlWorldgenField current = sdl_worldgen_form_active_field();
    int count = field_cycle(panel, fields);
    int next = reverse ? count - 1 : 0;
    int index;
    sdl_worldgen_form_model_normalize(current);
    for (index = 0; index < count; index++) {
        if (fields[index] == current) {
            next = (index + (reverse ? count - 1 : 1)) % count;
            break;
        }
    }
    if (count <= 0) {
        sdl_worldgen_form_deactivate();
        return;
    }
    ui_worldgen_control_state_set_focused(
        sdl_worldgen_form_target_from_field(fields[next]));
    begin_field(fields[next], 1);
    reveal_field(panel, fields[next]);
}

int sdl_worldgen_form_key(const UiWorldgenPanelLayout *panel,
                          SDL_Keycode key, SDL_Keymod modifiers) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    SdlSingleLineEditResult result;
    char *buffer;
    size_t capacity;
    int numeric_only;
    int symbol_only;
    if (field == SDL_FORM_NONE) return 0;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
        sdl_worldgen_form_deactivate();
        return 1;
    }
    if (key == SDLK_TAB) {
        transfer_focus(panel, (modifiers & SDL_KMOD_SHIFT) != 0);
        return 1;
    }
    buffer = sdl_worldgen_form_model_buffer(
        field, &capacity, &numeric_only, &symbol_only);
    result = sdl_single_line_editor_key(
        &editor, buffer, capacity, key, modifiers,
        numeric_only, symbol_only);
    if (result.changed) sdl_worldgen_form_model_update_live(field);
    return 1;
}

int sdl_worldgen_form_active_rect(
    const UiWorldgenPanelLayout *panel, RECT *out) {
    SdlWorldgenFormLayout layout;
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    if (!panel || !out || field == SDL_FORM_NONE) return 0;
    sdl_worldgen_form_layout_build(panel, &layout);
    *out = field_rect(&layout, field);
    return rect_contained(layout.viewport, *out);
}

int sdl_worldgen_form_caret_offset(TTF_Font *font, int field_width) {
    SdlWorldgenField field = sdl_worldgen_form_active_field();
    char *buffer;
    size_t selection_start;
    size_t selection_end;
    size_t insertion;
    int visual_x;
    int inner_width = max(1, field_width - 12);
    if (field == SDL_FORM_NONE) return 0;
    buffer = sdl_worldgen_form_model_buffer(field, NULL, NULL, NULL);
    sdl_single_line_editor_selection(
        &editor, &selection_start, &selection_end);
    insertion = editor.preedit[0] ? selection_start : editor.caret;
    visual_x = text_width(font, buffer, insertion);
    if (editor.preedit[0]) {
        size_t preedit_offset = sdl_single_line_editor_character_offset(
            editor.preedit, editor.preedit_start);
        visual_x += text_width(font, editor.preedit, preedit_offset);
    }
    if (visual_x - editor.scroll_x > inner_width - 2)
        editor.scroll_x = visual_x - inner_width + 2;
    if (visual_x - editor.scroll_x < 0) editor.scroll_x = visual_x;
    if (editor.scroll_x < 0) editor.scroll_x = 0;
    return clamp(6 + visual_x - editor.scroll_x, 0, field_width);
}

const SdlSingleLineEditor *sdl_worldgen_form_editor_state(
    SdlWorldgenField field) {
    return field == sdl_worldgen_form_active_field() ? &editor : NULL;
}

#endif
