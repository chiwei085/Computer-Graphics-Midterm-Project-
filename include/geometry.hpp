#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace rik_obj
{

constexpr float kNormalizationEpsilon = 1.0e-6F;

struct Vec3
{
    float x{};
    float y{};
    float z{};
};

struct ObjMesh
{
    std::string name{};
    std::vector<Vec3> vertices{};
    std::vector<std::size_t> indices{};
    std::vector<std::size_t> face_offsets{0};
};

[[nodiscard]] inline std::size_t face_count(const ObjMesh& mesh) {
    if (mesh.face_offsets.empty()) {
        return 0;
    }

    return mesh.face_offsets.size() - 1;
}

struct BoundingBox
{
    Vec3 min{};
    Vec3 max{};
};

[[nodiscard]] inline BoundingBox compute_bounding_box(
    std::span<const Vec3> vertices) {
    if (vertices.empty()) {
        throw std::runtime_error(
            "cannot compute bounding box of an empty vertex span");
    }

    BoundingBox bbox{
        .min = vertices.front(),
        .max = vertices.front(),
    };

    for (const Vec3& vertex : vertices) {
        bbox.min.x = std::min(bbox.min.x, vertex.x);
        bbox.min.y = std::min(bbox.min.y, vertex.y);
        bbox.min.z = std::min(bbox.min.z, vertex.z);

        bbox.max.x = std::max(bbox.max.x, vertex.x);
        bbox.max.y = std::max(bbox.max.y, vertex.y);
        bbox.max.z = std::max(bbox.max.z, vertex.z);
    }

    return bbox;
}

[[nodiscard]] inline Vec3 center(const BoundingBox& box) {
    return Vec3{
        .x = (box.min.x + box.max.x) * 0.5F,
        .y = (box.min.y + box.max.y) * 0.5F,
        .z = (box.min.z + box.max.z) * 0.5F,
    };
}

[[nodiscard]] inline Vec3 extent(const BoundingBox& box) {
    return Vec3{
        .x = box.max.x - box.min.x,
        .y = box.max.y - box.min.y,
        .z = box.max.z - box.min.z,
    };
}

[[nodiscard]] inline float max_extent(const BoundingBox& box) {
    const Vec3 size = extent(box);
    return std::max({size.x, size.y, size.z});
}

[[nodiscard]] inline float dot(const Vec3& left, const Vec3& right) {
    return (left.x * right.x) + (left.y * right.y) + (left.z * right.z);
}

[[nodiscard]] inline Vec3 add(const Vec3& left, const Vec3& right) {
    return Vec3{
        .x = left.x + right.x,
        .y = left.y + right.y,
        .z = left.z + right.z,
    };
}

[[nodiscard]] inline Vec3 subtract(const Vec3& left, const Vec3& right) {
    return Vec3{
        .x = left.x - right.x,
        .y = left.y - right.y,
        .z = left.z - right.z,
    };
}

[[nodiscard]] inline Vec3 scale(const Vec3& value, const float factor) {
    return Vec3{
        .x = value.x * factor,
        .y = value.y * factor,
        .z = value.z * factor,
    };
}

[[nodiscard]] inline Vec3 cross(const Vec3& left, const Vec3& right) {
    return Vec3{
        .x = (left.y * right.z) - (left.z * right.y),
        .y = (left.z * right.x) - (left.x * right.z),
        .z = (left.x * right.y) - (left.y * right.x),
    };
}

[[nodiscard]] inline float length(const Vec3& value) {
    return std::sqrt(dot(value, value));
}

[[nodiscard]] inline Vec3 normalize(const Vec3& value) {
    const float value_length = length(value);
    if (value_length < kNormalizationEpsilon) {
        throw std::runtime_error("cannot normalize a near-zero vector");
    }

    return Vec3{
        .x = value.x / value_length,
        .y = value.y / value_length,
        .z = value.z / value_length,
    };
}

[[nodiscard]] inline float bounding_radius(const BoundingBox& box) {
    const Vec3 half_extent = scale(extent(box), 0.5F);
    return std::sqrt(dot(half_extent, half_extent));
}

[[nodiscard]] inline float degrees_to_radians(const float degrees) {
    return degrees * (std::numbers::pi_v<float> / 180.0F);
}

struct Color
{
    float r{};
    float g{};
    float b{};
};

inline const Vec3 kDefaultArbitraryAxis =
    normalize(Vec3{.x = 1.0F, .y = 1.0F, .z = 0.0F});

struct Transform
{
    Vec3 translation{};
    Vec3 rotation_degrees{};
    Vec3 arbitrary_axis{kDefaultArbitraryAxis};
    float arbitrary_rotation_degrees{};
    float uniform_scale{1.0F};
};

}  // namespace rik_obj
