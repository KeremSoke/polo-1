# Tests that drive libweston directly (suite unit-c).

drm_failed_load_env = environment()
drm_failed_load_env.set('WESTON_MODULE_MAP', weston_module_map)
test_drm_failed_load = executable('test-drm-failed-load', 'drm-failed-load.c',
  dependencies: [libweston_dep, glib_dep, dependency('wayland-server')],
  link_with: weston_proj.get_variable('lib_weston'),
)
test('drm-failed-load', test_drm_failed_load, suite: 'unit-c', protocol: 'tap',
  args: ['--tap'], env: drm_failed_load_env)
