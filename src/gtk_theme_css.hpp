#pragma once

#include <string_view>

namespace plainroot::appearance::detail {

inline constexpr std::string_view gtk_color_aliases = R"css(
@define-color theme_bg_color @m3_surface;
@define-color theme_fg_color @m3_on_surface;
@define-color theme_base_color @m3_surface;
@define-color theme_text_color @m3_on_surface;
@define-color theme_selected_bg_color @m3_primary;
@define-color theme_selected_fg_color @m3_on_primary;
@define-color theme_unfocused_bg_color @m3_surface;
@define-color theme_unfocused_fg_color @m3_on_surface;
@define-color theme_unfocused_base_color @m3_surface;
@define-color theme_unfocused_text_color @m3_on_surface;
@define-color theme_unfocused_selected_bg_color @m3_secondary_container;
@define-color theme_unfocused_selected_fg_color @m3_on_secondary_container;
@define-color borders @m3_outline_variant;
@define-color unfocused_borders @m3_outline_variant;
@define-color insensitive_fg_color @m3_disabled_ink;
@define-color placeholder_text_color @m3_on_surface_variant;
@define-color accent_color @m3_primary;
@define-color accent_bg_color @m3_primary;
@define-color accent_fg_color @m3_on_primary;
@define-color window_bg_color @m3_surface;
@define-color window_fg_color @m3_on_surface;
@define-color view_bg_color @m3_surface;
@define-color view_fg_color @m3_on_surface;
@define-color headerbar_bg_color @m3_surface_container;
@define-color headerbar_fg_color @m3_on_surface;
@define-color card_bg_color @m3_surface_container_low;
@define-color card_fg_color @m3_on_surface;
@define-color popover_bg_color @m3_surface_container_high;
@define-color popover_fg_color @m3_on_surface;
@define-color dialog_bg_color @m3_surface_container_high;
@define-color dialog_fg_color @m3_on_surface;
@define-color sidebar_bg_color @m3_surface_container_low;
@define-color sidebar_fg_color @m3_on_surface;
@define-color destructive_color @m3_error;
@define-color destructive_bg_color @m3_error;
@define-color destructive_fg_color @m3_on_error;
@define-color error_color @m3_error;
@define-color focus_color @m3_primary;

@define-color m3_primary_hover alpha(@m3_primary, 0.08);
@define-color m3_primary_pressed alpha(@m3_primary, 0.12);
@define-color m3_neutral_hover alpha(@m3_on_surface, 0.08);
@define-color m3_neutral_pressed alpha(@m3_on_surface, 0.12);
@define-color m3_primary_fill_hover mix(@m3_primary, @m3_on_primary, 0.08);
@define-color m3_primary_fill_pressed mix(@m3_primary, @m3_on_primary, 0.12);
@define-color m3_selection_hover mix(@m3_secondary_container, @m3_on_secondary_container, 0.08);
@define-color m3_selection_pressed mix(@m3_secondary_container, @m3_on_secondary_container, 0.12);
@define-color m3_error_fill_hover mix(@m3_error, @m3_on_error, 0.08);
@define-color m3_error_fill_pressed mix(@m3_error, @m3_on_error, 0.12);
@define-color m3_disabled_fill alpha(@m3_on_surface, 0.12);
@define-color m3_disabled_ink alpha(@m3_on_surface, 0.38);
)css";

// The shared rules use GTK 3.24 and GTK 4 CSS properties. Keep rules for nodes
// that changed between toolkits in the corresponding version block.
inline constexpr std::string_view gtk_material_css = R"css(
window, dialog, .background {
  background-color: @m3_surface;
  color: @m3_on_surface;
}
headerbar, toolbar, .toolbar, actionbar, searchbar, menubar {
  background-image: none;
  background-color: @m3_surface_container;
  color: @m3_on_surface;
  border-color: @m3_outline_variant;
  box-shadow: none;
}
headerbar .title, .title-2 { font-weight: 600; }
.dim-label, .subtitle { color: @m3_on_surface_variant; }

frame > border, .frame, separator { border-color: @m3_outline_variant; }
separator { background: @m3_outline_variant; }
.card {
  background: @m3_surface_container_low;
  color: @m3_on_surface;
  border: 1px solid @m3_outline_variant;
  border-radius: 12px;
}

button {
  background-image: none;
  box-shadow: none;
  text-shadow: none;
  border: 1px solid @m3_outline;
  border-radius: 999px;
  padding: 7px 15px;
  color: @m3_primary;
  background-color: transparent;
}
button:hover { background: @m3_primary_hover; }
button:active { background: @m3_primary_pressed; }
button.flat, button.link, headerbar button, toolbar button, .toolbar button {
  border-color: transparent;
}
button.image-button, button.circular, button.titlebutton {
  padding: 6px;
}
button:checked {
  background: @m3_secondary_container;
  color: @m3_on_secondary_container;
  border-color: transparent;
}
button:checked:hover { background: @m3_selection_hover; }
button:checked:active { background: @m3_selection_pressed; }
button.suggested-action, button.suggested-action:checked {
  box-shadow: none;
  border-color: transparent;
  background: @m3_primary;
  color: @m3_on_primary;
}
button.suggested-action:hover {
  background: @m3_primary_fill_hover;
  color: @m3_on_primary;
  border-color: transparent;
  box-shadow: none;
}
button.suggested-action:active {
  background: @m3_primary_fill_pressed;
  color: @m3_on_primary;
  border-color: transparent;
  box-shadow: none;
}
button.destructive-action, button.destructive-action:checked {
  box-shadow: none;
  background: @m3_error;
  color: @m3_on_error;
  border-color: transparent;
}
button.destructive-action:hover {
  background: @m3_error_fill_hover;
  color: @m3_on_error;
  border-color: transparent;
  box-shadow: none;
}
button.destructive-action:active {
  background: @m3_error_fill_pressed;
  color: @m3_on_error;
  border-color: transparent;
  box-shadow: none;
}

button:disabled, button:hover:disabled {
  color: @m3_disabled_ink;
  border-color: @m3_disabled_fill;
  background: transparent;
}
button.flat:disabled, button.link:disabled, headerbar button:disabled,
toolbar button:disabled, .toolbar button:disabled { border-color: transparent; }
button.suggested-action:disabled, button.destructive-action:disabled,
button.suggested-action:checked:disabled, button.destructive-action:checked:disabled,
button:checked:disabled {
  background: @m3_disabled_fill;
  color: @m3_disabled_ink;
  border-color: transparent;
}

/* Junctions use the toolkit's sibling order, including right-to-left layouts. */
.linked > button:not(:only-child), .linked > entry:not(:only-child) {
  border-radius: 0;
}
.linked:not(.vertical) > :first-child:dir(ltr),
.linked:not(.vertical) > :last-child:dir(rtl) {
  border-top-left-radius: 10px;
  border-bottom-left-radius: 10px;
}
.linked:not(.vertical) > :last-child:dir(ltr),
.linked:not(.vertical) > :first-child:dir(rtl) {
  border-top-right-radius: 10px;
  border-bottom-right-radius: 10px;
}
.linked.vertical > :first-child {
  border-top-left-radius: 10px;
  border-top-right-radius: 10px;
}
.linked.vertical > :last-child {
  border-bottom-left-radius: 10px;
  border-bottom-right-radius: 10px;
}

entry, spinbutton, dropdown > button, combobox button.combo {
  background-image: none;
  box-shadow: none;
  border: 1px solid @m3_outline;
  color: @m3_on_surface;
  background-color: @m3_surface;
}
entry, spinbutton, dropdown > button, combobox button.combo { border-radius: 5px; }
entry { padding: 7px 10px; caret-color: @m3_primary; }
entry:hover, spinbutton:hover, dropdown > button:hover, combobox button.combo:hover {
  border-color: @m3_on_surface;
}
entry:focus, spinbutton:focus, dropdown > button:checked {
  border-color: @m3_primary;
  box-shadow: inset 0 0 0 1px @m3_primary;
  outline: none;
}
entry.error, spinbutton.error { color: @m3_error; border-color: @m3_error; }
entry.error:focus, spinbutton.error:focus { box-shadow: inset 0 0 0 1px @m3_error; }
entry:disabled, spinbutton:disabled, dropdown > button:disabled, combobox button.combo:disabled {
  color: @m3_disabled_ink;
  border-color: @m3_disabled_fill;
  background-color: @m3_surface;
}
spinbutton > entry, spinbutton > text {
  background-color: transparent;
  border-color: transparent;
}
spinbutton > button {
  border-radius: 0;
  border-color: transparent;
  padding: 5px;
}
textview, textview text, list, listview, treeview.view, columnview, gridview, .view {
  background-color: @m3_surface;
  color: @m3_on_surface;
}
selection, entry selection, textview text selection, row:selected, .view:selected, columnview row:selected,
listview row:selected, gridview child:selected {
  background-color: @m3_secondary_container;
  color: @m3_on_secondary_container;
}
row:selected:hover, .view:selected:hover { background: @m3_selection_hover; }
row.activatable:hover, row:hover:not(:selected) { background: @m3_neutral_hover; }
row.activatable:active { background: @m3_neutral_pressed; }
label:link, button.link { color: @m3_primary; }
label:visited, button.link:visited { color: @m3_tertiary; }
label:disabled { color: @m3_disabled_ink; }

check, radio {
  background-image: none;
  box-shadow: none;
  border: 2px solid @m3_on_surface_variant;
  background: transparent;
  color: @m3_on_surface_variant;
  min-width: 14px;
  min-height: 14px;
}
check { border-radius: 3px; }
radio { border-radius: 999px; }
check:hover, radio:hover { background: @m3_neutral_hover; }
check:active, radio:active { background: @m3_neutral_pressed; }
check:checked, check:indeterminate {
  background: @m3_primary;
  border-color: @m3_primary;
  color: @m3_on_primary;
}
check:checked:hover, check:indeterminate:hover { background: @m3_primary_fill_hover; }
check:checked, check:indeterminate, radio:checked { box-shadow: none; }
check:checked:active, check:indeterminate:active {
  background: @m3_primary_fill_pressed;
  box-shadow: none;
}
radio:checked {
  background: @m3_surface;
  color: @m3_primary;
  border-color: @m3_primary;
}
radio:checked:hover { background: @m3_primary_hover; }
radio:checked:active { background: @m3_primary_pressed; box-shadow: none; }
check:disabled, radio:disabled, radio:checked:disabled {
  border-color: @m3_disabled_ink;
  color: @m3_disabled_ink;
  background: transparent;
}
check:checked:disabled, check:indeterminate:disabled {
  background: @m3_disabled_ink;
  border-color: transparent;
  color: @m3_surface;
}

switch {
  background-image: none;
  background-color: @m3_surface_container_highest;
  border: 2px solid @m3_outline;
  border-radius: 999px;
  box-shadow: none;
  padding: 2px;
  min-width: 44px;
  color: @m3_on_surface_variant;
}
switch > slider {
  background-image: none;
  border: none;
  border-radius: 999px;
  background: @m3_outline;
  box-shadow: none;
  min-width: 18px;
  min-height: 18px;
}
switch:hover > slider { border: none; box-shadow: none; background: @m3_on_surface_variant; }
switch:active > slider { border: none; background: @m3_on_surface; }
switch:checked {
  background: @m3_primary;
  border-color: @m3_primary;
  color: @m3_on_primary;
}
switch:checked > slider { border: none; background: @m3_on_primary; }
switch:checked:hover { background: @m3_primary_fill_hover; }
switch:checked:active { background: @m3_primary_fill_pressed; }
switch:disabled, switch:checked:disabled {
  color: @m3_disabled_ink;
  border-color: @m3_disabled_ink;
  background: @m3_disabled_fill;
}
switch:disabled > slider, switch:checked:disabled > slider {
  background: @m3_disabled_ink;
}

scale trough, progressbar trough, levelbar trough {
  background-image: none;
  background-color: @m3_secondary_container;
  border-color: transparent;
  border-radius: 999px;
  box-shadow: none;
}
scale.horizontal trough, progressbar.horizontal trough { min-height: 4px; }
scale.vertical trough, progressbar.vertical trough { min-width: 4px; }
scale trough > highlight, scale trough > fill,
progressbar > trough > progress, levelbar block.filled {
  background-image: none;
  background-color: @m3_primary;
  border-color: transparent;
  border-radius: 999px;
  box-shadow: none;
}
scale trough > slider {
  background: @m3_primary;
  border: none;
  border-radius: 999px;
  box-shadow: none;
  min-width: 16px;
  min-height: 16px;
}
scale:hover trough > slider { background: @m3_primary_fill_hover; }
scale:active trough > slider { background: @m3_primary_fill_pressed; }
scale:disabled trough { background: @m3_disabled_fill; }
scale:disabled trough > slider, scale:disabled trough > highlight { background: @m3_disabled_ink; }
scrollbar,
scrollbar trough { background-image: none; background-color: transparent; }
scrollbar slider {
  background-image: none;
  background: @m3_outline;
  border-color: transparent;
  border-radius: 999px;
}
scrollbar slider:hover, scrollbar slider:active { background: @m3_on_surface_variant; }

notebook > header {
  background-image: none;
  background-color: @m3_surface_container;
  border-color: @m3_outline_variant;
}
notebook > header > tabs > tab {
  background-image: none;
  color: @m3_on_surface_variant;
  border-color: transparent;
}
notebook > header > tabs > tab:hover { background: @m3_neutral_hover; }
notebook > header > tabs > tab:checked {
  background-color: @m3_secondary_container;
  color: @m3_on_secondary_container;
  border-radius: 999px;
}
notebook > header.top > tabs > tab:checked, notebook > header.bottom > tabs > tab:checked,
notebook > header.left > tabs > tab:checked, notebook > header.right > tabs > tab:checked {
  box-shadow: none;
}
notebook > stack:not(:only-child) { background: @m3_surface; }
notebook > header > tabs > tab:disabled { color: @m3_disabled_ink; }
stacksidebar, .sidebar {
  background-color: @m3_surface_container_low;
  color: @m3_on_surface;
}

tooltip.background, tooltip {
  border-radius: 5px;
  background-image: none;
  background: @m3_inverse_surface;
  color: @m3_inverse_on_surface;
}
)css";

inline constexpr std::string_view gtk3_material_css = R"css(
entry placeholder { color: @m3_on_surface_variant; }
menu, .menu, popover.background {
  background-image: none;
  background-color: @m3_surface_container_high;
  color: @m3_on_surface;
  border: 1px solid @m3_outline_variant;
  border-radius: 8px;
}
menuitem:hover, menubar > menuitem:hover {
  background-color: @m3_neutral_hover;
  color: @m3_on_surface;
}
menuitem:disabled { color: @m3_disabled_ink; }
checkbutton:focus, radiobutton:focus, button:focus, switch:focus, scale:focus,
row:focus, notebook tab:focus {
  outline: 2px solid @m3_primary;
  outline-offset: 1px;
}
)css";

inline constexpr std::string_view gtk4_material_css = R"css(
entry > text > placeholder { color: @m3_on_surface_variant; }
entry > text { caret-color: @m3_primary; }
entry:focus-within, spinbutton:focus-within:not(.vertical) {
  border-color: @m3_primary;
  box-shadow: inset 0 0 0 1px @m3_primary;
  outline: none;
}
entry.error:focus-within, spinbutton.error:focus-within:not(.vertical) {
  border-color: @m3_error;
  box-shadow: inset 0 0 0 1px @m3_error;
}
entry > text > selection:focus-within {
  background: @m3_secondary_container;
  color: @m3_on_secondary_container;
}
popover > contents, popover > arrow {
  background-image: none;
  background-color: @m3_surface_container_high;
  color: @m3_on_surface;
  border-color: @m3_outline_variant;
}
popover > contents { border-radius: 8px; }
popover.menu modelbutton:hover { background-color: @m3_neutral_hover; }
popover.menu modelbutton:disabled { color: @m3_disabled_ink; }
button:focus:focus-visible, button.suggested-action:focus:focus-visible,
button.destructive-action:focus:focus-visible, checkbutton:focus-visible, switch:focus-visible,
scale:focus-visible,
dropdown > button:focus-visible, row:focus-visible, notebook tab:focus-visible {
  outline: 2px solid @m3_primary;
  outline-offset: 1px;
}
)css";

}  // namespace plainroot::appearance::detail
