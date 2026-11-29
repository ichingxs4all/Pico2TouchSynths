/* SPDX-License-Identifier: GPL-3.0-only
 * The port's engine.c against drone.c as the FM-1's host tests build it: built twice by run.sh, the outputs compared. */
#define OM_HOST 1
#include <stdio.h>
#include "drone.h"
int main(void)
{
    static int32_t b[512];
    dr_init();
    dr_play(1);
    for (int i = 0; i < 172 * 20; i++) {
        if (i == 400) dr_set(P_FEEDBACK, 60);
        if (i == 800) { dr_set(P_XMOD, DR_XMOD_FM); dr_set(P_AGE, 50); }
        if (i == 1600) dr_set(P_REV_TYPE, 4);
        if (i == 2400) { dr_gesture(DR_G_STUTTER, 800); dr_set(P_DLY_TYPE, 5); }
        dr_render(b, 256, 3000);
        fwrite(b, 1, sizeof b, stdout);
    }
    return 0;
}
