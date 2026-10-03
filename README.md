# lattice-appearance

The LatticeDesktop appearance application is being reimplemented here on
`lattice-toolkit` and `lattice-ui`, replacing the GTK4 ForgeDE `looknfeel`
application. Generated themes are the primary workflow; installed themes will
remain a separate choice.

The initial vertical slice exercises stable palette-source and style-profile
IDs and updates a live light/dark UI preview. It is a preview prototype; it
does not yet scan wallpapers, save generated themes, or write desktop outputs.
Those are subsequent rewrite steps.
See [`lattice-appearance-roadmap.md`](../lattice-docs/lattice-appearance-roadmap.md)
for the naming model and migration plan.

## Build from the project-family checkout

Build `lattice-toolkit` and its dependencies first, then configure against the
uninstalled Meson metadata:

```sh
meson setup builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath ../lattice-toolkit/builddir/meson-uninstalled),$(realpath ../lattice-ui/builddir/meson-uninstalled),$(realpath ../lattice-wayland/builddir/meson-uninstalled)"
meson compile -C builddir
```

Run `./builddir/lattice-appearance`. An alternate font file can be passed as
the first argument.
