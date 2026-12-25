/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Popup animations on GL with 2 s animations, and the lifecycle of a popup
 * under them: a menu fades in; slides out of the side it opens on (below,
 * above, right) and not at all when it covers its anchor; fades out where
 * it was after its client destroyed it. Then the weird cases: destroyed
 * while still fading in, opened and closed thirty times without waiting, a
 * chain of submenus closed in the middle, its client committing no buffer
 * and showing again, its wl_surface reused for the next menu while the old
 * one fades out (the new one takes clicks), a panel's menu, animations
 * turned off halfway, its client gone halfway, its client killed by a
 * protocol error halfway, and Polo stopping with popups halfway. Nothing
 * may stay on the screen and Polo must never leave a view without content
 * in a layer. With "pixman": opening still fades, closing happens at once.
 * With "x11" and tests/xwm/x-menu: X menus, override-redirect windows, slide
 * from the pointer's side, and stay clean when they map and unmap faster
 * than they animate, unmap halfway or their client dies.
 */

#include <signal.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <linux/input.h>

#include "harness.h"
#include "xdg-shell-client-protocol.h"

#define WINDOW_COLOUR 0x3070c0u
#define POPUP_COLOUR 0xd04020u
#define OTHER_COLOUR 0x20a050u
#define WIDTH 300
#define HEIGHT 200
#define PW 120
#define PH 90

#define UNMAPPED_WARNING "Detected an unmapped surface or view"

static uint32_t *baseline;
static int screen_width, screen_height;
static char log_path[] = "/tmp/polo-popup-animations-XXXXXX";

/* ---- Connections ----------------------------------------------------------
 */

struct conn {
	struct wl_display *display;
	struct wl_compositor *compositor;
	struct wl_shm *shm;
	struct xdg_wm_base *wm_base;
	struct wl_seat *seat;
	struct wl_registry *registry;
};

static void
conn_roundtrip(struct conn *c)
{
	wl_display_roundtrip(c->display);
}

static void
second_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial)
{
	xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener second_wm_base_listener = {
	second_ping,
};

static void
second_global(void *data, struct wl_registry *registry, uint32_t name,
	      const char *interface, uint32_t version)
{
	struct conn *c = data;

	if (strcmp(interface, wl_compositor_interface.name) == 0)
		c->compositor = wl_registry_bind(
			registry, name, &wl_compositor_interface, 4);
	else if (strcmp(interface, wl_shm_interface.name) == 0)
		c->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
	else if (strcmp(interface, xdg_wm_base_interface.name) == 0) {
		c->wm_base = wl_registry_bind(registry, name,
					      &xdg_wm_base_interface,
					      version < 3 ? version : 3);
		xdg_wm_base_add_listener(c->wm_base, &second_wm_base_listener,
					 c);
	}
}

static void
second_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
}

static const struct wl_registry_listener second_registry_listener = {
	second_global,
	second_global_remove,
};

/* A second client in this process, to vanish under its popups. */
static struct conn *
second_connect(struct harness *h)
{
	struct conn *c = calloc(1, sizeof *c);

	c->display = wl_display_connect(h->socket);
	CHECK(c->display, "the second client cannot connect");
	c->registry = wl_display_get_registry(c->display);
	wl_registry_add_listener(c->registry, &second_registry_listener, c);
	conn_roundtrip(c);
	conn_roundtrip(c);
	CHECK(c->compositor && c->shm && c->wm_base,
	      "the second client misses globals");
	return c;
}

static void
second_disconnect(struct conn *c)
{
	wl_display_disconnect(c->display);
	free(c);
}

static struct conn
main_conn(struct harness *h)
{
	return (struct conn){ .display = h->display,
			      .compositor = h->compositor,
			      .shm = h->shm,
			      .wm_base = h->wm_base,
			      .seat = h->seat };
}

/* ---- A toplevel of the second client ---------------------------------------
 */

struct parent {
	struct conn *c;
	struct wl_surface *surface;
	struct xdg_surface *xdg_surface;
	struct xdg_toplevel *xdg_toplevel;
	struct wl_buffer *buffer;
	bool configured;
};

static void
parent_surface_configure(void *data, struct xdg_surface *xdg_surface,
			 uint32_t serial)
{
	struct parent *p = data;

	xdg_surface_ack_configure(xdg_surface, serial);
	if (!p->buffer) {
		p->buffer = harness_buffer_create_colour(
			p->c->shm, WIDTH, HEIGHT, 0xff000000u | WINDOW_COLOUR);
		wl_surface_attach(p->surface, p->buffer, 0, 0);
		wl_surface_damage_buffer(p->surface, 0, 0, WIDTH, HEIGHT);
	}
	wl_surface_commit(p->surface);
	p->configured = true;
}

static const struct xdg_surface_listener parent_surface_listener = {
	parent_surface_configure,
};

static void
parent_toplevel_configure(void *data, struct xdg_toplevel *toplevel,
			  int32_t width, int32_t height, struct wl_array *states)
{
}

static void
parent_toplevel_close(void *data, struct xdg_toplevel *toplevel)
{
}

static void
parent_toplevel_bounds(void *data, struct xdg_toplevel *toplevel,
		       int32_t width, int32_t height)
{
}

static void
parent_toplevel_caps(void *data, struct xdg_toplevel *toplevel,
		     struct wl_array *caps)
{
}

static const struct xdg_toplevel_listener parent_toplevel_listener = {
	parent_toplevel_configure,
	parent_toplevel_close,
	parent_toplevel_bounds,
	parent_toplevel_caps,
};

static struct parent *
parent_create(struct conn *c)
{
	struct parent *p = calloc(1, sizeof *p);

	p->c = c;
	p->surface = wl_compositor_create_surface(c->compositor);
	p->xdg_surface = xdg_wm_base_get_xdg_surface(c->wm_base, p->surface);
	xdg_surface_add_listener(p->xdg_surface, &parent_surface_listener, p);
	p->xdg_toplevel = xdg_surface_get_toplevel(p->xdg_surface);
	xdg_toplevel_add_listener(p->xdg_toplevel, &parent_toplevel_listener,
				  p);
	xdg_toplevel_set_title(p->xdg_toplevel, "second client");
	wl_surface_commit(p->surface);
	for (int i = 0; i < 20 && !p->configured; i++)
		conn_roundtrip(c);
	CHECK(p->configured, "the second client's window is not configured");
	return p;
}

/* ---- Popups ---------------------------------------------------------------
 */

struct popup {
	struct conn *c;
	struct conn own;
	struct wl_surface *surface;
	struct xdg_surface *xdg_surface;
	struct xdg_popup *xdg_popup;
	struct wl_buffer *buffer;
	uint32_t colour;
	int x, y, width, height;
	bool configured;
};

static void
popup_surface_configure(void *data, struct xdg_surface *xdg_surface,
			uint32_t serial)
{
	struct popup *p = data;

	xdg_surface_ack_configure(xdg_surface, serial);
	if (!p->buffer) {
		p->buffer = harness_buffer_create_colour(
			p->c->shm, p->width, p->height,
			0xff000000u | p->colour);
		wl_surface_attach(p->surface, p->buffer, 0, 0);
		wl_surface_damage_buffer(p->surface, 0, 0, p->width,
					 p->height);
	}
	wl_surface_commit(p->surface);
	p->configured = true;
}

static const struct xdg_surface_listener popup_surface_listener = {
	popup_surface_configure,
};

static void
popup_configure(void *data, struct xdg_popup *xdg_popup, int32_t x, int32_t y,
		int32_t width, int32_t height)
{
	struct popup *p = data;

	p->x = x;
	p->y = y;
	p->width = width;
	p->height = height;
}

static void
popup_done(void *data, struct xdg_popup *xdg_popup)
{
}

static void
popup_repositioned(void *data, struct xdg_popup *xdg_popup, uint32_t token)
{
}

static const struct xdg_popup_listener popup_listener = {
	popup_configure,
	popup_done,
	popup_repositioned,
};

static struct xdg_positioner *
positioner_new(struct conn *c, int ax, int ay, int aw, int ah,
	       enum xdg_positioner_anchor anchor,
	       enum xdg_positioner_gravity gravity)
{
	struct xdg_positioner *positioner =
		xdg_wm_base_create_positioner(c->wm_base);

	xdg_positioner_set_size(positioner, PW, PH);
	xdg_positioner_set_anchor_rect(positioner, ax, ay, aw, ah);
	xdg_positioner_set_anchor(positioner, anchor);
	xdg_positioner_set_gravity(positioner, gravity);
	return positioner;
}

/* Gives p a role on its wl_surface, as a popup of parent, and waits until
 * it is shown. */
static void
popup_show(struct popup *p, struct xdg_surface *parent, int ax, int ay,
	   int aw, int ah, enum xdg_positioner_anchor anchor,
	   enum xdg_positioner_gravity gravity)
{
	struct xdg_positioner *positioner =
		positioner_new(p->c, ax, ay, aw, ah, anchor, gravity);

	p->configured = false;
	p->buffer = NULL;
	p->width = PW;
	p->height = PH;
	p->xdg_surface = xdg_wm_base_get_xdg_surface(p->c->wm_base, p->surface);
	xdg_surface_add_listener(p->xdg_surface, &popup_surface_listener, p);
	p->xdg_popup = xdg_surface_get_popup(p->xdg_surface, parent, positioner);
	xdg_popup_add_listener(p->xdg_popup, &popup_listener, p);
	xdg_positioner_destroy(positioner);
	wl_surface_commit(p->surface);
	for (int i = 0; i < 20 && !p->configured; i++)
		conn_roundtrip(p->c);
	CHECK(p->configured, "popup not configured");
}

static struct popup *
popup_open_on(struct conn *c, struct xdg_surface *parent, int ax, int ay,
	      int aw, int ah, enum xdg_positioner_anchor anchor,
	      enum xdg_positioner_gravity gravity, uint32_t colour)
{
	struct popup *p = calloc(1, sizeof *p);

	p->own = *c;
	p->c = &p->own;
	p->colour = colour;
	p->surface = wl_compositor_create_surface(c->compositor);
	popup_show(p, parent, ax, ay, aw, ah, anchor, gravity);
	return p;
}

/* A menu below the window's (20, 20, 60, 20) menubar item. */
static struct popup *
menu_open(struct harness *h, struct harness_window *w)
{
	struct conn c = main_conn(h);

	return popup_open_on(&c, w->xdg_surface, 20, 20, 60, 20,
			     XDG_POSITIONER_ANCHOR_BOTTOM_LEFT,
			     XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT,
			     POPUP_COLOUR);
}

/* Takes the role away and keeps the wl_surface, as GTK4 does. */
static void
popup_hide(struct popup *p)
{
	xdg_popup_destroy(p->xdg_popup);
	xdg_surface_destroy(p->xdg_surface);
	p->xdg_popup = NULL;
	p->xdg_surface = NULL;
	wl_display_flush(p->c->display);
}

/* Destroys it all, as GTK3 does: the role, then the wl_surface. */
static void
popup_close(struct popup *p)
{
	if (p->xdg_popup)
		popup_hide(p);
	wl_surface_destroy(p->surface);
	if (p->buffer)
		wl_buffer_destroy(p->buffer);
	wl_display_flush(p->c->display);
	free(p);
}

/* ---- A panel --------------------------------------------------------------
 */

struct panel {
	struct harness *h;
	struct wl_surface *surface;
	struct zwlr_layer_surface_v1 *layer_surface;
	struct wl_buffer *buffer;
	int width, height;
	bool mapped;
};

static void
panel_configure(void *data, struct zwlr_layer_surface_v1 *ls, uint32_t serial,
		uint32_t width, uint32_t height)
{
	struct panel *p = data;

	zwlr_layer_surface_v1_ack_configure(ls, serial);
	if (!p->mapped) {
		p->width = width ? (int)width : p->width;
		p->height = height ? (int)height : p->height;
		p->buffer = harness_buffer_create(p->h->shm, p->width,
						  p->height);
		wl_surface_attach(p->surface, p->buffer, 0, 0);
		wl_surface_damage_buffer(p->surface, 0, 0, p->width, p->height);
		p->mapped = true;
	}
	wl_surface_commit(p->surface);
}

static void
panel_closed(void *data, struct zwlr_layer_surface_v1 *ls)
{
}

static const struct zwlr_layer_surface_v1_listener panel_listener = {
	panel_configure,
	panel_closed,
};

static struct panel *
panel_create(struct harness *h, int width, int height)
{
	struct panel *p = calloc(1, sizeof *p);

	p->h = h;
	p->width = width;
	p->height = height;
	p->surface = wl_compositor_create_surface(h->compositor);
	p->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
		h->layer_shell, p->surface, NULL, ZWLR_LAYER_SHELL_V1_LAYER_TOP,
		"panel");
	zwlr_layer_surface_v1_add_listener(p->layer_surface, &panel_listener,
					   p);
	zwlr_layer_surface_v1_set_anchor(
		p->layer_surface, ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
					  ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT);
	zwlr_layer_surface_v1_set_size(p->layer_surface, width, height);
	wl_surface_commit(p->surface);
	for (int i = 0; i < 20 && !harness_layer_info(h, p->surface)->mapped;
	     i++)
		harness_roundtrip(h);
	CHECK(harness_layer_info(h, p->surface)->mapped, "panel not mapped");
	harness_wait_frame(h, p->surface);
	return p;
}

static void
panel_destroy(struct panel *p)
{
	zwlr_layer_surface_v1_destroy(p->layer_surface);
	wl_surface_destroy(p->surface);
	wl_buffer_destroy(p->buffer);
	harness_roundtrip(p->h);
	free(p);
}

/* ---- Pictures --------------------------------------------------------------
 */

struct shot {
	int changed, exact, other;
	int x1, y1, x2, y2;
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

static struct shot
shoot(struct harness *h)
{
	int width, height;
	uint32_t *pixels = harness_capture(h, &width, &height);
	struct shot s = { .x1 = width, .y1 = height, .x2 = -1, .y2 = -1 };

	CHECK(pixels && width == screen_width && height == screen_height,
	      "cannot capture");
	for (int i = 0; i < width * height; i++) {
		int x = i % width, y = i / width;
		uint32_t p = pixels[i] & 0xffffff;

		s.exact += p == POPUP_COLOUR;
		s.other += p == OTHER_COLOUR;
		if (p == (baseline[i] & 0xffffff))
			continue;
		s.changed++;
		if (x < s.x1)
			s.x1 = x;
		if (y < s.y1)
			s.y1 = y;
		if (x > s.x2)
			s.x2 = x;
		if (y > s.y2)
			s.y2 = y;
	}
	free(pixels);
	return s;
}

static int
warnings(void)
{
	FILE *log = fopen(log_path, "r");
	char line[1024];
	int count = 0;

	if (!log)
		return 0;
	while (fgets(line, sizeof line, log))
		count += strstr(line, UNMAPPED_WARNING) != NULL;
	fclose(log);
	return count;
}

/* Everything finished and gone, and never a view without content. */
static void
settle(struct harness *h, const char *what)
{
	pause_ms(h, 2400);
	struct shot s = shoot(h);

	CHECK(s.changed == 0,
	      "%s left %d pixels behind at %d,%d-%d,%d", what, s.changed, s.x1,
	      s.y1, s.x2, s.y2);
	CHECK(warnings() == 0, "%s left a view without content in a layer",
	      what);
}

static struct harness_window *window;
static int wx, wy;

static void
set_kind(struct harness *h, const char *kind)
{
	char value[32];

	snprintf(value, sizeof value, "'%s'", kind);
	harness_set_setting(h, "org.mate.polo.effects", "popup-animation",
			    value);
}

/* ---- Tests -----------------------------------------------------------------
 */

static void
test_fade(struct harness *h)
{
	set_kind(h, "fade");
	struct popup *p = menu_open(h, window);
	int x = wx + p->x, y = wy + p->y;

	pause_ms(h, 300);
	struct shot s = shoot(h);
	CHECK(s.exact == 0 && s.changed > PW * PH / 2,
	      "fading in: %d exact and %d changed pixels", s.exact, s.changed);
	CHECK(s.x1 == x && s.y1 == y && s.x2 == x + PW - 1 &&
		      s.y2 == y + PH - 1,
	      "a fading menu moved: %d,%d-%d,%d, expected %d,%d", s.x1, s.y1,
	      s.x2, s.y2, x, y);
	pause_ms(h, 2100);
	s = shoot(h);
	CHECK(s.exact == PW * PH, "faded in to %d pixels", s.exact);

	popup_close(p);
	pause_ms(h, 300);
	s = shoot(h);
	CHECK(s.exact == 0 && s.changed > PW * PH / 2 && s.x1 >= x &&
		      s.y1 >= y && s.x2 < x + PW && s.y2 < y + PH,
	      "a closed menu is not fading out where it was: %d changed at "
	      "%d,%d-%d,%d",
	      s.changed, s.x1, s.y1, s.x2, s.y2);
	settle(h, "fading out");
}

/* The menu's drawn box partway: it must have come from the given side. */
static void
check_slide(struct harness *h, struct popup *p, const char *side)
{
	int x = wx + p->x, y = wy + p->y;

	pause_ms(h, 300);
	struct shot s = shoot(h);
	bool moved = strcmp(side, "below") == 0   ? s.y1 < y - 3
		     : strcmp(side, "above") == 0 ? s.y2 > y + PH + 2
		     : strcmp(side, "right") == 0 ? s.x1 < x - 3
						  : s.x1 == x && s.y1 == y;

	CHECK(s.changed > 0 && moved,
	      "a menu opening %s is drawn at %d,%d-%d,%d, placed at %d,%d",
	      side, s.x1, s.y1, s.x2, s.y2, x, y);
	pause_ms(h, 2100);
	s = shoot(h);
	CHECK(s.exact == PW * PH && s.x1 == x && s.y1 == y,
	      "a menu opening %s ended at %d,%d with %d pixels, placed at "
	      "%d,%d",
	      side, s.x1, s.y1, s.exact, x, y);
}

static void
test_slide(struct harness *h)
{
	struct conn c = main_conn(h);
	struct popup *p;

	set_kind(h, "slide");
	p = menu_open(h, window);
	check_slide(h, p, "below");
	popup_close(p);
	settle(h, "a menu sliding back up");

	p = popup_open_on(&c, window->xdg_surface, 20, 180, 60, 20,
			  XDG_POSITIONER_ANCHOR_TOP_LEFT,
			  XDG_POSITIONER_GRAVITY_TOP_RIGHT, POPUP_COLOUR);
	check_slide(h, p, "above");
	popup_close(p);
	settle(h, "a menu sliding back down");

	p = popup_open_on(&c, window->xdg_surface, 20, 20, 60, 20,
			  XDG_POSITIONER_ANCHOR_TOP_RIGHT,
			  XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT, POPUP_COLOUR);
	check_slide(h, p, "right");
	popup_close(p);
	settle(h, "a submenu sliding back");

	/* A combo box's list covers its anchor: it only fades. */
	p = popup_open_on(&c, window->xdg_surface, 20, 40, 60, 20,
			  XDG_POSITIONER_ANCHOR_NONE,
			  XDG_POSITIONER_GRAVITY_NONE, POPUP_COLOUR);
	check_slide(h, p, "nowhere");
	popup_close(p);
	settle(h, "a combo box list");
}

static void
test_destroyed_while_opening(struct harness *h)
{
	set_kind(h, "slide");
	struct popup *p = menu_open(h, window);

	pause_ms(h, 200);
	popup_close(p);
	pause_ms(h, 100);
	struct shot s = shoot(h);
	CHECK(s.changed > 0 && s.exact == 0,
	      "a menu closed while opening did not fade out from where it "
	      "was: %d changed, %d exact",
	      s.changed, s.exact);
	settle(h, "a menu closed while it opened");
}

static void
test_rapid(struct harness *h)
{
	set_kind(h, "slide");
	for (int i = 0; i < 30; i++) {
		struct popup *p = menu_open(h, window);

		if (i % 3 == 0)
			harness_roundtrip(h);
		popup_close(p);
	}
	settle(h, "thirty menus opened and closed at once");
}

/* A menu, its submenu and the submenu's submenu, none grabbing: the middle
 * one goes first and leaves its child without a parent. */
static void
test_submenus(struct harness *h)
{
	struct conn c = main_conn(h);

	set_kind(h, "slide");
	struct popup *menu = menu_open(h, window);
	struct popup *sub = popup_open_on(
		&c, menu->xdg_surface, 0, 10, PW, 20,
		XDG_POSITIONER_ANCHOR_TOP_RIGHT,
		XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT, POPUP_COLOUR);
	struct popup *subsub = popup_open_on(
		&c, sub->xdg_surface, 0, 10, PW, 20,
		XDG_POSITIONER_ANCHOR_TOP_RIGHT,
		XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT, OTHER_COLOUR);

	pause_ms(h, 300);
	popup_close(sub);
	pause_ms(h, 100);
	popup_close(subsub);
	pause_ms(h, 100);
	popup_close(menu);
	settle(h, "a chain of submenus closed while it opened");
}

/* The client commits no buffer, then shows the menu again on the same
 * role: no ghost of nothing, and it ends up whole. */
static void
test_null_buffer(struct harness *h)
{
	set_kind(h, "fade");
	struct popup *p = menu_open(h, window);

	pause_ms(h, 300);
	wl_surface_attach(p->surface, NULL, 0, 0);
	wl_surface_commit(p->surface);
	pause_ms(h, 100);
	struct shot s = shoot(h);
	CHECK(s.changed == 0,
	      "a menu that lost its buffer is still drawn: %d pixels",
	      s.changed);
	CHECK(warnings() == 0, "a menu without a buffer stayed in a layer");

	wl_surface_attach(p->surface, p->buffer, 0, 0);
	wl_surface_damage_buffer(p->surface, 0, 0, PW, PH);
	wl_surface_commit(p->surface);
	pause_ms(h, 300);
	s = shoot(h);
	CHECK(s.exact == 0 && s.changed > 0,
	      "a menu shown again did not fade in: %d exact", s.exact);
	pause_ms(h, 2100);
	CHECK(shoot(h).exact == PW * PH,
	      "a menu shown again did not end up whole");
	popup_close(p);
	settle(h, "a menu shown twice");
}

/* GTK4: the next menu on the same wl_surface while the last fades out.
 * The ghost goes with the new content, and the new menu takes clicks
 * although the ghost cleared the surface's input region. */
static void
test_surface_reused(struct harness *h)
{
	set_kind(h, "fade");
	struct popup *p = menu_open(h, window);
	int x = wx + p->x, y = wy + p->y;

	pause_ms(h, 2300);
	popup_hide(p);
	pause_ms(h, 200);
	CHECK(shoot(h).changed > 0, "the hidden menu does not fade out");
	wl_surface_attach(p->surface, NULL, 0, 0);
	wl_surface_commit(p->surface);
	wl_buffer_destroy(p->buffer);
	p->colour = OTHER_COLOUR;
	popup_show(p, window->xdg_surface, 20, 20, 60, 20,
		   XDG_POSITIONER_ANCHOR_BOTTOM_LEFT,
		   XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
	pause_ms(h, 2300);
	struct shot s = shoot(h);
	CHECK(s.exact == 0 && s.other == PW * PH,
	      "the reused surface shows %d old and %d new pixels", s.exact,
	      s.other);
	CHECK(warnings() == 0, "a reused surface left a view without content");

	harness_click(h, x + PW / 2, y + PH / 2);
	pause_ms(h, 100);
	CHECK(h->pointer_focus == p->surface,
	      "the menu on a reused surface takes no clicks");
	harness_move_pointer(h, 2, 2);
	popup_close(p);
	settle(h, "a reused menu surface");
}

static void
test_animations_off_halfway(struct harness *h)
{
	set_kind(h, "fade");
	struct popup *p = menu_open(h, window);

	pause_ms(h, 300);
	harness_set_setting(h, "org.mate.interface", "enable-animations",
			    "false");
	pause_ms(h, 200);
	CHECK(shoot(h).exact == PW * PH,
	      "a menu did not show whole when animations went off");
	popup_close(p);
	pause_ms(h, 100);
	CHECK(shoot(h).changed == 0,
	      "with animations off a menu did not close at once");
	harness_set_setting(h, "org.mate.interface", "enable-animations",
			    "true");
	settle(h, "animations off halfway");

	set_kind(h, "none");
	p = menu_open(h, window);
	pause_ms(h, 50);
	CHECK(shoot(h).exact == PW * PH, "without an animation a menu fades");
	popup_close(p);
	pause_ms(h, 100);
	CHECK(shoot(h).changed == 0, "without an animation a menu lingers");
}

/* The client goes while its menu fades in, and while another fades out. */
static void
test_client_gone(struct harness *h)
{
	set_kind(h, "slide");
	for (int round = 0; round < 2; round++) {
		struct conn *c = second_connect(h);
		struct parent *parent = parent_create(c);
		struct popup *closing, *opening;

		pause_ms(h, 100);
		closing = popup_open_on(c, parent->xdg_surface, 20, 20, 60, 20,
					XDG_POSITIONER_ANCHOR_BOTTOM_LEFT,
					XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT,
					POPUP_COLOUR);
		pause_ms(h, 300);
		popup_hide(closing);
		opening = popup_open_on(c, parent->xdg_surface, 100, 20, 60,
					20, XDG_POSITIONER_ANCHOR_BOTTOM_LEFT,
					XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT,
					OTHER_COLOUR);
		pause_ms(h, 200);
		if (round == 0) {
			second_disconnect(c);
		} else {
			/* A protocol error: Polo disconnects the client. */
			struct xdg_positioner *bad =
				xdg_wm_base_create_positioner(c->wm_base);

			xdg_positioner_set_size(bad, 0, 0);
			conn_roundtrip(c);
			CHECK(wl_display_get_error(c->display) != 0,
			      "a zero size positioner was accepted");
			second_disconnect(c);
		}
		free(closing);
		free(opening);
		free(parent);
		pause_ms(h, 200);
		settle(h, round == 0 ? "a client gone halfway"
				     : "a client killed halfway");
	}
}

/* zwlr_layer_surface_v1.get_popup: Polo places the view itself. */
static void
test_panel_menu(struct harness *h)
{
	struct conn c = main_conn(h);
	struct panel *panel = panel_create(h, 200, 30);

	set_kind(h, "slide");
	pause_ms(h, 200);
	uint32_t *before = baseline;
	int width, height;

	baseline = harness_capture(h, &width, &height);
	CHECK(baseline, "cannot capture the panel");

	struct popup *p = calloc(1, sizeof *p);
	struct xdg_positioner *positioner = positioner_new(
		&c, 10, 0, 50, 30, XDG_POSITIONER_ANCHOR_TOP_LEFT,
		XDG_POSITIONER_GRAVITY_TOP_RIGHT);

	p->own = c;
	p->c = &p->own;
	p->colour = POPUP_COLOUR;
	p->width = PW;
	p->height = PH;
	p->surface = wl_compositor_create_surface(h->compositor);
	p->xdg_surface = xdg_wm_base_get_xdg_surface(h->wm_base, p->surface);
	xdg_surface_add_listener(p->xdg_surface, &popup_surface_listener, p);
	p->xdg_popup = xdg_surface_get_popup(p->xdg_surface, NULL, positioner);
	xdg_popup_add_listener(p->xdg_popup, &popup_listener, p);
	zwlr_layer_surface_v1_get_popup(panel->layer_surface, p->xdg_popup);
	xdg_positioner_destroy(positioner);
	wl_surface_commit(p->surface);
	for (int i = 0; i < 20 && !p->configured; i++)
		harness_roundtrip(h);
	CHECK(p->configured, "the panel menu is not configured");

	pause_ms(h, 300);
	struct shot s = shoot(h);
	int top = screen_height - 30 - PH;
	CHECK(s.changed > 0 && s.y2 > top + PH + 2 - 1,
	      "a panel menu opening above its panel is drawn at "
	      "%d,%d-%d,%d, placed at y %d",
	      s.x1, s.y1, s.x2, s.y2, top);
	pause_ms(h, 2100);
	CHECK(shoot(h).exact == PW * PH, "the panel menu did not end whole");
	popup_close(p);
	settle(h, "a panel menu");

	panel_destroy(panel);
	free(baseline);
	baseline = before;
	settle(h, "a panel and its menu");
}

/* Left running for harness_stop (): one menu fading in, one fading out. */
static void
leave_halfway(struct harness *h)
{
	set_kind(h, "slide");
	struct popup *closing = menu_open(h, window);

	pause_ms(h, 300);
	popup_close(closing);
	menu_open(h, window);
	pause_ms(h, 200);
}

static void
test_pixman(struct harness *h)
{
	set_kind(h, "fade");
	struct popup *p = menu_open(h, window);

	pause_ms(h, 300);
	struct shot s = shoot(h);
	CHECK(s.exact == 0 && s.changed > 0,
	      "with Pixman a menu did not fade in: %d exact", s.exact);
	pause_ms(h, 2100);
	CHECK(shoot(h).exact == PW * PH, "with Pixman a menu did not show whole");
	popup_close(p);
	pause_ms(h, 100);
	CHECK(shoot(h).changed == 0,
	      "with Pixman a closed menu is still drawn");
	CHECK(warnings() == 0, "with Pixman a view without content stayed");
}

/* ---- X menus ---------------------------------------------------------------
 */

static int
x_display(struct harness *h)
{
	for (int display = 0; display < 64; display++) {
		char path[64];
		int pid = 0;

		snprintf(path, sizeof path, "/tmp/.X%d-lock", display);
		FILE *file = fopen(path, "r");

		if (!file)
			continue;
		if (fscanf(file, "%d", &pid) != 1)
			pid = 0;
		fclose(file);
		if (pid == h->pid)
			return display;
	}
	return -1;
}

static void
find_xauth(struct harness *h, char *path, size_t size)
{
	char command[512];

	snprintf(command, sizeof command, "ls %s/xauth_polo-* 2>/dev/null",
		 h->runtime_dir);
	FILE *pipe = popen(command, "r");

	CHECK(pipe && fgets(path, size, pipe), "no xauth_polo file in %s",
	      h->runtime_dir);
	pclose(pipe);
	path[strcspn(path, "\n")] = '\0';
}

#define MX 600
#define MY 300

static const char *x_menu_path;
static char xauth[256];
static int display = -1;

/* An X menu at MX, MY; see tests/xwm/x-menu.c for count, up, down. */
static pid_t
x_menu(struct harness *h, int count, int up, int down, bool unmapped)
{
	char colour[16], counts[16], ups[16], downs[16], xs[16], ys[16];
	char ws[16], hs[16];
	pid_t pid;

	if (display < 0) {
		display = x_display(h);
		CHECK(display >= 0, "Polo did not take an X display");
		find_xauth(h, xauth, sizeof xauth);
	}
	snprintf(colour, sizeof colour, "%06x", POPUP_COLOUR);
	snprintf(counts, sizeof counts, "%d", count);
	snprintf(ups, sizeof ups, "%d", up);
	snprintf(downs, sizeof downs, "%d", down);
	snprintf(xs, sizeof xs, "%d", MX);
	snprintf(ys, sizeof ys, "%d", MY);
	snprintf(ws, sizeof ws, "%d", PW);
	snprintf(hs, sizeof hs, "%d", PH);
	pid = fork();
	if (pid == 0) {
		char name[16];

		int null = open("/dev/null", O_WRONLY);

		prctl(PR_SET_PDEATHSIG, SIGKILL);
		dup2(null, STDOUT_FILENO);
		snprintf(name, sizeof name, ":%d", display);
		setenv("DISPLAY", name, 1);
		setenv("XAUTHORITY", xauth, 1);
		setenv("HOME", "/nonexistent", 1);
		execl(x_menu_path, x_menu_path, xs, ys, ws, hs, colour, counts,
		      ups, downs, unmapped ? "unmapped" : "mapped", NULL);
		_exit(127);
	}
	CHECK(pid > 0, "cannot start x-menu");
	return pid;
}

static void
x_menu_kill(pid_t pid)
{
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
}

static struct shot
wait_shown(struct harness *h)
{
	struct shot s = { 0 };

	for (int i = 0; i < 300 && s.changed == 0; i++) {
		pause_ms(h, 10);
		s = shoot(h);
	}
	CHECK(s.changed > 0, "the X menu never showed");
	return s;
}

static void
test_x_open_close(struct harness *h)
{
	set_kind(h, "slide");
	harness_move_pointer(h, MX + 30, MY - 5);
	pause_ms(h, 100);
	pid_t menu = x_menu(h, 0, 0, 0, false);

	wait_shown(h);
	harness_move_pointer(h, 2, 2);
	pause_ms(h, 300);
	struct shot s = shoot(h);
	CHECK(s.exact == 0 && s.y1 < MY - 3,
	      "an X menu below the pointer is drawn at %d,%d-%d,%d with %d "
	      "exact pixels, placed at %d,%d",
	      s.x1, s.y1, s.x2, s.y2, s.exact, MX, MY);
	pause_ms(h, 2100);
	s = shoot(h);
	CHECK(s.exact == PW * PH && s.x1 == MX && s.y1 == MY,
	      "an X menu ended at %d,%d with %d pixels", s.x1, s.y1, s.exact);
	x_menu_kill(menu);
	settle(h, "an X menu whose client died");
}

static void
test_x_weird(struct harness *h)
{
	set_kind(h, "slide");

	pid_t menu = x_menu(h, 30, 15, 5, false);
	pause_ms(h, 1500);
	x_menu_kill(menu);
	settle(h, "an X menu mapped thirty times faster than it animates");

	menu = x_menu(h, 1, 300, 0, true);
	pause_ms(h, 800);
	settle(h, "an X menu unmapped halfway");
	x_menu_kill(menu);
	settle(h, "the client of an unmapped X menu dying");

	menu = x_menu(h, 3, 150, 60, false);
	pause_ms(h, 900);
	pause_ms(h, 2300);
	CHECK(shoot(h).exact == PW * PH,
	      "an X menu mapped again halfway did not end up whole");
	x_menu_kill(menu);
	settle(h, "an X menu mapped again halfway");

	menu = x_menu(h, 0, 0, 0, false);
	wait_shown(h);
	pause_ms(h, 200);
	x_menu_kill(menu);
	settle(h, "an X menu whose client died while it opened");
}

int
main(int argc, char **argv)
{
	bool pixman = argc > 2 && strcmp(argv[2], "pixman") == 0;
	bool x11 = argc > 3 && strcmp(argv[2], "x11") == 0;
	int fd = mkstemp(log_path);

	CHECK(fd >= 0, "cannot create the log");
	close(fd);
	setenv("POLO_TEST_LOG", log_path, 1);
	if (!pixman)
		setenv("POLO_TEST_RENDERER", "--renderer=gl", 1);
	if (x11)
		setenv("POLO_XWAYLAND", "eager", 1);
	struct harness *h = harness_start(argc, argv);

	harness_set_setting(h, "org.mate.polo.effects",
			    "popup-animation-duration-ms", "2000");
	harness_move_pointer(h, 2, 2);
	window = harness_window_create(h, WIDTH, HEIGHT, "menu owner");
	wx = harness_window_info(window)->x;
	wy = harness_window_info(window)->y;
	pause_ms(h, 200);
	baseline = harness_capture(h, &screen_width, &screen_height);
	CHECK(baseline, "cannot capture the window");

	if (x11) {
		x_menu_path = argv[3];
		test_x_open_close(h);
		test_x_weird(h);
	} else if (pixman) {
		test_pixman(h);
	} else {
		test_fade(h);
		test_slide(h);
		test_destroyed_while_opening(h);
		test_rapid(h);
		test_submenus(h);
		test_null_buffer(h);
		test_surface_reused(h);
		test_animations_off_halfway(h);
		test_client_gone(h);
		test_panel_menu(h);
		leave_halfway(h);
	}
	CHECK(harness_stop(h) == 0, "polo did not stop cleanly");
	CHECK(warnings() == 0, "Polo left a view without content in a layer");
	unlink(log_path);
	free(baseline);
	printf("ok\n");
	return 0;
}
