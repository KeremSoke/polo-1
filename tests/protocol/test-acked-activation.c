/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A window that acks a deactivating configure without committing, as
 * Chromium does while minimised, still gets the activating configure when it
 * is focused again or restored from the task bar (issue #74).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "harness.h"
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

struct toplevel {
	struct zwlr_foreign_toplevel_handle_v1 *handle;
	char title[64];
};

static struct zwlr_foreign_toplevel_manager_v1 *manager;
static struct toplevel toplevels[16];
static int n_toplevels;

static void
handle_title(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
	     const char *title)
{
	struct toplevel *t = data;

	snprintf(t->title, sizeof t->title, "%s", title);
}

static void
handle_app_id(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
	      const char *app_id)
{
}

static void
handle_output(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
	      struct wl_output *output)
{
}

static void
handle_state(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
	     struct wl_array *state)
{
}

static void
handle_noop(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle)
{
}

static void
handle_parent(void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
	      struct zwlr_foreign_toplevel_handle_v1 *parent)
{
}

static const struct zwlr_foreign_toplevel_handle_v1_listener handle_listener = {
	handle_title, handle_app_id, handle_output, handle_output,
	handle_state, handle_noop,   handle_noop,   handle_parent,
};

static void
manager_toplevel(void *data, struct zwlr_foreign_toplevel_manager_v1 *m,
		 struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	CHECK(n_toplevels < 16, "too many toplevels");
	struct toplevel *t = &toplevels[n_toplevels++];

	t->handle = handle;
	zwlr_foreign_toplevel_handle_v1_add_listener(handle, &handle_listener,
						     t);
}

static void
manager_finished(void *data, struct zwlr_foreign_toplevel_manager_v1 *m)
{
}

static const struct zwlr_foreign_toplevel_manager_v1_listener
	manager_listener = {
		manager_toplevel,
		manager_finished,
	};

static void
registry_global(void *data, struct wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version)
{
	if (strcmp(interface,
		   zwlr_foreign_toplevel_manager_v1_interface.name) == 0) {
		manager = wl_registry_bind(
			registry, name,
			&zwlr_foreign_toplevel_manager_v1_interface, 3);
		zwlr_foreign_toplevel_manager_v1_add_listener(
			manager, &manager_listener, NULL);
	}
}

static void
registry_remove(void *data, struct wl_registry *registry, uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	registry_global,
	registry_remove,
};

static void
pause_ms(struct harness *h, int ms)
{
	struct timespec step = { 0, 10 * 1000000L };

	for (int i = 0; i < ms / 10; i++) {
		harness_roundtrip(h);
		nanosleep(&step, NULL);
	}
}

static struct zwlr_foreign_toplevel_handle_v1 *
handle_for(const char *title)
{
	for (int i = 0; i < n_toplevels; i++)
		if (strcmp(toplevels[i].title, title) == 0)
			return toplevels[i].handle;
	CHECK(false, "no task-bar handle for %s", title);
	return NULL;
}

static void
wait_deactivated(struct harness *h, struct harness_window *w, const char *when)
{
	for (int i = 0; i < 100 && w->xdg_activated; i++)
		pause_ms(h, 10);
	CHECK(!w->xdg_activated, "%s: the browser was not deactivated", when);
}

static void
check_activated(struct harness *h, struct harness_window *w, const char *when)
{
	int before = w->activated_configures;

	for (int i = 0; i < 100 && w->activated_configures == before; i++)
		pause_ms(h, 10);
	CHECK(harness_window_info(w)->focused, "%s: the browser is not focused",
	      when);
	CHECK(w->activated_configures > before,
	      "%s: the browser got focus but no activated configure, so it "
	      "still thinks it is inactive",
	      when);
	CHECK(w->xdg_activated, "%s: the last configure is not activated",
	      when);
}

int
main(int argc, char **argv)
{
	struct harness *h = harness_start(argc, argv);
	struct wl_registry *registry = wl_display_get_registry(h->display);

	wl_registry_add_listener(registry, &registry_listener, NULL);
	harness_roundtrip(h);

	struct harness_window *browser =
		harness_window_create(h, 400, 300, "browser");
	pause_ms(h, 100);
	CHECK(browser->xdg_activated, "the new browser was not activated");
	harness_wait_frame(h, browser->surface);

	struct harness_window *other =
		harness_window_create(h, 300, 200, "other");
	wait_deactivated(h, browser, "another window opened");
	harness_roundtrip(h);
	harness_roundtrip(h);

	zwlr_foreign_toplevel_handle_v1_activate(handle_for("browser"),
						 h->seat);
	check_activated(h, browser, "focused from the task bar");

	harness_wait_frame(h, browser->surface);
	xdg_toplevel_set_minimized(browser->xdg_toplevel);
	wait_deactivated(h, browser, "minimised");
	CHECK(harness_window_info(other)->focused,
	      "the other window did not take focus");

	zwlr_foreign_toplevel_handle_v1_activate(handle_for("browser"),
						 h->seat);
	check_activated(h, browser, "restored from the task bar");

	for (int i = 0; i < n_toplevels; i++)
		zwlr_foreign_toplevel_handle_v1_destroy(toplevels[i].handle);
	zwlr_foreign_toplevel_manager_v1_destroy(manager);
	wl_registry_destroy(registry);
	harness_window_destroy(other);
	harness_window_destroy(browser);
	CHECK(harness_stop(h) == 0, "polo did not stop cleanly");
	return 0;
}
