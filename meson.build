project('singularity-scanner', ['vala', 'c'],
  version: '0.1.0',
  meson_version: '>= 0.59.0'
)

i18n = import('i18n')
fs = import('fs')
add_project_arguments('-DGETTEXT_PACKAGE="singularity-scanner"', language: 'c')
subdir('po')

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

bridge = static_library('scanner-bridge', 'src/sane-bridge.c', 'src/pdf-helper.c',
  dependencies: [dependency('glib-2.0'), sane_dep, cairo_dep])

executable('singularity-scanner',
  files('src/scan.vala', 'src/export.vala', 'src/window.vala', 'src/app.vala', 'src/agent_intents.vala'),
  vala_args: ['--vapidir=' + meson.current_source_dir() / 'vapi', '--pkg=sanebridge', '--pkg=pdfhelper'],
  include_directories: include_directories('src'),
  link_with: bridge,
  dependencies: [gtk_dep, gee_dep, cairo_dep, libsingularity_dep, pdf_engine_dep],
  install: true
)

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

test_export = executable('export-test', files('src/scan.vala', 'src/export.vala', 'tests/export_test.vala'),
  vala_args: ['--vapidir=' + meson.current_source_dir() / 'vapi', '--pkg=sanebridge', '--pkg=pdfhelper'],
  include_directories: include_directories('src'),
  link_with: bridge,
  dependencies: [gtk_dep, gee_dep, cairo_dep, libsingularity_dep, pdf_engine_dep])
test('export', test_export)
