#include "appearance_window.hpp"
#include "appearance_ui.hpp"
#include "i18n.hpp"
#include "wallpaper_loader.hpp"

#include <gio/gio.h>
#include <plainroot/core/log.hpp>
#include <plainroot/ui/style.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <unistd.h>

namespace plainroot::appearance {
namespace {

constexpr char app_id[] = "org.plainroot.plainroot.appearance";

uint32_t length(const char* text) {
  return static_cast<uint32_t>(std::char_traits<char>::length(text));
}

std::string hyprland_window_mode_command() {
  const char* instance = std::getenv("HYPRLAND_INSTANCE_SIGNATURE");
  const char* runtime = std::getenv("XDG_RUNTIME_DIR");
  if (instance == nullptr || *instance == '\0' || runtime == nullptr) return {};
  const std::filesystem::path name(instance);
  if (name != name.filename() || name == "." || name == "..") return {};
  std::error_code error;
  const auto socket = std::filesystem::path(runtime) / "hypr" / name / ".socket.sock";
  if (!std::filesystem::is_socket(socket, error)) return {};
  std::unique_ptr<gchar, decltype(&g_free)> path(g_find_program_in_path("hyprctl"), g_free);
  return path ? path.get() : "";
}

void log_window_error(std::string_view text) {
  (void)plainroot::core::logging::write(PLAINROOT_LOG_LEVEL_WARN, "window", text);
}

}  // namespace

AppearanceWindow::AppearanceWindow(plainroot_toolkit_application* application,
                                   AppearanceUi& ui, WallpaperLoader& loader)
    : application_(application), ui_(ui), loader_(loader),
      hyprctl_(hyprland_window_mode_command()) {}

AppearanceWindow::~AppearanceWindow() { shutdown(); }

bool AppearanceWindow::initialize(std::string* error) {
  const char* close_label = tr("Close Appearance");
  const plainroot_toolkit_app_bar_action_v2 close_action{
      sizeof(close_action), 1, PLAINROOT_UI_ICON_CLOSE, close_label, length(close_label), 1,
      [](void* data, plainroot_ui_widget*) {
        plainroot_toolkit_application_quit(static_cast<AppearanceWindow*>(data)->application_);
      }, this};
  auto* context = ui_.context();
  menu_ = plainroot_ui_menu_create_v1(context, nullptr, 0.0F);
  const char* minimize_label = tr("Minimize to tray");
  minimize_ = plainroot_ui_menu_item_create_v1(context, minimize_label, length(minimize_label),
      0.0F, [](void* data, plainroot_ui_widget*) {
        static_cast<AppearanceWindow*>(data)->minimize();
      }, this);
  const char* mode_label = tr("Toggle floating mode");
  window_mode_ = plainroot_ui_menu_item_create_v1(context, mode_label, length(mode_label),
      0.0F, [](void* data, plainroot_ui_widget*) {
        static_cast<AppearanceWindow*>(data)->toggle_window_mode();
      }, this);
  if (plainroot_toolkit_navigation_host_set_global_action_v2(ui_.navigation_host(), &close_action) !=
          PLAINROOT_TOOLKIT_RESULT_OK ||
      plainroot_ui_widget_add_child_v1(menu_, minimize_) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_add_child_v1(menu_, window_mode_) != PLAINROOT_UI_RESULT_OK) {
    *error = tr("Unable to assemble the appearance controls.");
    return false;
  }
  update_actions();
  if (!open(error)) return false;

  const plainroot_toolkit_tray_item_options_v1 tray_options{
      sizeof(tray_options), app_id, tr("PlainrootDE Appearance"),
      "preferences-desktop-theme", nullptr,
      [](void* data) { static_cast<AppearanceWindow*>(data)->restore(); },
      [](void* data, uint32_t available) {
        auto& owner = *static_cast<AppearanceWindow*>(data);
        owner.update_actions();
        if (!available && owner.window_ == nullptr) owner.restore();
      }, this};
  (void)plainroot_toolkit_tray_item_create_v1(&tray_options, &tray_);
  return true;
}

bool AppearanceWindow::open(std::string* error) {
  if (window_ != nullptr) return true;
  plainroot_toolkit_window_options_v1 options{};
  options.struct_size = sizeof(options);
  options.title = tr("PlainrootDE Appearance");
  options.app_id = app_id;
  options.initial_width = width_;
  options.initial_height = height_;
  options.minimum_width = 320;
  options.minimum_height = 280;
  options.ui_context = ui_.context();
  options.clear_color[3] = 1.0F;
  (void)plainroot_ui_context_theme_color_v5(
      ui_.context(), PLAINROOT_UI_COLOR_SURFACE_V3, options.clear_color);
  std::array<char, 512> message{};
  const auto closed = [](void* data, plainroot_toolkit_window*) -> int {
    auto& owner = *static_cast<AppearanceWindow*>(data);
    owner.loader_.set_window(nullptr);
    owner.window_ = nullptr;
    plainroot_toolkit_application_quit(owner.application_);
    return 1;
  };
  if (plainroot_toolkit_window_create_v1(application_, &options, closed, this,
                                        &window_, message.data(), message.size()) !=
      PLAINROOT_TOOLKIT_RESULT_OK) {
    *error = message.data();
    return false;
  }

  const auto ready = [](void* data, plainroot_toolkit_window* window) {
    auto& owner = *static_cast<AppearanceWindow*>(data);
    owner.loader_.set_window(window);
    owner.ui_.set_thumbnail_request([&loader = owner.loader_](std::size_t index) {
      loader.request_thumbnail(index);
    });
    owner.ui_.request_selected_wallpaper();
  };
  if (plainroot_toolkit_navigation_host_attach_window_v1(ui_.navigation_host(), window_) !=
          PLAINROOT_TOOLKIT_RESULT_OK ||
      plainroot_toolkit_window_set_ready_callback_v1(window_, ready, this) !=
          PLAINROOT_TOOLKIT_RESULT_OK) {
    *error = tr("Unable to assemble the appearance controls.");
    (void)plainroot_toolkit_window_destroy(window_);
    window_ = nullptr;
    return false;
  }
  return true;
}

void AppearanceWindow::restore() {
  std::string error;
  if (!open(&error)) {
    log_window_error(error);
    if (!plainroot_toolkit_tray_item_is_available_v1(tray_))
      plainroot_toolkit_application_quit(application_);
  }
}

void AppearanceWindow::minimize() {
  if (window_ == nullptr || !plainroot_toolkit_tray_item_is_available_v1(tray_)) return;
  plainroot_toolkit_window_state_v1 state{};
  state.struct_size = sizeof(state);
  if (plainroot_toolkit_window_get_state(window_, &state) == PLAINROOT_TOOLKIT_RESULT_OK &&
      state.width != 0 && state.height != 0) {
    width_ = state.width;
    height_ = state.height;
  }
  if (plainroot_toolkit_window_destroy(window_) == PLAINROOT_TOOLKIT_RESULT_OK) {
    window_ = nullptr;
    loader_.set_window(nullptr);
  }
}

void AppearanceWindow::update_actions() {
  const bool can_hide = plainroot_toolkit_tray_item_is_available_v1(tray_) != 0;
  (void)plainroot_ui_widget_set_visible_v1(minimize_, can_hide);
  (void)plainroot_ui_widget_set_visible_v1(window_mode_, !hyprctl_.empty());
  const char* label = tr("Window controls");
  const plainroot_toolkit_navigation_menu_v1 menu{
      sizeof(menu), 2, PLAINROOT_UI_ICON_MORE, label, length(label), 1, menu_};
  (void)plainroot_toolkit_navigation_host_set_global_menu_v1(
      ui_.navigation_host(), can_hide || !hyprctl_.empty() ? &menu : nullptr);
  if (window_ != nullptr)
    (void)plainroot_toolkit_window_request_redraw(window_);
}

void AppearanceWindow::toggle_window_mode() const {
  if (window_ == nullptr || hyprctl_.empty()) return;
  // Match this process's toplevel even when another window gained focus.
  const std::string command = "for _, window in pairs(hl.get_windows()) do "
      "if window.pid == " + std::to_string(getpid()) + " and window.class == '" + app_id +
      "' then hl.dispatch(hl.dsp.window.float({action = 'toggle', window = window})); return end "
      "end; error('Appearance window not found')";
  GError* error = nullptr;
  auto* process = g_subprocess_new(
      static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_SILENCE),
      &error, hyprctl_.c_str(), "eval", command.c_str(), nullptr);
  if (process == nullptr) {
    log_window_error(error == nullptr ? "could not request floating mode" : error->message);
    g_clear_error(&error);
    return;
  }
  g_subprocess_wait_check_async(process, nullptr, [](GObject* object, GAsyncResult* result, gpointer) {
    GError* failure = nullptr;
    if (!g_subprocess_wait_check_finish(G_SUBPROCESS(object), result, &failure)) {
      log_window_error(failure == nullptr ? "could not toggle floating mode" : failure->message);
      g_clear_error(&failure);
    }
  }, nullptr);
  g_object_unref(process);
}

void AppearanceWindow::shutdown() {
  if (tray_ != nullptr) {
    plainroot_toolkit_tray_item_destroy_v1(tray_);
    tray_ = nullptr;
  }
  if (window_ != nullptr) {
    loader_.set_window(nullptr);
    (void)plainroot_toolkit_window_destroy(window_);
    window_ = nullptr;
  }
}

}  // namespace plainroot::appearance
