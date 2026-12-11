project(
  'plainroot-appearance',
  'cpp',
  version: '0.3.0',
  license: 'GPL-3.0-or-later',
  license_files: ['LICENSE'],
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
  ],
)

toolkit_dep = dependency('plainroot-toolkit', version: '>= 0.16.0')
ui_dep = dependency('plainroot-ui', version: '>= 0.24.0')
image_dep = dependency('plainroot-image', version: '>= 0.1.0')
core_dep = dependency('plainroot-core', version: '>= 0.3.0')
i18n_dep = dependency('plainroot-i18n', version: '>= 0.1.0')
settings_client_dep = dependency('plainroot-settings-client', version: '>= 0.2.0')
threads_dep = dependency('threads')
openssl_dep = dependency('openssl', version: '>= 3.0')
absl_strings_dep = dependency('absl_strings')
jansson_dep = dependency('jansson')
toml_dep = dependency('tomlplusplus', version: '>= 3.4.0')
gio_dep = dependency('gio-2.0')

subdir('po')

fs = import('fs')
mcu_source_option = get_option('material_color_utilities_source_dir')
if mcu_source_option == ''
  mcu_source_dir = join_paths(meson.project_source_root(), '..', 'third_party',
                              'material-color-utilities')
elif fs.is_absolute(mcu_source_option)
  mcu_source_dir = mcu_source_option
else
  mcu_source_dir = join_paths(meson.project_source_root(), mcu_source_option)
endif
if not fs.is_dir(mcu_source_dir / 'cpp') or not fs.exists(mcu_source_dir / 'LICENSE')
  error('Material Color Utilities source not found at ' + mcu_source_dir +
        '; initialize third_party/material-color-utilities or set ' +
        '-Dmaterial_color_utilities_source_dir=/path/to/source')
endif

mcu_include_arg = '-I' + mcu_source_dir
mcu_library = static_library(
  'material-color-utilities-scheme',
  [
    mcu_source_dir / 'cpp/blend/blend.cc',
    mcu_source_dir / 'cpp/cam/cam.cc',
    mcu_source_dir / 'cpp/cam/hct.cc',
    mcu_source_dir / 'cpp/cam/hct_solver.cc',
    mcu_source_dir / 'cpp/cam/viewing_conditions.cc',
    mcu_source_dir / 'cpp/contrast/contrast.cc',
    mcu_source_dir / 'cpp/dislike/dislike.cc',
    mcu_source_dir / 'cpp/dynamiccolor/dynamic_color.cc',
    mcu_source_dir / 'cpp/dynamiccolor/dynamic_scheme.cc',
    mcu_source_dir / 'cpp/dynamiccolor/material_dynamic_colors.cc',
    mcu_source_dir / 'cpp/palettes/tones.cc',
    mcu_source_dir / 'cpp/scheme/scheme_tonal_spot.cc',
    mcu_source_dir / 'cpp/utils/utils.cc',
  ],
  cpp_args: [mcu_include_arg],
  dependencies: [absl_strings_dep],
  override_options: ['warning_level=0'],
  install: false,
)
mcu_dep = declare_dependency(
  link_with: mcu_library,
  compile_args: [mcu_include_arg],
  dependencies: [absl_strings_dep],
)

cursor_feature = get_option('cursor_theme_generation')
cursor_dependencies = [
  dependency('xcursor', required: cursor_feature),
  dependency('librsvg-2.0', version: '>= 2.46', required: cursor_feature),
  dependency('libarchive', required: cursor_feature),
]
cursor_sources = []
cursor_args = []
cursor_package_requires = []
if cursor_dependencies[0].found() and cursor_dependencies[1].found() and cursor_dependencies[2].found()
  cursor_sources = ['src/cursor_theme_exporter.cpp']
  cursor_args = ['-DPLAINROOT_APPEARANCE_CURSOR_EXPORT']
  cursor_package_requires = ['xcursor', 'librsvg-2.0 >= 2.46', 'libarchive']
else
  cursor_dependencies = []
endif

appearance_operations_library = shared_library(
  'plainroot-appearance-operations',
  [
    'src/appearance_operations.cpp',
    'src/appearance_operations_apply.cpp',
    'src/generated_file.cpp',
    'src/theme_targets.cpp',
    'src/gtk_theme_exporter.cpp',
    'src/terminal_theme_exporter.cpp',
    'src/wezterm_theme_exporter.cpp',
    'src/operations_theme_model.cpp',
    'src/material_theme_generator.cpp',
    'src/wallpaper_palette.cpp',
    'src/wallpaper_catalog_discovery.cpp',
    'src/wallpaper_catalog_api.cpp',
  ] + cursor_sources,
  include_directories: include_directories('include', 'src'),
  dependencies: [ui_dep, core_dep, i18n_dep, settings_client_dep,
                 openssl_dep, mcu_dep, jansson_dep, toml_dep, gio_dep] + cursor_dependencies,
  cpp_args: ['-DPLAINROOT_APPEARANCE_OPERATIONS_BUILD',
             '-fvisibility-inlines-hidden'] + cursor_args,
  version: '0.1.0',
  soversion: '0',
  gnu_symbol_visibility: 'hidden',
  link_args: ['-Wl,--version-script=' +
    (meson.current_source_dir() / 'plainroot-appearance-operations.map')],
  link_depends: files('plainroot-appearance-operations.map'),
  install: true,
)

install_headers(
  'include/plainroot/appearance/operations.h',
  subdir: 'plainroot/appearance',
)

pkg = import('pkgconfig')
pkg.generate(
  appearance_operations_library,
  name: 'plainroot-appearance-operations',
  description: 'Headless appearance operations and wallpaper catalog for PlainrootDE',
  version: '0.1.0',
  subdirs: '.',
  requires_private: [
    'plainroot-ui >= 0.24.0',
    'plainroot-core >= 0.5.0',
    'plainroot-i18n >= 0.1.0',
    'plainroot-settings-client >= 0.2.0',
    'openssl >= 3.0',
    'absl_strings',
    'jansson',
    'tomlplusplus >= 3.4.0',
    'gio-2.0',
  ] + cursor_package_requires,
)

install_data(
  mcu_source_dir / 'LICENSE',
  install_dir: join_paths(get_option('datadir'), 'licenses',
                          'plainroot-appearance', 'material-color-utilities'),
)

executable(
  'plainroot-appearance',
  [
    'src/main.cpp',
    'src/appearance_apply.cpp',
    'src/appearance_ui.cpp',
    'src/appearance_ui_selection.cpp',
    'src/appearance_ui_wallpaper.cpp',
    'src/appearance_ui_display.cpp',
    'src/appearance_window.cpp',
    'src/appearance_ui_contrast.cpp',
    'src/theme_model.cpp',
    'src/theme_contrast.cpp',
    'src/wallpaper_catalog.cpp',
    'src/wallpaper_command.cpp',
    'src/wallpaper_loader.cpp',
  ],
  include_directories: include_directories('include', 'src'),
  link_with: appearance_operations_library,
  dependencies: [toolkit_dep, ui_dep, image_dep, core_dep,
                 i18n_dep, settings_client_dep, threads_dep,
                 jansson_dep, gio_dep],
  install: true,
)

if get_option('alacritty_theme_extension')
  install_subdir('extensions/org.alacritty.Alacritty',
    install_dir: get_option('datadir') / 'plainroot/appearance/generators')
endif

gtk_theme_exporter_test = executable(
  'plainroot-gtk-theme-exporter-tests',
  [
    'tests/gtk_theme_exporter_test.cpp',
    'src/gtk_theme_exporter.cpp',
    'src/material_theme_generator.cpp',
    'src/operations_theme_model.cpp',
  ],
  include_directories: include_directories('src'),
  dependencies: [ui_dep, core_dep, i18n_dep, mcu_dep],
)
test('Material 3 GTK theme files and variants', gtk_theme_exporter_test)

wallpaper_catalog_test = executable(
  'plainroot-wallpaper-catalog-tests',
  'tests/wallpaper_catalog_test.cpp',
  include_directories: include_directories('include'),
  link_with: appearance_operations_library,
)
foreach case : ['localized', 'absolute', 'disabled', 'exported-home', 'missing-target', 'fallback']
  test('XDG Pictures wallpaper catalog: ' + case, wallpaper_catalog_test, args: [case])
endforeach

terminal_theme_exporter_test = executable(
  'plainroot-terminal-theme-exporter-tests',
  [
    'tests/terminal_theme_exporter_test.cpp',
    'src/generated_file.cpp',
    'src/terminal_theme_exporter.cpp',
    'src/wezterm_theme_exporter.cpp',
    'src/material_theme_generator.cpp',
    'src/operations_theme_model.cpp',
  ],
  include_directories: include_directories('src'),
  dependencies: [ui_dep, core_dep, i18n_dep, mcu_dep, toml_dep, gio_dep],
)
test('Terminal palette exports preserve user configuration', terminal_theme_exporter_test)
