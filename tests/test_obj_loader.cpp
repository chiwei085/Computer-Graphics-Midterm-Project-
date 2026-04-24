#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include "obj_loader.hpp"

namespace rik_obj
{

namespace
{

class ScopedTempFile
{
public:
    ScopedTempFile(std::string filename, std::string contents)
        : path_(std::filesystem::temp_directory_path() / std::move(filename)) {
        std::ofstream output{path_};
        output << contents;
    }

    ~ScopedTempFile() { std::filesystem::remove(path_); }

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

}  // namespace

TEST_CASE("load_obj_mesh parses supported vertex and face records") {
    ScopedTempFile file{
        "rik_obj_loader_success.obj",
        "# comment\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "vn 0 0 1\n"
        "f 1/1/1 2//1 3/2 4\n",
    };

    const ObjMesh mesh = load_obj_mesh(file.path());

    CHECK(mesh.name == "rik_obj_loader_success");
    REQUIRE(mesh.vertices.size() == 4);
    REQUIRE(mesh.indices.size() == 4);
    CHECK(mesh.indices == std::vector<std::size_t>{0, 1, 2, 3});
    CHECK(mesh.face_offsets == std::vector<std::size_t>{0, 4});
}

TEST_CASE("load_obj_mesh parses multiple faces") {
    ScopedTempFile file{
        "rik_obj_loader_faces.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "v 0 0 1\n"
        "f 1 2 3\n"
        "f 1 3 4\n",
    };

    const ObjMesh mesh = load_obj_mesh(file.path());

    CHECK(mesh.indices == std::vector<std::size_t>{0, 1, 2, 0, 2, 3});
    CHECK(mesh.face_offsets == std::vector<std::size_t>{0, 3, 6});
}

TEST_CASE("load_obj_mesh reports file open failures as runtime errors") {
    CHECK_THROWS_WITH(
        load_obj_mesh("/definitely/not/here.obj"),
        Catch::Matchers::ContainsSubstring("failed to open file"));
}

TEST_CASE("load_obj_mesh reports files without vertices as runtime errors") {
    ScopedTempFile file{
        "rik_obj_loader_no_vertices.obj",
        "# still empty\n",
    };

    CHECK_THROWS_WITH(load_obj_mesh(file.path()),
                      Catch::Matchers::ContainsSubstring(
                          "file does not contain any vertices"));
}

TEST_CASE("load_obj_mesh rejects faces that appear before any vertices") {
    ScopedTempFile file{
        "rik_obj_loader_face_before_vertices.obj",
        "f 1 2 3\n",
    };

    CHECK_THROWS_WITH(load_obj_mesh(file.path()),
                      Catch::Matchers::ContainsSubstring(
                          "face references vertex index out of range: 1"));
}

TEST_CASE("load_obj_mesh rejects malformed vertex coordinates") {
    ScopedTempFile file{
        "rik_obj_loader_bad_vertex.obj",
        "v 0 nope 1\n",
    };

    CHECK_THROWS_WITH(
        load_obj_mesh(file.path()),
        Catch::Matchers::ContainsSubstring("invalid y coordinate: nope"));
}

TEST_CASE("load_obj_mesh rejects zero face indices") {
    ScopedTempFile file{
        "rik_obj_loader_zero_index.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "f 1 2 0\n",
    };

    CHECK_THROWS_WITH(
        load_obj_mesh(file.path()),
        Catch::Matchers::ContainsSubstring("face vertex index must not be 0"));
}

TEST_CASE("load_obj_mesh rejects missing face vertex indices") {
    ScopedTempFile file{
        "rik_obj_loader_missing_vertex_index.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "f /1/1 2 3\n",
    };

    CHECK_THROWS_WITH(
        load_obj_mesh(file.path()),
        Catch::Matchers::ContainsSubstring("face vertex index is missing"));
}

TEST_CASE("load_obj_mesh rejects negative face indices") {
    ScopedTempFile file{
        "rik_obj_loader_negative_index.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "f 1 -2 3\n",
    };

    CHECK_THROWS_WITH(
        load_obj_mesh(file.path()),
        Catch::Matchers::ContainsSubstring(
            "negative face vertex indices are not supported yet"));
}

TEST_CASE("load_obj_mesh rejects out-of-range face indices") {
    ScopedTempFile file{
        "rik_obj_loader_out_of_range.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "f 1 2 4\n",
    };

    CHECK_THROWS_WITH(load_obj_mesh(file.path()),
                      Catch::Matchers::ContainsSubstring(
                          "face references vertex index out of range: 4"));
}

TEST_CASE("load_obj_mesh rejects incomplete vertex records") {
    ScopedTempFile file{
        "rik_obj_loader_short_vertex.obj",
        "v 0 1\n",
    };

    CHECK_THROWS_WITH(load_obj_mesh(file.path()),
                      Catch::Matchers::ContainsSubstring(
                          "vertex record must have at least 3 coordinates"));
}

TEST_CASE("load_obj_mesh rejects incomplete face records") {
    ScopedTempFile file{
        "rik_obj_loader_short_face.obj",
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "f 1 2\n",
    };

    CHECK_THROWS_WITH(load_obj_mesh(file.path()),
                      Catch::Matchers::ContainsSubstring(
                          "face record must have at least 3 vertex indices"));
}

}  // namespace rik_obj
