python = find_program('python3')

subdir('schemas')
subdir('c')
subdir('backend')
subdir('vala')
subdir('policy')
if get_option('fuzz')
  subdir('fuzz')
endif

# VAPI coverage: always --fatal-warnings, and the
# generated C must agree with the headers (vala_c_args).
vapi_tests = {
  'backend': [polo_backend_dep, ['--pkg', 'polo-backend', '--pkg', 'posix']],
  'marco': [polo_marco_dep, ['--pkg', 'polo-marco']],
  'fx': [polo_fx_dep, ['--pkg', 'polo-fx']],
  'bg': [polo_bg_dep, ['--pkg', 'polo-bg']],
}
if get_option('xwayland')
  vapi_tests += {'xwm': [polo_xwm_dep, ['--pkg', 'polo-xwm', '--pkg', 'polo-backend', '--pkg', 'posix', '--pkg', 'gio-2.0']]}
  x_test_client = executable('x-test-client', 'xwm/x-test-client.c', dependencies: dependency('xcb'))
  x_send = executable('x-send', 'xwm/x-send.c', dependencies: dependency('xcb'))
  x_clip = executable('x-clip', 'xwm/x-clip.c', dependencies: dependency('xcb'))
  x_dnd = executable('x-dnd', 'xwm/x-dnd.c', dependencies: dependency('xcb'))
  x_menu = executable('x-menu', 'xwm/x-menu.c', dependencies: dependency('xcb'))
  x_prop_fuzz = executable('x-prop-fuzz', 'xwm/x-prop-fuzz.c', dependencies: dependency('xcb'))
endif
vapi_test_env = environment()
vapi_test_env.set('WESTON_MODULE_MAP', weston_module_map)
foreach name, spec : vapi_tests
  exe = executable('vapi-' + name,
    'vapi' / name + '.vala',
    vala_args: ['--fatal-warnings'] + spec[1],
    c_args: vala_c_args,
    dependencies: [glib_dep, gobject_dep, gio_dep, spec[0]],
  )
  test('vapi-' + name, exe, suite: 'vapi', env: vapi_test_env,
    args: name == 'xwm' ? [x_test_client.full_path()] : [],
    depends: name == 'xwm' ? [x_test_client] : [],
  )
endforeach

test('dconf-profile', python,
  args: [files('session/test-dconf-profile.py'), meson.project_source_root()],
  suite: 'session',
  timeout: 30,
)

if get_option('test-protocol')
  test('session', python,
    args: [files('session/test-session.py'), polo_exe, get_option('systemd') ? 'systemd' : 'no-systemd'],
    env: vapi_test_env,
    suite: 'session',
    timeout: 90,
    is_parallel: false,
  )

  test('watchdog', python,
    args: [files('session/test-watchdog.py'), polo_exe],
    env: vapi_test_env,
    suite: 'session',
    timeout: 120,
  )

  test('crash-report', python,
    args: [files('session/test-crash-report.py'), polo_exe],
    env: vapi_test_env,
    suite: 'session',
    timeout: 120,
  )

  test('sm-abi', python,
    args: [files('session/test-sm-abi.py'), polo_exe, meson.project_source_root() / 'data' / 'dbus' / 'fixtures'],
    env: vapi_test_env,
    suite: 'session',
    timeout: 60,
    is_parallel: false,
  )

  test('sm-manager', python,
    args: [files('session/test-sm-manager.py'), polo_exe],
    env: vapi_test_env,
    suite: 'session',
    timeout: 60,
    is_parallel: false,
  )

  if have_xsmp
    xsmp_test_client = executable('xsmp-test-client', 'session/xsmp-test-client.c',
      dependencies: [dependency('sm'), dependency('ice')])
    test('xsmp', python,
      args: [files('session/test-xsmp.py'), polo_exe, xsmp_test_client],
      env: vapi_test_env,
      suite: 'session',
      timeout: 90,
      is_parallel: false,
    )
  endif

  test('saved-session', python,
    args: [files('session/test-saved-session.py'), polo_exe],
    env: vapi_test_env,
    suite: 'session',
    timeout: 60,
    is_parallel: false,
  )
endif

autostart_dump = executable('autostart-dump',
  'session/autostart-dump.vala', meson.project_source_root() / 'src/session/autostart.vala',
  vala_args: vala_args,
  c_args: vala_c_args,
  dependencies: [glib_dep, gobject_dep, gio_dep],
)
test('autostart', python,
  args: [files('session/test-autostart.py'), autostart_dump],
  suite: 'session',
  timeout: 60,
)

test('binary', python,
  args: [files('check-binary.py'), polo_exe, meson.project_build_root()],
  suite: 'unit-vala',
)
test('logging', python,
  args: [files('check-logging.py'), polo_exe],
  suite: 'unit-vala',
)
test('i18n', python,
  args: [files('i18n/test-i18n.py'), meson.project_source_root(), polo_exe],
  env: vapi_test_env,
  suite: 'unit-vala',
  timeout: 60,
)

if get_option('test-protocol')
  subdir('protocol')
  subdir('multimon')
endif

# What a build made for users offers: registered only without the test and
# debug options, which add globals and bindings on purpose.
if not get_option('test-protocol') and not get_option('debug-protocol') and not get_option('debug-kill')
  list_globals = executable('list-globals', 'protocol/list-globals.c', dependencies: dependency('wayland-client'))
  release_env = environment()
  release_env.set('WESTON_MODULE_MAP', weston_module_map)
  release_env.set('GSETTINGS_BACKEND', 'memory')
  release_env.set('GSETTINGS_SCHEMA_DIR', meson.project_build_root() / 'data')
  test('release-surfaces', python,
    args: [files('protocol/test-release-surfaces.py'), polo_exe, list_globals],
    env: release_env,
    suite: ['protocol', 'release'],
    timeout: 60,
  )
  test('install-layout', python,
    args: [files('install/test-install-layout.py'), meson.project_build_root()],
    suite: ['install', 'release'],
    timeout: 120,
  )
endif

if get_option('test-protocol')
  test('end-session', python,
    args: [files('session/test-end-session.py'), polo_exe, fake_shell_ui],
    env: vapi_test_env,
    suite: 'session',
    timeout: 120,
    is_parallel: false,
  )
  test('outputs1', python,
    args: [files('session/test-outputs1.py'), polo_exe, fake_shell_ui],
    env: vapi_test_env,
    suite: 'session',
    timeout: 90,
    is_parallel: false,
  )
  test('sm-consumers', python,
    args: [files('session/test-sm-consumers.py'), polo_exe, fake_shell_ui],
    env: vapi_test_env,
    suite: 'session',
    timeout: 240,
    is_parallel: false,
  )
  test('logind', python,
    args: [files('session/test-logind.py'), polo_exe, fake_shell_ui],
    env: vapi_test_env,
    suite: 'session',
    timeout: 90,
    is_parallel: false,
  )
endif

if get_option('xwayland') and get_option('test-protocol')
  map_client = executable('map-client', 'session/map-client.c', dependencies: harness_dep)
  phases_env = environment()
  phases_env.set('WESTON_MODULE_MAP', weston_module_map)
  phases_env.set('GSETTINGS_SCHEMA_DIR', meson.project_build_root() / 'data')
  test('phases', python,
    args: [files('session/test-phases.py'), polo_exe, map_client, x_test_client, get_option('shell-ui') ? shell_ui_exe.full_path() : ''],
    env: phases_env,
    depends: get_option('shell-ui') ? [polo_schemas, shell_ui_exe] : [polo_schemas],
    suite: 'session',
    timeout: 120,
    is_parallel: false,
  )
endif

# Boundary enforcement and its self-tests.
check_boundary = files('../tools/check-boundary.py')
test('boundary', python,
  args: [check_boundary, '--root', meson.project_source_root()],
  suite: 'vapi',
)
test('boundary-selftest-clean', python,
  args: [check_boundary, '--root', meson.current_source_dir() / 'boundary' / 'clean'],
  suite: 'vapi',
)
foreach case : [['rule1-namespace', '1'], ['rule1-package', '1'], ['rule2', '2'],
                ['rule3', '3'], ['rule4', '4']]
  test('boundary-selftest-' + case[0], python,
    args: [check_boundary, '--root', meson.current_source_dir() / 'boundary' / case[0],
           '--expect', case[1]],
    suite: 'vapi',
  )
endforeach

# Linters run when installed (always in CI).
clang_format = find_program('clang-format', required: false)
if clang_format.found()
  c_sources = run_command(python, '-c',
    'import pathlib,sys; print("\\n".join(str(p) for p in sorted(pathlib.Path(sys.argv[1]).rglob("*.[ch]"))))',
    meson.project_source_root() / 'lib', check: true).stdout().strip().split('\n')
  test('clang-format', clang_format,
    args: ['--dry-run', '--Werror'] + c_sources,
    suite: 'lint',
  )
endif

vala_lint = find_program('io.elementary.vala-lint', required: false)
if vala_lint.found()
  test('vala-lint', vala_lint,
    args: ['--config', meson.project_source_root() / 'vala-lint.conf',
           meson.project_source_root() / 'src', meson.project_source_root() / 'tests' / 'vapi'],
    suite: 'lint',
  )
endif
