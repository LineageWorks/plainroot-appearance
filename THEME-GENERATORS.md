# Attach a theme generator

Appearance discovers installed generators when you apply a wallpaper or palette
theme. The GUI and `plainroot-ctl appearance apply` call the same operation.
Each generator receives the same semantic palette and can choose different
colors for its own interface, widget, sprite art, or config file.

Install a directory containing `generator.json` under
`share/plainroot/appearance/generators/<target-id>/` in the application's
package. For a per-user generator, use
`${XDG_DATA_HOME:-$HOME/.local/share}/plainroot/appearance/generators/<target-id>/`.
Appearance searches the user data directory first, then the absolute entries in
`XDG_DATA_DIRS` in order. The first directory with a manifest for a given ID
wins. Use a stable reverse-DNS target ID. IDs and file names use ASCII letters,
digits, periods, underscores, and hyphens and cannot start with a period.

## Native targets

This generator uses the desktop's tertiary color pair as the target's primary
color pair. The mapping runs independently for light and dark and reads every
source role from the original palette, so the order of the mappings has no
effect.

```json
{
  "schema_version": 1,
  "ui_colors": {
    "primary": "tertiary",
    "on_primary": "on_tertiary"
  }
}
```

The role names are the keys under `material_roles` in the generated Appearance
bundle. Each target's active, light, and dark snapshots are stored under its ID
in `ui_targets` in that same bundle. A target inherits the desktop's other
colors, typography, spacing, and motion preferences.

- Toolkit consumers call
  `plainroot_toolkit_application_follow_theme_target_v1` for the UI context
  that should use the target. The context uses the desktop palette when its
  attachment is unavailable. Each context can subscribe to a different target.
- Other consumers can select a target with
  `plainroot_ui_theme_parse_target_bundle_json_v1`. The Plainroot Godot bridge
  exposes `PlainrootTheme.get_theme_target_tokens(target_id)` after
  `follow_system_theme()`. It returns an empty dictionary for an unavailable
  target. Snake uses its target's primary color for the snake sprite paint.

## Third-party extensions

An extension can include an `outputs` object with one or more output file names
mapped to UTF-8 template file names beside the manifest. It can also include
`ui_colors` for an app with both a native palette and an export.

```json
{
  "schema_version": 1,
  "outputs": {
    "theme.toml": "theme.toml.in"
  }
}
```

An expression such as `{{primary}}` emits the selected variant's color as
`#RRGGBB`. Use `{{light.primary}}` and `{{dark.primary}}` to reference
specific variants, or `{{variant}}` for the current mode name. Template text
outside these expressions is copied as-is. Appearance publishes output under
`${XDG_DATA_HOME:-$HOME/.local/share}/plainroot/appearance/targets/<target-id>/`.
An attachment can generate at most eight files of 64 KiB each. The overall
operation supports up to 32 attachments. Appearance renders and validates
their inputs before writing the theme artifacts. Apply reports failures in
the theme bundle outcome and leaves the settings selection intact on failure.

The optional Alacritty extension is a working example. Build Appearance with
`-Dalacritty_theme_extension=true` or install the example directory
`extensions/org.alacritty.Alacritty` into a generator search path. Apply a theme
and add the generated file to the `import` list in Alacritty's `[general]`
section. For the default user data directory, use this TOML entry.

```toml
[general]
import = ["~/.local/share/plainroot/appearance/targets/org.alacritty.Alacritty/theme.toml"]
```

Alacritty reads this file through its normal configuration import system. Set
the appropriate absolute path if you use a custom `XDG_DATA_HOME`.
[Alacritty configuration reference](https://alacritty.org/config-alacritty.html)
