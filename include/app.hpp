#pragma once

#include <cstddef>
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

#include "geometry.hpp"
#include "renderer.hpp"

namespace rik_obj
{

struct SceneObject
{
    std::filesystem::path path{};
    ObjMesh mesh{};
    BoundingBox bbox{};
    std::vector<Color> face_colors{};
};

struct Camera
{
    Vec3 eye{};
    Vec3 center{};
    Vec3 up{};
    float fov_y_degrees{};
    float near_plane{};
    float far_plane{};
};

struct Toast
{
    std::string text{};
    int birth_ms{};
    int duration_ms{1500};
};

struct AppState
{
    std::vector<SceneObject> objects{};
    std::size_t current_object_index{0};

    RenderMode render_mode{RenderMode::Faces};
    ColorMode color_mode{ColorMode::Single};

    Camera camera{};
    Transform object_transform{};
    bool axis_pick_mode{false};
    bool show_arbitrary_axis{false};
    std::deque<Toast> toasts{};
    int hover_x{-1};
    int hover_y{-1};
    int window_width{1080};
    int window_height{1080};
};

enum class SpecialKey
{
    Left,
    Right,
    Up,
    Down,
    PageUp,
    PageDown,
    Unknown,
};

enum class MenuValue : int
{
    RenderModePoints = -1,
    RenderModeLines = -2,
    RenderModeFaces = -3,
    ColorModeSingle = -101,
    ColorModeRandom = -102,
};

[[nodiscard]] std::string format_vec3(const Vec3& value);
[[nodiscard]] const SceneObject& current_object(const AppState& app);
[[nodiscard]] Camera make_camera_for(const ObjMesh& mesh, int width,
                                     int height);
[[nodiscard]] std::vector<SceneObject> load_scene_objects(int argc,
                                                          char** argv);
void handle_axis_pick(AppState& app, const Vec3& point);
void cancel_axis_pick(AppState& app);
void push_toast(AppState& app, std::string text, int duration_ms = 1500);
void render(const AppState& app);
void handle_keyboard(AppState& app, unsigned char key);
void handle_special_key(AppState& app, SpecialKey key);
void handle_menu(AppState& app, int value);
void handle_resize(AppState& app, int width, int height);
void request_app_exit();
void update_window_title(const AppState& app);

int run_app(int argc, char** argv);

}  // namespace rik_obj
