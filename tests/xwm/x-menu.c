/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * An X menu for tests/protocol/test-popup-animations.c: an override-redirect
 * window of one colour at X,Y, mapped and unmapped COUNT times, UP ms
 * mapped and DOWN ms unmapped, then mapped again unless the last argument
 * is "unmapped", until it is killed.
 *
 *   x-menu X Y WIDTH HEIGHT RRGGBB COUNT UP DOWN [unmapped]
 */

#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <xcb/xcb.h>

static void
sleep_ms(int ms)
{
	struct timespec step = { ms / 1000, (ms % 1000) * 1000000L };

	nanosleep(&step, NULL);
}

int
main(int argc, char **argv)
{
	if (argc < 9) {
		fprintf(stderr,
			"usage: x-menu X Y WIDTH HEIGHT RRGGBB COUNT UP DOWN "
			"[unmapped]\n");
		return 2;
	}
	int x = atoi(argv[1]), y = atoi(argv[2]);
	int width = atoi(argv[3]), height = atoi(argv[4]);
	uint32_t colour = strtoul(argv[5], NULL, 16);
	int count = atoi(argv[6]), up = atoi(argv[7]), down = atoi(argv[8]);
	bool unmapped = argc > 9 && strcmp(argv[9], "unmapped") == 0;
	xcb_connection_t *conn = xcb_connect(NULL, NULL);

	if (xcb_connection_has_error(conn))
		return 1;
	xcb_screen_t *screen =
		xcb_setup_roots_iterator(xcb_get_setup(conn)).data;
	xcb_window_t window = xcb_generate_id(conn);
	uint32_t values[] = { colour, 1 };

	xcb_create_window(conn, XCB_COPY_FROM_PARENT, window, screen->root, x,
			  y, width, height, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
			  screen->root_visual,
			  XCB_CW_BACK_PIXEL | XCB_CW_OVERRIDE_REDIRECT, values);
	for (int i = 0; i < count; i++) {
		xcb_map_window(conn, window);
		xcb_flush(conn);
		sleep_ms(up);
		xcb_unmap_window(conn, window);
		xcb_flush(conn);
		sleep_ms(down);
	}
	if (!unmapped)
		xcb_map_window(conn, window);
	xcb_flush(conn);
	printf("ready\n");
	fflush(stdout);
	for (;;)
		pause();
}
