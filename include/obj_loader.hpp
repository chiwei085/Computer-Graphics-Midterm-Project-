#pragma once

#include <filesystem>

#include "geometry.hpp"

namespace rik_obj
{

[[nodiscard]] ObjMesh load_obj_mesh(const std::filesystem::path& path);

}  // namespace rik_obj
