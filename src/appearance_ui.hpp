#pragma once

#include "theme_model.hpp"

#include <lattice/ui/widgets.h>

#include <string>
#include <vector>

namespace lattice::appearance {

class AppearanceUi final {
 public:
  AppearanceUi() = default;
  ~AppearanceUi();
  AppearanceUi(const AppearanceUi&) = delete;
  AppearanceUi& operator=(const AppearanceUi&) = delete;

  bool initialize(const std::string& font_path, std::string* error);
  lattice_ui_context* context() const noexcept { return context_; }

 private:
  enum class ChoiceKind { source, profile, variant };
  struct ChoiceBinding {
    AppearanceUi* owner;
    ChoiceKind kind;
  };

  static void choice_changed(void* user_data, lattice_ui_widget* widget);
  bool build(std::string* error);
  bool append(lattice_ui_widget* parent, lattice_ui_widget* child,
              std::string* error);
  bool add_heading(lattice_ui_widget* parent, const char* title,
                   const char* description, std::string* error);
  void update_preview();

  std::vector<char> font_data_;
  std::vector<ChoiceBinding> bindings_;
  lattice_ui_context* context_ = nullptr;
  lattice_ui_widget* sources_ = nullptr;
  lattice_ui_widget* profiles_ = nullptr;
  lattice_ui_widget* variants_ = nullptr;
  lattice_ui_widget* theme_name_ = nullptr;
  lattice_ui_widget* theme_id_ = nullptr;
  ThemeSelection selection_{};
};

}  // namespace lattice::appearance
