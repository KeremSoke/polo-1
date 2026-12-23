/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * sound-theme.vala, the theme and the enable switch the bell and the volume
 * sound put on their libcanberra context: org.mate.sound theme-name,
 * freedesktop without the schema or with an empty name, and event-sounds,
 * which makes libcanberra refuse every play before it opens a driver, as
 * Marco's bell sees it. The schema is a copy of mate-desktop's keys, on the
 * memory backend.
 */

using Polo.Shell;

GLib.SettingsSchemaSource fixture_source () {
    try {
        var dir = GLib.Environment.get_variable ("POLO_SOUND_SCHEMAS");
        return new GLib.SettingsSchemaSource.from_directory (dir, null, false);
    } catch (GLib.Error e) {
        GLib.error ("fixture: %s", e.message);
    }
}

void test_follows_setting () {
    var settings = SoundTheme.settings (fixture_source ());
    assert_true (settings != null);
    assert_cmpstr (SoundTheme.name (settings), CompareOperator.EQ, "freedesktop");
    settings.set_string ("theme-name", "__custom");
    assert_cmpstr (SoundTheme.name (settings), CompareOperator.EQ, "__custom");
    settings.set_string ("theme-name", "ubuntu");
    assert_cmpstr (SoundTheme.name (settings), CompareOperator.EQ, "ubuntu");
}

void test_fallback () {
    var settings = SoundTheme.settings (fixture_source ());
    settings.set_string ("theme-name", "");
    assert_cmpstr (SoundTheme.name (settings), CompareOperator.EQ, SoundTheme.FALLBACK);
    assert_cmpstr (SoundTheme.name (null), CompareOperator.EQ, SoundTheme.FALLBACK);
    assert_true (SoundTheme.settings (null) == null);
}

void test_event_sounds () {
    var settings = SoundTheme.settings (fixture_source ());
    assert_true (SoundTheme.enabled (settings));
    settings.set_boolean ("event-sounds", false);
    assert_false (SoundTheme.enabled (settings));
    GLib.Environment.set_variable ("CANBERRA_FORCE_EVENT_SOUNDS", "1", true);
    assert_true (SoundTheme.enabled (settings));
    GLib.Environment.unset_variable ("CANBERRA_FORCE_EVENT_SOUNDS");
    assert_true (SoundTheme.enabled (null));
    assert_true (SoundTheme.affects ("event-sounds"));
    assert_true (SoundTheme.affects ("theme-name"));
    assert_false (SoundTheme.affects ("input-feedback-sounds"));
}

int play (Canberra.Context context) {
    Canberra.Proplist props;
    assert_cmpint (Canberra.Proplist.create (out props), CompareOperator.EQ, Canberra.SUCCESS);
    props.sets (Canberra.PROP_EVENT_ID, "bell-window-system");
    return context.play_full (1, props);
}

void test_context_disabled () {
    var settings = SoundTheme.settings (fixture_source ());
    Canberra.Context context;
    assert_cmpint (Canberra.Context.create (out context), CompareOperator.EQ, Canberra.SUCCESS);
    assert_cmpint (context.set_driver ("null"), CompareOperator.EQ, Canberra.SUCCESS);
    settings.set_boolean ("event-sounds", false);
    SoundTheme.apply (context, settings);
    assert_cmpint (play (context), CompareOperator.EQ, (int) Canberra.Error.DISABLED);
    settings.set_boolean ("event-sounds", true);
    SoundTheme.apply (context, settings);
    assert_cmpint (play (context), CompareOperator.NE, (int) Canberra.Error.DISABLED);
}

int main (string[] args) {
    Test.init (ref args);
    Test.add_func ("/sound-theme/follows-setting", test_follows_setting);
    Test.add_func ("/sound-theme/fallback", test_fallback);
    Test.add_func ("/sound-theme/event-sounds", test_event_sounds);
    Test.add_func ("/sound-theme/context-disabled", test_context_disabled);
    return Test.run ();
}
