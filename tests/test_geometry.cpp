#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "geometry.hpp"

namespace rik_obj
{

namespace
{

constexpr float kFloatTolerance = 1.0e-5F;

void check_vec3(const Vec3& value, const Vec3& expected) {
    CHECK(value.x == Catch::Approx(expected.x).margin(kFloatTolerance));
    CHECK(value.y == Catch::Approx(expected.y).margin(kFloatTolerance));
    CHECK(value.z == Catch::Approx(expected.z).margin(kFloatTolerance));
}

}  // namespace

TEST_CASE("face_count returns zero for empty face offsets") {
    const ObjMesh mesh{
        .face_offsets = {},
    };

    CHECK(face_count(mesh) == 0);
}

TEST_CASE("face_count uses face offset sentinel layout") {
    const ObjMesh mesh{
        .face_offsets = {0, 3, 7, 10},
    };

    CHECK(face_count(mesh) == 3);
}

TEST_CASE("compute_bounding_box returns min and max corners") {
    const std::vector<Vec3> vertices{
        Vec3{.x = 3.0F, .y = -2.0F, .z = 5.0F},
        Vec3{.x = -1.5F, .y = 4.0F, .z = 2.0F},
        Vec3{.x = 0.5F, .y = -3.0F, .z = 7.5F},
    };

    const BoundingBox bbox = compute_bounding_box(vertices);

    check_vec3(bbox.min, Vec3{.x = -1.5F, .y = -3.0F, .z = 2.0F});
    check_vec3(bbox.max, Vec3{.x = 3.0F, .y = 4.0F, .z = 7.5F});
}

TEST_CASE("compute_bounding_box rejects empty spans") {
    const std::vector<Vec3> vertices;

    CHECK_THROWS_WITH(
        compute_bounding_box(vertices),
        Catch::Matchers::ContainsSubstring(
            "cannot compute bounding box of an empty vertex span"));
}

TEST_CASE("center extent and max_extent derive from bounding box") {
    const BoundingBox bbox{
        .min = Vec3{.x = -2.0F, .y = 1.0F, .z = -4.0F},
        .max = Vec3{.x = 6.0F, .y = 5.0F, .z = 8.0F},
    };

    check_vec3(center(bbox), Vec3{.x = 2.0F, .y = 3.0F, .z = 2.0F});
    check_vec3(extent(bbox), Vec3{.x = 8.0F, .y = 4.0F, .z = 12.0F});
    CHECK(max_extent(bbox) == Catch::Approx(12.0F).margin(kFloatTolerance));
}

TEST_CASE("vector helpers produce expected values") {
    const Vec3 left{.x = 1.0F, .y = 2.0F, .z = 3.0F};
    const Vec3 right{.x = -4.0F, .y = 5.0F, .z = -6.0F};

    CHECK(dot(left, right) == Catch::Approx(-12.0F).margin(kFloatTolerance));
    check_vec3(add(left, right), Vec3{.x = -3.0F, .y = 7.0F, .z = -3.0F});
    check_vec3(subtract(left, right), Vec3{.x = 5.0F, .y = -3.0F, .z = 9.0F});
    check_vec3(scale(left, 2.5F), Vec3{.x = 2.5F, .y = 5.0F, .z = 7.5F});
    check_vec3(cross(left, right), Vec3{.x = -27.0F, .y = -6.0F, .z = 13.0F});
    CHECK(length(Vec3{.x = 3.0F, .y = 4.0F, .z = 12.0F}) ==
          Catch::Approx(13.0F).margin(kFloatTolerance));
}

TEST_CASE("normalize returns unit vector") {
    const Vec3 value{.x = 0.0F, .y = 3.0F, .z = 4.0F};

    const Vec3 normalized = normalize(value);

    check_vec3(normalized, Vec3{.x = 0.0F, .y = 0.6F, .z = 0.8F});
    CHECK(length(normalized) == Catch::Approx(1.0F).margin(kFloatTolerance));
}

TEST_CASE("normalize rejects near-zero vectors") {
    CHECK_THROWS_WITH(normalize(Vec3{.x = 1.0e-8F, .y = 0.0F, .z = 0.0F}),
                      Catch::Matchers::ContainsSubstring(
                          "cannot normalize a near-zero vector"));
}

TEST_CASE("bounding_radius uses half extent length") {
    const BoundingBox bbox{
        .min = Vec3{.x = -1.0F, .y = -2.0F, .z = -3.0F},
        .max = Vec3{.x = 5.0F, .y = 2.0F, .z = 1.0F},
    };

    CHECK(bounding_radius(bbox) ==
          Catch::Approx(std::sqrt(17.0F)).margin(kFloatTolerance));
}

TEST_CASE("degrees_to_radians converts common angles") {
    CHECK(degrees_to_radians(180.0F) ==
          Catch::Approx(std::numbers::pi_v<float>).margin(kFloatTolerance));
    CHECK(degrees_to_radians(90.0F) ==
          Catch::Approx(std::numbers::pi_v<float> * 0.5F)
              .margin(kFloatTolerance));
}

}  // namespace rik_obj
