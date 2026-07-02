#include "p3_input.h"
#include "p3_ps1_assets.h"
#include "p3_ps1_input.h"
#include "p3_ps1_renderer.h"
#include "p3_render.h"
#include "p3_shell.h"
#include "p3_version.h"

#include <stdio.h>

int main(void)
{
    P3Ps1Renderer renderer;
    P3Ps1Assets assets;
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};
    P3RenderList render_list;

    printf("PSPSPS boot %s\n", p3_version_string());

    p3_shell_init(&shell);
    p3_ps1_assets_init(&assets);
    p3_ps1_renderer_init(&renderer, &assets);
    p3_ps1_assets_upload(&assets);
    p3_ps1_input_init();

    for (;;) {
        p3_ps1_input_read(&input);
        p3_shell_step(&shell, &input);
        p3_shell_build_render_list(&shell, &render_list);
        p3_ps1_renderer_render(&renderer, &render_list);
    }

    return 0;
}
