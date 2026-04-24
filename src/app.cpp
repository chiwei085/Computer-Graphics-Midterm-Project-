#include "app.hpp"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace rik_obj
{

namespace
{

std::optional<AppState> g_app_state;
constexpr int kMenuSeparator = -999;
bool g_redraw_timer_active = false;

[[nodiscard]] AppState& app_state() {
    if (!g_app_state.has_value()) {
        throw std::runtime_error("application state is not initialized");
    }

    return g_app_state.value();
}

[[nodiscard]] SpecialKey to_special_key(const int key) {
    switch (key) {
        case GLUT_KEY_LEFT:
            return SpecialKey::Left;

        case GLUT_KEY_RIGHT:
            return SpecialKey::Right;

        case GLUT_KEY_UP:
            return SpecialKey::Up;

        case GLUT_KEY_DOWN:
            return SpecialKey::Down;

        case GLUT_KEY_PAGE_UP:
            return SpecialKey::PageUp;

        case GLUT_KEY_PAGE_DOWN:
            return SpecialKey::PageDown;

        default:
            return SpecialKey::Unknown;
    }
}

void draw_bitmap_text(const int x, const int y, const std::string_view text) {
    glRasterPos2i(x, y);
    for (const unsigned char ch : text) {
        glutBitmapCharacter(GLUT_BITMAP_8_BY_13, ch);
    }
}

[[nodiscard]] bool toast_is_expired(const Toast& toast, const int now_ms) {
    return now_ms >= toast.birth_ms + toast.duration_ms;
}

void prune_expired_toasts(AppState& app, const int now_ms) {
    while (!app.toasts.empty() &&
           toast_is_expired(app.toasts.front(), now_ms)) {
        app.toasts.pop_front();
    }
}

void redraw_timer(int) {
    g_redraw_timer_active = false;

    if (!g_app_state.has_value()) {
        return;
    }

    AppState& app = g_app_state.value();
    prune_expired_toasts(app, glutGet(GLUT_ELAPSED_TIME));
    if (app.toasts.empty()) {
        return;
    }

    glutPostRedisplay();
    g_redraw_timer_active = true;
    glutTimerFunc(16, redraw_timer, 0);
}

void ensure_redraw_timer() {
    if (g_redraw_timer_active) {
        return;
    }

    g_redraw_timer_active = true;
    glutTimerFunc(16, redraw_timer, 0);
}

void apply_model_view(const AppState& app) {
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(app.camera.eye.x, app.camera.eye.y, app.camera.eye.z,
              app.camera.center.x, app.camera.center.y, app.camera.center.z,
              app.camera.up.x, app.camera.up.y, app.camera.up.z);
    apply_transform(app.object_transform);
}

[[nodiscard]] std::optional<Vec3> pick_object_space_point(const AppState& app,
                                                          const int x,
                                                          const int y) {
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);

    const GLint read_y = viewport[3] - y - 1;
    if (x < viewport[0] || x >= viewport[0] + viewport[2] ||
        read_y < viewport[1] || read_y >= viewport[1] + viewport[3]) {
        return std::nullopt;
    }

    GLfloat depth = 1.0F;
    glReadPixels(x, read_y, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);

    if (depth >= 1.0F) {
        return std::nullopt;
    }

    GLdouble projection[16]{};
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    const int safe_height = std::max(app.window_height, 1);
    const float aspect_ratio =
        static_cast<float>(app.window_width) / static_cast<float>(safe_height);
    gluPerspective(app.camera.fov_y_degrees, aspect_ratio,
                   app.camera.near_plane, app.camera.far_plane);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);
    glPopMatrix();

    GLdouble modelview[16]{};
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    apply_model_view(app);
    glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
    glPopMatrix();

    GLdouble object_x{};
    GLdouble object_y{};
    GLdouble object_z{};
    if (gluUnProject(static_cast<GLdouble>(x), static_cast<GLdouble>(read_y),
                     static_cast<GLdouble>(depth), modelview, projection,
                     viewport, &object_x, &object_y, &object_z) != GL_TRUE) {
        return std::nullopt;
    }

    return Vec3{
        .x = static_cast<float>(object_x),
        .y = static_cast<float>(object_y),
        .z = static_cast<float>(object_z),
    };
}

void draw_arbitrary_axis(const SceneObject& object,
                         const Transform& transform) {
    const float axis_half_length =
        std::max(bounding_radius(object.bbox) * 1.35F, 1.0F);
    const Vec3 axis_start = scale(transform.arbitrary_axis, -axis_half_length);
    const Vec3 axis_end = scale(transform.arbitrary_axis, axis_half_length);

    glPushMatrix();
    glTranslatef(transform.translation.x, transform.translation.y,
                 transform.translation.z);

    glPushAttrib(GL_CURRENT_BIT | GL_ENABLE_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST);
    glLineWidth(2.5F);
    glColor3f(0.98F, 0.38F, 0.18F);
    glBegin(GL_LINES);
    glVertex3f(axis_start.x, axis_start.y, axis_start.z);
    glVertex3f(axis_end.x, axis_end.y, axis_end.z);
    glEnd();
    glPopAttrib();
    glPopMatrix();
}

void draw_hover_preview(const SceneObject& object, const Transform& transform,
                        const Vec3& hover_point) {
    const float point_scale =
        std::max(bounding_radius(object.bbox) * 0.015F, 6.0F);

    glPushMatrix();
    glTranslatef(transform.translation.x, transform.translation.y,
                 transform.translation.z);

    glPushAttrib(GL_CURRENT_BIT | GL_ENABLE_BIT | GL_LINE_BIT | GL_POINT_BIT);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_LINE_STIPPLE);
    glLineStipple(1, 0x0F0F);
    glLineWidth(1.75F);
    glColor4f(0.98F, 0.72F, 0.18F, 0.85F);

    glBegin(GL_LINES);
    glVertex3f(0.0F, 0.0F, 0.0F);
    glVertex3f(hover_point.x, hover_point.y, hover_point.z);
    glEnd();

    glPointSize(point_scale);
    glBegin(GL_POINTS);
    glVertex3f(hover_point.x, hover_point.y, hover_point.z);
    glEnd();

    glPopAttrib();
    glPopMatrix();
}

void draw_overlay(const AppState& app) {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(app.window_width), 0.0,
            static_cast<double>(app.window_height), -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glPushAttrib(GL_CURRENT_BIT | GL_ENABLE_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (app.axis_pick_mode) {
        glColor4f(0.98F, 0.50F, 0.10F, 0.75F);
        glLineWidth(6.0F);
        glBegin(GL_LINE_LOOP);
        glVertex2i(0, 0);
        glVertex2i(app.window_width, 0);
        glVertex2i(app.window_width, app.window_height);
        glVertex2i(0, app.window_height);
        glEnd();
    }

    constexpr int kToastLeft = 16;
    constexpr int kToastBottom = 20;
    constexpr int kToastSpacing = 18;
    const int now_ms = glutGet(GLUT_ELAPSED_TIME);
    int line_index = 0;
    for (auto it = app.toasts.rbegin(); it != app.toasts.rend();
         ++it, ++line_index) {
        const float progress =
            std::clamp(static_cast<float>(now_ms - it->birth_ms) /
                           static_cast<float>(it->duration_ms),
                       0.0F, 1.0F);
        const float alpha = 1.0F - progress;
        glColor4f(0.95F, 0.96F, 0.98F, alpha);
        draw_bitmap_text(kToastLeft, kToastBottom + line_index * kToastSpacing,
                         it->text);
    }

    glPopAttrib();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void apply_projection(const AppState& app) {
    const int safe_height = std::max(app.window_height, 1);
    const float aspect_ratio =
        static_cast<float>(app.window_width) / static_cast<float>(safe_height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(app.camera.fov_y_degrees, aspect_ratio,
                   app.camera.near_plane, app.camera.far_plane);
}

void display_callback() {
    AppState& app = app_state();
    prune_expired_toasts(app, glutGet(GLUT_ELAPSED_TIME));
    render(app);
}

void keyboard_callback(const unsigned char key, int, int) {
    AppState& app = app_state();
    handle_keyboard(app, key);
    glutPostRedisplay();
}

void special_callback(const int key, int, int) {
    AppState& app = app_state();
    handle_special_key(app, to_special_key(key));
    glutPostRedisplay();
}

void mouse_callback(const int button, const int state, const int x,
                    const int y) {
    if (button != GLUT_LEFT_BUTTON || state != GLUT_DOWN) {
        return;
    }

    AppState& app = app_state();
    if (!app.axis_pick_mode) {
        return;
    }

    const std::optional<Vec3> picked_point = pick_object_space_point(app, x, y);
    if (!picked_point.has_value()) {
        push_toast(app, "Pick a visible point on the model");
        return;
    }

    try {
        handle_axis_pick(app, picked_point.value());
    }
    catch (const std::runtime_error&) {
        push_toast(app, "Pick failed: selected point is too close to origin");
    }

    glutPostRedisplay();
}

void passive_motion_callback(const int x, const int y) {
    AppState& app = app_state();
    app.hover_x = x;
    app.hover_y = y;

    if (app.axis_pick_mode) {
        glutPostRedisplay();
    }
}

void reshape_callback(const int width, const int height) {
    AppState& app = app_state();
    handle_resize(app, width, height);
    glViewport(0, 0, app.window_width, app.window_height);
    glutPostRedisplay();
}

void menu_callback(const int value) {
    AppState& app = app_state();
    handle_menu(app, value);
    glutPostRedisplay();
}

void initialize_gl() {
    glClearColor(0.08F, 0.09F, 0.11F, 1.0F);
    glEnable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void initialize_menu() {
    const int root_menu = glutCreateMenu(menu_callback);

    glutAddMenuEntry("Points", static_cast<int>(MenuValue::RenderModePoints));
    glutAddMenuEntry("Lines", static_cast<int>(MenuValue::RenderModeLines));
    glutAddMenuEntry("Faces", static_cast<int>(MenuValue::RenderModeFaces));
    glutAddMenuEntry("---", kMenuSeparator);
    glutAddMenuEntry("Single Color",
                     static_cast<int>(MenuValue::ColorModeSingle));
    glutAddMenuEntry("Random Colors",
                     static_cast<int>(MenuValue::ColorModeRandom));

    if (app_state().objects.size() > 1) {
        const int objects_menu = glutCreateMenu(menu_callback);
        for (std::size_t index = 0; index < app_state().objects.size();
             ++index) {
            const SceneObject& object = app_state().objects[index];
            const std::string label = object.path.filename().string();
            glutAddMenuEntry(label.c_str(), static_cast<int>(index));
        }

        glutSetMenu(root_menu);
        glutAddMenuEntry("---", kMenuSeparator);
        glutAddSubMenu("Objects", objects_menu);
    }

    glutAttachMenu(GLUT_RIGHT_BUTTON);
}

void initialize_window(AppState& app, int& argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(app.window_width, app.window_height);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,
                  GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutCreateWindow(current_object(app).path.string().c_str());

    initialize_gl();
    initialize_menu();

    glutDisplayFunc(display_callback);
    glutReshapeFunc(reshape_callback);
    glutKeyboardFunc(keyboard_callback);
    glutSpecialFunc(special_callback);
    glutMouseFunc(mouse_callback);
    glutPassiveMotionFunc(passive_motion_callback);
}

}  // namespace

std::string format_vec3(const Vec3& value) {
    return std::format("{:.6f} {:.6f} {:.6f}", value.x, value.y, value.z);
}

const SceneObject& current_object(const AppState& app) {
    if (app.objects.empty()) {
        throw std::runtime_error(
            "application state does not contain any scene objects");
    }

    return app.objects.at(app.current_object_index);
}

void render(const AppState& app) {
    const SceneObject& object = current_object(app);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    apply_projection(app);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    apply_model_view(app);

    glPushMatrix();
    draw_mesh(object.mesh, object.face_colors, app.render_mode, app.color_mode);
    glPopMatrix();

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(app.camera.eye.x, app.camera.eye.y, app.camera.eye.z,
              app.camera.center.x, app.camera.center.y, app.camera.center.z,
              app.camera.up.x, app.camera.up.y, app.camera.up.z);
    if (app.show_arbitrary_axis) {
        draw_arbitrary_axis(object, app.object_transform);
    }

    if (app.axis_pick_mode && app.hover_x >= 0 && app.hover_y >= 0) {
        const std::optional<Vec3> hover_point =
            pick_object_space_point(app, app.hover_x, app.hover_y);
        if (hover_point.has_value()) {
            draw_hover_preview(object, app.object_transform,
                               hover_point.value());
        }
    }

    draw_overlay(app);

    glutSwapBuffers();
}

void request_app_exit() {
    glutLeaveMainLoop();
}

void update_window_title(const AppState& app) {
    const std::string title = current_object(app).path.string();
    glutSetWindowTitle(title.c_str());
}

void push_toast(AppState& app, std::string text, const int duration_ms) {
    app.toasts.push_back(Toast{
        .text = std::move(text),
        .birth_ms = glutGet(GLUT_ELAPSED_TIME),
        .duration_ms = duration_ms,
    });
    ensure_redraw_timer();
}

int run_app(int argc, char** argv) {
    if (argc < 2) {
        throw std::runtime_error(
            "usage: ./build/default/obj_viewer <path-to-obj> "
            "[more-obj-files...]");
    }

    AppState app{
        .objects = load_scene_objects(argc, argv),
    };
    app.camera = make_camera_for(current_object(app).mesh, app.window_width,
                                 app.window_height);

#ifndef NDEBUG
    std::cout << std::format("active object: {}\n",
                             current_object(app).path.string());
    std::cout << std::format("camera eye: {}\n", format_vec3(app.camera.eye));
    std::cout << std::format("camera center: {}\n",
                             format_vec3(app.camera.center));
    std::cout << std::format("camera up: {}\n", format_vec3(app.camera.up));
    std::cout << std::format("camera fov y: {:.6f}\n",
                             app.camera.fov_y_degrees);
    std::cout << std::format("camera near/far: {:.6f} {:.6f}\n",
                             app.camera.near_plane, app.camera.far_plane);
    std::cout.flush();
#endif

    g_app_state.emplace(std::move(app));
    initialize_window(app_state(), argc, argv);
    update_window_title(app_state());

    std::cout << "controls: WASDQE translate, x/X y/Y z/Z rotate axes, "
                 "1/2/3 select arbitrary axis, P pick arbitrary axis with "
                 "mouse, t/g rotate arbitrary axis, r reset object, "
                 "arrows/PageUp/PageDown move camera eye, H/L J/K N/M move "
                 "look target, C reset camera, Esc quit\n";
    std::cout << "menu: right click for object/render/color options\n";
    std::cout.flush();

    glutMainLoop();
    g_app_state.reset();
    return 0;
}

}  // namespace rik_obj
