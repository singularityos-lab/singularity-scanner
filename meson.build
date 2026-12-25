project('singularity-scanner',
  version: '0.1.0',
  meson_version: '>= 0.59.0'
)

i18n = import('i18n')
fs = import('fs')
subdir('po')

if get_option('legacy_vala')
  add_languages('vala', 'c')
  add_project_arguments('-DGETTEXT_PACKAGE="singularity-scanner"', language: 'c')
  gtk_dep = dependency('sit-1')
  gee_dep = dependency('gee-0.8')
  cairo_dep = dependency('cairo')
  sane_dep = dependency('sane-backends')

  libsingularity_dep = dependency('singularity-1.0',
    fallback: ['libsingularity', 'libsingularity_dep']
  )
  pdf_engine_dep = subproject('libsingularity').get_variable('libsingularity_pdf_dep')

  if not meson.is_subproject() and libsingularity_dep.type_name() == 'internal'
    libsingularity_vapi_dir = join_paths(meson.project_build_root(), 'subprojects', 'libsingularity')
    add_project_arguments(['--vapidir=' + libsingularity_vapi_dir], language: 'vala')
  endif

  bridge = static_library('scanner-bridge', 'legacy/src/sane-bridge.c', 'legacy/src/pdf-helper.c',
    dependencies: [dependency('glib-2.0'), sane_dep, cairo_dep])

  executable('singularity-scanner',
    files('legacy/src/scan.vala', 'legacy/src/export.vala', 'legacy/src/window.vala', 'legacy/src/app.vala', 'legacy/src/agent_intents.vala'),
    vala_args: ['--vapidir=' + meson.current_source_dir() / 'legacy' / 'vapi', '--pkg=sanebridge', '--pkg=pdfhelper'],
    include_directories: include_directories('legacy/src'),
    link_with: bridge,
    dependencies: [gtk_dep, gee_dep, cairo_dep, libsingularity_dep, pdf_engine_dep],
    install: true
  )

  test_export = executable('export-test', files('legacy/src/scan.vala', 'legacy/src/export.vala', 'legacy/tests/export_test.vala'),
    vala_args: ['--vapidir=' + meson.current_source_dir() / 'legacy' / 'vapi', '--pkg=sanebridge', '--pkg=pdfhelper'],
    include_directories: include_directories('legacy/src'),
    link_with: bridge,
    dependencies: [gtk_dep, gee_dep, cairo_dep, libsingularity_dep, pdf_engine_dep])
  test('export', test_export)
elif get_option('foundation_binary') == ''
  foundationc = find_program('foundationc')
  run_command('foundation', 'package', 'prepare', meson.current_source_dir() / 'singularity-scanner', check: true)
  custom_target('singularity-scanner',
    output: 'singularity-scanner',
    command: [foundationc, 'build', meson.current_source_dir() / 'singularity-scanner',
              '--backend', 'llvm', '--native-link', 'sinty-system-core', '-o', '@OUTPUT@'],
    build_always_stale: true,
    build_by_default: true,
    install: true,
    install_dir: get_option('bindir')
  )
else
  install_data(get_option('foundation_binary'),
    rename: 'singularity-scanner',
    install_mode: 'rwxr-xr-x',
    install_dir: get_option('bindir')
  )
endif

install_data('data/dev.sinty.scanner.desktop',
  install_dir: get_option('datadir') / 'applications'
)

if fs.exists('data/icons/dev.sinty.scanner.svg')
  install_data('data/icons/dev.sinty.scanner.svg',
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
  )
endif

iride = find_program('iride', required: get_option('iride'))
if iride.found()
  custom_target('iride-icon',
    input: 'data/icons/iride/iride.json',
    output: 'dev.sinty.scanner.iride',
    depend_files: files(
      'data/icons/iride/layers/000.svg',
      'data/icons/iride/layers/001.svg',
      'data/icons/iride/layers/002.svg',
      'data/icons/iride/layers/003.svg',
      'data/icons/iride/layers/004.svg',
      'data/icons/iride/layers/005.svg',
      'data/icons/iride/layers/006.svg',
      'data/icons/iride/layers/007.svg',
      'data/icons/iride/layers/008.svg',
      'data/icons/iride/layers/009.svg',
      'data/icons/iride/layers/010.svg',
      'data/icons/iride/layers/011.svg',
      'data/icons/iride/layers/012.svg',
      'data/icons/iride/layers/013.svg',
    ),
    command: [iride, 'build', meson.current_source_dir() / 'data' / 'icons' / 'iride', '@OUTPUT@'],
    install: true,
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
  )
endif

install_subdir('guide/C',
  install_dir: get_option('datadir') / 'singularity' / 'help'
)
