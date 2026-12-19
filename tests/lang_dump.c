/* SPDX-License-Identifier: MPL-2.0
 * Reads grids (20 rows each, a line "~" after each), runs 48 frames, prints every frame's grid hash and events. */
#include <stdio.h>
#include <string.h>
#include "../app/core/kosatka.h"
int main(void)
{
    static orca_t o;
    char line[128], buf[2048] = "";
    while (fgets(line, sizeof line, stdin)) {
        if (line[0] == '~') {
            orca_load(&o, buf);
            o.rng = 12345;
            for (int f = 0; f < 48; f++) {
                uint32_t h = 2166136261u;
                orca_step(&o);
                for (int i = 0; i < KOS_CELLS; i++)
                    h = (h ^ (uint8_t)o.g[i]) * 16777619u;
                printf("%08x", h);
                for (uint32_t i = 0; i < o.nev; i++)
                    printf(" %d,%d,%d,%d,%d", o.ev[i].kind, o.ev[i].ch, o.ev[i].a, o.ev[i].b, o.ev[i].len);
                printf("\n");
            }
            buf[0] = 0;
        } else
            strcat(buf, line);
    }
    return 0;
}
