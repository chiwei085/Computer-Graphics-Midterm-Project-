#include <algorithm>
#include <cstdint>
#include <format>
#include <iostream>
#include <iterator>
#include <random>

#include "app.hpp"
#include "obj_loader.hpp"

namespace rik_obj
{

namespace
{

constexpr float kRotationStepDegrees = 5.0F;
constexpr float kMinimumNearPlane = 0.01F;
constexpr float kNearPlanePullback = 1.5F;
constexpr float kFarPlanePushout = 2.5F;

[[nodiscard]] float current_object_radius(const AppState& app) {
    return std::max(bounding_radius(current_object(app).bbox), 0.5F);
}

void reset_object_transform(AppState& app) {
    app.object_transform = Transform{};
    app.show_arbitrary_axis = false;
}

void update_camera_planes(AppState& app) {
    const float radius = current_object_radius(app);
    const float distance =
        std::max(length(subtract(app.camera.center, app.camera.eye)), 0.5F);
    app.camera.near_plane =
        std::max(kMinimumNearPlane, distance - radius * kNearPlanePullback);
    app.camera.far_plane = distance + radius * kFarPlanePushout;
}

void fit_camera_to_current_object(AppState& app) {
    const SceneObject& object = current_object(app);
    app.camera =
        make_camera_for(object.mesh, app.window_width, app.window_height);
}

void select_current_object(AppState& app, const std::size_t index) {
    app.current_object_index = index;
    fit_camera_to_current_object(app);
    reset_object_transform(app);
    update_window_title(app);
}

[[nodiscard]] float interaction_step(const AppState& app) {
    return std::max(max_extent(current_object(app).bbox) * 0.05F, 0.05F);
}

[[nodiscard]] Vec3 safe_normalize(const Vec3& value, const Vec3& fallback) {
    if (length(value) < kNormalizationEpsilon) {
        return fallback;
    }

    return normalize(value);
}

[[nodiscard]] Vec3 camera_forward(const Camera& camera) {
    return safe_normalize(subtract(camera.center, camera.eye),
                          Vec3{.x = 0.0F, .y = 0.0F, .z = -1.0F});
}

[[nodiscard]] Vec3 camera_right(const Camera& camera) {
    return safe_normalize(cross(camera_forward(camera), camera.up),
                          Vec3{.x = 1.0F, .y = 0.0F, .z = 0.0F});
}

void translate_camera_eye(Camera& camera, const Vec3& delta) {
    camera.eye = add(camera.eye, delta);
}

void translate_camera_center(Camera& camera, const Vec3& delta) {
    camera.center = add(camera.center, delta);
}

void translate_object(Transform& transform, const Vec3& delta) {
    transform.translation = add(transform.translation, delta);
}

void translate_camera_center_and_update(AppState& app, const Vec3& delta) {
    translate_camera_center(app.camera, delta);
    update_camera_planes(app);
}

void rotate_component(float& rotation_degrees, const float delta_degrees) {
    rotation_degrees += delta_degrees;
}

void set_arbitrary_axis(Transform& transform, const Vec3& axis) {
    transform.arbitrary_axis = normalize(axis);
}

[[nodiscard]] std::vector<Color> make_face_colors(const ObjMesh& mesh,
                                                  const std::uint32_t seed) {
    std::mt19937 rng{seed};
    std::uniform_real_distribution<float> channel_dist{0.25F, 0.95F};
    const auto face_total = face_count(mesh);

    std::vector<Color> face_colors;
    face_colors.reserve(face_total);
    std::generate_n(std::back_inserter(face_colors), face_total, [&] {
        return Color{
            .r = channel_dist(rng),
            .g = channel_dist(rng),
            .b = channel_dist(rng),
        };
    });

    return face_colors;
}

}  // namespace

Camera make_camera_for(const ObjMesh& mesh, const int width, const int height) {
    constexpr float target_fill_ratio = 0.88F;
    constexpr float kMinBoundingRadius = 0.5F;
    constexpr float kMinCameraDistance = 0.5F;

    const BoundingBox box = compute_bounding_box(mesh.vertices);
    const Vec3 box_center = center(box);
    const float radius = std::max(bounding_radius(box), kMinBoundingRadius);
    const int safe_width = std::max(width, 1);
    const int safe_height = std::max(height, 1);
    const float aspect_ratio =
        static_cast<float>(safe_width) / static_cast<float>(safe_height);

    Camera camera{
        .center = box_center,
        .up = Vec3{.x = 0.0F, .y = 1.0F, .z = 0.0F},
        .fov_y_degrees = 45.0F,
    };

    const float half_vertical_fov =
        degrees_to_radians(camera.fov_y_degrees * 0.5F);
    const float half_horizontal_fov =
        std::atan(std::tan(half_vertical_fov) * aspect_ratio);
    const float tan_vertical = std::tan(half_vertical_fov) * target_fill_ratio;
    const float tan_horizontal =
        std::tan(half_horizontal_fov) * target_fill_ratio;

    float distance = kMinCameraDistance;
    for (const Vec3& vertex : mesh.vertices) {
        const float relative_x = std::abs(vertex.x - box_center.x);
        const float relative_y = std::abs(vertex.y - box_center.y);
        const float relative_z = vertex.z - box_center.z;
        const float vertex_min_distance =
            relative_z +
            std::max(relative_x / tan_horizontal, relative_y / tan_vertical);

        distance = std::max(distance, vertex_min_distance);
    }

    camera.eye = Vec3{
        .x = box_center.x,
        .y = box_center.y,
        .z = box_center.z + distance,
    };
    camera.near_plane =
        std::max(kMinimumNearPlane, distance - radius * kNearPlanePullback);
    camera.far_plane = distance + radius * kFarPlanePushout;

    return camera;
}

std::vector<SceneObject> load_scene_objects(const int argc, char** argv) {
    std::vector<SceneObject> objects;
    objects.reserve(static_cast<std::size_t>(argc - 1));

    for (int argument_index = 1; argument_index < argc; ++argument_index) {
        const std::filesystem::path input_path{argv[argument_index]};
        ObjMesh mesh = load_obj_mesh(input_path);
        const BoundingBox bbox = compute_bounding_box(mesh.vertices);

#ifndef NDEBUG
        std::cout << std::format("loaded: {}\n", input_path.string());
        std::cout << std::format("vertices: {}\n", mesh.vertices.size());
        std::cout << std::format("faces: {}\n", face_count(mesh));
        std::cout << std::format("bbox min: {}\n", format_vec3(bbox.min));
        std::cout << std::format("bbox max: {}\n", format_vec3(bbox.max));
        std::cout << std::format("center: {}\n", format_vec3(center(bbox)));
        std::cout << std::format("extent: {}\n", format_vec3(extent(bbox)));
        std::cout << std::format("max extent: {:.6f}\n", max_extent(bbox));
        std::cout << std::format("bounding radius: {:.6f}\n",
                                 bounding_radius(bbox));
#endif

        std::vector<Color> face_colors = make_face_colors(
            mesh, 0xC0FFEEU + static_cast<std::uint32_t>(argument_index - 1));

        objects.push_back(SceneObject{
            .path = input_path,
            .mesh = std::move(mesh),
            .bbox = bbox,
            .face_colors = std::move(face_colors),
        });
    }

    return objects;
}

void handle_axis_pick(AppState& app, const Vec3& point) {
    set_arbitrary_axis(app.object_transform, point);
    app.axis_pick_mode = false;
    app.show_arbitrary_axis = true;
    app.hover_x = -1;
    app.hover_y = -1;
    push_toast(app,
               std::format("Arbitrary axis set: {}",
                           format_vec3(app.object_transform.arbitrary_axis)));
#ifndef NDEBUG
    std::cout << std::format("arbitrary axis set from picked point: {}\n",
                             format_vec3(app.object_transform.arbitrary_axis));
    std::cout.flush();
#endif
}

void cancel_axis_pick(AppState& app) {
    if (!app.axis_pick_mode) {
        return;
    }

    app.axis_pick_mode = false;
    app.hover_x = -1;
    app.hover_y = -1;
    push_toast(app, "Arbitrary axis pick cancelled");
#ifndef NDEBUG
    std::cout << "arbitrary axis pick cancelled\n";
    std::cout.flush();
#endif
}

void handle_keyboard(AppState& app, const unsigned char key) {
    const float step = interaction_step(app);
    switch (key) {
        case 27:
            request_app_exit();
            return;

        case 'w':
        case 'W':
            translate_object(app.object_transform, Vec3{.y = step});
            push_toast(app, "Object moved +Y");
            return;

        case 's':
        case 'S':
            translate_object(app.object_transform, Vec3{.y = -step});
            push_toast(app, "Object moved -Y");
            return;

        case 'a':
        case 'A':
            translate_object(app.object_transform, Vec3{.x = -step});
            push_toast(app, "Object moved -X");
            return;

        case 'd':
        case 'D':
            translate_object(app.object_transform, Vec3{.x = step});
            push_toast(app, "Object moved +X");
            return;

        case 'q':
        case 'Q':
            translate_object(app.object_transform, Vec3{.z = step});
            push_toast(app, "Object moved +Z");
            return;

        case 'e':
        case 'E':
            translate_object(app.object_transform, Vec3{.z = -step});
            push_toast(app, "Object moved -Z");
            return;

        case 'x':
            rotate_component(app.object_transform.rotation_degrees.x,
                             kRotationStepDegrees);
            push_toast(app, "Rotate X +5");
            return;

        case 'X':
            rotate_component(app.object_transform.rotation_degrees.x,
                             -kRotationStepDegrees);
            push_toast(app, "Rotate X -5");
            return;

        case 'y':
            rotate_component(app.object_transform.rotation_degrees.y,
                             kRotationStepDegrees);
            push_toast(app, "Rotate Y +5");
            return;

        case 'Y':
            rotate_component(app.object_transform.rotation_degrees.y,
                             -kRotationStepDegrees);
            push_toast(app, "Rotate Y -5");
            return;

        case 'z':
            rotate_component(app.object_transform.rotation_degrees.z,
                             kRotationStepDegrees);
            push_toast(app, "Rotate Z +5");
            return;

        case 'Z':
            rotate_component(app.object_transform.rotation_degrees.z,
                             -kRotationStepDegrees);
            push_toast(app, "Rotate Z -5");
            return;

        case '1':
            set_arbitrary_axis(app.object_transform,
                               Vec3{.x = 1.0F, .y = 1.0F, .z = 0.0F});
            app.show_arbitrary_axis = false;
            push_toast(app, "Arbitrary axis preset: (1, 1, 0)");
            return;

        case '2':
            set_arbitrary_axis(app.object_transform,
                               Vec3{.x = 1.0F, .y = 0.0F, .z = 1.0F});
            app.show_arbitrary_axis = false;
            push_toast(app, "Arbitrary axis preset: (1, 0, 1)");
            return;

        case '3':
            set_arbitrary_axis(app.object_transform,
                               Vec3{.x = 0.0F, .y = 1.0F, .z = 1.0F});
            app.show_arbitrary_axis = false;
            push_toast(app, "Arbitrary axis preset: (0, 1, 1)");
            return;

        case 'p':
        case 'P':
            if (app.axis_pick_mode) {
                cancel_axis_pick(app);
            }
            else {
                app.axis_pick_mode = true;
                app.hover_x = -1;
                app.hover_y = -1;
                push_toast(app,
                           "Pick arbitrary axis: click a point on the model");
#ifndef NDEBUG
                std::cout << "arbitrary axis pick mode: click a point on the "
                             "model with the left mouse button\n";
                std::cout.flush();
#endif
            }
            return;

        case 't':
        case 'T':
            rotate_component(app.object_transform.arbitrary_rotation_degrees,
                             kRotationStepDegrees);
            push_toast(app, "Rotate arbitrary axis +5");
            return;

        case 'g':
        case 'G':
            rotate_component(app.object_transform.arbitrary_rotation_degrees,
                             -kRotationStepDegrees);
            push_toast(app, "Rotate arbitrary axis -5");
            return;

        case 'r':
        case 'R':
            reset_object_transform(app);
            push_toast(app, "Object transform reset");
            return;

        case 'h':
        case 'H':
            translate_camera_center_and_update(app, Vec3{.x = -step});
            push_toast(app, "Look target moved -X");
            return;

        case 'l':
        case 'L':
            translate_camera_center_and_update(app, Vec3{.x = step});
            push_toast(app, "Look target moved +X");
            return;

        case 'j':
        case 'J':
            translate_camera_center_and_update(app, Vec3{.y = -step});
            push_toast(app, "Look target moved -Y");
            return;

        case 'k':
        case 'K':
            translate_camera_center_and_update(app, Vec3{.y = step});
            push_toast(app, "Look target moved +Y");
            return;

        case 'n':
        case 'N':
            translate_camera_center_and_update(app, Vec3{.z = -step});
            push_toast(app, "Look target moved -Z");
            return;

        case 'm':
        case 'M':
            translate_camera_center_and_update(app, Vec3{.z = step});
            push_toast(app, "Look target moved +Z");
            return;

        case 'c':
        case 'C':
            fit_camera_to_current_object(app);
            push_toast(app, "Camera reset to fit object");
            return;

        default:
            return;
    }
}

void handle_special_key(AppState& app, const SpecialKey key) {
    const float step = interaction_step(app);
    const Vec3 forward = camera_forward(app.camera);
    const Vec3 right = camera_right(app.camera);
    const Vec3 up =
        safe_normalize(app.camera.up, Vec3{.x = 0.0F, .y = 1.0F, .z = 0.0F});

    switch (key) {
        case SpecialKey::Left:
            translate_camera_eye(app.camera, scale(right, -step));
            update_camera_planes(app);
            push_toast(app, "Camera moved left");
            return;

        case SpecialKey::Right:
            translate_camera_eye(app.camera, scale(right, step));
            update_camera_planes(app);
            push_toast(app, "Camera moved right");
            return;

        case SpecialKey::Up:
            translate_camera_eye(app.camera, scale(up, step));
            update_camera_planes(app);
            push_toast(app, "Camera moved up");
            return;

        case SpecialKey::Down:
            translate_camera_eye(app.camera, scale(up, -step));
            update_camera_planes(app);
            push_toast(app, "Camera moved down");
            return;

        case SpecialKey::PageUp:
            translate_camera_eye(app.camera, scale(forward, step));
            update_camera_planes(app);
            push_toast(app, "Camera moved forward");
            return;

        case SpecialKey::PageDown:
            translate_camera_eye(app.camera, scale(forward, -step));
            update_camera_planes(app);
            push_toast(app, "Camera moved backward");
            return;

        case SpecialKey::Unknown:
            return;
    }
}

void handle_menu(AppState& app, const int value) {
    if (value >= 0 && value < static_cast<int>(app.objects.size())) {
        select_current_object(app, static_cast<std::size_t>(value));
        push_toast(app,
                   std::format("Object: {}",
                               current_object(app).path.filename().string()));
        return;
    }

    switch (static_cast<MenuValue>(value)) {
        case MenuValue::RenderModePoints:
            app.render_mode = RenderMode::Points;
            push_toast(app, "Render mode: Points");
            return;

        case MenuValue::RenderModeLines:
            app.render_mode = RenderMode::Lines;
            push_toast(app, "Render mode: Lines");
            return;

        case MenuValue::RenderModeFaces:
            app.render_mode = RenderMode::Faces;
            push_toast(app, "Render mode: Faces");
            return;

        case MenuValue::ColorModeSingle:
            app.color_mode = ColorMode::Single;
            push_toast(app, "Color mode: Single");
            return;

        case MenuValue::ColorModeRandom:
            app.color_mode = ColorMode::Random;
            push_toast(app, "Color mode: Random");
            return;

        default:
            return;
    }
}

void handle_resize(AppState& app, const int width, const int height) {
    app.window_width = std::max(width, 1);
    app.window_height = std::max(height, 1);
    fit_camera_to_current_object(app);
}

}  // namespace rik_obj
