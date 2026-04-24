#include <stdexcept>
#include <string>
#include <utility>

#include "app.hpp"

namespace rik_obj
{

std::string format_vec3(const Vec3& value) {
    return std::to_string(value.x) + " " + std::to_string(value.y) + " " +
           std::to_string(value.z);
}

const SceneObject& current_object(const AppState& app) {
    if (app.objects.empty()) {
        throw std::runtime_error(
            "application state does not contain any scene objects");
    }

    return app.objects.at(app.current_object_index);
}

void push_toast(AppState& app, std::string text, const int duration_ms) {
    app.toasts.push_back(Toast{
        .text = std::move(text),
        .birth_ms = 0,
        .duration_ms = duration_ms,
    });
}

void update_window_title(const AppState&) {}

void request_app_exit() {}

}  // namespace rik_obj
