#include "platform/sdl_worldgen_interaction_probe_render_followup.h"

#ifdef _WIN32

void sdl_worldgen_interaction_probe_render_followup_run(
    int *checks, int *failures) {
    (void)checks;
    (void)failures;
}

#else

#include "core/game_state.h"
#include "core/render_snapshot.h"
#include "core/worldgen_fault_injection.h"
#include "game/game_worldgen.h"
#include "platform/sdl_input.h"
#include "platform/sdl_render_map_texture.h"
#include "platform/sdl_world.h"
#include "platform/sdl_worldgen_form.h"
#include "platform/sdl_worldgen_input.h"
#include "platform/sdl_worldgen_interaction_probe_targets.h"
#include "platform/sdl_worldgen_probe_harness.h"
#include "sim/civilization_metrics.h"
#include "sim/regions.h"
#include "ui/color_picker.h"
#include "ui/pause_menu.h"
#include "ui/ui_layout.h"
#include "ui/ui_worldgen_command_core.h"
#include "ui/ui_worldgen_interaction.h"
#include "ui/ui_worldgen_view.h"
#include "world/world_physical_state.h"
#include "world/terrain_query.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void record(const char *name, int pass,
                   int *checks, int *failures) {
    (*checks)++;
    if (!pass) (*failures)++;
    printf("check\trender_followup_%s\t%s\n",
           name, pass ? "PASS" : "FAIL");
}

static void reset_ui(SdlWorldgenProbeHarness *harness) {
    panel_tab = PANEL_WORLD;
    side_panel_collapsed = 0;
    side_panel_w = DEFAULT_SIDE_PANEL_W;
    side_panel_expanded_w = DEFAULT_SIDE_PANEL_W;
    pause_menu_open = 0;
    if (color_picker_active()) color_picker_close();
    ui_map_view_reset();
    ui_side_panel_apply_state(harness->client);
    sdl_worldgen_input_initialize();
    sdl_worldgen_input_bind_runtime(&harness->progress, &harness->text);
    sdl_worldgen_input_set_generate_hook_for_tests(NULL);
}

static uint64_t backbuffer_hash(SDL_Renderer *renderer) {
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    uint64_t hash = UINT64_C(1469598103934665603);
    int y;
    if (!surface) return 0;
    for (y = 0; y < surface->h; y++) {
        const unsigned char *row =
            (const unsigned char *)surface->pixels + y * surface->pitch;
        int x;
        for (x = 0; x < surface->pitch; x++) {
            hash ^= row[x];
            hash *= UINT64_C(1099511628211);
        }
    }
    SDL_DestroySurface(surface);
    return hash;
}

static void dispatch_right(SdlWorldgenProbeHarness *harness,
                           Uint32 type, int x, int y) {
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.button.windowID = SDL_GetWindowID(harness->window);
    event.button.button = SDL_BUTTON_RIGHT;
    event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.x = (float)x;
    event.button.y = (float)y;
    sdl_input_handle_event(
        &event, harness->window, &harness->map, &harness->quit);
}

static void ordinary_draw_retry(SdlWorldgenProbeHarness *harness,
                                int *checks, int *failures) {
    SdlRenderMapTextureDiagnostics diagnostics;
    UiWorldgenCommandDiagnostics command;
    const RenderSnapshot *snapshot;
    SDL_Texture *retained;
    SdlRenderDrawResult failed;
    SdlRenderDrawResult retried;
    uint64_t before_pixels;
    uint64_t failed_pixels;
    uint64_t identity;
    unsigned int revision;
    int physical_revision;
    int civs_before;
    int old_mode;
    int old_w;
    int old_h;

    reset_ui(harness);
    sdl_world_generate_default(6, MAP_SIZE_SMALL);
    display_mode = DISPLAY_POLITICAL;
    sdl_render_invalidate_map(&harness->map);
    record("ordinary_draw_baseline",
           sdl_render_draw_backbuffer(
               &harness->map, harness->renderer, &harness->text,
               1280, 820, display_mode, 0, 1) ==
               SDL_RENDER_DRAW_PRESENTED,
           checks, failures);
    retained = harness->map.map_texture;
    old_mode = harness->map.texture_mode;
    old_w = harness->map.texture_w;
    old_h = harness->map.texture_h;
    before_pixels = backbuffer_hash(harness->renderer);
    identity = game_worldgen_retained_identity_hash();
    physical_revision = world_physical_state_revision();
    civs_before = civ_count;
    revision = render_snapshot_revision();
    ui_worldgen_command_core_reset_diagnostics();
    sdl_render_map_texture_reset_diagnostics();
    sdl_render_invalidate_map(&harness->map);
    sdl_render_map_texture_validation_fail_next_builds(1);
    failed = sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_CLIMATE, 0, 1);
    failed_pixels = backbuffer_hash(harness->renderer);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    ui_worldgen_command_core_get_diagnostics(&command);
    record("ordinary_draw_failure_retryable", failed ==
               SDL_RENDER_DRAW_RETRYABLE_MAP &&
           harness->map.map_texture == retained && harness->map.dirty &&
           harness->map.texture_mode == old_mode &&
           harness->map.texture_w == old_w && harness->map.texture_h == old_h &&
           before_pixels && failed_pixels == before_pixels &&
           diagnostics.failed_builds == 1 &&
           diagnostics.successful_builds == 0 &&
           command.generator_calls == 0 &&
           identity == game_worldgen_retained_identity_hash() &&
           physical_revision == world_physical_state_revision() &&
           civs_before == civ_count && revision == render_snapshot_revision(),
           checks, failures);
    retried = sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_CLIMATE, 0, 1);
    snapshot = render_snapshot_acquire();
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("ordinary_draw_later_frame_commits", retried ==
               SDL_RENDER_DRAW_PRESENTED && snapshot &&
           sdl_render_map_texture_is_current(
               &harness->map, snapshot, DISPLAY_CLIMATE) &&
           diagnostics.failed_builds == 1 &&
           diagnostics.successful_builds == 1 &&
           diagnostics.tile_visits ==
               (uint64_t)snapshot->map_w * (uint64_t)snapshot->map_h &&
           identity == game_worldgen_retained_identity_hash() &&
           physical_revision == world_physical_state_revision() &&
           civs_before == civ_count,
           checks, failures);
    render_snapshot_release(snapshot);
}

static void camera_and_cache_keys(SdlWorldgenProbeHarness *harness,
                                  int *checks, int *failures) {
    SdlRenderMapTextureDiagnostics diagnostics;
    const RenderSnapshot *snapshot;
    RECT viewport = get_map_viewport_rect(harness->client);
    int x = (viewport.left + viewport.right) / 2;
    int y = (viewport.top + viewport.bottom) / 2;
    int draws = 0;
    int index;
    int start_zoom;
    int start_x;
    int start_y;
    uint64_t area;

    ui_map_view_reset();
    start_zoom = map_zoom_percent;
    start_x = map_offset_x;
    start_y = map_offset_y;
    sdl_render_map_texture_reset_diagnostics();
    for (index = 0; index < 5; index++) {
        sdl_worldgen_probe_dispatch_wheel(harness, x, y, 1.0f);
        draws += sdl_render_draw_backbuffer(
            &harness->map, harness->renderer, &harness->text,
            1280, 820, DISPLAY_CLIMATE, 0, 1) ==
            SDL_RENDER_DRAW_PRESENTED;
    }
    dispatch_right(harness, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    for (index = 0; index < 5; index++) {
        sdl_worldgen_probe_dispatch_motion(
            harness, x + 12 * (index + 1), y + 7 * (index + 1));
        draws += sdl_render_draw_backbuffer(
            &harness->map, harness->renderer, &harness->text,
            1280, 820, DISPLAY_CLIMATE, 0, 1) ==
            SDL_RENDER_DRAW_PRESENTED;
    }
    dispatch_right(harness, SDL_EVENT_MOUSE_BUTTON_UP, x + 60, y + 35);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("camera_reuses_texture", draws == 10 &&
           map_zoom_percent != start_zoom &&
           (map_offset_x != start_x || map_offset_y != start_y) &&
           diagnostics.ensure_calls == 10 && diagnostics.cache_hits == 10 &&
           diagnostics.build_attempts == 0 &&
           diagnostics.successful_builds == 0 &&
           diagnostics.tile_visits == 0,
           checks, failures);

    snapshot = render_snapshot_acquire();
    area = snapshot ?
        (uint64_t)snapshot->map_w * (uint64_t)snapshot->map_h : 0;
    render_snapshot_release(snapshot);
    sdl_render_map_texture_reset_diagnostics();
    sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_POLITICAL, 0, 1);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("mode_key_rebuilds", diagnostics.successful_builds == 1 &&
           diagnostics.tile_visits == area, checks, failures);
    sdl_render_invalidate_map(&harness->map);
    sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_POLITICAL, 0, 1);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("dirty_key_rebuilds", diagnostics.successful_builds == 2 &&
           diagnostics.tile_visits == area * 2, checks, failures);
    render_snapshot_publish_from_live_state();
    sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_POLITICAL, 0, 1);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("revision_key_rebuilds", diagnostics.successful_builds == 3 &&
           diagnostics.tile_visits == area * 3, checks, failures);
    harness->map.texture_w--;
    sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        1280, 820, DISPLAY_POLITICAL, 0, 1);
    sdl_render_map_texture_get_diagnostics(&diagnostics);
    record("dimension_key_rebuilds", diagnostics.successful_builds == 4 &&
           diagnostics.tile_visits == area * 4, checks, failures);
}

static int draw_form_background(SdlWorldgenProbeHarness *harness, RECT field) {
    SDL_Rect point = {field.right - 7, field.top + 5, 1, 1};
    SDL_Surface *surface;
    Uint8 r, g, b, a;
    int result;
    if (sdl_render_draw_backbuffer(
            &harness->map, harness->renderer, &harness->text,
            harness->client.right, harness->client.bottom,
            DISPLAY_POLITICAL, 0, 1) != SDL_RENDER_DRAW_PRESENTED) return -1;
    surface = SDL_RenderReadPixels(harness->renderer, &point);
    if (!surface) return -1;
    result = SDL_ReadSurfacePixel(surface, 0, 0, &r, &g, &b, &a)
        ? (r == 32 && g == 39 && b == 43) : -1;
    SDL_DestroySurface(surface);
    return result;
}

static void modal_hides_legacy_form(SdlWorldgenProbeHarness *harness,
                                    int *checks, int *failures) {
    RECT name;
    int visible;
    int modal;
    int restored;
    reset_ui(harness);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    if (!sdl_worldgen_probe_dispatch_target(harness,
            ui_worldgen_interaction_target(
                UI_WORLDGEN_CONTROL_LEGACY_FORM_FIELD, SDL_FORM_NAME), &name)) {
        record("color_picker_visible_name_target", 0, checks, failures);
        return;
    }
    sdl_worldgen_probe_dispatch_text(harness, "Test Name");
    sdl_worldgen_input_deactivate(harness->window, harness->client);
    visible = draw_form_background(harness, name);
    color_picker_open_setup(COLOR32_RGB(126, 145, 192));
    modal = draw_form_background(harness, name);
    color_picker_close();
    restored = draw_form_background(harness, name);
    printf("metric\tcolor_picker_field_background\tvisible=%d modal=%d restored=%d\n",
           visible, modal, restored);
    record("color_picker_hides_legacy_form",
           visible == 1 && modal == 0 && restored == 1,
           checks, failures);
}

typedef struct {
    char name[NAME_LEN];
    char symbol;
    Color32 color;
    int metrics[WORLDGEN_CORE_METRIC_COUNT];
} CivDraft;

static CivDraft read_form(void) {
    CivDraft value;
    int i;
    snprintf(value.name, sizeof(value.name), "%s",
             sdl_worldgen_form_field_text(SDL_FORM_NAME));
    value.symbol = sdl_worldgen_form_field_text(SDL_FORM_SYMBOL)[0];
    value.color = selected_civ_color;
    for (i = 0; i < WORLDGEN_CORE_METRIC_COUNT; i++)
        value.metrics[i] = atoi(sdl_worldgen_form_field_text(
            (SdlWorldgenField)(SDL_FORM_METRIC_BASE + i)));
    return value;
}

static CivDraft read_civ(int id, int *uid) {
    CivDraft value = {0};
    const RenderSnapshot *snapshot = render_snapshot_acquire();
    if (snapshot && id >= 0 && id < snapshot->civ_count &&
        snapshot->civs[id].alive) {
        const SnapshotCiv *civ = &snapshot->civs[id];
        snprintf(value.name, sizeof(value.name), "%s", civ->name_en);
        value.symbol = civ->symbol;
        value.color = civ->color;
        value.metrics[WORLDGEN_METRIC_MILITARY] = civ->military;
        value.metrics[WORLDGEN_METRIC_LOGISTICS] = civ->logistics;
        value.metrics[WORLDGEN_METRIC_GOVERNANCE] = civ->governance;
        value.metrics[WORLDGEN_METRIC_COHESION] = civ->cohesion;
        value.metrics[WORLDGEN_METRIC_PRODUCTION] = civ->production;
        value.metrics[WORLDGEN_METRIC_COMMERCE] = civ->commerce;
        value.metrics[WORLDGEN_METRIC_INNOVATION] = civ->innovation;
        if (uid) *uid = civ->uid;
    }
    render_snapshot_release(snapshot);
    return value;
}

static int same_draft(CivDraft a, CivDraft b) {
    return strcmp(a.name, b.name) == 0 && a.symbol == b.symbol &&
           a.color == b.color && memcmp(a.metrics, b.metrics, sizeof(a.metrics)) == 0;
}

static int draw_legacy(SdlWorldgenProbeHarness *harness) {
    return sdl_render_draw_backbuffer(
        &harness->map, harness->renderer, &harness->text,
        harness->client.right, harness->client.bottom,
        DISPLAY_POLITICAL, 0, 1) == SDL_RENDER_DRAW_PRESENTED;
}

static int click_legacy(SdlWorldgenProbeHarness *harness,
                        UiWorldgenControlKind kind, int index) {
    return sdl_worldgen_probe_dispatch_target(
        harness, ui_worldgen_interaction_target(kind, index), NULL);
}

static void expect_birth_bonuses(CivDraft *draft, int x, int y) {
    Civilization civ = {0};
    int *m = draft->metrics;
    apply_civilization_core_metrics(
        &civ, m[WORLDGEN_METRIC_GOVERNANCE], m[WORLDGEN_METRIC_COHESION],
        m[WORLDGEN_METRIC_PRODUCTION], m[WORLDGEN_METRIC_MILITARY],
        m[WORLDGEN_METRIC_COMMERCE], m[WORLDGEN_METRIC_LOGISTICS],
        m[WORLDGEN_METRIC_INNOVATION], tile_stats(x, y), 1);
    m[WORLDGEN_METRIC_MILITARY] = civ.military;
    m[WORLDGEN_METRIC_LOGISTICS] = civ.logistics;
    m[WORLDGEN_METRIC_GOVERNANCE] = civ.governance;
    m[WORLDGEN_METRIC_COHESION] = civ.cohesion;
    m[WORLDGEN_METRIC_PRODUCTION] = civ.production;
    m[WORLDGEN_METRIC_COMMERCE] = civ.commerce;
    m[WORLDGEN_METRIC_INNOVATION] = civ.innovation;
}

static void random_draft_commit(SdlWorldgenProbeHarness *harness, int apply,
                                int *checks, int *failures) {
    CivDraft old, draft, actual;
    int old_id = apply ? 0 : -1;
    int old_count = civ_count;
    int old_uid = -1, actual_uid = -1;
    int clicked, framed, survived, published, region;
    selected_civ = old_id;
    selected_x = selected_y = -1;
    framed = draw_legacy(harness);
    old = read_civ(old_id, &old_uid);
    actual = read_form();
    record(apply ? "apply_form_synchronized" : "add_form_synchronized",
           framed && (apply ? same_draft(actual, old) :
                                strcmp(actual.name, "New Realm") == 0),
           checks, failures);
    clicked = click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    draft = read_form();
    record(apply ? "apply_random_changes_draft_only" : "add_random_changes_draft_only",
           clicked && !same_draft(actual, draft) && actual.color != draft.color &&
           civ_count == old_count && selected_civ == old_id &&
           (!apply || same_draft(old, read_civ(old_id, NULL))),
           checks, failures);
    framed = draw_legacy(harness);
    survived = same_draft(draft, read_form());
    framed &= draw_legacy(harness);
    survived &= same_draft(draft, read_form());
    published = render_snapshot_publish_from_live_state_throttled(1);
    framed &= draw_legacy(harness);
    record(apply ? "selected_draft_survives_frames" : "unselected_draft_survives_frames",
           framed && survived && published && same_draft(draft, read_form()) &&
           (apply ? same_draft(old, read_civ(old_id, NULL)) : civ_count == old_count),
           checks, failures);

    if (!apply) {
        if (!regions_select_spawn_region(-1, -1, &region, &selected_x, &selected_y)) {
            record("add_fixture_has_unowned_cradle", 0, checks, failures);
            return;
        }
        expect_birth_bonuses(&draft, selected_x, selected_y);
    }
    clicked = click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_ACTION,
                           apply ? SDL_WORLDGEN_FORM_ACTION_APPLY :
                                   SDL_WORLDGEN_FORM_ACTION_ADD);
    framed = draw_legacy(harness);
    actual = read_civ(selected_civ, &actual_uid);
    record(apply ? "apply_commits_exact_draft_same_uid" : "add_commits_exact_draft_new_uid",
           clicked && framed && same_draft(actual, draft) &&
           same_draft(read_form(), actual) && civ_count == old_count + !apply &&
           (apply ? (selected_civ == old_id && actual_uid == old_uid) :
                    (selected_civ == old_count && actual_uid > 0)),
           checks, failures);
}

static void random_draft_lifetime(SdlWorldgenProbeHarness *harness,
                                  int *checks, int *failures) {
    CivDraft draft;
    int old_uid = -1, new_uid = -1, framed, clicked, generated;
    int language = ui_language;
    reset_ui(harness);
    ui_language = UI_LANG_EN;
    sdl_world_generate_default(6, MAP_SIZE_SMALL);
    ui_worldgen_control_state_set_tab(UI_WORLDGEN_TAB_LEGACY);
    random_draft_commit(harness, 1, checks, failures);
    random_draft_commit(harness, 0, checks, failures);

    selected_civ = 0;
    draw_legacy(harness);
    click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    selected_civ = 1;
    framed = draw_legacy(harness);
    record("draft_reloads_on_real_selection",
           framed && same_draft(read_form(), read_civ(1, NULL)), checks, failures);

    clicked = click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    draft = read_form();
    worldgen_fault_injection_arm(WORLDGEN_FAULT_PREPARE_ALLOCATION, 1, 1);
    generated = sdl_worldgen_input_generate(harness->window, &harness->map, harness->client);
    worldgen_fault_injection_clear();
    framed = draw_legacy(harness);
    record("draft_survives_failed_generate", clicked && !generated &&
           framed && same_draft(draft, read_form()), checks, failures);

    clicked = click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    draft = read_form();
    generated = sdl_worldgen_input_generate(harness->window, &harness->map, harness->client);
    record("successful_generate_discards_draft_before_frame", clicked &&
           generated && selected_civ == -1 && !same_draft(draft, read_form()) &&
           draft.color != read_form().color, checks, failures);

    selected_civ = 0;
    draw_legacy(harness);
    read_civ(0, &old_uid);
    click_legacy(harness, UI_WORLDGEN_CONTROL_LEGACY_RANDOM, 2);
    draft = read_form();
    sdl_world_generate_default(6, MAP_SIZE_SMALL);
    selected_civ = 0;
    framed = draw_legacy(harness);
    {
        CivDraft new_civ = read_civ(0, &new_uid);
        record("replacement_reloads_even_when_uid_reused", framed && old_uid > 0 &&
               old_uid == new_uid && !same_draft(draft, read_form()) &&
               same_draft(read_form(), new_civ), checks, failures);
    }
    ui_language = language;
}

void sdl_worldgen_interaction_probe_render_followup_run(
    int *checks, int *failures) {
    SdlWorldgenProbeHarness harness;
    if (!checks || !failures) return;
    if (!sdl_worldgen_probe_harness_init(&harness, 1280, 820)) {
        record("harness_init", 0, checks, failures);
        return;
    }
    ordinary_draw_retry(&harness, checks, failures);
    camera_and_cache_keys(&harness, checks, failures);
    modal_hides_legacy_form(&harness, checks, failures);
    random_draft_lifetime(&harness, checks, failures);
    sdl_render_map_texture_validation_fail_next_builds(0);
    sdl_worldgen_probe_harness_shutdown(&harness);
}

#endif
