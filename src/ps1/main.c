#include "p3_version.h"

#include <psxapi.h>
#include <psxgpu.h>
#include <stdio.h>

int main(void)
{
    ResetGraph(0);
    printf("PSPSPS boot %s\n", p3_version_string());

    for (;;) {
        VSync(0);
    }

    return 0;
}
