// Compile with:
// typst compile --font-path report/fonts report/main.typ output.pdf

#set page(margin: (x: 1.8cm, y: 1.6cm))
#set text(
  lang: "en",
  size: 11pt,
  font: ("Source Serif 4", "DejaVu Serif", "Droid Sans Fallback"),
)
#set par(justify: true, leading: 0.68em)
#set heading(numbering: "1.")
#show raw: set text(font: "Source Code Pro", size: 9.6pt)

#let project = "OBJ Viewer"
#let course = "Computer Graphics Midterm Project Report"
#let authors = "114598085 葉騏緯"

#set page(
  header: context [
    #set text(font: "Source Sans 3", size: 9pt, fill: rgb("#5b6678"))
    #h(100%)
    #box(width: 50%)[#course]
    #box(width: 50%)[#align(right)[#project]]
  ],
  footer: context [
    #set text(font: "Source Sans 3", size: 9pt, fill: rgb("#5b6678"))
    #align(center)[Page #counter(page).display("1")]
  ],
)

#show heading.where(level: 1): it => [
  #v(0.6em)
  #text(font: "Source Sans 3", weight: "semibold", size: 15pt)[#it.body]
  #v(0.3em)
]

#show heading.where(level: 2): it => text(
  font: "Source Sans 3",
  weight: "semibold",
  size: 12.5pt,
)[#it.body]

#align(center)[
  #v(1.5em)
  #text(font: "Source Sans 3", weight: "semibold", size: 22pt)[#course] \
  #v(0.5em)
  #text(font: "Source Sans 3", weight: "semibold", size: 18pt)[#project] \
  #v(0.8em)
  #text(11pt)[#authors]
  #v(1.4em)
]

This report focuses on three connected design decisions:

- How OBJ polygons are stored
- How the camera is fitted to the model
- How object transforms are composed and inverted during picking.

= OBJ Parser and Mesh Storage

== Mesh Data Layout

The `ObjMesh` struct stores polygon faces without triangulating them:

```cpp
struct ObjMesh {
    std::vector<Vec3>        vertices;
    std::vector<std::size_t> indices;
    std::vector<std::size_t> face_offsets{0};
};
```

`indices` is a flat array of vertex references across all faces. `face_offsets`
is a sentinel array: `face_offsets[i]` is the start of face $i$ in `indices`, and
`face_offsets[i+1]` is its exclusive end. The array is initialized with `{0}` so
that each parsed face simply appends `mesh.indices.size()` as its end marker.

The renderer traverses this layout directly:

```cpp
for (std::size_t face = 0; face < face_count(mesh); ++face) {
    glBegin(GL_POLYGON);  // or GL_LINE_LOOP
    for (std::size_t i = mesh.face_offsets[face];
         i < mesh.face_offsets[face + 1]; ++i) {
        emit_vertex(mesh, mesh.indices[i]);
    }
    glEnd();
}
```

Triangulating faces in advance would eliminate this structure, forcing the
renderer to use `GL_TRIANGLES` and losing the ability to draw true polygon
outlines with `GL_LINE_LOOP`. The sentinel layout also makes per-face color
assignment natural: `face_colors[face]` corresponds directly to the face index
in the loop.

== Supported OBJ Face Syntax

OBJ face records can carry three indices per vertex: position, texture, and
normal, separated by `/`. The parser extracts only the position index:

```cpp
const std::size_t delimiter = token.find('/');
const std::string_view vertex_part = token.substr(0, delimiter);
```

Everything after the first `/` is discarded. This design accepts the constraint
that the viewer cannot do per-vertex lighting or texturing — neither of which the
project requires. The benefit is that the mesh format is simpler: `ObjMesh` holds
one vertex array and one index array, with no parallel normal or UV arrays to
keep consistent. The parser handles `v`, `v/vt`, `v//vn`, and `v/vt/vn` records
identically, reducing a format-detection problem to a prefix-extraction problem.

The parser validates index values before accepting them: it rejects zero indices
(OBJ uses 1-based indexing), negative indices (relative addressing is
unsupported), and out-of-range indices. Errors include the file path and line
number so that malformed input is diagnosable.

The same representation also drives the visualization modes. `Points`, `Lines`,
and `Faces` all traverse the same `ObjMesh`, differing only in whether each face
range is emitted as vertices, `GL_LINE_LOOP`, or `GL_POLYGON`. Likewise, the
random-color mode depends on preserved face identity: `face_colors[face]` is
stable only because the renderer still knows which polygon each index range
belongs to.

= Camera Fitting

`make_camera_for` places the camera so that every vertex of the model is
visible, without over-pulling back for models that are wide and flat. A
bounding-radius approximation — $d = r / tan(theta\/2)$ — over-estimates the
required distance for any model whose extent in the depth direction is much
smaller than its width. The implementation avoids this by computing the minimum
fitting distance per vertex.

For a camera at $bold(e) = (c_x, c_y, c_z + d)$ looking toward the bounding
center $bold(c)$, a vertex $bold(v)$ is within the frustum when:

$
  frac(|v_x - c_x|, d - (v_z - c_z)) <= tan theta_h
  quad "and" quad
  frac(|v_y - c_y|, d - (v_z - c_z)) <= tan theta_v
$

where $theta_v = 22.5degree$ (half of the 45° vertical FOV) and
$theta_h = arctan(tan theta_v dot "aspect")$. Solving for the minimum $d$ that
satisfies both constraints gives:

$
  d_min (bold(v)) =
  (v_z - c_z) +
  max lr(
    frac(|v_x - c_x|, tan theta_h),
    frac(|v_y - c_y|, tan theta_v)
  )
$

The final camera distance is $d = max_bold(v) d_min(bold(v))$, scaled by a fill
ratio of $0.88$ (applied to both tangents) to leave a visible margin. This
formula is not an approximation — it is the tightest distance that keeps every
vertex inside the frustum, computed exactly by inspecting each vertex.

Near and far planes are derived from this distance and the bounding radius
$r = ||"half-extent"||$:

$
  z_"near" = max(0.01, d - 1.5r)
  quad quad
  z_"far" = d + 2.5r
$

The constants 1.5 and 2.5 provide enough margin for the user to translate or
orbit the object without immediate clipping, while keeping the near plane as far
from zero as possible to preserve depth buffer precision. The same formula is
re-evaluated whenever the window is resized, so aspect ratio changes do not
break the fit.

= Arbitrary-Axis Rotation

== Matrix Ordering Semantics

`apply_transform` issues six OpenGL calls in the following order:

```cpp
glTranslatef(t.x, t.y, t.z);
glRotatef(rx, 1,0,0);
glRotatef(ry, 0,1,0);
glRotatef(rz, 0,0,1);
glRotatef(ra, ax, ay, az);
glScalef(s, s, s);
```

Each `gl*` call post-multiplies the current matrix. The combined modelview
matrix after all six calls is:

$
  bold(M) = bold(T) dot bold(R)_x dot bold(R)_y dot bold(R)_z dot bold(R)_a dot bold(S)
$

Vertices are transformed as $bold(M) bold(v)$, so the geometric effect order
reads from right to left: scale first, then arbitrary-axis rotation, then
Z-axis, Y-axis, X-axis rotation, then translation. The call order in source
code is the *inverse* of the geometric effect order.

== Transform Order

Translation is applied last geometrically, which means it always moves the
object along world-aligned axes regardless of the current rotation state. This
is the expected behavior for an object viewer: pressing `W` should move the
object upward on screen, not along the object's local Y axis after it has been
rotated upside-down.

Arbitrary-axis rotation is placed between the axis-aligned rotations and the
scale. This makes it an additional rotation layer that composes with, rather
than replacing, the XYZ rotations. The viewer can therefore combine all three
rotation types simultaneously: XYZ rotations from keyboard, arbitrary-axis
rotation from either keyboard presets or mouse picking. If $bold(R)_a$ were
placed before $bold(R)_x$ in the call sequence, arbitrary-axis rotation would
apply in the object's pre-XYZ local frame, which is less intuitive for
interactive use.

== Depth-Buffer Picking

Arbitrary-axis rotation requires the user to select a point on the visible
surface of the model. The implementation uses the depth buffer to recover the
3D object-space coordinates of a screen pixel. This operation inverts the full
OpenGL rendering pipeline.

=== Forward Pipeline (Rendering)

During rendering, vertex positions pass through three transforms:

$
  bold(p)_"clip" = bold(P) dot bold(M V) dot bold(p)_"obj"
  quad arrow.r quad
  bold(p)_"ndc" = bold(p)_"clip" \/ bold(p)_"clip"[w]
  quad arrow.r quad
  z_"win" = (z_"ndc" + 1) \/ 2
$

The depth buffer stores $z_"win" in [0, 1]$ for the frontmost fragment at each
pixel. A value of $1.0$ means no geometry was rendered at that pixel.

=== Inverse Pipeline (Picking)

`pick_object_space_point` reads the depth value at the cursor position:

```cpp
GLfloat depth = 1.0F;
glReadPixels(x, y_flipped, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
if (depth >= 1.0F) return std::nullopt;  // background — no surface here
```

Note the Y flip: GLUT reports mouse coordinates with Y increasing downward, but
OpenGL's framebuffer has Y increasing upward. The corrected row is
`y_flipped = viewport_height - y - 1`. Without this correction, picking would
reflect across the horizontal midline.

With `depth` in hand, `gluUnProject` inverts the full forward pipeline. It
reconstructs normalized device coordinates from the window-space triple
$(x, y_"flipped", "depth")$, then multiplies by the inverse of the combined
projection-modelview matrix:

$
  bold(p)_"obj" = (bold(P) dot bold(M V))^(-1)
  dot
  vec(
    2(x - v_x) \/ v_w - 1,
    2(y_"flipped" - v_y) \/ v_h - 1,
    2 dot "depth" - 1,
    1
  )
$

The function uses the projection and modelview matrices as they exist at the
moment of picking — including `apply_transform` — so the returned coordinates
are in the object's local space with the current transform already applied.
This is why picking remains correct when the object has been rotated or
translated: the matrices used for unprojection match the matrices used for
rendering.

=== From Picked Point to Rotation Axis

The picked object-space position is normalized from the origin to produce the
rotation axis:

```cpp
void handle_axis_pick(AppState& app, const Vec3& point) {
    set_arbitrary_axis(app.object_transform, point);  // calls normalize()
}
```

Normalizing from the origin rather than from the bounding center makes the axis
direction independent of the object's translation, so the axis remains
meaningful after the user moves the object. A point with
$||bold(p)|| < 10^(-6)$ is rejected with an error toast, since normalization of
a near-zero vector is undefined. Clicking the background, where
`depth == 1.0`, returns `std::nullopt` before the normalization step is
reached.

= Operation Guide

The interaction design is built around three layers rather than a flat list of
key bindings.

- *Object manipulation:* the user can translate the model, rotate it around the
  three canonical axes, or rotate it around a custom arbitrary axis.
- *Camera manipulation:* the user can move the eye position and the look target
  independently, which makes it possible to distinguish between moving the
  viewer and changing the object itself.
- *Mode and visualization control:* the popup menu switches render mode, color
  mode, and active object; pick mode temporarily changes the interaction model
  from transformation to geometric selection.

This structure is important because the controls are not interchangeable. `W`
and the up-arrow both move something on screen, but they belong to different
spaces: one changes the object transform, while the other changes the camera.
Similarly, `1`, `2`, and `3` do not rotate the object directly; they define the
axis that `t/T` and `g/G` will later use. The controls are therefore designed as
an interaction grammar: select a space, define a transformation, then apply it.

#table(
  columns: (22%, 24%, 54%),
  inset: 6pt,
  stroke: rgb("#cfd6df"),
  [*Interaction Group*], [*Bindings*], [*What The Reader Can Do*],
  [Object translation and rotation],
  [`W/S`, `A/D`, `Q/E`, `x/X`, `y/Y`, `z/Z`, `R`],
  [Move the model along the three axes, rotate it in 5-degree steps, or reset the pose to the initial state.],

  [Arbitrary-axis workflow],
  [`1`, `2`, `3`, `P`, mouse move, left click, `t/T`, `g/G`],
  [Choose a preset axis or enter pick mode, preview a visible point on the surface, confirm that point as the axis direction, then rotate around the selected axis.],

  [Camera control],
  [Arrow keys, `PageUp/PageDown`, `H/L`, `J/K`, `N/M`, `C`],
  [Move the eye position, shift the look target, and recompute a fit-to-object view for the current model.],

  [Visualization and scene control],
  [Right click, `Points`, `Lines`, `Faces`, `Single Color`, `Random Colors`, `Objects >`, `Esc`],
  [Switch between point, wireframe, and filled rendering; toggle between uniform and per-face colors; switch loaded models; or exit the viewer.],
)

The #link(<controls-appendix>)[#text(fill: rgb("#1f5fbf"))[#underline[appendix]]]
keeps the full control reference, but the table above summarizes the interaction
model at the level that matters for a reader trying to understand how the
system is meant to be used.

= Result Screenshots

#figure(
  placement: none,
  [
    #grid(
      columns: (1fr, 1fr),
      column-gutter: 12pt,
      row-gutter: 14pt,
      [
        #image("assets/teapot.png", width: 100%)
        #align(center)[*Teapot*]
      ],
      [
        #image("assets/teddy.png", width: 100%)
        #align(center)[*Teddy Bear*]
      ],

      [
        #image("assets/gourd.png", width: 100%)
        #align(center)[*Gourd*]
      ],
      [
        #image("assets/octahedron.png", width: 100%)
        #align(center)[*Octahedron*]
      ],
    )
  ],
  caption: [
    Screenshots demonstrating the render and color modes. The teapot and
    octahedron screenshots show per-face random colors, which reveal polygon
    topology without shading; this requires that polygon identity is preserved
    through the mesh format and renderer — triangulation would lose it. The gourd
    screenshot shows wireframe mode using `GL_LINE_LOOP` per face, which draws
    the actual polygon outlines rather than triangulated edges. The teddy bear
    shows single-color filled mode.
  ],
)

= Demo Video

The demo video for this project is available at
#link("https://youtu.be/4YAMj_5IId0")[
  #text(fill: rgb("#1f5fbf"))[#underline[https://youtu.be/4YAMj_5IId0]]
].

#pagebreak()

= Appendix: Controls <controls-appendix>

== Object Controls

#table(
  columns: (16%, 25%, 59%),
  inset: 6pt,
  stroke: rgb("#cfd6df"),
  [*Input*], [*Function*], [*Description*],
  [`W / S`], [Translate Y], [Move object up / down.],
  [`A / D`], [Translate X], [Move object left / right.],
  [`Q / E`], [Translate Z], [Move object forward / backward.],
  [`x / X`], [Rotate X], [`+5°` / `−5°` around X axis.],
  [`y / Y`], [Rotate Y], [`+5°` / `−5°` around Y axis.],
  [`z / Z`], [Rotate Z], [`+5°` / `−5°` around Z axis.],
  [`1`], [Axis preset], [Set arbitrary axis to `(1, 1, 0)`.],
  [`2`], [Axis preset], [Set arbitrary axis to `(1, 0, 1)`.],
  [`3`], [Axis preset], [Set arbitrary axis to `(0, 1, 1)`.],
  [`t / T`], [Arb. axis rotate], [`+5°` / `−5°` around the current arbitrary axis.],
  [`g / G`], [Reverse arb. rotate], [Alias for the negative direction.],
  [`R`], [Reset transform], [Clear all translation, rotation, and scale.],
)

== Camera Controls

#table(
  columns: (22%, 20%, 58%),
  inset: 6pt,
  stroke: rgb("#cfd6df"),
  [*Input*], [*Function*], [*Description*],
  [Arrow keys], [Move camera eye], [Translate eye left / right / up / down.],
  [`PageUp / PageDown`], [Dolly], [Move eye along the viewing direction.],
  [`H / L`], [Shift look target X], [Move the look-at point left / right.],
  [`J / K`], [Shift look target Y], [Move the look-at point down / up.],
  [`N / M`], [Shift look target Z], [Move the look-at point along depth.],
  [`C`], [Reset camera], [Refit camera to the current object's bounding box.],
)

== Pick Mode and Mouse

#table(
  columns: (18%, 20%, 62%),
  inset: 6pt,
  stroke: rgb("#cfd6df"),
  [*Input*], [*Function*], [*Description*],
  [`P`], [Toggle pick mode], [Enter or cancel arbitrary-axis pick mode. Orange border shown while active.],
  [Mouse move], [Preview], [Preview point and dashed line shown over visible geometry.],
  [Left click], [Confirm axis], [Unproject the clicked pixel and normalize to set the arbitrary axis.],
)

== Popup Menu

#table(
  columns: (24%, 20%, 56%),
  inset: 6pt,
  stroke: rgb("#cfd6df"),
  [*Input*], [*Function*], [*Description*],
  [Right click], [Open menu], [Access render mode, color mode, and object selection.],
  [`Points`], [Point mode], [Draw all vertices as points.],
  [`Lines`], [Wireframe], [Draw each polygon outline using `GL_LINE_LOOP`.],
  [`Faces`], [Filled], [Draw solid polygons using `GL_POLYGON`.],
  [`Single Color`], [Uniform color], [Render in a uniform light gray.],
  [`Random Colors`], [Per-face color], [Assign a stable seeded random color per face.],
  [`Objects >`], [Switch model], [Select which loaded OBJ is displayed.],
  [`Esc`], [Quit], [Exit the viewer.],
)
