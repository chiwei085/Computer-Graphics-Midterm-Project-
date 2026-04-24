#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "app.hpp"

namespace rik_obj
{

namespace
{

constexpr float kFloatTolerance = 1.0e-5F;

SceneObject make_object(const std::string& name, const BoundingBox& bbox) {
    return SceneObject{
        .path = std::filesystem::path{name},
        .mesh =
            ObjMesh{
                .name = name,
                .vertices = {bbox.min, bbox.max},
            },
        .bbox = bbox,
    };
}

AppState make_app_state() {
    AppState app;
    app.window_width = 800;
    app.window_height = 600;
    app.objects.push_back(make_object(
        "alpha.obj", BoundingBox{
                         .min = Vec3{.x = -1.0F, .y = -1.0F, .z = -1.0F},
                         .max = Vec3{.x = 3.0F, .y = 1.0F, .z = 5.0F},
                     }));
    app.objects.push_back(make_object(
        "beta.obj", BoundingBox{
                        .min = Vec3{.x = -2.0F, .y = -2.0F, .z = -2.0F},
                        .max = Vec3{.x = 2.0F, .y = 4.0F, .z = 6.0F},
                    }));
    app.camera = make_camera_for(app.objects.front().mesh, app.window_width,
                                 app.window_height);
    return app;
}

}  // namespace

TEST_CASE("handle_axis_pick stores a normalized arbitrary axis") {
    AppState app = make_app_state();
    app.axis_pick_mode = true;
    app.hover_x = 25;
    app.hover_y = 30;

    handle_axis_pick(app, Vec3{.x = 0.0F, .y = 3.0F, .z = 4.0F});

    CHECK(app.axis_pick_mode == false);
    CHECK(app.show_arbitrary_axis == true);
    CHECK(app.hover_x == -1);
    CHECK(app.hover_y == -1);
    CHECK(app.object_transform.arbitrary_axis.x ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.arbitrary_axis.y ==
          Catch::Approx(0.6F).margin(kFloatTolerance));
    CHECK(app.object_transform.arbitrary_axis.z ==
          Catch::Approx(0.8F).margin(kFloatTolerance));
    REQUIRE(app.toasts.empty() == false);
}

TEST_CASE("cancel_axis_pick clears hover state only when pick mode is active") {
    AppState app = make_app_state();
    app.axis_pick_mode = true;
    app.hover_x = 99;
    app.hover_y = 101;

    cancel_axis_pick(app);

    CHECK(app.axis_pick_mode == false);
    CHECK(app.hover_x == -1);
    CHECK(app.hover_y == -1);
    REQUIRE(app.toasts.size() == 1);
}

TEST_CASE("cancel_axis_pick is a no-op when pick mode is already inactive") {
    AppState app = make_app_state();
    app.hover_x = 42;
    app.hover_y = 42;

    cancel_axis_pick(app);

    CHECK(app.axis_pick_mode == false);
    CHECK(app.hover_x == 42);
    CHECK(app.hover_y == 42);
    CHECK(app.toasts.empty());
}

TEST_CASE("handle_keyboard translates object by interaction step") {
    AppState app = make_app_state();

    handle_keyboard(app, 'd');
    handle_keyboard(app, 'w');
    handle_keyboard(app, 'q');

    CHECK(app.object_transform.translation.x ==
          Catch::Approx(0.3F).margin(kFloatTolerance));
    CHECK(app.object_transform.translation.y ==
          Catch::Approx(0.3F).margin(kFloatTolerance));
    CHECK(app.object_transform.translation.z ==
          Catch::Approx(0.3F).margin(kFloatTolerance));
}

TEST_CASE("handle_keyboard rotates object and arbitrary axis") {
    AppState app = make_app_state();

    handle_keyboard(app, 'x');
    handle_keyboard(app, 'Y');

    CHECK(app.object_transform.rotation_degrees.x ==
          Catch::Approx(5.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.rotation_degrees.y ==
          Catch::Approx(-5.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.arbitrary_rotation_degrees ==
          Catch::Approx(0.0F).margin(kFloatTolerance));

    handle_keyboard(app, 't');
    CHECK(app.object_transform.arbitrary_rotation_degrees ==
          Catch::Approx(5.0F).margin(kFloatTolerance));

    handle_keyboard(app, 'G');
    CHECK(app.object_transform.arbitrary_rotation_degrees ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
}

TEST_CASE("handle_keyboard applies arbitrary axis presets and reset") {
    AppState app = make_app_state();
    app.show_arbitrary_axis = true;
    app.object_transform.translation = Vec3{.x = 9.0F, .y = 1.0F, .z = -2.0F};

    handle_keyboard(app, '2');

    CHECK(app.show_arbitrary_axis == false);
    CHECK(app.object_transform.arbitrary_axis.x ==
          Catch::Approx(normalize(Vec3{.x = 1.0F, .y = 0.0F, .z = 1.0F}).x)
              .margin(kFloatTolerance));
    CHECK(app.object_transform.arbitrary_axis.z ==
          Catch::Approx(normalize(Vec3{.x = 1.0F, .y = 0.0F, .z = 1.0F}).z)
              .margin(kFloatTolerance));

    handle_keyboard(app, 'r');

    CHECK(app.object_transform.translation.x ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.arbitrary_rotation_degrees ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.show_arbitrary_axis == false);
}

TEST_CASE("handle_keyboard toggles axis pick mode") {
    AppState app = make_app_state();

    handle_keyboard(app, 'p');
    CHECK(app.axis_pick_mode == true);

    handle_keyboard(app, 'P');
    CHECK(app.axis_pick_mode == false);
    CHECK(app.hover_x == -1);
    CHECK(app.hover_y == -1);
}

TEST_CASE("handle_keyboard moves camera center and can refit camera") {
    AppState app = make_app_state();
    const Camera original_camera = app.camera;

    handle_keyboard(app, 'l');

    CHECK(app.camera.center.x > original_camera.center.x);
    CHECK(app.camera.near_plane >= 0.01F);
    CHECK(app.camera.far_plane > app.camera.near_plane);

    handle_keyboard(app, 'c');

    CHECK(app.camera.center.x ==
          Catch::Approx(original_camera.center.x).margin(kFloatTolerance));
    CHECK(app.camera.center.y ==
          Catch::Approx(original_camera.center.y).margin(kFloatTolerance));
    CHECK(app.camera.center.z ==
          Catch::Approx(original_camera.center.z).margin(kFloatTolerance));
}

TEST_CASE("handle_special_key moves camera eye") {
    AppState app = make_app_state();
    const Vec3 original_eye = app.camera.eye;

    handle_special_key(app, SpecialKey::Right);
    CHECK(app.camera.eye.x > original_eye.x);

    const Vec3 eye_after_right = app.camera.eye;
    handle_special_key(app, SpecialKey::Up);
    CHECK(app.camera.eye.y > eye_after_right.y);

    const Vec3 eye_after_up = app.camera.eye;
    handle_special_key(app, SpecialKey::PageDown);

    CHECK(app.camera.eye.z > eye_after_up.z);
    CHECK(app.camera.near_plane >= 0.01F);
    CHECK(app.camera.far_plane > app.camera.near_plane);
}

TEST_CASE("handle_special_key ignores unknown keys") {
    AppState app = make_app_state();
    const Camera original_camera = app.camera;

    handle_special_key(app, SpecialKey::Unknown);

    CHECK(app.camera.eye.x ==
          Catch::Approx(original_camera.eye.x).margin(kFloatTolerance));
    CHECK(app.camera.eye.y ==
          Catch::Approx(original_camera.eye.y).margin(kFloatTolerance));
    CHECK(app.camera.eye.z ==
          Catch::Approx(original_camera.eye.z).margin(kFloatTolerance));
    CHECK(app.toasts.empty());
}

TEST_CASE("handle_special_key falls back when camera basis degenerates") {
    AppState app = make_app_state();
    app.camera.eye = app.camera.center;

    handle_special_key(app, SpecialKey::Right);

    CHECK(app.camera.eye.x > app.camera.center.x + kFloatTolerance);
    CHECK(app.camera.eye.y ==
          Catch::Approx(app.camera.center.y).margin(kFloatTolerance));
    CHECK(app.camera.eye.z ==
          Catch::Approx(app.camera.center.z).margin(kFloatTolerance));
    CHECK(app.camera.near_plane >= 0.01F);
    CHECK(app.camera.far_plane > app.camera.near_plane);
}

TEST_CASE("handle_menu switches render and color modes") {
    AppState app = make_app_state();

    handle_menu(app, static_cast<int>(MenuValue::RenderModePoints));
    handle_menu(app, static_cast<int>(MenuValue::ColorModeRandom));

    CHECK(app.render_mode == RenderMode::Points);
    CHECK(app.color_mode == ColorMode::Random);
}

TEST_CASE("handle_menu can switch color mode back to single") {
    AppState app = make_app_state();

    handle_menu(app, static_cast<int>(MenuValue::ColorModeRandom));
    REQUIRE(app.color_mode == ColorMode::Random);

    handle_menu(app, static_cast<int>(MenuValue::ColorModeSingle));

    CHECK(app.color_mode == ColorMode::Single);
}

TEST_CASE("handle_menu ignores out-of-range positive object indices") {
    AppState app = make_app_state();

    handle_menu(app, 99);

    CHECK(app.current_object_index == 0);
    CHECK(app.render_mode == RenderMode::Faces);
    CHECK(app.color_mode == ColorMode::Single);
    CHECK(app.toasts.empty());
}

TEST_CASE("handle_menu can switch current object and reset transform") {
    AppState app = make_app_state();
    app.object_transform.translation = Vec3{.x = 5.0F, .y = 5.0F, .z = 5.0F};
    app.show_arbitrary_axis = true;

    handle_menu(app, 1);

    CHECK(app.current_object_index == 1);
    CHECK(app.object_transform.translation.x ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.translation.y ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.object_transform.translation.z ==
          Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(app.show_arbitrary_axis == false);
    CHECK(app.camera.center.y == Catch::Approx(1.0F).margin(kFloatTolerance));
}

TEST_CASE("handle_resize clamps dimensions and refits camera") {
    AppState app = make_app_state();

    handle_resize(app, 0, -50);

    CHECK(app.window_width == 1);
    CHECK(app.window_height == 1);
    CHECK(app.camera.near_plane >= 0.01F);
    CHECK(app.camera.far_plane > app.camera.near_plane);
}

}  // namespace rik_obj
