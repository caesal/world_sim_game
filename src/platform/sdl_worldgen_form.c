#include "platform/sdl_worldgen_form.h"

#include "core/game_state.h"
#include "platform/sdl_worldgen_civ_form.h"
#include "platform/sdl_worldgen_form_internal.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_view.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int terrain_revision;
    int world_generated;
    int slot;
    int uid;
} CivDraftOwner;

static CivDraftOwner synced_owner = {.slot = -2};
static int randomized_preview;
static Color32 preview_before_random;
static int preview_index_before_random;
static char initial_text[4];
static char region_custom_text[4];
static char name_text[NAME_LEN];
static char symbol_text[8];
static char metric_text[WORLDGEN_CORE_METRIC_COUNT][3];

static int field_is_metric(SdlWorldgenField field) {
    return field >= SDL_FORM_METRIC_BASE &&
           field < SDL_FORM_METRIC_BASE + WORLDGEN_CORE_METRIC_COUNT;
}

static void write_int_text(char *buffer, size_t capacity, int value) {
    snprintf(buffer, capacity, "%d", value);
}

static void set_civ_defaults(void) {
    int index;
    snprintf(name_text, sizeof(name_text), "%s", "New Realm");
    snprintf(symbol_text, sizeof(symbol_text), "%s", "N");
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
        write_int_text(metric_text[index], sizeof(metric_text[index]), 5);
}

static void discard_random_preview(void) {
    if (!randomized_preview) return;
    selected_civ_color = preview_before_random;
    selected_civ_color_index = preview_index_before_random;
    randomized_preview = 0;
}

void sdl_worldgen_form_reset_civ_draft(void) {
    discard_random_preview();
    synced_owner.slot = -2;
    set_civ_defaults();
}

void sdl_worldgen_form_init(void) {
    write_int_text(initial_text, sizeof(initial_text),
        ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT));
    write_int_text(region_custom_text, sizeof(region_custom_text),
        ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_REGION_SIZE));
    sdl_worldgen_form_reset_civ_draft();
    sdl_worldgen_form_editor_init();
}

char *sdl_worldgen_form_model_buffer(
    SdlWorldgenField field, size_t *capacity,
    int *numeric_only, int *symbol_only) {
    if (capacity) *capacity = 0;
    if (numeric_only) *numeric_only = 0;
    if (symbol_only) *symbol_only = 0;
    if (field == SDL_FORM_INITIAL) {
        if (capacity) *capacity = sizeof(initial_text);
        if (numeric_only) *numeric_only = 1;
        return initial_text;
    }
    if (field == SDL_FORM_REGION_CUSTOM) {
        if (capacity) *capacity = sizeof(region_custom_text);
        if (numeric_only) *numeric_only = 1;
        return region_custom_text;
    }
    if (field == SDL_FORM_NAME) {
        if (capacity) *capacity = sizeof(name_text);
        return name_text;
    }
    if (field == SDL_FORM_SYMBOL) {
        if (capacity) *capacity = 2;
        if (symbol_only) *symbol_only = 1;
        return symbol_text;
    }
    if (field_is_metric(field)) {
        if (capacity) *capacity = sizeof(metric_text[0]);
        if (numeric_only) *numeric_only = 1;
        return metric_text[field - SDL_FORM_METRIC_BASE];
    }
    return NULL;
}

static int read_int_field(const char *buffer, int fallback,
                          int min_value, int max_value) {
    char *end = NULL;
    long value;
    if (!buffer || !buffer[0]) return fallback;
    errno = 0;
    value = strtol(buffer, &end, 10);
    if (errno == ERANGE || end == buffer || *end != '\0') return fallback;
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return (int)value;
}

void sdl_worldgen_form_apply_initial_count(void) {
    int fallback = ui_worldgen_config_get_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT);
    int value = read_int_field(initial_text, fallback, 0, MAX_CIVS);
    ui_worldgen_control_state_set_field(
        UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT, value);
    write_int_text(initial_text, sizeof(initial_text), value);
}

static void apply_region_custom(void) {
    int fallback = ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_REGION_SIZE);
    int value = read_int_field(region_custom_text, fallback, 0, 100);
    ui_worldgen_control_state_set_region_custom_value(value);
    write_int_text(region_custom_text, sizeof(region_custom_text), value);
}

static int metric_value(int index, int fallback) {
    int value = read_int_field(metric_text[index], fallback, 0, 10);
    write_int_text(metric_text[index], sizeof(metric_text[index]), value);
    return value;
}

void sdl_worldgen_form_model_normalize(SdlWorldgenField field) {
    if (field == SDL_FORM_INITIAL) sdl_worldgen_form_apply_initial_count();
    else if (field == SDL_FORM_REGION_CUSTOM) apply_region_custom();
    else if (field_is_metric(field))
        (void)metric_value(field - SDL_FORM_METRIC_BASE, 5);
}

void sdl_worldgen_form_model_update_live(SdlWorldgenField field) {
    char *end = NULL;
    long value;
    if (field != SDL_FORM_INITIAL || !initial_text[0]) return;
    errno = 0;
    value = strtol(initial_text, &end, 10);
    if (errno == ERANGE || end == initial_text || *end != '\0') return;
    if (value >= 0 && value <= MAX_CIVS)
        ui_worldgen_control_state_set_field(
            UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT, (int)value);
}

static void normalize_all(void) {
    int index;
    sdl_worldgen_form_apply_initial_count();
    if (ui_worldgen_control_state_get()->region_category ==
        UI_WORLDGEN_REGION_CUSTOM) apply_region_custom();
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
        (void)metric_value(index, 5);
    if (!name_text[0]) snprintf(name_text, sizeof(name_text), "%s", "New Realm");
    if (!symbol_text[0])
        snprintf(symbol_text, sizeof(symbol_text), "%c",
                 (char)('A' + civ_count % 26));
}

static int add_or_apply(int apply) {
    int metrics[WORLDGEN_CORE_METRIC_COUNT];
    int index;
    if (randomized_preview) {
        const RenderSnapshot *snapshot = render_snapshot_acquire();
        sdl_worldgen_form_sync_selected(snapshot);
        render_snapshot_release(snapshot);
    }
    normalize_all();
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
        metrics[index] = metric_value(index, 5);
    if (!sdl_worldgen_civ_form_action(apply, name_text, symbol_text[0], metrics))
        return 0;
    randomized_preview = 0;
    synced_owner.slot = -2;
    return 1;
}

void sdl_worldgen_form_sync_selected(const RenderSnapshot *snapshot) {
    const SnapshotCiv *civ = NULL;
    CivDraftOwner owner;
    if (!snapshot || sdl_worldgen_form_active()) return;
    owner = (CivDraftOwner){snapshot->terrain_revision, snapshot->world_generated, -1, 0};
    if (selected_civ >= 0 && selected_civ < snapshot->civ_count &&
        snapshot->civs[selected_civ].alive) {
        civ = &snapshot->civs[selected_civ];
        owner.slot = selected_civ;
        owner.uid = civ->uid;
    }
    /* Publication alone does not replace a world or a civilization. */
    if (owner.terrain_revision == synced_owner.terrain_revision &&
        owner.world_generated == synced_owner.world_generated &&
        owner.slot == synced_owner.slot && owner.uid == synced_owner.uid) return;
    discard_random_preview();
    synced_owner = owner;
    if (!civ) {
        set_civ_defaults();
        return;
    }
    snprintf(name_text, sizeof(name_text), "%s",
             ui_language == UI_LANG_ZH ? civ->name_zh : civ->name_en);
    snprintf(symbol_text, sizeof(symbol_text), "%c",
             civ->symbol ? civ->symbol : 'N');
    write_int_text(metric_text[WORLDGEN_METRIC_MILITARY], sizeof(metric_text[0]), civ->military);
    write_int_text(metric_text[WORLDGEN_METRIC_LOGISTICS], sizeof(metric_text[0]), civ->logistics);
    write_int_text(metric_text[WORLDGEN_METRIC_GOVERNANCE], sizeof(metric_text[0]), civ->governance);
    write_int_text(metric_text[WORLDGEN_METRIC_COHESION], sizeof(metric_text[0]), civ->cohesion);
    write_int_text(metric_text[WORLDGEN_METRIC_PRODUCTION], sizeof(metric_text[0]), civ->production);
    write_int_text(metric_text[WORLDGEN_METRIC_COMMERCE], sizeof(metric_text[0]), civ->commerce);
    write_int_text(metric_text[WORLDGEN_METRIC_INNOVATION], sizeof(metric_text[0]), civ->innovation);
    selected_civ_color = civ->color;
    selected_civ_color_index = -1;
}

void sdl_worldgen_form_randomize(void) {
    const RenderSnapshot *snapshot = render_snapshot_acquire();
    int metrics[WORLDGEN_CORE_METRIC_COUNT];
    int index;
    sdl_worldgen_form_sync_selected(snapshot);
    render_snapshot_release(snapshot);
    if (!randomized_preview) {
        preview_before_random = selected_civ_color;
        preview_index_before_random = selected_civ_color_index;
        randomized_preview = 1;
    }
    sdl_worldgen_civ_form_randomize(
        name_text, sizeof(name_text), symbol_text, sizeof(symbol_text), metrics);
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
        write_int_text(metric_text[index], sizeof(metric_text[index]),
                       metrics[index]);
}

static int rect_contained(RECT viewport, RECT rect) {
    return rect.right > rect.left && rect.bottom > rect.top &&
           rect.left >= viewport.left && rect.right <= viewport.right &&
           rect.top >= viewport.top && rect.bottom <= viewport.bottom;
}

static int visible_inside(RECT viewport, RECT rect, int x, int y) {
    return rect_contained(viewport, rect) && x >= rect.left && x < rect.right &&
           y >= rect.top && y < rect.bottom;
}

void sdl_worldgen_form_layout_build(const UiWorldgenPanelLayout *panel,
                                    SdlWorldgenFormLayout *layout) {
    WorldgenLayout legacy;
    int index;
    if (!layout) return;
    memset(layout, 0, sizeof(*layout));
    if (!panel) return;
    layout->viewport = panel->content_viewport;
    if (panel->tab == UI_WORLDGEN_TAB_HYDROLOGY_REGIONS) {
        layout->initial_input = panel->hydrology.initial_civs_input_frame;
        if (ui_worldgen_control_state_get()->region_category ==
            UI_WORLDGEN_REGION_CUSTOM)
            layout->region_custom_input = panel->hydrology.region_custom_input;
        return;
    }
    if (panel->tab != UI_WORLDGEN_TAB_LEGACY) return;
    ui_worldgen_view_build_legacy_layout(&panel->legacy, &legacy);
    layout->initial_input = legacy.initial_input_frame;
    layout->name_input = legacy.name_input_frame;
    layout->symbol_input = legacy.symbol_input_frame;
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++)
        layout->metric_input[index] = legacy.metric_input_frame[index];
    layout->add_button = legacy.add_button;
    layout->apply_button = legacy.apply_button;
}

UiWorldgenControlTarget sdl_worldgen_form_target_from_field(
    SdlWorldgenField field) {
    if (field == SDL_FORM_INITIAL)
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT, 0);
    if (field == SDL_FORM_REGION_CUSTOM)
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT, 0);
    return ui_worldgen_interaction_target(
        UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, field);
}

SdlWorldgenField sdl_worldgen_form_field_from_target(
    UiWorldgenControlTarget target) {
    if (target.kind == UI_WORLDGEN_CONTROL_INITIAL_CIV_INPUT)
        return SDL_FORM_INITIAL;
    if (target.kind == UI_WORLDGEN_CONTROL_REGION_CUSTOM_INPUT)
        return SDL_FORM_REGION_CUSTOM;
    if (target.kind == UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD)
        return (SdlWorldgenField)target.index;
    return SDL_FORM_NONE;
}

UiWorldgenControlTarget sdl_worldgen_form_hit_test(
    const UiWorldgenPanelLayout *panel, int x, int y) {
    SdlWorldgenFormLayout layout;
    int index;
    sdl_worldgen_form_layout_build(panel, &layout);
    if (visible_inside(layout.viewport, layout.initial_input, x, y))
        return sdl_worldgen_form_target_from_field(SDL_FORM_INITIAL);
    if (visible_inside(layout.viewport, layout.region_custom_input, x, y))
        return sdl_worldgen_form_target_from_field(SDL_FORM_REGION_CUSTOM);
    if (visible_inside(layout.viewport, layout.name_input, x, y))
        return sdl_worldgen_form_target_from_field(SDL_FORM_NAME);
    if (visible_inside(layout.viewport, layout.symbol_input, x, y))
        return sdl_worldgen_form_target_from_field(SDL_FORM_SYMBOL);
    for (index = 0; index < WORLDGEN_CORE_METRIC_COUNT; index++) {
        if (visible_inside(layout.viewport, layout.metric_input[index], x, y))
            return sdl_worldgen_form_target_from_field(
                (SdlWorldgenField)(SDL_FORM_METRIC_BASE + index));
    }
    if (visible_inside(layout.viewport, layout.add_button, x, y))
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_ADD);
    if (visible_inside(layout.viewport, layout.apply_button, x, y))
        return ui_worldgen_interaction_target(
            UI_WORLDGEN_CONTROL_LEGACY_ACTION,
            SDL_WORLDGEN_FORM_ACTION_APPLY);
    return ui_worldgen_interaction_no_target();
}

int sdl_worldgen_form_activate_target(UiWorldgenControlTarget target) {
    if (target.kind != UI_WORLDGEN_CONTROL_LEGACY_ACTION) return 0;
    sdl_worldgen_form_deactivate();
    return add_or_apply(target.index == SDL_WORLDGEN_FORM_ACTION_APPLY);
}

void sdl_worldgen_form_sync_config(void) {
    SdlWorldgenField active = sdl_worldgen_form_active_field();
    if (active != SDL_FORM_INITIAL)
        write_int_text(initial_text, sizeof(initial_text),
            ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_INITIAL_CIV_COUNT));
    if (active != SDL_FORM_REGION_CUSTOM)
        write_int_text(region_custom_text, sizeof(region_custom_text),
            ui_worldgen_config_get_field(UI_WORLDGEN_FIELD_REGION_SIZE));
}

void sdl_worldgen_form_commit_worldgen_inputs(void) {
    sdl_worldgen_form_deactivate();
    sdl_worldgen_form_apply_initial_count();
    if (ui_worldgen_control_state_get()->region_category ==
        UI_WORLDGEN_REGION_CUSTOM) apply_region_custom();
}

const char *sdl_worldgen_form_field_text(SdlWorldgenField field) {
    return sdl_worldgen_form_model_buffer(field, NULL, NULL, NULL);
}
