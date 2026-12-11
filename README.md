# plainroot-appearance

The PlainrootDE appearance application is built on `plainroot-toolkit` and
`plainroot-ui`. Generated themes are the primary workflow; installed themes
will remain a separate choice.

The wallpaper catalog discovers files with supported wallpaper-image suffixes
in the configured XDG Pictures directory and `/usr/share/backgrounds`.
It uses `~/Pictures` when there is no Pictures setting. Pointing the Pictures
setting at the home directory disables that search location. The optional
`PLAINROOT_APPEARANCE_WALLPAPER_DIR` and `XDG_PICTURES_DIR` environment
variables add search locations. Wallpaper formats
include PNG, JPEG, GIF, BMP, WebP, JPEG XL, TIFF, static SVG, AVIF, HEIF/HEIC,
Camera RAW, JPEG 2000, TGA, Netpbm, OpenEXR, and Radiance HDR. The catalog uses
suffixes to find candidates; the shared decoder validates file content and may
reject files outside its documented format profile. See the
[image library README](../plainroot-image/README.md) for supported profiles,
limits, and build dependencies. Selecting an image loads its preview on a
worker thread and samples up to five perceptually distinct, visible colors.
Material 3 Tonal Spot turns the seed into semantic roles for
primary, secondary, tertiary, error, and surfaces in light and dark variants.
The Desktop page shows the whole wallpaper with an optional sample interface.
Theme settings sit beside the preview when space allows and stack beneath it
at narrow widths. The wallpaper catalog uses a keyboard-accessible thumbnail
grid. Paired light and dark swatches show the generated palette, and
**Advanced semantic colors and contrast** expands the contrast ratios for
semantic text roles. The debug log also records the ratios. The version 6
manifest keeps the complete Material role set, sampled colors, and the
previous accent palette field for compatibility. Nord and
Solarized remain built-in palette sources; Default, Retro, Modern, and Compact
are style profiles. Preview changes recolor the Appearance window. Use
**Apply to desktop** to save the theme system-wide and assign the selected
image to the named monitor when using a wallpaper-derived theme.
For wallpaper sampling, choose a palette strategy: **Balanced** ranks common
color neighborhoods with a slight saturation preference, **Dominant colors**
prioritizes image coverage, and **Vivid colors** favors saturated regions.
The selected strategy is part of the generated theme identity and saved
manifest. At startup, Appearance restores the active generated source, profile,
palette strategy, color mode, and saved wallpaper palette before creating its
window. Each subsequent selection previews its colors in the Appearance window;
the active desktop theme remains unchanged until you apply it.
One connected monitor is selected as the wallpaper apply target. Appearance
uses the saved default output from `plainroot-settingsd` when it is connected.
Otherwise, it falls back to the output at logical `(0, 0)`, then the first
output reported by the compositor. Choose a monitor from the Display tiles
or the **Choose a target monitor** dropdown
and select **Set selected monitor as default** to save it across sessions.
Appearance uses that output's saved wallpaper assignment as the initial
palette image, including files outside the usual wallpaper folders. Other
connected outputs' assigned images are also added to the picker. If the
default output has no assigned wallpaper, choose an image from the catalog.
The fallback uses the compositor's logical output positions. Display updates
the list while monitors connect and disconnect. When the current target
disconnects, select a connected monitor before saving any per-monitor changes.
Generated theme identity remains independent of its selected output.
Future multi-monitor palette sampling
will keep the default monitor as its strongest influence.

The Display page previews and saves per-output wallpaper assignments through
the typed settings client. Assign the selected image, use a solid `#RRGGBB`
color, or clear to black. Display has separate actions for applying the
assignment, saving audio-reactive effects, and setting the default monitor.
These actions preserve the current Desktop preview. Wallpaperd listens for
saved assignments and effects.

**Close Appearance** exits the application. **Window controls** offers
**Minimize to tray** when a system tray host is available. Activating the tray
icon restores the current page and preview. On supported Hyprland sessions,
the menu also offers **Toggle floating mode**.

The Desktop and Display layouts follow the [Appearance v1.0 design studies](https://github.com/LineageWorks/plainroot-art/tree/71d0d89c834f1e0b0f2e741978ef58060cdd7dc7/design-system/applications/appearance/v1.0).

The same wallpaper catalog is available through the versioned operations C
API, the standalone `plainroot-appearance wallpapers` command, and
`plainroot-ctl appearance wallpapers`. Both commands list all catalog locations
by default and accept `--location system` or `--location home` to filter the
results without contacting the settings service or starting the UI.

```sh
just run-appearance wallpapers
just run-appearance wallpapers --location home
just run-appearance wallpapers --json --location system
```

Changing the preview has no desktop side effects. **Apply to desktop** writes
the generated semantic theme manifest under
`$XDG_DATA_HOME/plainroot/appearance/themes/` (or
`~/.local/share/plainroot/appearance/themes/`), exports GTK 3 and GTK 4 CSS under
`$XDG_DATA_HOME/themes/` (or `~/.local/share/themes/`), and selects the
generated GTK theme, stable PlainrootDE theme ID, and light/dark mode through
`plainroot-settingsd`. GTK applications that honor user GTK themes can consume
the generated CSS; applications that enforce their own styling may continue
to follow only the light/dark preference. For wallpaper-derived themes,
Appearance also assigns the source image to the selected monitor. Palette-only
themes leave the wallpaper unchanged. `plainroot-wallpaperd` applies wallpaper
assignments live; its Lua output configuration remains the fallback when no
Appearance assignment exists. The generated manifest includes a versioned
`ui_theme` snapshot with all semantic colors, spacing, and UI metrics. Toolkit
windows follow the selected generated theme at startup and respond to later
`ActiveTheme` and `ColorScheme` changes. Consumers that own a separate theme
policy can opt out through the toolkit's manual-theme application flag.

Apply checks the selected output's wallpaper revision before generating files
and when committing settings. A newer color, image, or effect change causes a
conflict. Select Apply again after reviewing the current settings. This
operation uses `plainroot-settings-client` 0.2.0 and the matching v2
Appearance methods in Settingsd.

Apply writes Bash, Vim, and Starship integration files alongside the theme
manifest in
`$XDG_DATA_HOME/plainroot/appearance/themes/` (or
`~/.local/share/plainroot/appearance/themes/`): a prompt script
(`<theme-name>.bash`), a Vim colorscheme (`<theme-name>.vim`), and a
Starship palette (`<theme-name>.starship.toml`) and a WezTerm color module
(`<theme-name>.wezterm.lua`). Apply also maintains `~/.vim/color.vim`
when that path is absent or contains a Plainroot-generated file. Source it with
`:source ~/.vim/color.vim`, or add that command to `.vimrc` to load the
generated colors automatically. Source the generated Bash script from your
shell configuration to use its prompt. To use the Starship palette, set
`STARSHIP_CONFIG` to the generated TOML before initializing Starship.
The export preserves settings and custom palette colors from your existing
Starship configuration in the generated file. Appearance validates the base
TOML before writing theme artifacts or committing the new desktop theme.
The WezTerm module is also available at
`$XDG_CONFIG_HOME/wezterm/plainroot-appearance-colors.lua` when that path
is absent or contains a Plainroot-generated file. Existing user files and
symbolic links are preserved at both integration paths. Load the theme's
Vim or WezTerm file from the Appearance data directory in that case.
See [`plainroot-appearance-roadmap.md`](../plainroot-docs/plainroot-appearance-roadmap.md)
for the naming model and migration plan.

## Generated GTK themes

Appearance uses the selected Material 3 palette to style GTK 3 and GTK 4.
Their theme directories contain `gtk.css` for the applied mode and explicit
light and dark stylesheets for toolkits that request a variant. GTK 4.20
and later load palette updates from versioned stylesheets as the desktop
color preference changes. Earlier GTK releases use the static variants.
The generator inherits each GTK version's native widget baseline and applies
paired colors to suggested and destructive actions, outlined inputs, selected rows and
tabs, checkboxes, radios, switches, sliders, and progress bars. Focus, hover,
press, and disabled states have separate treatments. GTK controls retain their
native text direction and input behavior.

The theme is selected through the usual Appearance Apply action. GTK
applications that accept the active theme load it by name. Some applications
own their styling and use the desktop light or dark preference separately.

## Generated cursor theme

Apply recolors the Oreo cursor artwork with the selected Material 3 palette
and writes `Plainroot-Oreo` under `$XDG_DATA_HOME/icons/` (by default,
`~/.local/share/icons/`). The same theme contains Xcursor images at 16, 24,
32, 48, 64, and 96 pixels and scalable Hyprcursor artwork. It includes the
Wayland cursor-shape protocol names, legacy Xcursor aliases, and Oreo’s wait
and progress animations.

Select `Plainroot-Oreo` in the desktop’s cursor settings. On desktops that use
GSettings, run `gsettings set org.gnome.desktop.interface cursor-theme Plainroot-Oreo`.
On Hyprland, `hyprctl setcursor Plainroot-Oreo 24` selects the Hyprcursor theme at
24 pixels. Later Appearance applies regenerate the same theme name with the current
palette. Run the same command to reload the theme in a running compositor.
When using a custom `XDG_DATA_HOME`, include it in the compositor’s
`XDG_DATA_DIRS` so Hyprcursor can find the generated theme.

Cursor generation uses the Oreo sources provided by `plainroot-art` and is
available when built with libXcursor, librsvg, and libarchive. Set
`-Dcursor_theme_generation=enabled` to require these dependencies at build time.

## Attach app and widget generators

Applications, widgets, and third-party extensions can install a generator
manifest. Each attachment maps semantic colors for a native target or
renders files for the target application's native import mechanism.
[Theme generator contract](THEME-GENERATORS.md)

## Build from the project-family checkout

Build `plainroot-core` and `plainroot-toolkit` and their dependencies first, then
configure against the uninstalled Meson metadata:

```sh
meson setup builddir --prefix=/usr \
  -Dmaterial_color_utilities_source_dir="$(realpath ../third_party/material-color-utilities)" \
  -Dpkg_config_path="$(realpath ../plainroot-toolkit/builddir/meson-uninstalled),$(realpath ../plainroot-ui/builddir/meson-uninstalled),$(realpath ../plainroot-wayland/builddir/meson-uninstalled),$(realpath ../plainroot-image/builddir/meson-uninstalled),$(realpath ../plainroot-core/builddir/meson-uninstalled),$(realpath ../plainroot-settings-client/builddir/meson-uninstalled)"
meson compile -C builddir
```

`plainroot-appearance-operations` is a versioned shared library built and
installed with the application. Its C-compatible API provides headless theme
generation, wallpaper palette extraction, stable theme identity parsing, and
an owned prepare/apply plan, plus a wallpaper catalog query for enumerating
home and system image sources. Preparation validates and copies the request but
does not write files or contact `plainroot-settingsd`; applying the plan writes
the theme artifacts and then updates settings. The plan uses the stable output
name for wallpaper assignment. Preview upload, window events, and the user's
explicit Apply action remain owned by the GUI. Public headers expose no UI,
toolkit, Wayland, or Vulkan types. The generated theme implementation retains a
private `plainroot-ui` semantic theme dependency for compatibility.

Material 3 Tonal Spot schemes are generated through the pinned Material Color
Utilities C++ source. The operations library also owns wallpaper palette
extraction, which supplies the seed color. The build requires the Abseil
strings development package used by upstream Material Color Utilities, and
installed applications need its runtime libraries. The Starship exporter requires
`tomlplusplus` 3.4 or later for parsing and serializing TOML.

Run `./builddir/plainroot-appearance`. Pass `--debug` to include debug-level
startup and wallpaper loading records. Pass an alternate font as a positional
argument, for example:

```sh
./builddir/plainroot-appearance --debug /path/to/font.ttf
```

## License

Copyright © 2026 Alexei Nasra. This project is licensed under the GNU General Public License, version 3 or any later version. See [LICENSE](LICENSE).
