/*
 * Copyright 2026 Kerem Soke
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Menus, tooltips and other popups fading, or fading while they slide a
 * little out of the side they open on, as KWin's Fading and Sliding Popups
 * do. Wayland popups come from libweston-desktop (Weston patch 0050), X11
 * ones from the override-redirect windows. A popup that goes fades out as
 * ghosts, views that keep its last content after its client destroyed it,
 * so on GL only, as closing windows do.
 *
 * Every view here can be destroyed under the animation: a ghost when its
 * surface gets new content, a popup and its subsurfaces when the client or
 * its parent goes. An entry ends when its view is destroyed and touches
 * nothing after that; the views a popup paints with only ever lose their
 * weston_view, which the backend's setters ignore.
 */

namespace Polo.Effects {
    public enum PopupAnimationKind {
        NONE,
        FADE,
        SLIDE;

        public static PopupAnimationKind parse (string? name) {
            switch (name) {
                case "fade":
                    return FADE;
                case "slide":
                    return SLIDE;
                default:
                    return NONE;
            }
        }
    }

    public class PopupAnimations : GLib.Object {
        public const string KIND_KEY = "popup-animation";
        public const string DURATION_KEY = "popup-animation-duration-ms";
        public const double SLIDE_FRACTION = 0.25;
        public const double SLIDE_MAX = 20.0;

        private class Entry {
            public Backend.View view;
            public GLib.GenericArray<Backend.View> painted;
            public Policy.WindowAnimation animation;
            public double dx;
            public double dy;
            public bool ghost;
            public ulong destroyed_handler;
        }

        private Engine engine;
        private GLib.HashTable<Backend.View, Entry> running =
            new GLib.HashTable<Backend.View, Entry> (GLib.direct_hash, GLib.direct_equal);
        private class Shown {
            public Backend.PopupSide side;
            public ulong destroyed_handler;
        }

        private GLib.HashTable<Backend.View, Shown> shown_popups =
            new GLib.HashTable<Backend.View, Shown> (GLib.direct_hash, GLib.direct_equal);
        private int64 last_usec = -1;

        public bool animating { get; private set; default = false; }

        public PopupAnimations (Engine engine) {
            this.engine = engine;
        }

        private PopupAnimationKind kind () {
            var settings = engine.settings;
            if (settings == null || !settings.settings_schema.has_key (KIND_KEY) ||
                !engine.permits ("", false)) {
                return PopupAnimationKind.NONE;
            }
            return PopupAnimationKind.parse (settings.get_string (KIND_KEY));
        }

        private double duration_ms () {
            var settings = engine.settings;
            if (settings == null || !settings.settings_schema.has_key (DURATION_KEY)) {
                return 150.0;
            }
            return settings.get_uint (DURATION_KEY);
        }

        public static void slide_offset (Backend.PopupSide side, int width, int height, out double dx, out double dy) {
            dx = 0.0;
            dy = 0.0;
            double across = double.min (width * SLIDE_FRACTION, SLIDE_MAX);
            double down = double.min (height * SLIDE_FRACTION, SLIDE_MAX);
            switch (side) {
                case Backend.PopupSide.BELOW:
                    dy = -down;
                    break;
                case Backend.PopupSide.ABOVE:
                    dy = down;
                    break;
                case Backend.PopupSide.RIGHT:
                    dx = -across;
                    break;
                case Backend.PopupSide.LEFT:
                    dx = across;
                    break;
                default:
                    break;
            }
        }

        public void shown (Backend.View view, Backend.PopupSide side) {
            stop (view);
            remember (view, side);
            var kind = kind ();
            if (kind == PopupAnimationKind.NONE) {
                return;
            }
            var entry = new Entry ();
            entry.view = view;
            entry.painted = view.mirror_views ();
            entry.animation = new Policy.WindowAnimation (Policy.WindowAnimationKind.FADE, duration_ms (), true);
            entry.ghost = false;
            offset_for (entry, view, kind, side);
            start (entry);
        }

        public void hiding (Backend.View view) {
            unowned Shown? known = shown_popups[view];
            Backend.PopupSide side = known != null ? known.side : Backend.PopupSide.NONE;
            double from = 1.0;
            unowned Entry? opening = running[view];
            if (opening != null && !opening.ghost) {
                from = opening.animation.shown;
            }
            stop (view);
            forget (view);
            var kind = kind ();
            if (kind == PopupAnimationKind.NONE || !engine.deformation_supported) {
                return;
            }
            var ghost = view.ghost ();
            if (ghost == null) {
                return;
            }
            var entry = new Entry ();
            entry.view = ghost;
            entry.painted = ghost.mirror_views ();
            entry.animation = new Policy.WindowAnimation (Policy.WindowAnimationKind.FADE, duration_ms (), false);
            entry.animation.start_from (from);
            entry.ghost = true;
            offset_for (entry, view, kind, side);
            start (entry);
        }

        private void offset_for (Entry entry, Backend.View view, PopupAnimationKind kind, Backend.PopupSide side) {
            entry.dx = 0.0;
            entry.dy = 0.0;
            if (kind == PopupAnimationKind.SLIDE) {
                int width, height;
                view.get_size (out width, out height);
                slide_offset (side, width, height, out entry.dx, out entry.dy);
            }
        }

        private void remember (Backend.View view, Backend.PopupSide side) {
            unowned Shown? known = shown_popups[view];
            if (known != null) {
                known.side = side;
                return;
            }
            var shown = new Shown ();
            shown.side = side;
            unowned Backend.View target = view;
            shown.destroyed_handler = view.destroyed.connect (() => forget (target));
            shown_popups[view] = shown;
        }

        private void forget (Backend.View view) {
            Shown? shown;
            if (shown_popups.steal_extended (view, null, out shown)) {
                view.disconnect (shown.destroyed_handler);
            }
        }

        private void start (Entry entry) {
            unowned Backend.View target = entry.view;
            entry.destroyed_handler = entry.view.destroyed.connect (() => on_view_destroyed (target));
            running[entry.view] = entry;
            show_frame (entry);
            update_animating ();
        }

        private static void show_frame (Entry entry) {
            double s = entry.animation.shown;
            float alpha = (float) s.clamp (0.0, 1.0);
            double dx = entry.dx * (1 - s), dy = entry.dy * (1 - s);
            foreach (var painted in entry.painted) {
                painted.set_alpha (alpha);
            }
            if (dx != 0.0 || dy != 0.0) {
                entry.view.set_offset (dx, dy);
            } else {
                entry.view.clear_effect_transform ();
            }
        }

        private static void restore (Entry entry) {
            if (entry.ghost) {
                return;
            }
            foreach (var painted in entry.painted) {
                painted.set_alpha (1.0f);
            }
            entry.view.clear_effect_transform ();
        }

        /* Ends the animation of view as it is, a live popup shown whole. */
        public void stop (Backend.View view) {
            Entry? entry;
            if (!running.steal_extended (view, null, out entry)) {
                return;
            }
            entry.view.disconnect (entry.destroyed_handler);
            restore (entry);
            update_animating ();
        }

        private void on_view_destroyed (Backend.View view) {
            Entry? entry;
            if (running.steal_extended (view, null, out entry)) {
                entry.view.disconnect (entry.destroyed_handler);
                update_animating ();
            }
        }

        public void tick (int64 usec) {
            if (running.size () == 0) {
                last_usec = -1;
                return;
            }
            if (usec <= last_usec) {
                return;
            }
            double dt = last_usec < 0 ? 0.0 : (usec - last_usec) / 1000.0;
            last_usec = usec;
            bool allowed = engine.permits ("", false);
            var done = new GLib.GenericArray<Entry> ();
            var iter = GLib.HashTableIter<Backend.View, Entry> (running);
            unowned Entry entry;
            while (iter.next (null, out entry)) {
                entry.animation.advance (dt);
                if (!allowed || entry.animation.done) {
                    done.add (entry);
                    iter.remove ();
                    continue;
                }
                show_frame (entry);
            }
            foreach (var finished in done) {
                finished.view.disconnect (finished.destroyed_handler);
                restore (finished);
            }
            update_animating ();
        }

        public void shutdown () {
            foreach (var view in running.get_keys ()) {
                stop (view);
            }
            foreach (var view in shown_popups.get_keys ()) {
                forget (view);
            }
        }

        private void update_animating () {
            bool now = running.size () > 0;
            if (!now) {
                last_usec = -1;
            }
            if (animating != now) {
                animating = now;
            }
        }
    }
}
