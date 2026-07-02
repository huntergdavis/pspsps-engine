#include "p3_input.h"
#include "p3_ps1_assets.h"
#include "p3_ps1_audio.h"
#include "p3_ps1_cd.h"
#include "p3_ps1_input.h"
#include "p3_ps1_level.h"
#include "p3_ps1_renderer.h"
#include "p3_ps1_storage.h"
#include "p3_render.h"
#include "p3_shell.h"
#include "p3_storage.h"
#include "p3_version.h"

#include <stdio.h>

int main(void)
{
    P3Ps1Renderer renderer;
    P3Ps1Assets assets;
    P3Ps1Audio audio;
    P3Ps1CdProbe cd_probe;
    P3Ps1Storage ps1_storage;
    P3Storage storage;
    P3Level level;
    P3Shell shell;
    P3DebugStats debug_stats = {0u, 0u, 0u};
    P3Input input = {0u, 0u, 0u};
    P3RenderList render_list;
    P3AudioList audio_list;

    printf("PSPSPS boot %s\n", p3_version_string());

    p3_ps1_storage_init(&ps1_storage);
    storage = p3_ps1_storage_as_storage(&ps1_storage);
    p3_shell_init_with_storage(&shell, &storage);
    p3_ps1_assets_init(&assets);
    p3_ps1_renderer_init(&renderer, &assets);
    p3_ps1_audio_init(&audio);
    p3_ps1_audio_upload(&audio);
    p3_ps1_cd_probe_init(&cd_probe);
    (void)p3_ps1_cd_probe_bundles(&cd_probe);
    if (!p3_ps1_assets_load_from_cd(&assets)) {
        printf("P2D sprite chunks unavailable; primitive fallback\n");
    }
    if (p3_ps1_level_load_from_cd(&level)) {
        p3_shell_set_level(&shell, &level);
    } else {
        printf("LEVEL001 unavailable; tiny scene fallback\n");
    }
    p3_ps1_assets_upload(&assets);
    p3_ps1_input_init();

    for (;;) {
        p3_ps1_input_read(&input);
        p3_shell_step(&shell, &input);
        p3_shell_build_audio_list(&shell, &audio_list);
        p3_ps1_audio_play_list(&audio, &audio_list);
        debug_stats.vram_pages_used = assets.sprites_uploaded != 0u ? 1u : 0u;
        p3_shell_set_debug_stats(&shell, &debug_stats);
        p3_shell_build_render_list(&shell, &render_list);
        p3_ps1_renderer_render(&renderer, &render_list);
    }

    return 0;
}
