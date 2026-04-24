#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "app.hpp"

namespace rik_obj
{

namespace
{

constexpr float kFloatTolerance = 1.0e-5F;

ObjMesh make_box_mesh() {
    return ObjMesh{
        .name = "box",
        .vertices =
            {
                Vec3{.x = -2.0F, .y = -1.0F, .z = -3.0F},
                Vec3{.x = 4.0F, .y = 5.0F, .z = 9.0F},
            },
    };
}

}  // namespace

TEST_CASE("make_camera_for centers camera on mesh bounding box") {
    const Camera camera = make_camera_for(make_box_mesh(), 1280, 720);

    CHECK(camera.center.x == Catch::Approx(1.0F).margin(kFloatTolerance));
    CHECK(camera.center.y == Catch::Approx(2.0F).margin(kFloatTolerance));
    CHECK(camera.center.z == Catch::Approx(3.0F).margin(kFloatTolerance));
    CHECK(camera.eye.x ==
          Catch::Approx(camera.center.x).margin(kFloatTolerance));
    CHECK(camera.eye.y ==
          Catch::Approx(camera.center.y).margin(kFloatTolerance));
    CHECK(camera.eye.z > camera.center.z);
    CHECK(camera.up.x == Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(camera.up.y == Catch::Approx(1.0F).margin(kFloatTolerance));
    CHECK(camera.up.z == Catch::Approx(0.0F).margin(kFloatTolerance));
    CHECK(camera.fov_y_degrees == Catch::Approx(45.0F).margin(kFloatTolerance));
}

TEST_CASE("make_camera_for sanitizes zero-sized viewport inputs") {
    const Camera camera = make_camera_for(make_box_mesh(), 0, 0);

    CHECK(camera.eye.z > camera.center.z);
    CHECK(camera.near_plane >= 0.01F);
    CHECK(camera.far_plane > camera.near_plane);
}

TEST_CASE("make_camera_for keeps planes valid for small meshes") {
    const ObjMesh mesh{
        .name = "tiny",
        .vertices =
            {
                Vec3{.x = 0.0F, .y = 0.0F, .z = 0.0F},
                Vec3{.x = 0.01F, .y = 0.01F, .z = 0.01F},
            },
    };

    const Camera camera = make_camera_for(mesh, 800, 600);

    CHECK(camera.eye.z > camera.center.z);
    CHECK(camera.near_plane >= 0.01F);
    CHECK(camera.far_plane > camera.near_plane);
}

}  // namespace rik_obj
