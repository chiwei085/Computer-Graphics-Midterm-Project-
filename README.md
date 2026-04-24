# OBJ Viewer

*Midterm Report for 1142_電腦圖學_356787*

This project is a C++20 OBJ viewer built with legacy OpenGL and GLUT. It loads one or more OBJ files, switches between them at runtime, and supports basic object and camera interaction.

## Prerequisites

To build the project you need CMake 3.25 or newer, a C++20 compiler, a build tool that matches the preset you choose (`Ninja`, `make`, Xcode, or Visual Studio 2022), and the development packages for OpenGL and GLUT / freeglut.

## Build Instructions

### Debug

| Preset         | Use case                                         |
| -------------- | ------------------------------------------------ |
| `clang-debug`  | Team clang + Ninja debug workflow                |
| `ninja-debug`  | Ninja with environment-default compiler          |
| `make-debug`   | Unix Makefiles with environment-default compiler |
| `xcode-debug`  | Xcode on macOS                                   |
| `vs2022-debug` | Visual Studio 2022 on Windows                    |

Use the preset that matches your environment. For example:

```sh
cmake --preset clang-debug
cmake --build --preset clang-debug
```

### Release

The commands below use `clang-release` as the example release preset:

```sh
cmake --preset clang-release
cmake --build --preset clang-release
cmake --install build/clang-release
```

| Release preset  | Install path                 |
| --------------- | ---------------------------- |
| `clang-release` | `release/clang-release/bin/` |
| `ninja-release` | `release/ninja-release/bin/` |
| `make-release`  | `release/make-release/bin/`  |

If you want to run the installed `clang-release` binary without typing the full path every time, source `env.sh` on Linux / macOS / WSL or `env.ps1` on PowerShell. Those scripts add `release/clang-release/bin` to `PATH` for the current shell session.

```sh
source env.sh
obj_viewer test_objs/teapot.obj
```

If you install a different release preset, either run the binary by full path or adjust the environment script to match that install directory.

## Test Instructions

The project includes unit tests for geometry helpers, camera fitting, OBJ parsing, and scene state transitions.

Use any debug preset that matches your environment. For example:

```sh
cmake --preset ninja-debug
cmake --build --preset ninja-debug --target obj_viewer_tests
ctest --preset ninja-debug
```

If you prefer the clang-based workflow, replace `ninja-debug` with `clang-debug`.

## Controls

<table>
  <thead>
    <tr>
      <th align="left">Group</th>
      <th align="left">Input</th>
      <th align="left">Action</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <th colspan="3" align="left">Object</th>
    </tr>
    <tr>
      <td>Translate</td>
      <td><code>W</code> / <code>S</code></td>
      <td>Move object <code>+Y</code> / <code>-Y</code></td>
    </tr>
    <tr>
      <td>Translate</td>
      <td><code>A</code> / <code>D</code></td>
      <td>Move object <code>-X</code> / <code>+X</code></td>
    </tr>
    <tr>
      <td>Translate</td>
      <td><code>Q</code> / <code>E</code></td>
      <td>Move object <code>+Z</code> / <code>-Z</code></td>
    </tr>
    <tr>
      <td>Rotate</td>
      <td><code>x</code> / <code>X</code></td>
      <td>Rotate around X axis</td>
    </tr>
    <tr>
      <td>Rotate</td>
      <td><code>y</code> / <code>Y</code></td>
      <td>Rotate around Y axis</td>
    </tr>
    <tr>
      <td>Rotate</td>
      <td><code>z</code> / <code>Z</code></td>
      <td>Rotate around Z axis</td>
    </tr>
    <tr>
      <td>Axis preset</td>
      <td><code>1</code></td>
      <td>Set arbitrary axis to <code>(1, 1, 0)</code></td>
    </tr>
    <tr>
      <td>Axis preset</td>
      <td><code>2</code></td>
      <td>Set arbitrary axis to <code>(1, 0, 1)</code></td>
    </tr>
    <tr>
      <td>Axis preset</td>
      <td><code>3</code></td>
      <td>Set arbitrary axis to <code>(0, 1, 1)</code></td>
    </tr>
    <tr>
      <td>Reset</td>
      <td><code>R</code></td>
      <td>Reset object transform</td>
    </tr>
    <tr>
      <th colspan="3" align="left">Camera</th>
    </tr>
    <tr>
      <td>Move eye</td>
      <td>Arrow keys</td>
      <td>Move camera eye left / right / up / down</td>
    </tr>
    <tr>
      <td>Move eye</td>
      <td><code>PageUp</code> / <code>PageDown</code></td>
      <td>Move camera eye forward / backward</td>
    </tr>
    <tr>
      <td>Look target</td>
      <td><code>H</code> / <code>L</code></td>
      <td>Move look target <code>-X</code> / <code>+X</code></td>
    </tr>
    <tr>
      <td>Look target</td>
      <td><code>J</code> / <code>K</code></td>
      <td>Move look target <code>-Y</code> / <code>+Y</code></td>
    </tr>
    <tr>
      <td>Look target</td>
      <td><code>N</code> / <code>M</code></td>
      <td>Move look target <code>-Z</code> / <code>+Z</code></td>
    </tr>
    <tr>
      <td>Reset</td>
      <td><code>C</code></td>
      <td>Reset camera to fit current object</td>
    </tr>
    <tr>
      <th colspan="3" align="left">Pick Mode</th>
    </tr>
    <tr>
      <td>Toggle</td>
      <td><code>P</code></td>
      <td>Enter or cancel arbitrary-axis pick mode</td>
    </tr>
    <tr>
      <td>Rotate</td>
      <td><code>t</code> / <code>T</code></td>
      <td>Rotate <code>+5</code> degrees around the arbitrary axis</td>
    </tr>
    <tr>
      <td>Rotate</td>
      <td><code>g</code> / <code>G</code></td>
      <td>Rotate <code>-5</code> degrees around the arbitrary axis</td>
    </tr>
    <tr>
      <td>Pick point</td>
      <td>Left click</td>
      <td>Choose a visible point and use the ray from origin to that point as the arbitrary axis</td>
    </tr>
    <tr>
      <td>Preview</td>
      <td>Mouse hover</td>
      <td>Preview the point and preview line</td>
    </tr>
    <tr>
      <th colspan="3" align="left">Popup Menu</th>
    </tr>
    <tr>
      <td>Open</td>
      <td>Right click</td>
      <td>Open the popup menu</td>
    </tr>
    <tr>
      <td>Render mode</td>
      <td><code>Points</code></td>
      <td>Render as points</td>
    </tr>
    <tr>
      <td>Render mode</td>
      <td><code>Lines</code></td>
      <td>Render as wireframe loops</td>
    </tr>
    <tr>
      <td>Render mode</td>
      <td><code>Faces</code></td>
      <td>Render filled polygons</td>
    </tr>
    <tr>
      <td>Color mode</td>
      <td><code>Single Color</code></td>
      <td>Use one color for the whole object</td>
    </tr>
    <tr>
      <td>Color mode</td>
      <td><code>Random Colors</code></td>
      <td>Use stable per-face random colors</td>
    </tr>
    <tr>
      <td>Object switch</td>
      <td><code>Objects &gt;</code></td>
      <td>Switch active object when multiple OBJ files are loaded</td>
    </tr>
    <tr>
      <th colspan="3" align="left">Exit</th>
    </tr>
    <tr>
      <td>Quit</td>
      <td><code>Esc</code></td>
      <td>Quit</td>
    </tr>
  </tbody>
</table>

## Supported OBJ Subset

The parser supports vertex positions with `v x y z` and polygon faces with `f ...`. For face tokens it accepts formats such as `f 1 2 3`, `f 1/1 2/2 3/3`, `f 1//1 2//2 3//3`, and `f 1/1/1 2/2/2 3/3/3`. Only the first vertex index is used, and records other than `v` and `f` are ignored.

## Known Limitations

- Uses legacy immediate-mode OpenGL.
- Uses `GL_POLYGON`, so concave or non-planar faces are not triangulated.
- Ignores normals, UVs, materials, and negative indices in OBJ files.
- Fit-to-screen behavior is approximate.
- Arbitrary-axis picking depends on the current depth buffer visibility.
- Popup menu behavior can vary slightly across platforms and window systems.
