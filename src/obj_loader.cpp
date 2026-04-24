#include "obj_loader.hpp"

#include <cctype>
#include <charconv>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace rik_obj
{

namespace
{

class ObjParseError final : public std::runtime_error
{
public:
    ObjParseError(const std::filesystem::path& path,
                  const std::size_t line_number, std::string reason)
        : std::runtime_error(
              std::format("[{}:{}]: {}", path.string(), line_number, reason)) {}
};

[[nodiscard]] std::string_view trim(std::string_view text) {
    while (!text.empty() &&
           std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }

    while (!text.empty() &&
           std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }

    return text;
}

[[nodiscard]] std::vector<std::string_view> split_tokens(
    std::string_view line) {
    std::vector<std::string_view> tokens;

    line = trim(line);
    while (!line.empty()) {
        std::size_t index = 0;
        while (index < line.size() &&
               std::isspace(static_cast<unsigned char>(line[index])) == 0) {
            ++index;
        }

        tokens.emplace_back(line.substr(0, index));
        line.remove_prefix(index);
        line = trim(line);
    }

    return tokens;
}

[[nodiscard]] float parse_float_token(std::string_view token,
                                      const std::filesystem::path& path,
                                      const std::size_t line_number,
                                      const char* field_name) {
    float value{};
    const char* begin = token.data();
    const char* end = token.data() + token.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);

    if (ec != std::errc{} || ptr != end) {
        throw ObjParseError(
            path, line_number,
            std::format("invalid {} coordinate: {}", field_name, token));
    }

    return value;
}

[[nodiscard]] std::size_t parse_face_vertex_index(
    std::string_view token, const std::filesystem::path& path,
    const std::size_t line_number) {
    const std::size_t delimiter = token.find('/');
    const std::string_view vertex_part = token.substr(0, delimiter);

    if (vertex_part.empty()) {
        throw ObjParseError(path, line_number, "face vertex index is missing");
    }

    long long parsed_index{};
    const char* begin = vertex_part.data();
    const char* end = vertex_part.data() + vertex_part.size();
    const auto [ptr, ec] = std::from_chars(begin, end, parsed_index);

    if (ec != std::errc{} || ptr != end) {
        throw ObjParseError(
            path, line_number,
            std::format("invalid face vertex index: {}", token));
    }

    if (parsed_index == 0) {
        throw ObjParseError(path, line_number,
                            "face vertex index must not be 0");
    }

    if (parsed_index < 0) {
        throw ObjParseError(
            path, line_number,
            "negative face vertex indices are not supported yet");
    }

    return static_cast<std::size_t>(parsed_index);
}

void parse_vertex_record(const std::vector<std::string_view>& tokens,
                         const std::filesystem::path& path,
                         const std::size_t line_number, ObjMesh& mesh) {
    if (tokens.size() < 4) {
        throw ObjParseError(path, line_number,
                            "vertex record must have at least 3 coordinates");
    }

    mesh.vertices.push_back(Vec3{
        .x = parse_float_token(tokens[1], path, line_number, "x"),
        .y = parse_float_token(tokens[2], path, line_number, "y"),
        .z = parse_float_token(tokens[3], path, line_number, "z"),
    });
}

void parse_face_record(const std::vector<std::string_view>& tokens,
                       const std::filesystem::path& path,
                       const std::size_t line_number, ObjMesh& mesh) {
    if (tokens.size() < 4) {
        throw ObjParseError(path, line_number,
                            "face record must have at least 3 vertex indices");
    }

    for (std::size_t index = 1; index < tokens.size(); ++index) {
        const std::size_t vertex_index =
            parse_face_vertex_index(tokens[index], path, line_number);
        if (vertex_index > mesh.vertices.size()) {
            throw ObjParseError(
                path, line_number,
                std::format("face references vertex index out of range: {}",
                            vertex_index));
        }

        mesh.indices.push_back(vertex_index - 1);
    }

    mesh.face_offsets.push_back(mesh.indices.size());
}

}  // namespace

ObjMesh load_obj_mesh(const std::filesystem::path& path) {
    std::ifstream input{path};
    if (!input) {
        throw std::runtime_error(
            std::format("[{}:0]: failed to open file", path.string()));
    }

    ObjMesh mesh;
    mesh.name = path.stem().string();

    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;

        const std::string_view trimmed_line = trim(line);
        if (trimmed_line.empty() || trimmed_line.starts_with('#')) {
            continue;
        }

        const std::vector<std::string_view> tokens = split_tokens(trimmed_line);
        const std::string_view record = tokens.front();
        if (record == "v") {
            parse_vertex_record(tokens, path, line_number, mesh);
            continue;
        }

        if (record == "f") {
            parse_face_record(tokens, path, line_number, mesh);
            continue;
        }
    }

    if (mesh.vertices.empty()) {
        throw std::runtime_error(std::format(
            "[{}:0]: file does not contain any vertices", path.string()));
    }

    return mesh;
}

}  // namespace rik_obj
