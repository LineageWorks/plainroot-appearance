project(
  'lattice-appearance',
  'cpp',
  version: '0.1.0',
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
  ],
)

toolkit_dep = dependency('lattice-toolkit', version: '>= 0.2.0')
ui_dep = dependency('lattice-ui', version: '>= 0.3.0')

executable(
  'lattice-appearance',
  [
    'src/main.cpp',
    'src/appearance_ui.cpp',
    'src/theme_model.cpp',
  ],
  include_directories: include_directories('src'),
  dependencies: [toolkit_dep, ui_dep],
  install: true,
)
