/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * libcanberra-gtk's ca_gtk_context_get () for Polo's event sounds, which
 * Marco's bell plays through: the context carries canberra.xdg-theme.name and
 * canberra.enable, which mate-settings-daemon hands to GTK from org.mate.sound
 * theme-name and event-sounds, and follows their changes. With event sounds
 * off every play fails with CA_ERROR_DISABLED, unless CANBERRA_FORCE_EVENT_SOUNDS
 * is set. Without the schema or with an empty name, libcanberra's freedesktop
 * theme.
 */

namespace Polo.Shell.SoundTheme {
    public const string SCHEMA = "org.mate.sound";
    public const string FALLBACK = "freedesktop";

    public static GLib.Settings? settings (
        GLib.SettingsSchemaSource? source = GLib.SettingsSchemaSource.get_default ()) {
        var schema = source != null ? source.lookup (SCHEMA, true) : null;
        return schema != null ? new GLib.Settings.full (schema, null, null) : null;
    }

    public static string name (GLib.Settings? settings) {
        if (settings != null && settings.settings_schema.has_key ("theme-name")) {
            string theme = settings.get_string ("theme-name");
            if (theme != "") {
                return theme;
            }
        }
        return FALLBACK;
    }

    public static bool enabled (GLib.Settings? settings) {
        if (GLib.Environment.get_variable ("CANBERRA_FORCE_EVENT_SOUNDS") != null) {
            return true;
        }
        return settings == null || !settings.settings_schema.has_key ("event-sounds") ||
               settings.get_boolean ("event-sounds");
    }

    public static bool affects (string key) {
        return key == "theme-name" || key == "event-sounds";
    }

    public static void apply (Canberra.Context context, GLib.Settings? settings) {
        context.change_props (Canberra.PROP_CANBERRA_XDG_THEME_NAME, name (settings),
                              Canberra.PROP_CANBERRA_ENABLE, enabled (settings) ? "1" : "0");
    }
}
