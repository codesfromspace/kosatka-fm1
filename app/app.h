/* SPDX-License-Identifier: MPL-2.0
 * Kosatka on fm1-base: the app's half of the contract with the platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "KOSATKA"
#define APP_SPLASH_RGB RGB(244, 112, 42)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 20u)       /* one row of the grid, zoomed */

/* the store: three pairs of 4 KiB sectors, as in fm1-base's template */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_SLOTS, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
