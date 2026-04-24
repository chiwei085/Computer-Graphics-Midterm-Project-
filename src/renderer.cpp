#include "renderer.hpp"

#include <GL/glut.h>

#include <cstddef>

namespace rik_obj
{

namespace
{

constexpr Color kDefaultColor{
    .r = 0.86F,
    .g = 0.86F,
    .b = 0.88F,
};

constexpr float kDefaultPointSize = 4.0F;
constexpr float kDefaultLineWidth = 1.5F;

void set_single_color() {
    glColor3f(kDefaultColor.r, kDefaultColor.g, kDefaultColor.b);
}

void set_face_color(std::span<const Color> face_colors,
                    const std::size_t face_index) {
    if (face_index >= face_colors.size()) {
        set_single_color();
        return;
    }

    const Color& color = face_colors[face_index];
    glColor3f(color.r, color.g, color.b);
}

void set_color(const ColorMode color_mode, std::span<const Color> face_colors,
               const std::size_t primitive_index) {
    if (color_mode == ColorMode::Single) {
        set_single_color();
        return;
    }

    set_face_color(face_colors, primitive_index);
}

void emit_vertex(const ObjMesh& mesh, const std::size_t index) {
    const Vec3& vertex = mesh.vertices[index];
    glVertex3f(vertex.x, vertex.y, vertex.z);
}

}  // namespace

void apply_transform(const Transform& transform) {
    glTranslatef(transform.translation.x, transform.translation.y,
                 transform.translation.z);
    glRotatef(transform.rotation_degrees.x, 1.0F, 0.0F, 0.0F);
    glRotatef(transform.rotation_degrees.y, 0.0F, 1.0F, 0.0F);
    glRotatef(transform.rotation_degrees.z, 0.0F, 0.0F, 1.0F);
    glRotatef(transform.arbitrary_rotation_degrees, transform.arbitrary_axis.x,
              transform.arbitrary_axis.y, transform.arbitrary_axis.z);
    glScalef(transform.uniform_scale, transform.uniform_scale,
             transform.uniform_scale);
}

void draw_mesh(const ObjMesh& mesh, std::span<const Color> face_colors,
               const RenderMode mode, const ColorMode color_mode) {
    switch (mode) {
        case RenderMode::Points: {
            set_color(color_mode, face_colors, 0);
            glPointSize(kDefaultPointSize);
            glBegin(GL_POINTS);
            for (const Vec3& vertex : mesh.vertices) {
                glVertex3f(vertex.x, vertex.y, vertex.z);
            }
            glEnd();
            return;
        }

        case RenderMode::Lines: {
            glLineWidth(kDefaultLineWidth);
            for (std::size_t face_index = 0; face_index < face_count(mesh);
                 ++face_index) {
                set_color(color_mode, face_colors, face_index);
                glBegin(GL_LINE_LOOP);
                for (std::size_t index = mesh.face_offsets[face_index];
                     index < mesh.face_offsets[face_index + 1]; ++index) {
                    emit_vertex(mesh, mesh.indices[index]);
                }
                glEnd();
            }
            return;
        }

        case RenderMode::Faces: {
            for (std::size_t face_index = 0; face_index < face_count(mesh);
                 ++face_index) {
                set_color(color_mode, face_colors, face_index);
                glBegin(GL_POLYGON);
                for (std::size_t index = mesh.face_offsets[face_index];
                     index < mesh.face_offsets[face_index + 1]; ++index) {
                    emit_vertex(mesh, mesh.indices[index]);
                }
                glEnd();
            }
            return;
        }
    }
}

}  // namespace rik_obj
