#include "render/render_world_static_prewarm.h"

static RenderWorldStaticPrewarmStats stats;

int render_world_static_prewarm_layout(HDC hdc, RECT client, MapLayout layout,
                                       int zoom_percent,
                                       const RenderSnapshot *snapshot) {
    (void)hdc;
    (void)client;
    (void)layout;
    (void)zoom_percent;
    (void)snapshot;
    stats.attempts++;
    stats.completions++;
    return 1;
}

int render_world_static_prewarm_from_published(HWND hwnd) {
    (void)hwnd;
    stats.requests++;
    stats.attempts++;
    stats.completions++;
    return 1;
}

const RenderWorldStaticPrewarmStats *render_world_static_prewarm_stats(void) {
    return &stats;
}
