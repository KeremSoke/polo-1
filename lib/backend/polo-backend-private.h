/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Internal to libpolo-backend: the handle structs and the glue between the
 * C files. Never included by Vala-generated code.
 *
 * Handle lifetime: the server keeps one reference on every handle it
 * creates. When the libweston object goes away, the handle becomes inert
 * (its libweston pointer is cleared), emits "destroyed", and the server drops
 * its reference. Vala may hold further references; every method checks for
 * an inert handle and does nothing.
 */

#ifndef POLO_BACKEND_PRIVATE_H
#define POLO_BACKEND_PRIVATE_H

#include <libweston/libweston.h>
#include <libweston/desktop.h>

struct udev;
struct udev_monitor;

#include "polo-backend.h"

struct _PoloBackendLayer {
	struct weston_layer layer;
	PoloBackendLayerKind kind;
};

struct polo_layer_surface;

struct _PoloBackendServer {
	GObject parent_instance;

	struct wl_display *display;
	struct weston_compositor *compositor;
	struct weston_backend *backend;
	struct weston_desktop *desktop;
	PoloBackendKind kind;
	gboolean manage_outputs; /* DRM, or config->manage_outputs */
	char *socket_name;
	GSource *source;
	gboolean started;
	gboolean stopped;
	struct polo_cursor *cursor;
	struct polo_zoom *zoom;
	struct polo_internal_client *internal_client; /* pixel-buffer.c */
	char *cursor_theme;
	int cursor_size;

	PoloBackendLayer layers[POLO_BACKEND_N_LAYERS];

	GPtrArray *outputs; /* PoloBackendOutput, owned */
	gboolean animating;
	GPtrArray *seats; /* PoloBackendSeat, owned */
	GHashTable
		*input_devices; /* libinput_device -> PoloBackendInputDevice */
	GHashTable *clients;    /* wl_client -> PoloBackendClient, owned */
	GHashTable *views;      /* weston_view -> PoloBackendView */
	/* Server-decoration decisions received before their toplevel exists. */
	GHashTable *early_server_decorations;
	GHashTable *fake_heads;    /* names of polo_test_v1 add_output heads */
	GHashTable *head_monitors; /* weston_head -> its output's monitor */
	guint monitor_count;       /* for polo_test_v1 get_outputs */
	struct udev *gpu_udev;     /* gpu-reset.c, DRM only */
	struct udev_monitor *gpu_monitor;
	guint gpu_source;
	int output_width; /* windowed/headless outputs */
	int output_height;
	int output_scale;
	int output_scales[8];
	int n_output_scales;

	struct wl_listener heads_changed_listener;
	guint head_retry_source;
	guint head_retries;
	struct wl_listener seat_created_listener;
	struct wl_listener client_created_listener;

	PoloBackendGlobalFilter global_filter;
	gpointer global_filter_data;
	GDestroyNotify global_filter_destroy;
	PoloBackendKeyFilter key_prefilter;
	gpointer key_prefilter_data;
	GDestroyNotify key_prefilter_destroy;

	PoloBackendTestInspector test_inspector;
	gpointer test_inspector_data;
	GDestroyNotify test_inspector_destroy;
	PoloBackendTestSettings test_settings;
	gpointer test_settings_data;
	GDestroyNotify test_settings_destroy;
	struct wl_global *test_global;
	PoloBackendView *test_mirror;  /* bend_mirror's, owned */
	struct wl_list test_resources; /* polo_test_v1 */
	char *test_color_table; /* Latest color table, cached for clients that
				   bind later. */
	struct wl_listener screenshot_authority; /* test mode */
	struct wl_global *layer_shell_global;
	struct wl_global *foreign_toplevel_global;
	struct wl_list foreign_toplevels; /* PoloBackendForeignToplevel */
	struct wl_list foreign_toplevel_managers; /* manager wl_resources */
	struct wl_list foreign_toplevel_clients;  /* struct ft_client */
	struct wl_global *ext_toplevel_list_global;
	struct wl_global *xfce_toplevel_global;
	struct wl_global *xfce_output_global;
	struct wl_list xfce_outputs;
	struct wl_list xfce_seats;
	struct wl_listener xfce_seat_created;
	struct wl_list ext_toplevel_lists; /* ext_foreign_toplevel_list_v1 */
	struct wl_global *activation_global;
	struct wl_global *xwayland_keyboard_grab_global;
	struct wl_global *primary_selection_global;
	struct wl_signal primary_selection_signal; /* struct weston_seat */
	struct wl_global *ext_data_control_global;
	struct wl_global *wlr_data_control_global;
	struct dc_global *ext_data_control;
	struct dc_global *wlr_data_control;
	struct wl_global *gamma_control_global;
	struct wl_list gamma_controls;
	struct wl_global *image_copy_capture_global;
	struct wl_global *output_capture_source_global;
	struct wl_global *toplevel_capture_source_global;
	struct wl_global *text_input_global;
	struct wl_global *input_method_global;
	struct wl_global *virtual_keyboard_global;
	struct wl_global *idle_inhibit_global;
	struct wl_global *fractional_scale_global;
	struct wl_list fractional_scales;
	struct wl_list idle_inhibitors;
	struct wl_global *idle_notifier_global;
	struct polo_session_lock *session_lock;
	struct polo_output_management *output_management;
	struct polo_mate_output *mate_output;
	guint wallpaper_capabilities;
	struct polo_mate_input *mate_input;
	struct wl_list idle_watches;
	struct wl_listener idle_wake_listener;
	struct wl_listener idle_idle_listener;
	gint64 last_input_usec;
	gboolean input_idle;
	gboolean session_idle_inhibited;
	gboolean idle_ready;
	struct wl_global *shortcuts_inhibit_global;
	struct wl_global *cursor_shape_global;
	struct wl_global *pointer_gestures_global;
	struct wl_global *xdg_exporter_global;
	struct wl_global *xdg_importer_global;
	struct wl_list xdg_exports;
	struct wl_global *xdg_dialog_global;
	struct wl_list xdg_dialogs;
	struct wl_global *toplevel_icon_global;
	struct wl_list toplevel_icons;
	struct wl_global *security_context_global;
	struct wl_list security_contexts;
	struct wl_global *system_bell_global;
	struct wl_list flashes;
	struct wl_global *gtk_shell_global;
	struct wl_list gtk_surfaces;
	struct wl_global *kde_appmenu_global;
	struct wl_list kde_appmenus;
	struct wl_global *mate_appmenu_global;
	struct wl_list appmenu_managers;
	struct {
		gboolean set;
		char *app_id;
		char *title;
		guint pid;
		char *service_name;
		char *object_path;
	} active_appmenu;
	struct wl_global *xdg_decoration_global;
	struct wl_global *kde_decoration_global;
	PoloBackendActivationMint activation_mint;
	gpointer activation_mint_data;
	GDestroyNotify activation_mint_destroy;
	PoloBackendActivationActivate activation_activate;
	gpointer activation_activate_data;
	GDestroyNotify activation_activate_destroy;
	PoloBackendShellUi *shell_ui;
	PoloBackendSessionManager *session_manager;
	PoloBackendWorkspaceManager *workspace_manager;
};

/* input-device.c */
struct libinput_device;

PoloBackendInputDevice *
polo_backend_input_device_new(struct libinput_device *device);

struct _PoloBackendDeviceDescription;

PoloBackendInputDevice *
polo_backend_input_device_new_fake(
	const struct _PoloBackendDeviceDescription *description);

/* Emits "removed" and lets the libinput device go. */
void
polo_backend_input_device_remove(PoloBackendInputDevice *device);

/* server.c: configure_device and device_removed. */
void
polo_backend_server_input_device_added(PoloBackendServer *server,
				       struct libinput_device *device);
void
polo_backend_server_input_device_removed(PoloBackendServer *server,
					 struct libinput_device *device);

/* loop-source.c: dispatches the Wayland event loop from GLib. */
GSource *
polo_backend_loop_source_new(struct wl_display *display);

/* log.c */
struct weston_log_context *
polo_backend_log_get_context(void);

/* server.c */
PoloBackendView *
polo_backend_server_lookup_view(PoloBackendServer *server,
				struct weston_view *view);

PoloBackendClient *
polo_backend_server_get_client(PoloBackendServer *server,
			       struct wl_client *wl_client);

/* Called by toplevel.c when libweston-desktop announces a toplevel. */
void
polo_backend_server_emit_new_toplevel(PoloBackendServer *server,
				      PoloBackendToplevel *toplevel);

/* Called by toplevel.c when libweston-desktop shows or hides a popup;
 * side is a PoloBackendPopupSide. */
void
polo_backend_server_emit_popup_shown(PoloBackendServer *server,
				     PoloBackendView *view, int side);

void
polo_backend_server_emit_popup_hiding(PoloBackendServer *server,
				      PoloBackendView *view);

void
polo_backend_server_remove_output(PoloBackendServer *server,
				  PoloBackendOutput *handle);

/* output.c */
PoloBackendOutput *
polo_backend_output_new(PoloBackendServer *server,
			struct weston_output *output);

struct weston_output *
polo_backend_output_get_weston_output(PoloBackendOutput *output);

void
polo_backend_output_destroy(PoloBackendOutput *output);

void
polo_backend_output_set_animating(PoloBackendOutput *output,
				  gboolean animating);

void
polo_backend_stats_input(const struct timespec *event_time);

void
polo_backend_server_emit_frame(PoloBackendServer *server,
			       PoloBackendOutput *output, gint64 usec);

/* seat.c */
PoloBackendSeat *
polo_backend_seat_new(PoloBackendServer *server, struct weston_seat *seat);

struct weston_seat *
polo_backend_seat_get_weston_seat(PoloBackendSeat *seat);

void
polo_backend_seat_destroy(PoloBackendSeat *seat);

void
polo_backend_seat_report_edge_motion(struct weston_pointer *pointer,
				     struct weston_coord_global intended,
				     gboolean absolute);

PoloBackendSeat *
polo_backend_server_lookup_seat(PoloBackendServer *server,
				struct weston_seat *seat);

/* view.c: a view handle does not own its weston_view. */
PoloBackendView *
polo_backend_view_new(PoloBackendServer *server, struct weston_view *view,
		      PoloBackendToplevel *toplevel);

struct weston_view *
polo_backend_view_get_weston_view(PoloBackendView *view);

void
polo_backend_view_destroy(PoloBackendView *view);

/* A ghost or mirror this handle made and destroys with itself. */
gboolean
polo_backend_view_is_owned(PoloBackendView *view);

/* toplevel.c */
gboolean
polo_backend_desktop_init(PoloBackendServer *server, GError **error);

void
polo_backend_desktop_fini(PoloBackendServer *server);

PoloBackendToplevel *
polo_backend_toplevel_from_surface(struct weston_surface *surface);

gboolean
polo_backend_toplevel_get_frame(
	PoloBackendToplevel *toplevel,
	struct weston_view *edges[POLO_BACKEND_FRAME_EDGES], int borders[4]);

/* Records the decoration mode agreed with the client. */
void
polo_backend_toplevel_set_server_decorated(struct weston_surface *surface,
					   gboolean server_decorated);

/* client.c */
PoloBackendClient *
polo_backend_client_new(PoloBackendServer *server, struct wl_client *client);

void
polo_backend_client_destroy(PoloBackendClient *client);

/* grab.c */
PoloBackendPointerGrab *
polo_backend_pointer_grab_start(struct weston_pointer *pointer);

/* Whether grab is one Polo started, which keeps the cursor it set. */
gboolean
polo_backend_pointer_grab_is_own(const struct weston_pointer_grab *grab);

/* test-protocol.c */
gboolean
polo_backend_test_protocol_init(PoloBackendServer *server, GError **error);

/* protocols/layer-shell.c */
gboolean
polo_backend_layer_shell_init(PoloBackendServer *server, GError **error);

void
polo_backend_layer_shell_fini(PoloBackendServer *server);

void
polo_backend_server_emit_new_layer_surface(PoloBackendServer *server,
					   PoloBackendLayerSurface *surface);

PoloBackendLayerSurface *
polo_backend_layer_surface_new(PoloBackendServer *server,
			       struct polo_layer_surface *impl,
			       const char *namespace_);

/* protocols/wlr-foreign-toplevel.c */
gboolean
polo_backend_foreign_toplevel_manager_init(PoloBackendServer *server,
					   GError **error);

void
polo_backend_foreign_toplevel_manager_fini(PoloBackendServer *server);

/* protocols/ext-foreign-toplevel-list.c */
gboolean
polo_backend_ext_toplevel_list_init(PoloBackendServer *server, GError **error);

void
polo_backend_ext_toplevel_list_fini(PoloBackendServer *server);

gboolean
polo_backend_output_get_work_area(PoloBackendOutput *output,
				  struct weston_geometry *area);

gboolean
polo_backend_output_get_primary(PoloBackendOutput *output);

PoloBackendServer *
polo_backend_output_get_server(PoloBackendOutput *output);

gboolean
polo_backend_xfce_private_init(PoloBackendServer *server, GError **error);

void
polo_backend_xfce_private_fini(PoloBackendServer *server);

gboolean
polo_backend_xdg_activation_init(PoloBackendServer *server, GError **error);

void
polo_backend_xdg_activation_fini(PoloBackendServer *server);

gboolean
polo_backend_idle_inhibit_init(PoloBackendServer *server, GError **error);

void
polo_backend_idle_inhibit_fini(PoloBackendServer *server);

gboolean
polo_backend_fractional_scale_init(PoloBackendServer *server, GError **error);

void
polo_backend_fractional_scale_fini(PoloBackendServer *server);

void
polo_backend_idle_init(PoloBackendServer *server);

void
polo_backend_idle_fini(PoloBackendServer *server);

void
polo_backend_idle_inhibitors_changed(PoloBackendServer *server, gboolean added);

void
polo_backend_server_emit_activity(PoloBackendServer *server);

gboolean
polo_backend_idle_notify_init(PoloBackendServer *server, GError **error);

void
polo_backend_idle_notify_fini(PoloBackendServer *server);

gboolean
polo_backend_output_management_init(PoloBackendServer *server, GError **error);

void
polo_backend_output_management_fini(PoloBackendServer *server);

/* zwlr_output_manager_v1 objects for mate_output_manager_v1. The head's
 * output, or NULL when @head is not a live head. */
PoloBackendOutput *
polo_output_management_head_output(struct wl_resource *head);

typedef enum {
	POLO_OM_EXTENSION_OK,
	POLO_OM_EXTENSION_ALREADY_CONSTRUCTED,
	POLO_OM_EXTENSION_ALREADY_USED,
	POLO_OM_EXTENSION_ALREADY_SET,
	POLO_OM_EXTENSION_INVALID_HEAD,
	POLO_OM_EXTENSION_NOT_A_CONFIGURATION,
} PoloOmExtensionResult;

PoloOmExtensionResult
polo_output_management_attach(struct wl_resource *config);

PoloOmExtensionResult
polo_output_management_set_primary(struct wl_resource *config,
				   struct wl_resource *config_head);

PoloOmExtensionResult
polo_output_management_set_temporary(struct wl_resource *config);

gboolean
polo_backend_mate_output_init(PoloBackendServer *server, GError **error);

void
polo_backend_mate_output_fini(PoloBackendServer *server);

void
polo_backend_mate_output_changed(PoloBackendOutput *output);

const char *
polo_backend_output_get_mate_id(PoloBackendOutput *output);

const char *
polo_backend_output_get_display_name(PoloBackendOutput *output);

const char *
polo_backend_output_get_mirror_of(PoloBackendOutput *output);

PoloBackendBackgroundOwner
polo_backend_output_get_background_owner(PoloBackendOutput *output);

/* What mate_input_device_manager_v1 reports about a device */
enum {
	POLO_DEVICE_TAG_TOUCHPAD = 1 << 0,
	POLO_DEVICE_TAG_POINTING_STICK = 1 << 1,
	POLO_DEVICE_TAG_TRACKBALL = 1 << 2,
};

typedef struct _PoloBackendDeviceDescription {
	char name[256];
	guint vendor, product;
	guint tags;
	guint capabilities;
	guint buttons;
	guint config;
	guint tap_fingers;
	guint accel_profiles, scroll_methods, click_methods, send_events;
	char phys[256];
	char output_name[64];
} PoloBackendDeviceDescription;

/* FALSE once the device is gone. */
gboolean
polo_backend_input_device_describe(PoloBackendInputDevice *device,
				   PoloBackendDeviceDescription *description);

PoloBackendInputDevice *
polo_backend_server_add_fake_input_device(
	PoloBackendServer *server,
	const PoloBackendDeviceDescription *description);

gboolean
polo_backend_server_remove_fake_input_device(PoloBackendServer *server,
					     const char *name);

gboolean
polo_backend_mate_input_device_init(PoloBackendServer *server, GError **error);

void
polo_backend_mate_input_device_fini(PoloBackendServer *server);

/* Mapped touchscreens and tablets resend their output. */
void
polo_backend_mate_input_outputs_changed(PoloBackendServer *server);

/* The connector's raw EDID in a sealed memfd (the caller closes it), or -1. */
int
polo_backend_head_edid_fd(struct weston_head *head, size_t *size);

gboolean
polo_backend_session_lock_init(PoloBackendServer *server, GError **error);

void
polo_backend_session_lock_fini(PoloBackendServer *server);

gboolean
polo_backend_session_lock_active(PoloBackendServer *server);

gboolean
polo_backend_session_lock_is_abandoned(PoloBackendServer *server);

/* While locked, only the live lock may have focus. */
gboolean
polo_backend_session_lock_allows_focus(PoloBackendServer *server,
				       struct weston_surface *surface);

void
polo_backend_session_lock_refocus(PoloBackendServer *server);

void
polo_backend_server_emit_lock_state(PoloBackendServer *server,
				    PoloBackendLockState state);

void
polo_backend_server_emit_lock_restart(PoloBackendServer *server);

gboolean
polo_backend_cursor_shape_init(PoloBackendServer *server, GError **error);

void
polo_backend_cursor_shape_fini(PoloBackendServer *server);

/* Valid shapes are below this. */
int
polo_backend_cursor_n_shapes(void);

void
polo_backend_cursor_set_shape(PoloBackendServer *server,
			      struct weston_pointer *pointer, uint32_t shape);

gboolean
polo_backend_xdg_foreign_init(PoloBackendServer *server, GError **error);

void
polo_backend_xdg_foreign_fini(PoloBackendServer *server);

void
polo_backend_xdg_foreign_surface_added(PoloBackendServer *server);

gboolean
polo_backend_xdg_dialog_init(PoloBackendServer *server, GError **error);

void
polo_backend_xdg_dialog_fini(PoloBackendServer *server);

void
polo_backend_xdg_dialog_surface_added(PoloBackendServer *server);

/* FALSE when the child or parent has no toplevel yet. parent NULL unsets. */
gboolean
polo_backend_toplevel_foreign_parent(struct weston_desktop_surface *child,
				     struct weston_desktop_surface *parent);

/* FALSE when the surface has no toplevel yet. */
gboolean
polo_backend_toplevel_set_modal_hint(struct weston_desktop_surface *surface,
				     gboolean modal);

gboolean
polo_backend_toplevel_icon_init(PoloBackendServer *server, GError **error);

void
polo_backend_toplevel_icon_fini(PoloBackendServer *server);

void
polo_backend_toplevel_icon_commit(PoloBackendServer *server,
				  struct weston_desktop_surface *surface);

void
polo_backend_toplevel_set_icon(struct weston_desktop_surface *surface,
			       const char *name, GBytes *pixels, int size);

gboolean
polo_backend_security_context_init(PoloBackendServer *server, GError **error);

void
polo_backend_security_context_fini(PoloBackendServer *server);

gboolean
polo_backend_system_bell_init(PoloBackendServer *server, GError **error);

void
polo_backend_system_bell_fini(PoloBackendServer *server);

gboolean
polo_backend_gamma_control_init(PoloBackendServer *server, GError **error);

void
polo_backend_gamma_control_fini(PoloBackendServer *server);

struct wl_client *
polo_backend_shell_ui_get_wl_client(PoloBackendShellUi *self);

void
polo_backend_zoom_init(PoloBackendServer *server);

void
polo_backend_zoom_fini(PoloBackendServer *server);

void
polo_backend_zoom_add_pointer(PoloBackendServer *server,
			      struct weston_pointer *pointer);

gboolean
polo_backend_image_capture_init(PoloBackendServer *server, GError **error);

void
polo_backend_image_capture_fini(PoloBackendServer *server);

gboolean
polo_backend_data_control_init(PoloBackendServer *server, GError **error);

void
polo_backend_data_control_fini(PoloBackendServer *server);

gboolean
polo_backend_appmenu_init(PoloBackendServer *server, GError **error);

void
polo_backend_appmenu_fini(PoloBackendServer *server);

gboolean
polo_backend_appmenu_find(PoloBackendServer *server,
			  struct weston_surface *surface,
			  const char **service_name, const char **object_path);

void
polo_backend_toplevel_appmenu_changed(PoloBackendToplevel *toplevel);

gboolean
polo_backend_gtk_shell_init(PoloBackendServer *server, GError **error);

void
polo_backend_gtk_shell_fini(PoloBackendServer *server);

void
polo_backend_gtk_shell_surface_added(PoloBackendServer *server);

bool
polo_backend_seat_prefilter_key(const struct weston_key_event *event,
				void *data);

void
polo_backend_flash_init(PoloBackendServer *server);

void
polo_backend_flash_fini(PoloBackendServer *server);

void
polo_backend_server_emit_system_bell(PoloBackendServer *server,
				     PoloBackendToplevel *toplevel);

struct polo_gestures;

gboolean
polo_backend_pointer_gestures_init(PoloBackendServer *server, GError **error);

void
polo_backend_pointer_gestures_fini(PoloBackendServer *server);

struct polo_gestures *
polo_gestures_new(PoloBackendServer *server);

void
polo_gestures_free(struct polo_gestures *gestures);

void
polo_gestures_attach_pointer(struct polo_gestures *gestures,
			     struct weston_pointer *pointer);

struct polo_gestures *
polo_backend_seat_get_gestures(PoloBackendSeat *seat);

struct polo_shortcuts;

gboolean
polo_backend_shortcuts_inhibit_init(PoloBackendServer *server, GError **error);

void
polo_backend_shortcuts_inhibit_fini(PoloBackendServer *server);

struct polo_shortcuts *
polo_shortcuts_new(void);

void
polo_shortcuts_free(struct polo_shortcuts *seat);

void
polo_shortcuts_attach_keyboard(struct polo_shortcuts *seat,
			       struct weston_keyboard *keyboard);

/* TRUE when an active inhibitor keeps this key from Polo's bindings. */
gboolean
polo_shortcuts_takes_key(struct polo_shortcuts *seat, gboolean escape_hatch);

struct polo_shortcuts *
polo_backend_seat_get_shortcuts(PoloBackendSeat *seat);

struct polo_text_seat;

gboolean
polo_backend_text_input_init(PoloBackendServer *server, GError **error);

void
polo_backend_text_input_fini(PoloBackendServer *server);

gboolean
polo_backend_virtual_keyboard_init(PoloBackendServer *server, GError **error);

void
polo_backend_virtual_keyboard_fini(PoloBackendServer *server);

struct polo_text_seat *
polo_text_seat_new(PoloBackendServer *server, struct weston_seat *seat);

void
polo_text_seat_free(struct polo_text_seat *seat);

void
polo_text_seat_attach_keyboard(struct polo_text_seat *seat,
			       struct weston_keyboard *keyboard);

/* TRUE when the input method took the key. */
gboolean
polo_text_seat_key(struct polo_text_seat *seat,
		   const struct weston_key_event *event);

void
polo_text_seat_modifiers(struct polo_text_seat *seat, uint32_t serial,
			 uint32_t depressed, uint32_t latched, uint32_t locked,
			 uint32_t group);

struct polo_text_seat *
polo_backend_seat_get_text(PoloBackendSeat *seat);

struct polo_primary;

gboolean
polo_backend_primary_selection_init(PoloBackendServer *server, GError **error);

void
polo_backend_primary_selection_fini(PoloBackendServer *server);

struct polo_primary *
polo_primary_new(PoloBackendServer *server, struct weston_seat *seat);

void
polo_primary_free(struct polo_primary *primary);

void
polo_primary_attach_keyboard(struct polo_primary *primary,
			     struct weston_keyboard *keyboard);

struct weston_data_source *
polo_primary_get_source(struct polo_primary *primary);

void
polo_primary_set_source(struct polo_primary *primary,
			struct weston_data_source *source);

struct polo_primary *
polo_backend_seat_get_primary(PoloBackendSeat *seat);

gboolean
polo_backend_xdg_decoration_init(PoloBackendServer *server, GError **error);

void
polo_backend_xdg_decoration_fini(PoloBackendServer *server);

gboolean
polo_backend_kde_decoration_init(PoloBackendServer *server, GError **error);

void
polo_backend_kde_decoration_fini(PoloBackendServer *server);

gboolean
polo_backend_xwayland_keyboard_grab_init(PoloBackendServer *server,
					 GError **error);

void
polo_backend_xwayland_keyboard_grab_fini(PoloBackendServer *server);

/* TRUE: grab belongs to seat until end; it may be granted later, once the
 * grabbing surface maps. */
gboolean
polo_backend_seat_begin_x_keyboard_grab(PoloBackendSeat *seat,
					struct wl_resource *grab,
					struct weston_surface *surface);

void
polo_backend_seat_end_x_keyboard_grab(PoloBackendSeat *seat,
				      struct wl_resource *grab);

/* protocols/ext-workspace.c */
gboolean
polo_backend_workspace_manager_init_global(PoloBackendServer *server,
					   GError **error);

void
polo_backend_workspace_manager_fini_global(PoloBackendServer *server);

struct wl_resource *
polo_backend_workspace_resource_for(PoloBackendWorkspace *workspace,
				    struct wl_client *client);

PoloBackendWorkspace *
polo_backend_workspace_from_resource(struct wl_resource *resource);

/* protocols/xfce-private.c */
void
polo_backend_xfce_sync_all_workspaces(PoloBackendServer *server);

void
polo_backend_xfce_workspace_removed(PoloBackendServer *server,
				    PoloBackendWorkspace *workspace);

void
polo_backend_xfce_workspace_handle_gone(PoloBackendServer *server,
					struct wl_resource *resource);

/* protocols/session-manager.c */
gboolean
polo_backend_session_manager_global_init(PoloBackendServer *server,
					 GError **error);

void
polo_backend_session_manager_global_fini(PoloBackendServer *server);

/* client.c */
gboolean
polo_backend_client_take_first_contact(PoloBackendClient *client);

/* The latest button press delivered to the client. */
void
polo_backend_client_note_press(PoloBackendClient *client, uint32_t serial,
			       guint32 time_msec);

gboolean
polo_backend_client_get_press(PoloBackendClient *client, uint32_t *serial,
			      guint32 *time_msec);

/* protocols/polo-shell-ui.c */
gboolean
polo_backend_shell_ui_global_init(PoloBackendServer *server, GError **error);

void
polo_backend_shell_ui_global_fini(PoloBackendServer *server);

void
polo_backend_xfce_output_changed(PoloBackendOutput *output,
				 gboolean became_primary);

PoloBackendOutput *
polo_backend_server_lookup_output(PoloBackendServer *server,
				  struct weston_output *output);

/* The Polo output for a client's wl_output resource, or NULL. */
PoloBackendOutput *
polo_backend_server_output_from_resource(PoloBackendServer *server,
					 struct wl_resource *resource);

/* The layer surface owning this wl_surface, or NULL (tests, teardown). */
PoloBackendLayerSurface *
polo_backend_layer_surface_from_surface(struct weston_surface *surface);

/* pixel-buffer.c: the in-process client behind PoloBackendPixelBuffer. */
void
polo_backend_internal_client_init(PoloBackendServer *server);

/* Reads and dispatches what a compositor-side client's socket already
 * holds, without blocking: the server it waits on runs on this thread. */
int
polo_backend_client_display_read(struct wl_display *display);

void
polo_backend_internal_client_fini(PoloBackendServer *server);

void
polo_backend_cursor_init(PoloBackendServer *server);
void
polo_backend_cursor_fini(PoloBackendServer *server);
void
polo_backend_cursor_reload(PoloBackendServer *server);
void
polo_backend_cursor_add_pointer(PoloBackendServer *server,
				struct weston_pointer *pointer);

void
polo_backend_cursor_set_hidden(PoloBackendServer *server,
			       struct weston_pointer *pointer, gboolean hidden);

gboolean
polo_backend_cursor_get_image(PoloBackendServer *server,
			      struct weston_pointer *pointer,
			      struct weston_surface **surface, int *hotspot_x,
			      int *hotspot_y);

struct weston_backend *
polo_backend_drm_load(PoloBackendServer *server,
		      const PoloBackendConfig *config);
struct libinput_device;
void
polo_backend_drm_configure_device(struct weston_compositor *compositor,
				  struct libinput_device *device);
void
polo_backend_drm_install_bindings(PoloBackendServer *server,
				  gboolean debug_kill);
struct weston_surface *
polo_backend_toplevel_get_weston_surface(PoloBackendToplevel *toplevel);

/* gpu-reset.c */
void
polo_backend_gpu_reset_init(PoloBackendServer *server);

void
polo_backend_gpu_reset_fini(PoloBackendServer *server);

void
polo_backend_gpu_wedged(PoloBackendServer *server, const char *device,
			const char *recovery);

unsigned
polo_backend_log_dump_ring(int fd);

#endif /* POLO_BACKEND_PRIVATE_H */
