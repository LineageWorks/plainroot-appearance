# Changelog

## Unreleased

- Preserve user files at the Vim and WezTerm integration paths and export a generated WezTerm module alongside each palette.
- Preserve valid Starship settings when generating a palette, including quoted keys and multiline formats.
- Discover wallpapers in the configured XDG Pictures folder and honor its disabled setting.
- Document how to load the generated Bash, Starship, and WezTerm files.
- Keep live GTK 4 clients on the selected palette when theme and color
  preference notifications arrive separately.
- Announce the result of Apply to screen readers while keeping focus on the
  Apply button.
- Protect newer output wallpaper changes from stale Appearance applies.
  Reject stale revisions before exporting artifacts and during settings commit.
