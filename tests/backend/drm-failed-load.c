/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A DRM backend that fails to start, loaded twice as Polo does when it
 * falls back from GL to Pixman (issue #73), must leave nothing of itself
 * on the compositor.
 */

#include <glib.h>
#include <libweston/backend-drm.h>
#include <libweston/libweston.h>
#include <libweston/weston-log.h>

static int
quiet(const char *fmt, va_list ap)
{
	return 0;
}

static struct weston_backend *
load(struct weston_compositor *compositor, enum weston_renderer_type renderer)
{
	struct weston_drm_backend_config config = { 0 };

	config.base.struct_version = WESTON_DRM_BACKEND_CONFIG_VERSION;
	config.base.struct_size = sizeof(config);
	config.renderer = renderer;
	config.seat_id = (char *)"seat0";
	config.specific_device = (char *)"polo-no-such-card";
	return weston_compositor_load_backend(compositor, WESTON_BACKEND_DRM,
					      &config.base);
}

static void
test_failed_load_leaves_nothing(void)
{
	struct wl_display *display = wl_display_create();
	struct weston_log_context *log = weston_log_ctx_create();
	struct weston_compositor *compositor =
		weston_compositor_create(display, log, NULL, NULL);

	g_assert_nonnull(compositor);
	g_assert_null(load(compositor, WESTON_RENDERER_GL));
	g_assert_null(load(compositor, WESTON_RENDERER_PIXMAN));
	g_assert_true(wl_list_empty(&compositor->backend_list));
	g_assert_true(wl_list_empty(&compositor->session_signal.listener_list));
	g_assert_null(compositor->launcher);

	wl_signal_emit(&compositor->session_signal, compositor);
	weston_compositor_destroy(compositor);
	weston_log_ctx_destroy(log);
	wl_display_destroy(display);
}

int
main(int argc, char **argv)
{
	g_setenv("LIBSEAT_BACKEND", "noop", TRUE);
	weston_log_set_handler(quiet, quiet);
	g_test_init(&argc, &argv, NULL);
	g_test_add_func("/drm/failed-load-leaves-nothing",
			test_failed_load_leaves_nothing);
	return g_test_run();
}
