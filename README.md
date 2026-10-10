# lattice-appearance

The LatticeDesktop appearance application is built on `lattice-toolkit` and
`lattice-ui`. Generated themes are the primary workflow; installed themes
will remain a separate choice.

The initial vertical slice discovers PNG/JPEG wallpaper files in `~/Pictures`,
`/usr/share/backgrounds`, and the optional
`LATTICE_APPEARANCE_WALLPAPER_DIR` or `XDG_PICTURES_DIR`. Selecting one loads
its preview on a worker thread and samples up to five perceptually distinct,
visible colors. Material 3 Tonal Spot turns the seed into semantic roles for
primary, secondary, tertiary, error, and surfaces in light and dark variants.
The generated theme preview shows paired role colors and their WCAG contrast
ratios. The version 4 manifest keeps the complete Material role set, sampled
colors, and the previous accent palette field for compatibility. Nord and
Solarized remain built-in palette sources; Default, Retro, Modern, and Compact
are style profiles. The selected source updates the UI theme and light/dark
contrast preview.
For wallpaper sampling, choose a palette strategy: **Balanced** ranks common
color neighborhoods with a slight saturation preference, **Dominant colors**
prioritizes image coverage, and **Vivid colors** favors saturated regions.
The selected strategy is part of the generated theme identity and saved
manifest.
One connected monitor is selected as the wallpaper apply target. Appearance
uses the saved default output from `lattice-settingsd` when it is connected.
Otherwise, it falls back to the output at logical `(0, 0)`, then the first
output reported by the compositor. Choose a monitor in the target dropdown
and select **Set selected monitor as default** to save it across sessions.
Appearance uses that output's saved wallpaper assignment as the initial
palette image, including files outside the usual wallpaper folders. Other
connected outputs' assigned images are also added to the picker. If the
default output has no assigned wallpaper, choose an image from the catalog.
Wayland does not provide a standard primary-output flag, so the fallback is a
startup convention. The available output list is a startup snapshot and does
not yet refresh after monitor hotplug. Generated theme identity remains
independent of its selected output. Future multi-monitor palette sampling
will keep the default monitor as its strongest influence.

Changing the preview has no desktop side effects. **Apply to desktop** writes
the generated semantic theme manifest under
`$XDG_DATA_HOME/lattice-appearance/themes/` (or
`~/.local/share/lattice-appearance/themes/`), exports GTK 3 and GTK 4 CSS under
`$XDG_DATA_HOME/themes/` (or `~/.local/share/themes/`), and selects the
generated GTK theme, stable Lattice theme ID, and light/dark mode through
`lattice-settingsd`. GTK applications that honor user GTK themes can consume
the generated CSS; applications that enforce their own styling may continue
to follow only the light/dark preference. For wallpaper-derived themes,
Appearance also assigns the source image to the selected monitor. Palette-only
themes leave the wallpaper unchanged. `lattice-wallpaperd` applies wallpaper
assignments live; its Lua output configuration remains the fallback when no
Appearance assignment exists. Wiring toolkit applications to load the
selected Lattice theme bundle is a follow-up integration step.

Apply also writes an opt-in Bash prompt script (`<theme-name>.bash`) and a Vim
colorscheme (`<theme-name>.vim`) alongside the theme manifest in
`$XDG_DATA_HOME/lattice-appearance/themes/` (or
`~/.local/share/lattice-appearance/themes/`). Bash has no shared theme-loading
convention, so `~/.bashrc.d/lattice.sh` loads the generated script for a plain
Bash prompt. When Starship is active, Apply also writes a Starship palette
configuration that preserves the current Starship options; the Bash loader
selects it through `STARSHIP_CONFIG`. Apply writes WezTerm colors to
`$XDG_CONFIG_HOME/wezterm/lattice-appearance-colors.lua` (or
`~/.config/wezterm/lattice-appearance-colors.lua`). Add
`config.colors = require 'lattice-appearance-colors'` to `.wezterm.lua`; the
module reload is watched by WezTerm, so applying another theme updates open
windows automatically. Load the Vim colorscheme with
`:source /path/to/<theme-name>.vim`, or copy it into a Vim `colors/` runtime
directory to select it by name. User shell, Starship, and Vim configuration
files remain unchanged.
See [`lattice-appearance-roadmap.md`](../lattice-docs/lattice-appearance-roadmap.md)
for the naming model and migration plan.

## Build from the project-family checkout

Build `lattice-core` and `lattice-toolkit` and their dependencies first, then
configure against the uninstalled Meson metadata:

```sh
meson setup builddir --prefix=/usr \
  -Dmaterial_color_utilities_source_dir="$(realpath ../third_party/material-color-utilities)" \
  -Dpkg_config_path="$(realpath ../lattice-toolkit/builddir/meson-uninstalled),$(realpath ../lattice-ui/builddir/meson-uninstalled),$(realpath ../lattice-wayland/builddir/meson-uninstalled),$(realpath ../lattice-image/builddir/meson-uninstalled),$(realpath ../lattice-core/builddir/meson-uninstalled),$(realpath ../lattice-settings-client/builddir/meson-uninstalled)"
meson compile -C builddir
```

Appearance generates Material 3 Tonal Spot schemes through the pinned
Material Color Utilities C++ source. Wallpaper palette extraction remains
local to Appearance and supplies the seed color. The build requires the
Abseil strings development package used by upstream Material Color Utilities,
and installed applications need its runtime libraries.

Run `./builddir/lattice-appearance`. Pass `--debug` to include debug-level
startup and wallpaper loading records. Pass an alternate font as a positional
argument, for example:

```sh
./builddir/lattice-appearance --debug /path/to/font.ttf
```

## License

Copyright © 2026 Alexei Nasra. This project is licensed under the GNU General Public License, version 3 or any later version. See [LICENSE](LICENSE).
