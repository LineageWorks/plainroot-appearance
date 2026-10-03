# lattice-appearance

The LatticeDesktop appearance application is being reimplemented here on
`lattice-toolkit` and `lattice-ui`, replacing the GTK4 ForgeDE `looknfeel`
application. Generated themes are the primary workflow; installed themes will
remain a separate choice.

The initial vertical slice discovers PNG/JPEG wallpaper files in `~/Pictures`,
`/usr/share/backgrounds`, and the optional
`LATTICE_APPEARANCE_WALLPAPER_DIR` or `XDG_PICTURES_DIR`. Selecting one loads
its preview on a worker thread and samples an accent palette. Nord and
Solarized remain built-in palette sources; Default, Retro, Modern, and Compact
are style profiles. The selected source updates a live light/dark UI preview.
One connected monitor is selected as the theme generation target. The initial
default is inferred from the output positioned at logical `(0, 0)`; if no
output is there, the first output reported by the compositor is selected.
Wayland does not provide a standard primary-output flag, so this is a startup
convention. The available output list is a startup snapshot and does not yet
refresh after monitor hotplug. Generated theme identity remains independent
of its selected output. Saving generated themes and writing desktop outputs
are subsequent rewrite steps.
See [`lattice-appearance-roadmap.md`](../lattice-docs/lattice-appearance-roadmap.md)
for the naming model and migration plan.

## Build from the project-family checkout

Build `lattice-core` and `lattice-toolkit` and their dependencies first, then
configure against the uninstalled Meson metadata:

```sh
meson setup builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath ../lattice-toolkit/builddir/meson-uninstalled),$(realpath ../lattice-ui/builddir/meson-uninstalled),$(realpath ../lattice-wayland/builddir/meson-uninstalled),$(realpath ../lattice-image/builddir/meson-uninstalled),$(realpath ../lattice-core/builddir/meson-uninstalled)"
meson compile -C builddir
```

Run `./builddir/lattice-appearance`. Pass `--debug` to include debug-level
startup and wallpaper loading records. Pass an alternate font as a positional
argument, for example:

```sh
./builddir/lattice-appearance --debug /path/to/font.ttf
```
