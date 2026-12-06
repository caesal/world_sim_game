#ifndef WORLD_SIM_GAME_WORLDGEN_H
#define WORLD_SIM_GAME_WORLDGEN_H

#include "world/world_gen.h"

#include "platform/platform_types.h"

typedef struct {
    void *context;
    void (*present_progress)(void *context);
    void (*request_redraw)(void *context);
    int (*prewarm_published)(void *context);
    void (*after_worldgen_ready)(void *context);
} GameWorldgenPresentationHost;

WorldGenConfig game_world_gen_config_from_globals(void);
uint64_t game_worldgen_retained_identity_hash(void);
void game_worldgen_validation_set_next_seed(const unsigned int *seed);
void game_clear_world_tiles(void);
int game_request_new_world_with_host(
    const GameWorldgenPresentationHost *host);
void game_request_new_world_with_progress(HWND hwnd);
int game_worldgen_publish_and_prewarm_with_host(
    const GameWorldgenPresentationHost *host);
int game_worldgen_publish_and_prewarm(HWND hwnd);
int game_worldgen_service_pending_presentation(void);
int game_worldgen_snapshot_publish_pending(void);

#endif
