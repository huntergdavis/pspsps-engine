#include "p3_input.h"
#include "p3_ps1_assets.h"
#include "p3_ps1_cd.h"
#include "p3_ps1_input.h"
#include "p3_ps1_renderer.h"
#include "p3_render.h"
#include "p3_runner.h"
#include "p3_runner_render.h"
#include "p3_version.h"

#include <stdio.h>

/*
 * pspsps boots straight into the zoomies runner: auto-run right, Cross to jump,
 * fidelity is the health bar. It starts on the bespoke tutorial "level 1" (flat
 * intro with power-downs then power-ups, then a short jumping section); Cross
 * restarts it after a run ends. The sim advances one tick per rendered NTSC
 * field (60 Hz), matching SIM_DT.
 */
int main(void)
{
    P3Ps1Renderer renderer;
    P3Ps1Assets assets;
    P3Ps1CdProbe cd_probe;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render_list;
    P3Runner runner;

    printf("PSPSPS zoomies boot %s\n", p3_version_string());

    p3_ps1_assets_init(&assets);
    p3_ps1_renderer_init(&renderer, &assets);
    p3_ps1_cd_probe_init(&cd_probe);
    (void)p3_ps1_cd_probe_bundles(&cd_probe);
    if (!p3_ps1_assets_load_from_cd(&assets)) {
        printf("P2D sprite chunks unavailable; primitive fallback\n");
    }
    p3_ps1_assets_upload(&assets);
    p3_ps1_input_init();

    p3_runner_init_level1(&runner, P3_RUN_STANDARD);

    for (;;) {
        p3_ps1_input_read(&input);

        if (runner.outcome == P3_RUN_RUNNING) {
            P3RunInput ri;
            ri.jump_pressed = (input.pressed & P3_BUTTON_CROSS) != 0u ? 1u : 0u;
            ri.jump_held = (input.held & P3_BUTTON_CROSS) != 0u ? 1u : 0u;
            ri.down_held = (input.held & P3_BUTTON_DOWN) != 0u ? 1u : 0u;
            p3_runner_step(&runner, &ri);
        } else if ((input.pressed & P3_BUTTON_CROSS) != 0u) {
            p3_runner_init_level1(&runner, P3_RUN_STANDARD);
        }

        p3_runner_build_render_list(&runner, &render_list, renderer.frame_counter);
        p3_ps1_renderer_render(&renderer, &render_list);
    }

    return 0;
}
