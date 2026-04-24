#pragma once

#include <span>

#include "geometry.hpp"

namespace rik_obj
{

enum class RenderMode
{
    Points,
    Lines,
    Faces,
};

enum class ColorMode
{
    Single,
    Random,
};

void draw_mesh(const ObjMesh& mesh, std::span<const Color> face_colors,
               RenderMode mode, ColorMode color_mode);
void apply_transform(const Transform& transform);

}  // namespace rik_obj
