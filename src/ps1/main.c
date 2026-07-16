#include "p3_input.h"
#include "p3_pad_script.h"
#include "p3_ps1_audio.h"
#include "p3_ps1_input.h"
#include "p3_ps1_music.h"
#include "p3_ps1_renderer.h"
#include "p3_render.h"
#include "p3_runner_shell.h"
#include "p3_version.h"

#include <stdio.h>

/*
 * pspsps boots into the zoomies front-end: title -> menu -> options / high
 * scores, then the runner (auto-run right, Cross to jump, fidelity is the health
 * bar), with Start to pause and a results screen. The sim advances one tick per
 * rendered NTSC field (60 Hz), matching SIM_DT.
 *
 * World art renders from procedural primitives. Period cabinets and event
 * takeover cards are resident textures uploaded once at boot; gameplay never
 * uploads them. Music streams from one interleaved CD-XA file whose channels
 * follow the graphics fidelity ladder.
 */
int main(void)
{
    P3Ps1Audio audio;
    P3Ps1Music music;
    P3Ps1Renderer renderer;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render_list;
    P3RunnerShell shell;

    printf("PSPSPS zoomies boot %s\n", p3_version_string());

    p3_ps1_renderer_init(&renderer, 0);
    p3_ps1_audio_init(&audio);
    p3_ps1_audio_upload(&audio);
    p3_ps1_music_init(&music);
    p3_ps1_input_init();
    p3_pad_script_init();
    p3_runner_shell_init(&shell);

    for (;;) {
        if (p3_pad_script_active()) {
            /* Headless harness: scripted input drives the front-end. */
            p3_input_update(&input, p3_pad_script_tick());
        } else {
            p3_ps1_input_read(&input);
        }
        p3_runner_shell_step(&shell, &input);
        /* Key the source-era event before a same-field XA filter command can
         * wait on the CD controller. Ducking then gives the short cue room. */
        p3_ps1_audio_play_list(&audio, &shell.audio);
        p3_ps1_music_set_takeover_duck(
            &music, shell.takeover_kind != P3_RENDER_EFFECT_NONE
        );
        p3_ps1_music_update_for_fidelity(
            &music,
            p3_ps1_music_fidelity_for_shell_state(shell.state, shell.runner.fidelity)
        );
        p3_runner_shell_build_render_list(&shell, &render_list, renderer.frame_counter);
        p3_ps1_renderer_render(&renderer, &render_list);
    }

    return 0;
}
