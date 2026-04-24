cmake_minimum_required(VERSION 3.25)

project(obj_viewer LANGUAGES CXX)

include(FetchContent)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BUILD_TESTS "Build test suite" ON)

find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)

add_executable(obj_viewer
    src/app.cpp
    src/main.cpp
    src/obj_loader.cpp
    src/renderer.cpp
    src/scene.cpp
)

install(TARGETS obj_viewer DESTINATION bin)

target_include_directories(obj_viewer
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
        ${GLUT_INCLUDE_DIRS}
)

target_link_libraries(obj_viewer
    PRIVATE
        OpenGL::GL
        OpenGL::GLU
        GLUT::GLUT
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(obj_viewer PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTS)
    enable_testing()

    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(obj_viewer_tests
        src/obj_loader.cpp
        src/scene.cpp
        tests/test_geometry.cpp
        tests/test_make_camera.cpp
        tests/test_obj_loader.cpp
        tests/test_scene.cpp
        tests/test_support.cpp
    )

    target_include_directories(obj_viewer_tests
        PRIVATE
            ${PROJECT_SOURCE_DIR}/include
    )

    target_link_libraries(obj_viewer_tests
        PRIVATE
            Catch2::Catch2WithMain
    )

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(obj_viewer_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    include(Catch)
    catch_discover_tests(obj_viewer_tests)
endif()
