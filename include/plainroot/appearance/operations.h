/**
 * @file
 * @brief Headless theme and wallpaper catalog, preview generation, and transactional appearance operations.
 *
 * Use the operations independently of graphical widgets. Preview generation
 * and applying preferences are separate steps. Commit appearance changes
 * through the settings service.
 */

#ifndef PLAINROOT_APPEARANCE_OPERATIONS_H
#define PLAINROOT_APPEARANCE_OPERATIONS_H

#include <stddef.h>
#include <stdint.h>

#if defined _WIN32 || defined __CYGWIN__
#  ifdef PLAINROOT_APPEARANCE_OPERATIONS_BUILD
#    define PLAINROOT_APPEARANCE_OPERATIONS_API __declspec(dllexport)
#  else
#    define PLAINROOT_APPEARANCE_OPERATIONS_API __declspec(dllimport)
#  endif
#elif defined __GNUC__
#  define PLAINROOT_APPEARANCE_OPERATIONS_API __attribute__((visibility("default")))
#else
#  define PLAINROOT_APPEARANCE_OPERATIONS_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PLAINROOT_APPEARANCE_OPERATIONS_ABI_VERSION 1u
#define PLAINROOT_APPEARANCE_PALETTE_COLOR_LIMIT_V1 5u
#define PLAINROOT_APPEARANCE_COLOR_ROLE_COUNT_V1 47u
#define PLAINROOT_APPEARANCE_STATUS_COLOR_ROLE_COUNT_V1 12u
#define PLAINROOT_APPEARANCE_SPACING_COUNT_V1 8u
#define PLAINROOT_APPEARANCE_CONTENT_ID_CAPACITY_V1 65u

typedef enum plainroot_appearance_result_v1 {
  PLAINROOT_APPEARANCE_RESULT_OK = 0,
  PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT = 1,
  PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION = 2,
  PLAINROOT_APPEARANCE_RESULT_PALETTE_NOT_READY = 3,
  PLAINROOT_APPEARANCE_RESULT_OUTPUT_REQUIRED = 4,
  PLAINROOT_APPEARANCE_RESULT_INVALID_STATE = 5,
  PLAINROOT_APPEARANCE_RESULT_INSUFFICIENT_SPACE = 6,
  PLAINROOT_APPEARANCE_RESULT_IO_ERROR = 7,
  PLAINROOT_APPEARANCE_RESULT_SETTINGS_ERROR = 8,
  PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR = 9,
  PLAINROOT_APPEARANCE_RESULT_CONFLICT = 10,
} plainroot_appearance_result_v1;

typedef enum plainroot_appearance_apply_target_v1 {
  PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE = 1,
  PLAINROOT_APPEARANCE_APPLY_TARGET_GTK_THEME = 2,
  PLAINROOT_APPEARANCE_APPLY_TARGET_TERMINAL_THEMES = 3,
  PLAINROOT_APPEARANCE_APPLY_TARGET_WEZTERM_THEME = 4,
  PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS = 5,
  PLAINROOT_APPEARANCE_APPLY_TARGET_WALLPAPER = 6,
} plainroot_appearance_apply_target_v1;

typedef enum plainroot_appearance_apply_status_v1 {
  PLAINROOT_APPEARANCE_APPLY_NOT_ATTEMPTED = 0,
  PLAINROOT_APPEARANCE_APPLY_SUCCEEDED = 1,
  PLAINROOT_APPEARANCE_APPLY_FAILED = 2,
  PLAINROOT_APPEARANCE_APPLY_NOT_REQUESTED = 3,
} plainroot_appearance_apply_status_v1;

#define PLAINROOT_APPEARANCE_APPLY_OUTCOME_COUNT_V1 6u
typedef struct plainroot_appearance_apply_outcome_v1 {
  uint32_t target;
  uint32_t status;
} plainroot_appearance_apply_outcome_v1;

/** A fixed-size report lets callers identify completed side effects after a
 * partial filesystem or settings failure. Initialize struct_size first.
 * Target statuses describe artifact groups; error_buffer includes a failed
 * file path or service diagnostic. */
typedef struct plainroot_appearance_apply_report_v1 {
  uint32_t struct_size;
  uint32_t result;
  uint32_t outcome_count;
  plainroot_appearance_apply_outcome_v1
      outcomes[PLAINROOT_APPEARANCE_APPLY_OUTCOME_COUNT_V1];
} plainroot_appearance_apply_report_v1;

typedef enum plainroot_appearance_palette_source_v1 {
  PLAINROOT_APPEARANCE_PALETTE_NORD_V1 = 1,
  PLAINROOT_APPEARANCE_PALETTE_SOLARIZED_V1 = 2,
  PLAINROOT_APPEARANCE_PALETTE_WALLPAPER_V1 = 3,
} plainroot_appearance_palette_source_v1;

typedef enum plainroot_appearance_style_profile_v1 {
  PLAINROOT_APPEARANCE_PROFILE_DEFAULT_V1 = 1,
  PLAINROOT_APPEARANCE_PROFILE_RETRO_V1 = 2,
  PLAINROOT_APPEARANCE_PROFILE_MODERN_V1 = 3,
  PLAINROOT_APPEARANCE_PROFILE_COMPACT_V1 = 4,
} plainroot_appearance_style_profile_v1;

typedef enum plainroot_appearance_color_variant_v1 {
  PLAINROOT_APPEARANCE_VARIANT_LIGHT_V1 = 1,
  PLAINROOT_APPEARANCE_VARIANT_DARK_V1 = 2,
} plainroot_appearance_color_variant_v1;

typedef enum plainroot_appearance_palette_strategy_v1 {
  PLAINROOT_APPEARANCE_STRATEGY_BALANCED_V1 = 1,
  PLAINROOT_APPEARANCE_STRATEGY_DOMINANT_V1 = 2,
  PLAINROOT_APPEARANCE_STRATEGY_VIVID_V1 = 3,
} plainroot_appearance_palette_strategy_v1;

/** Semantic Material color roles use this stable order in theme snapshots. */
typedef enum plainroot_appearance_color_role_v1 {
  PLAINROOT_APPEARANCE_COLOR_PRIMARY_V1 = 0,
  PLAINROOT_APPEARANCE_COLOR_ON_PRIMARY_V1,
  PLAINROOT_APPEARANCE_COLOR_PRIMARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_PRIMARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_SECONDARY_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SECONDARY_V1,
  PLAINROOT_APPEARANCE_COLOR_SECONDARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SECONDARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_TERTIARY_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_TERTIARY_V1,
  PLAINROOT_APPEARANCE_COLOR_TERTIARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_TERTIARY_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_ERROR_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_ERROR_V1,
  PLAINROOT_APPEARANCE_COLOR_ERROR_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_ERROR_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SURFACE_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_VARIANT_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SURFACE_VARIANT_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_DIM_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_BRIGHT_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_LOWEST_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_LOW_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_HIGH_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_HIGHEST_V1,
  PLAINROOT_APPEARANCE_COLOR_OUTLINE_V1,
  PLAINROOT_APPEARANCE_COLOR_OUTLINE_VARIANT_V1,
  PLAINROOT_APPEARANCE_COLOR_INVERSE_SURFACE_V1,
  PLAINROOT_APPEARANCE_COLOR_INVERSE_ON_SURFACE_V1,
  PLAINROOT_APPEARANCE_COLOR_INVERSE_PRIMARY_V1,
  PLAINROOT_APPEARANCE_COLOR_SHADOW_V1,
  PLAINROOT_APPEARANCE_COLOR_SCRIM_V1,
  PLAINROOT_APPEARANCE_COLOR_SURFACE_TINT_V1,
  PLAINROOT_APPEARANCE_COLOR_PRIMARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_PRIMARY_FIXED_DIM_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_PRIMARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_PRIMARY_FIXED_VARIANT_V1,
  PLAINROOT_APPEARANCE_COLOR_SECONDARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_SECONDARY_FIXED_DIM_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SECONDARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_SECONDARY_FIXED_VARIANT_V1,
  PLAINROOT_APPEARANCE_COLOR_TERTIARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_TERTIARY_FIXED_DIM_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_TERTIARY_FIXED_V1,
  PLAINROOT_APPEARANCE_COLOR_ON_TERTIARY_FIXED_VARIANT_V1,
} plainroot_appearance_color_role_v1;

typedef enum plainroot_appearance_status_color_role_v1 {
  PLAINROOT_APPEARANCE_STATUS_SUCCESS_V1 = 0,
  PLAINROOT_APPEARANCE_STATUS_ON_SUCCESS_V1,
  PLAINROOT_APPEARANCE_STATUS_SUCCESS_CONTAINER_V1,
  PLAINROOT_APPEARANCE_STATUS_ON_SUCCESS_CONTAINER_V1,
  PLAINROOT_APPEARANCE_STATUS_WARNING_V1,
  PLAINROOT_APPEARANCE_STATUS_ON_WARNING_V1,
  PLAINROOT_APPEARANCE_STATUS_WARNING_CONTAINER_V1,
  PLAINROOT_APPEARANCE_STATUS_ON_WARNING_CONTAINER_V1,
  PLAINROOT_APPEARANCE_STATUS_INFO_V1,
  PLAINROOT_APPEARANCE_STATUS_ON_INFO_V1,
  PLAINROOT_APPEARANCE_STATUS_INFO_CONTAINER_V1,
  PLAINROOT_APPEARANCE_STATUS_ON_INFO_CONTAINER_V1,
} plainroot_appearance_status_color_role_v1;

typedef struct plainroot_appearance_palette_color_v1 {
  float rgb[3];
  float weight;
} plainroot_appearance_palette_color_v1;

/** Input strings and color data are borrowed for the duration of each call.
 * Palette colors are normalized sRGB channel values in [0, 1]. */
typedef struct plainroot_appearance_selection_v1 {
  uint32_t struct_size;
  uint32_t source;
  uint32_t profile;
  uint32_t variant;
  uint32_t palette_strategy;
  const char *wallpaper_content_id;
  const char *wallpaper_label;
  const plainroot_appearance_palette_color_v1 *wallpaper_palette;
  size_t wallpaper_palette_count;
} plainroot_appearance_selection_v1;

/** Theme colors and metrics have semantic appearance-owned meanings. No UI,
 * toolkit, renderer, or window-system structs cross this API boundary. */
typedef struct plainroot_appearance_theme_snapshot_v1 {
  uint32_t struct_size;
  float colors[PLAINROOT_APPEARANCE_COLOR_ROLE_COUNT_V1][4];
  float status_colors[PLAINROOT_APPEARANCE_STATUS_COLOR_ROLE_COUNT_V1][4];
  float font_size;
  float line_height;
  float spacing;
  float control_radius;
  float focus_width;
  float motion_scale;
  float spacing_scale[PLAINROOT_APPEARANCE_SPACING_COUNT_V1];
  uint32_t motion_scheme;
  uint32_t reduced_motion;
} plainroot_appearance_theme_snapshot_v1;

typedef struct plainroot_appearance_wallpaper_palette_v1 {
  uint32_t struct_size;
  char content_id[PLAINROOT_APPEARANCE_CONTENT_ID_CAPACITY_V1];
  uint32_t strategy;
  size_t color_count;
  plainroot_appearance_palette_color_v1
      colors[PLAINROOT_APPEARANCE_PALETTE_COLOR_LIMIT_V1];
} plainroot_appearance_wallpaper_palette_v1;

typedef struct plainroot_appearance_theme_identity_v1 {
  uint32_t struct_size;
  uint32_t source;
  uint32_t profile;
  uint32_t variant;
  uint32_t palette_strategy;
  char wallpaper_content_id[PLAINROOT_APPEARANCE_CONTENT_ID_CAPACITY_V1];
} plainroot_appearance_theme_identity_v1;

typedef struct plainroot_appearance_plan plainroot_appearance_plan;
typedef struct plainroot_appearance_wallpaper_catalog_v1
    plainroot_appearance_wallpaper_catalog_v1;

typedef enum plainroot_appearance_wallpaper_location_v1 {
  PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1 = 0,
  PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1 = 1,
  PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1 = 2,
} plainroot_appearance_wallpaper_location_v1;

typedef struct plainroot_appearance_wallpaper_v1 {
  uint32_t struct_size;
  uint32_t location;
  const char *path;
  const char *label;
} plainroot_appearance_wallpaper_v1;

PLAINROOT_APPEARANCE_OPERATIONS_API uint32_t
plainroot_appearance_operations_abi_version(void);

/** Wallpaper catalog strings are borrowed and remain valid until the catalog
 * is destroyed. HOME searches user picture directories and the optional
 * PLAINROOT_APPEARANCE_WALLPAPER_DIR; SYSTEM searches
 * /usr/share/backgrounds. ALL combines both locations. */
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_wallpaper_catalog_create_v1(
    uint32_t location,
    plainroot_appearance_wallpaper_catalog_v1 **catalog,
    char *error_buffer, size_t error_buffer_size);
PLAINROOT_APPEARANCE_OPERATIONS_API size_t
plainroot_appearance_wallpaper_catalog_count_v1(
    const plainroot_appearance_wallpaper_catalog_v1 *catalog);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_wallpaper_catalog_get_v1(
    const plainroot_appearance_wallpaper_catalog_v1 *catalog, size_t index,
    plainroot_appearance_wallpaper_v1 *wallpaper);
PLAINROOT_APPEARANCE_OPERATIONS_API void
plainroot_appearance_wallpaper_catalog_destroy_v1(
    plainroot_appearance_wallpaper_catalog_v1 *catalog);

/** IDs are stable ASCII values suitable for settings and serialized data. The
 * returned strings are immutable library-owned values; callers must not free
 * or modify them. */
PLAINROOT_APPEARANCE_OPERATIONS_API const char *
plainroot_appearance_palette_source_id_v1(uint32_t source);
PLAINROOT_APPEARANCE_OPERATIONS_API const char *
plainroot_appearance_style_profile_id_v1(uint32_t profile);
PLAINROOT_APPEARANCE_OPERATIONS_API const char *
plainroot_appearance_palette_strategy_id_v1(uint32_t strategy);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_theme_id_v1(
    const plainroot_appearance_selection_v1 *selection, char *output,
    size_t output_capacity);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_parse_theme_identity_v1(
    const char *theme_id, const char *color_scheme,
    plainroot_appearance_theme_identity_v1 *identity);

/** Generate a theme snapshot or image palette without writing files or
 * contacting the settings service. Set output struct_size before calling.
 * Error text, when requested, is UTF-8 and truncated with a trailing NUL. */
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_generate_theme_v1(
    const plainroot_appearance_selection_v1 *selection,
    plainroot_appearance_theme_snapshot_v1 *theme, char *error_buffer,
    size_t error_buffer_size);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_extract_wallpaper_palette_v1(
    uint32_t width, uint32_t height, size_t row_stride,
    const uint8_t *rgba, size_t rgba_size, uint32_t strategy,
    plainroot_appearance_wallpaper_palette_v1 *palette,
    char *error_buffer, size_t error_buffer_size);

/** Plan handles are not thread-safe; serialize apply and destroy operations on
 * each handle. Prepare validates and copies the request into an owned plan. It
 * creates no files and does not contact settingsd. A wallpaper selection
 * requires an absolute source path and a stable output identity. Apply
 * captures the settings snapshot, writes generated artifacts, then commits
 * related settings and the optional wallpaper assignment together. Generated
 * files are separate filesystem effects and can remain after a later failure.
 * Overlapping applies are serialized across processes and stale snapshots
 * report a conflict before artifact generation when detected. */
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_prepare_v1(
    const plainroot_appearance_selection_v1 *selection,
    const char *output_name, const char *wallpaper_path,
    plainroot_appearance_plan **plan, char *error_buffer,
    size_t error_buffer_size);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_apply_v1(plainroot_appearance_plan *plan,
                              char *error_buffer,
                              size_t error_buffer_size);
PLAINROOT_APPEARANCE_OPERATIONS_API plainroot_appearance_result_v1
plainroot_appearance_apply_with_report_v1(
    plainroot_appearance_plan *plan,
    plainroot_appearance_apply_report_v1 *report,
    char *error_buffer, size_t error_buffer_size);
PLAINROOT_APPEARANCE_OPERATIONS_API void
plainroot_appearance_plan_destroy_v1(plainroot_appearance_plan *plan);

#ifdef __cplusplus
}
#endif

#endif
