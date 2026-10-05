project(
  'lattice-appearance',
  'cpp',
  version: '0.1.0',
  license: 'GPL-3.0-or-later',
  license_files: ['LICENSE'],
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
  ],
)

toolkit_dep = dependency('lattice-toolkit', version: '>= 0.2.0')
ui_dep = dependency('lattice-ui', version: '>= 0.5.0')
image_dep = dependency('lattice-image', version: '>= 0.1.0')
core_dep = dependency('lattice-core', version: '>= 0.1.0')
settings_client_dep = dependency('lattice-settings-client', version: '>= 0.1.0')
threads_dep = dependency('threads')
openssl_dep = dependency('openssl', version: '>= 3.0')

executable(
  'lattice-appearance',
  [
    'src/main.cpp',
    'src/appearance_apply.cpp',
    'src/gtk_theme_exporter.cpp',
    'src/terminal_theme_exporter.cpp',
    'src/wezterm_theme_exporter.cpp',
    'src/appearance_ui.cpp',
    'src/appearance_ui_selection.cpp',
    'src/theme_model.cpp',
    'src/wallpaper_palette.cpp',
    'src/wallpaper_catalog.cpp',
    'src/wallpaper_loader.cpp',
  ],
  include_directories: include_directories('src'),
  dependencies: [toolkit_dep, ui_dep, image_dep, core_dep,
                 settings_client_dep, threads_dep, openssl_dep],
  install: true,
)
