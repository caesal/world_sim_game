#ifdef _WIN32

int world_sim_sdl_worldgen_form_render_stub;

#else

#include "platform/sdl_worldgen_form.h"

#include "platform/sdl_ui_common.h"
#include "ui/ui_l10n.h"
#include "ui/ui_worldgen_interaction.h"

#include <stdio.h>
#include <string.h>

static int contained(RECT viewport, RECT rect) {
    return rect.right > rect.left && rect.bottom > rect.top &&
           rect.left >= viewport.left && rect.right <= viewport.right &&
           rect.top >= viewport.top && rect.bottom <= viewport.bottom;
}

static UiWorldgenControlTarget field_target(SdlWorldgenField field) {
    if (field == SDL_FORM_INITIAL) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0);
    }
    if (field == SDL_FORM_REGION_CUSTOM) {
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0);
    }
    return ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, field);
}

static int target_matches(UiWorldgenControlTarget left,
                          UiWorldgenControlTarget right) {
    return ui_worldgen_interaction_target_equal(left, right);
}

static int measured_width(TTF_Font *font, const char *value, size_t bytes) {
    int width = 0;
    int height = 0;
    if (!font || !value || bytes == 0) return 0;
    if (!TTF_GetStringSize(font, value, bytes, &width, &height)) return 0;
    return width;
}

static void build_display_text(
    const char *value, const SdlSingleLineEditor *editor,
    char *display, size_t capacity, size_t *preedit_byte_start) {
    size_t selection_start;
    size_t selection_end;
    size_t before;
    size_t preedit;
    size_t after;
    if (!display || capacity == 0) return;
    if (!editor || !editor->preedit[0]) {
        snprintf(display, capacity, "%s", value ? value : "");
        if (preedit_byte_start) *preedit_byte_start = 0;
        return;
    }
    sdl_single_line_editor_selection(
        editor, &selection_start, &selection_end);
    before = min(selection_start, capacity - 1);
    memcpy(display, value, before);
    preedit = min(strlen(editor->preedit), capacity - 1 - before);
    memcpy(display + before, editor->preedit, preedit);
    after = min(strlen(value + selection_end),
                capacity - 1 - before - preedit);
    memcpy(display + before + preedit, value + selection_end, after);
    display[before + preedit + after] = '\0';
    if (preedit_byte_start) *preedit_byte_start = before;
}

static void draw_editor_marks(
    SDL_Renderer *renderer, TTF_Font *font, RECT frame,
    const char *value, const SdlSingleLineEditor *editor, int origin_x,
    int foreground) {
    size_t selection_start;
    size_t selection_end;
    int baseline = frame.bottom - 5;
    int caret_x;
    if (!editor) return;
    sdl_single_line_editor_selection(
        editor, &selection_start, &selection_end);
    if (!foreground && !editor->preedit[0] && selection_start != selection_end) {
        RECT selected = {
            origin_x + measured_width(font, value, selection_start),
            frame.top + 4,
            origin_x + measured_width(font, value, selection_end),
            frame.bottom - 4
        };
        sdl_ui_fill(renderer, selected, sdl_ui_color(65, 91, 108));
    }
    if (!foreground) return;
    if (editor->preedit[0]) {
        size_t start_byte = sdl_single_line_editor_character_offset(
            editor->preedit, editor->preedit_start);
        size_t end_byte = sdl_single_line_editor_character_offset(
            editor->preedit,
            editor->preedit_start + editor->preedit_length);
        int x0 = origin_x + measured_width(font, value, selection_start);
        int x1 = x0 + measured_width(
            font, editor->preedit, strlen(editor->preedit));
        int sx0 = x0 + measured_width(font, editor->preedit, start_byte);
        int sx1 = x0 + measured_width(font, editor->preedit, end_byte);
        SDL_SetRenderDrawColor(renderer, 225, 205, 132, 255);
        SDL_RenderLine(renderer, (float)x0, (float)baseline,
                      (float)x1, (float)baseline);
        if (sx1 > sx0) {
            SDL_SetRenderDrawColor(renderer, 245, 241, 214, 255);
            SDL_RenderLine(renderer, (float)sx0, (float)(baseline - 1),
                          (float)sx1, (float)(baseline - 1));
        }
    }
    caret_x = frame.left + sdl_worldgen_form_caret_offset(
        font, frame.right - frame.left);
    SDL_SetRenderDrawColor(renderer, 245, 241, 214, 255);
    SDL_RenderLine(renderer, (float)caret_x, (float)(frame.top + 5),
                  (float)caret_x, (float)(frame.bottom - 5));
}

static void draw_input(SDL_Renderer *renderer, SdlText *text, RECT viewport,
                       RECT frame, SdlWorldgenField field) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget target = field_target(field);
    SDL_Color border = sdl_ui_color(86, 104, 113);
    const char *value = sdl_worldgen_form_field_text(field);
    const SdlSingleLineEditor *editor =
        sdl_worldgen_form_editor_state(field);
    SDL_Rect previous_clip;
    SDL_Rect field_clip;
    char display[NAME_LEN + SDL_SINGLE_LINE_PREEDIT_BYTES];
    int origin_x;
    if (!contained(viewport, frame) || !value) return;
    if (target_matches(state->interaction.pressed, target))
        border = sdl_ui_color(245, 224, 170);
    else if (target_matches(state->interaction.focused, target))
        border = sdl_ui_color(225, 205, 132);
    else if (target_matches(state->interaction.hovered, target))
        border = sdl_ui_color(151, 180, 185);
    sdl_ui_fill(renderer, frame, sdl_ui_color(32, 39, 43));
    sdl_ui_stroke(renderer, frame, border);
    if (editor) (void)sdl_worldgen_form_caret_offset(
        text->small, frame.right - frame.left);
    origin_x = frame.left + 6 - (editor ? editor->scroll_x : 0);
    build_display_text(value, editor, display, sizeof(display), NULL);
    SDL_GetRenderClipRect(renderer, &previous_clip);
    field_clip = (SDL_Rect){frame.left + 2, frame.top + 2,
        frame.right - frame.left - 4, frame.bottom - frame.top - 4};
    SDL_SetRenderClipRect(renderer, &field_clip);
    draw_editor_marks(
        renderer, text->small, frame, value, editor, origin_x, 0);
    sdl_ui_text_at(renderer, text, text->small, origin_x, frame.top + 7,
                   sdl_ui_color(235, 241, 244), display);
    draw_editor_marks(
        renderer, text->small, frame, value, editor, origin_x, 1);
    SDL_SetRenderClipRect(renderer, &previous_clip);
}

static void draw_action(SDL_Renderer *renderer, SdlText *text, RECT viewport,
                        RECT rect, int index, const char *label,
                        SDL_Color normal) {
    const UiWorldgenControlState *state = ui_worldgen_control_state_get();
    UiWorldgenControlTarget target = ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_ACTION, index);
    SDL_Color fill = normal;
    if (!contained(viewport, rect)) return;
    if (target_matches(state->interaction.pressed, target))
        fill = sdl_ui_color(88, 102, 76);
    else if (target_matches(state->interaction.hovered, target))
        fill = sdl_ui_color(72, 94, 82);
    sdl_ui_fill(renderer, rect, fill);
    sdl_ui_text_center(renderer, text, text->small, rect,
                       sdl_ui_color(245, 250, 248), label);
}

void sdl_worldgen_form_draw_overlay(SDL_Renderer *renderer, SdlText *text,
                                    const UiWorldgenPanelLayout *panel) {
    SdlWorldgenFormLayout layout;
    SDL_Rect clip;
    SDL_Rect old_clip;
    int had_clip;
    int i;
    if (!renderer || !text || !panel) return;
    sdl_worldgen_form_sync_config();
    sdl_worldgen_form_layout_build(panel, &layout);
    clip = (SDL_Rect){layout.viewport.left, layout.viewport.top,
                      layout.viewport.right - layout.viewport.left,
                      layout.viewport.bottom - layout.viewport.top};
    had_clip = SDL_RenderClipEnabled(renderer);
    SDL_GetRenderClipRect(renderer, &old_clip);
    SDL_SetRenderClipRect(renderer, &clip);
    draw_input(renderer, text, layout.viewport, layout.initial_input,
               SDL_FORM_INITIAL);
    draw_input(renderer, text, layout.viewport, layout.region_custom_input,
               SDL_FORM_REGION_CUSTOM);
    draw_input(renderer, text, layout.viewport, layout.name_input,
               SDL_FORM_NAME);
    draw_input(renderer, text, layout.viewport, layout.symbol_input,
               SDL_FORM_SYMBOL);
    for (i = 0; i < WORLDGEN_CORE_METRIC_COUNT; i++) {
        draw_input(renderer, text, layout.viewport, layout.metric_input[i],
                   (SdlWorldgenField)(SDL_FORM_METRIC_BASE + i));
    }
    draw_action(renderer, text, layout.viewport, layout.add_button,
                SDL_WORLDGEN_FORM_ACTION_ADD,
                ui_l10n("Add Civilization", "添加文明"),
                sdl_ui_color(58, 78, 68));
    draw_action(renderer, text, layout.viewport, layout.apply_button,
                SDL_WORLDGEN_FORM_ACTION_APPLY,
                ui_l10n("Apply Selected", "应用到所选"),
                sdl_ui_color(58, 68, 78));
    SDL_SetRenderClipRect(renderer, had_clip ? &old_clip : NULL);
}

#endif
