# Roadmap: Ergonomic & Holistic Neutrino Engine

> **Paths.** Each item keeps the file names it had when it was done; the video module was laid out in layers on 2026-12-04 ([`video_module.md`](video_module.md)): `draw.hh` was split into `painter/primitives.hh`, `painter/draw_texture.hh`, `painter/draw_picture.hh` and `sprite/draw_sprite.hh` (umbrella `video/painter.hh`), `globals.hh` became `device.hh`, `sprites.hh` became `sprite.hh`, and `geometry_types.hh` moved to `include/neutrino/`.

> **Mission**: Transform Neutrino from a collection of loosely coupled helper libraries (`sdlpp`, `euler`, `musac`, raw SDL) into a unified, ergonomic, and holistic 2D game engine. Game developers building with Neutrino should only need `#include <neutrino/neutrino.hh>` and should never have to manually convert between disparate math, color, or input types.

---

## 1. Executive Summary & Problem Diagnosis

Neutrino possesses excellent low-level engine capabilities: deterministic fixed-timestep simulation, continuous swept SAT collision, dynamic AABB broadphase trees, GPU sprite caching with atlas packing, and multi-channel audio streaming.

However, client code currently feels glued together because the seams of underlying libraries leak across the public boundary:

```
┌────────────────────────────────────────────────────────────────────────┐
│                          Current Client Code                           │
└────────┬───────────────────┬───────────────────┬───────────────────────┘
         │                   │                   │
         ▼                   ▼                   ▼
    sdlpp types         euler types         neutrino types
  • sdlpp::color      • euler::vec2       • world_pos / render_pos
  • sdlpp::scancode   • physics::aabb     • draw_* free functions
  • sdlpp::event      • method accessors  • base_scene lifecycle
  • SDLPP_MAIN          (.x(), .y())      • member accessors (.x, .y)
```

### Specific Friction Points

1. **The Math & Geometry Fragmentation**:
   * **Screen space**: `neutrino::point`, `rect`, `circle` (aliases of `sdlpp::point<int>`, member access `.x`, `.y`).
   * **World space**: `neutrino::world_point` (alias of `sdlpp::point<float>`).
   * **Physics geometry**: `neutrino::physics::vec` (`euler::vec2<float>`, method access `.x()`, `.y()`), `physics::aabb` (min/max vec), `physics::circle`.
   * **Strong coordinate types**: `world_pos`, `world_delta`, `world_velocity` in `coordinates.hh`.
   * *Impact*: Passing an actor's position to drawing requires `static_cast<int>` or explicit `to_world_point()`. Physics shapes cannot be debug-rendered without manually destructuring each shape into primitive draw calls.

2. **Leaky Dependencies in Public API**:
   * Colors require `#include <sdlpp/video/color.hh>` and `sdlpp::color{...}` or `sdlpp::colors::black`.
   * Input queries require `#include <sdlpp/events/keyboard_codes.hh>` and `in.pressed(hotkey{sdlpp::scancode::escape})`.
   * Application startup requires `#include <sdlpp/app/entry_point.hh>` and the `SDLPP_MAIN` macro.
   * Event handling forces every `base_scene` to implement pure virtual `handle_action(const sdlpp::event&)`.
   * Drawing calls return `sdlpp::expected<void, std::string>`, a result no caller checks (0 of 147 call sites in games, demos, examples and tutorials) and that also leaks the `sdlpp::` spelling.

3. **Subsystem Islands**:
   * Physics and visual sprites are disconnected. Sprite frames built with `sprite_builder` cannot declare hitboxes, and physics colliders have no built-in visual debug rendering.
   * Screen clearing has no native function (`neutrino::clear(...)` is missing, forcing users to call `get_renderer().clear()`).

4. **Header Sprawl**:
   * Writing a basic scene in `tutorials/01_window_and_scene` requires **7 separate `#include`s** across both `neutrino` and `sdlpp`.

---

## 2. Design Principles

1. **Zero Mandatory Dependency Leakage**: Client code should never need to include `<sdlpp/...>` or `<euler/...>` for standard gameplay, graphics, input, or audio.
2. **One Front Door**: `#include <neutrino/neutrino.hh>` gives you everything needed to build a 2D game.
3. **Float-First Gameplay & Graphics**: Gameplay math lives in floating-point world units. Drawing functions accept float render-space positions natively, rounding to pixels only at the final submission boundary; world positions are drawn through a camera.
4. **Explicit Space Crossings, Native Floats**: Same-space calls accept floats directly; crossings between world, render and physics spaces stay explicit (camera or named helper), never implicit conversions.
5. **Integrated Subsystems**: Physics, sprites, and rendering must cross-connect: built-in debug drawing for colliders, hitbox definitions on sprites, and scene-level audio/transition helpers.

---

## 3. Phased Roadmap

```mermaid
flowchart TD
    P1["Phase 1: Sealing the Perimeter<br/>(Drop third-party leaks, umbrella headers, entry point)"]
    P2["Phase 2: Typed Coordinate Ergonomics<br/>(Float render overloads, camera-aware world draw, physics helpers)"]
    P3["Phase 3: Subsystem Integration<br/>(Physics debug draw, sprite hitboxes, screen clearing)"]
    P4["Phase 4: Scene Ergonomics & Migration<br/>(Default scene stubs, tutorial & game migration)"]

    P1 --> P2
    P2 --> P3
    P3 --> P4
```

---

### Phase 1: Sealing the Perimeter (Quick Wins, High Impact)

**Goal**: Eradicate all mandatory `sdlpp` headers and syntax from client game code.

#### 1.1 First-Class Engine Colors (`neutrino::color`)
* **Location**: `<neutrino/video/color.hh>` (and re-exported by `<neutrino/neutrino.hh>`).
* **Implementation**: aliases, per the P1.7 decision (engine-owned *names*, not new types):
  ```cpp
  namespace neutrino {
      using color = sdlpp::color;
      using fcolor = sdlpp::fcolor;
      namespace colors = sdlpp::colors;   // the full named palette, not a hand-picked subset
  }
  ```
  A namespace alias keeps every named colour clients already use (`forest_green`, `coral`, `crimson`, ...); a hand-copied subset would have broken them.
* **Client Impact**: Clients write `neutrino::colors::white` and `neutrino::color{r, g, b, a}` without including `sdlpp/video/color.hh`. Public neutrino headers use the same spelling.
* **As implemented** (2026-10-27):
  * The free helpers are re-exported too (`using sdlpp::lerp`, `alpha_blend`, `to_rgba32`, `from_rgba32`), so `neutrino::to_rgba32()` packs an RGBA8888 texture pixel without spelling sdlpp; the demoscene `vga_canvas` uses it.
  * The palette keeps sdlpp's X11 values (`gray` 190, `dark_gray` 169, `green` 0,255,0), which differ from CSS. Changing them would silently alter existing output, so they are documented instead (`color.hh`, concepts/drawing.md section 1).
  * `<neutrino/neutrino.hh>` includes `color.hh` directly.
  * Tests: `test/video/test_color.cc` pins the aliases, the packing, the X11 values and the documented member behaviour (truncating `mix`, saturating `+`, alpha-preserving `*`, explicit `color` <-> `fcolor`).
  * Docs and demo: a Colors section in concepts/drawing.md, and drawing tutorial Part 5 (`tutorials/drawing/05_colors.cc`) with one row per operation.

#### 1.2 Native Input Enums & Fluent Queries
* **Location**: `<neutrino/input/keys.hh>` and `<neutrino/input/input_snapshot.hh>`.
* **Implementation**:
  * Provide `neutrino::key` (aliasing `sdlpp::scancode` for physical layout-independent keys), `neutrino::keycode`, `neutrino::mouse_button`, `neutrino::gamepad_button` and `neutrino::gamepad_axis` -- aliases, per P1.7.
  * Add direct convenience queries on `input_snapshot`:
    ```cpp
    // Direct key queries without wrapping in hotkey{}
    [[nodiscard]] bool key_pressed(key k) const noexcept;
    [[nodiscard]] bool key_held(key k) const noexcept;
    [[nodiscard]] bool key_released(key k) const noexcept;

    // Overloaded pressed/held/released
    [[nodiscard]] bool pressed(key k) const noexcept { return key_pressed(k); }
    [[nodiscard]] bool held(key k) const noexcept { return key_held(k); }
    [[nodiscard]] bool released(key k) const noexcept { return key_released(k); }

    // Direct mouse queries
    [[nodiscard]] bool mouse_pressed(mouse_button b) const noexcept;
    [[nodiscard]] bool mouse_held(mouse_button b) const noexcept;
    [[nodiscard]] bool mouse_down(mouse_button b) const noexcept { return mouse_held(b); }
    [[nodiscard]] render_pos mouse_pos() const noexcept { return pointer().render; }
    ```
* **Client Impact**:
  * Old: `in.pressed(neutrino::hotkey{sdlpp::scancode::escape})`
  * New: `in.pressed(neutrino::key::escape)` or `in.key_pressed(key::escape)`

#### 1.3 Engine Entry Point Macro (`NEUTRINO_MAIN`)
* **Location**: `<neutrino/entry_point.hh>`.
* **Implementation**:
  ```cpp
  #pragma once
  #include <sdlpp/app/entry_point.hh>

  #define NEUTRINO_MAIN(AppClass) SDLPP_MAIN(AppClass)
  ```
* **Client Impact**: Tutorial and game entry files include `<neutrino/entry_point.hh>` and invoke `NEUTRINO_MAIN(MyGame)`. No mention of `sdlpp`.

#### 1.4 Default Stubs in `base_scene`
* Make `handle_action` and `is_opaque` non-pure with sensible defaults (ignore raw events; opaque). Details in §4.1.

#### 1.5 The Umbrella "Front Door" (`<neutrino/neutrino.hh>`)
* **Location**: `include/neutrino/neutrino.hh`.
* **Contents**:
  * Core application: `<neutrino/application.hh>`, `<neutrino/scene/base_scene.hh>`, `<neutrino/scene/scene_stack.hh>`
  * Geometry & types: `<neutrino/geometry_types.hh>`, `<neutrino/video/color.hh>`, `<neutrino/coordinates.hh>`
  * Graphics & sprites: `<neutrino/video/device.hh>` and the video umbrellas: `image.hh`, `texture.hh`, `atlas.hh`, `painter.hh`, `text.hh`, `sprite.hh`, `world.hh` (until 2026-12-04: `draw.hh`, `sprites.hh`, `globals.hh`)
  * Input: `<neutrino/input/input_snapshot.hh>`, `<neutrino/input/keys.hh>`
  * Audio: `<neutrino/audio/audio.hh>`
* **Client Impact**: An entire game scene can be written with a single `#include <neutrino/neutrino.hh>`.

#### 1.6 Draw Calls Return `void`
* **Decision**: drawing is fire-and-forget. Draw primitives and `draw_sprite` return `void`; state getters return their value directly. This removes every `expected` from neutrino's public API, so no `neutrino::expected` alias is needed. (An alias was the original plan; it was dropped once it turned out `draw.hh` is the only public header that returns `expected`.)
* **Why `expected` buys nothing here**:
  * **No caller uses it.** 0 of 147 draw calls in games, demos, examples and tutorials look at the result. The only consumers are three engine-internal call sites in `world_renderer.cc` that bump `stats.failed`, which tests assert is 0 and `map_viewer` prints.
  * **Programmer errors never reach it.** A bad scale or rotation already fails `ENFORCE`; an invalid sprite reference or empty destination is a silent no-op.
  * **What remains is SDL's own return value** from `SDL_RenderLine`, `SDL_RenderFillRect`, `SDL_RenderGeometry`, etc. In SDL3 these fail only on a broken renderer, a texture from another renderer, or out-of-memory while queuing. None of these can be handled per call, mid-frame.
  * **It is unenforced.** The `void`-valued draws aren't `[[nodiscard]]`, so results are silently dropped; adding `[[nodiscard]]` would only spread `(void)` casts across 147 call sites.
  * **Getters wrap engine-owned state.** `get_draw_color()`, `get_draw_blend_mode()` and `get_line_style()` return `expected` for state the engine itself set.
* **New contract** (`include/neutrino/video/draw.hh`):
  ```cpp
  NEUTRINO_EXPORT void draw_line(const point& a, const point& b, const color& c);
  NEUTRINO_EXPORT void draw_sprite(const point& position, sprite_state_id state,
                                   const sprite_draw_params& params = {});
  NEUTRINO_EXPORT void set_draw_color(const color& c);
  NEUTRINO_EXPORT [[nodiscard]] color get_draw_color();
  ```
* **Failures stay visible, not silent**: when SDL reports an error, the engine logs it, rate-limited per call site (the 1st, 1001st, ... failure of each `DRAW_CHECK` site, logged with that site's line), and increments `draw_failure_count()`, a running total since startup. Tests and tools compare the count before and after a span of draws; `world_renderer`'s `stats.failed` does exactly that per tile. (Per-call-site limiting and a running total replaced the earlier "first failure per frame" / per-frame counter idea: neither needs a frame-start reset hook in `draw.cc`.)
* **Scope of `expected` vs. other error channels** (unchanged, now documented as policy):
  * Draw calls: `void` + log/counter (this item).
  * Loading images: throws (`image_loader.hh`); a missing asset is fatal for the caller.
  * Optional resources: `std::optional` (`render_texture::create`).
  * If a future public API has a failure the caller can genuinely act on, introduce `<neutrino/expected.hh>` (aliasing `failsafe::expected`) at that point, not before.
* **Client impact**: none for normal code. A call written as a statement compiles unchanged when its return type becomes `void`; only code that inspects the result (`.has_value()`, `return draw_...(...)`) must change, and none exists outside `world_renderer.cc`. Phase 2's float `render_pos` overloads (§2.1) are specified as `void` already and stay that way.

#### 1.7 Seal sdlpp Out of the Client-Facing API
* **Goal (option A)**: client code never needs to *spell* `sdlpp`. sdlpp stays compiled in and reachable through transitive includes; what is sealed is the documented API and its spelling, enforced by a check. Making sdlpp unreachable (wrapper types, no sdlpp in any public header) was considered and rejected: it is a large rewrite with conversion cost at every boundary, for a library we own.
* **Baseline** (2026-10-26): client code (games, demos, examples, tutorials) names `sdlpp::` ~600 times (~450 keys, ~120 colours, window flags, low-level video) and 18 client files include `<sdlpp/...>`; the website teaches the same spellings; neutrino's public headers name sdlpp ~180 times.
* **1. Vocabulary aliases** (engine-owned names, not new types -- these are SDL-shaped value types, so wrapping them would only add conversions):
  * `color`, `fcolor`, `colors` (P1.1); `key`, `keycode`, `mouse_button`, `gamepad_button`, `gamepad_axis` (P1.2)
  * `blend_mode`, `line_style`, `event`, and `image` (= `sdlpp::surface`, for `image_loader.hh` and the sprite-atlas constructors)
  * `window_flags` is already aliased; only its users need migrating.
  * Public neutrino headers are then rewritten in these names, so docs and IDE tooltips show neutrino types.
* **2. `application` inherits `sdlpp::game_application` privately.**
  * Drop the nine `using sdlpp::game_application::...` re-exports. The raw mouse/key getters are superseded by `input_snapshot`; fullscreen gets neutrino methods.
  * `render_scene(sdlpp::renderer&)` becomes `render_scene()` (there is one renderer).
  * Private inheritance makes the derived-to-base conversion inaccessible outside the class, which `SDLPP_MAIN` and the test harnesses rely on (`static_cast<sdlpp::abstract_application*>(&app)`). So `NEUTRINO_MAIN` gets its own expansion that reaches the base through a friend accessor (`neutrino::detail::application_access`), the pattern `simplex/entry_point.hh` already uses; the harnesses switch to it.
* **3. Raw SDL access stays where it is.** `get_renderer()` / `get_window()` remain in `device.hh` (then `globals.hh`): calling them does not make a client spell `sdlpp`, so a separate interop header would buy nothing under option A. They are documented as the escape hatch (they bypass `pixel_snap`, `DRAW_CHECK` and `draw_failure_count()`) and carry a marker the guard accepts. (Superseded: `get_window()` left the public API in painter milestone RM12 on 2026-12-20; `get_renderer()` stays, `render_model.md` R1.)
* **4. Guard** (CTest, CMake script, no extra dependencies): flags `sdlpp::` / `<sdlpp/` in public headers (except marked lines and `detail/`), tutorials, examples and website snippets. `demos/` and `games/` are allowlisted (the VGA canvas and KE asset loading are genuine low-level code). Starts **warning-only**, reporting the remaining count, and flips to failing once the migration lands.
* **5. Migration**: move clients and docs off `sdlpp::` (mostly mechanical: keys and colours), then flip the guard to fail.
* **As implemented** (refinements found while doing it):
  * The gamepad enums are `pad_button` / `pad_axis`: `gamepad_button` was already the per-slot button matcher class (as `key` feeds `hotkey` and `mouse_button` feeds `mouse_click`).
  * `renderer` and `window` got aliases too (in `globals.hh`; a `texture` alias was added here as well and later replaced by the `neutrino::texture` class, P3.4), so `get_renderer()` / `get_window()` need no guard marker: the only `sdlpp-ok` lines are alias definitions and the entry-point plumbing. Added `fpoint` (untyped float point) for the window/render coordinate mapping and camera parallax.
  * Members of the private base that are engine API are re-exported by the base's injected name, so the header spells no `sdlpp::`: `quit`, `is_running`, the fullscreen trio (public), and `get_renderer` / `get_window` (protected -- otherwise an unqualified `get_renderer()` inside an application subclass finds the private base member by class-scope lookup and fails access checking instead of reaching the free function). (Superseded: the `get_window` re-export and the `window` alias went in painter milestone RM12 on 2026-12-20; the window is internal, and `window.hh` changes it.)
  * `get_window_config()` became private `final` plumbing: `map_viewer` overrode it only to restate `application_config` fields and now uses `application(cfg)`.
  * `on_config(argc, argv)` followed (2026-12-14): `application::arguments()` gives the program's arguments after its name, from `ready()` on. KE overrode `on_config` to read its archive path from `argv[1]` and now reads `arguments()`; the tutorials' launcher reads the part to open from it (`neutrino_tutorials 6`).
  * Every client entry point moved from `SDLPP_MAIN` to `NEUTRINO_MAIN` (required: `SDLPP_MAIN` cannot convert to the private base). `map_viewer`'s wheel zoom moved from `handle_action` + `mouse_wheel_event` to the snapshot (`in.wheel()`, `in.pointer().render`); `sprite_demo` loads through `neutrino::load_image()`.
  * Result: 459 flagged lines -> 0; the `sdlpp_seal` CTest runs in fail mode. `games/` and `demos/` are allowlisted. A later sweep (2026-10-27) moved them onto the neutrino names (~460 spellings: keys, colours, `image`, `pixel_format`, `window_flags`, `mouse_button`); what remains is genuine low-level pixel work with no engine name: `sdlpp::palette` / `const_palette_ref` (KE's indexed formats), `sdlpp::pixel_format` channel masks (luxor's alpha merge) and `sdlpp::image::sdl_surface_adapter` (onyx image bridge).

---

### Phase 2: Typed Coordinate Ergonomics

**Goal**: Remove the casting noise at the draw and physics boundaries *without* collapsing the strong coordinate vocabulary. `coordinates.hh` deliberately separates `world_pos` / `world_delta` / `world_velocity`, and `render_pos` / `window_pos` exist so that mixing spaces is a compile error. Phase 2 keeps that: every crossing between spaces stays explicit, but becomes short, and every same-space call accepts floats natively.

> **Rejected: a universal `vec2<T>` adapter (former Option A).** A struct cannot declare both a data member `x` and a member function `x()`, so the "dual accessor" design does not compile. Bidirectional implicit conversions between `vec2`, `euler::vector`, `euler::point2` and `sdlpp::point` cause overload ambiguity in the existing `draw_*` sets, and re-aliasing `point` / `rect` breaks every sdlpp API taking `sdlpp::point<int>`. Most importantly, an implicit `world_pos → vec2f` conversion plus a `draw_sprite(world_pos)` overload would silently treat world coordinates as render coordinates (no camera applied) -- exactly the bug class the strong types were introduced to prevent. The measured friction is small (KE had 7 `to_world_point` calls, all at its sprite draws), so it is fixed at those boundaries instead.

#### 2.1 Float Render-Space Drawing
* **Location**: `<neutrino/video/draw.hh>`, `src/neutrino/video/draw.cc`, presentation config.
* **Decision**: draw in floats end to end. SDL3 draws in floats natively (`SDL_RenderPoint`, `SDL_RenderLine`, `SDL_RenderRect` / `SDL_RenderFillRect`, `SDL_RenderTexture` all take `float`), and sdlpp's `int` overloads only `static_cast<float>` into the same calls. Rounding a float to `int` before submission would just be converted straight back to float, losing precision for nothing. Under a scaled presentation (e.g. 640x360 logical in a 1920x1080 window) the fractional part is visible: it gives smooth sub-pixel motion and zoom instead of 3-physical-pixel steps.
* Add float **render-space** overloads of the immediate-mode primitives and `draw_sprite`:
  ```cpp
  // render_pos already exists in coordinates.hh: "what scenes draw in".
  void draw_point(render_pos p, const color& c);
  void draw_line(render_pos a, render_pos b, const color& c);
  void draw_rect(const render_rect& r, const color& c);       // render_rect: float {x, y, w, h}
  void draw_rect_fill(const render_rect& r, const color& c);
  void draw_circle(render_pos centre, float radius, const color& c);
  void draw_circle_fill(render_pos centre, float radius, const color& c);

  void draw_sprite(render_pos position, sprite_state_id state, const sprite_draw_params& params = {});
  void draw_sprite(render_pos position, sprite_visual_ref visual, const sprite_draw_params& params = {});
  void draw_sprite(render_pos position, const sprite_appearance& a, const sprite_draw_params& params = {});
  ```
* **Every primitive, including the line variants.** As implemented, `draw_line_aa`, `draw_line_thick`, `draw_line_dashed`, `draw_line_dotted`, `draw_arrow` and `draw_cross` got `render_pos` overloads too: the demos drew anti-aliased lines from float projections and had to truncate them to `int` first, which defeats the anti-aliasing.
* **One implementation, in float.** Each primitive is implemented once on floats; the existing `int` / `point` overloads become one-line forwards to it (`int` -> `float` is exact below 2^24). This mirrors how sdlpp itself is layered. Integer overloads remain; nothing is removed.
* **Optional pixel snapping, as a policy.** Integer-scaled pixel art (KE) wants positions on whole logical pixels: a sprite at a fractional position with nearest-neighbour sampling shows uneven pixel widths ("pixel crawl") while moving slowly, and can differ between GPU backends. So snapping is a single presentation-level setting, applied in the one submit helper shared by all overloads -- not hard-coded:
  ```cpp
  enum class pixel_snap { off, logical };   // off (default): faithful floats; logical: round to whole logical pixels
  ```
  KE opts into `pixel_snap::logical`; everything else draws faithful floats. Game code never writes `static_cast<int>(x)` either way.
* **Sprites**: `copy_ex` takes float rectangles, and the diagonal-flip / rotation path already builds float vertices for `render_geometry`. The float path therefore computes origin and size as `w * scale` directly instead of rounding through `scaled_offset` / `scaled_extent`. The `draw_sprite(const rect& dst, ...)` overload with an explicit integer destination stays unchanged: `world_renderer` derives that destination from two rounded world corners to keep tiles seam-free under fractional zoom. That is a tile-map decision, separate from the draw API's precision.
  * *Visible change*: with a fractional `scale` (e.g. a zoomed map viewer), sprites drawn at integer positions are no longer rounded to whole-pixel sizes/origins under `pixel_snap::off`. `pixel_snap::logical` must keep rounding them, so pixel-art output stays identical.
* **Circles are the exception.** sdlpp's `draw_circle` / `fill_circle` are `int`-only midpoint rasterizers, so the float overloads round centre and radius internally (documented). Build float circles from `render_geometry` (a triangle fan, as sdlpp's `fill_polygon` does) only if a client needs sub-pixel circles.
* **Brace-init must stay unambiguous**: if `draw_point({1, 2})` can build both a `point` and a `render_pos`, the call is ambiguous. Add a compile test pinning which overload `draw_*({x, y}, ...)` selects; prefer `render_pos{...}` in docs for new code over a second untyped float point.
* **Tests**: existing pixel-readback tests draw at integer coordinates, which are exact in float, so they are unaffected. Add coverage for a fractional position with `pixel_snap::off` vs `pixel_snap::logical`.

#### 2.2 Camera-Aware World Drawing
* World positions reach the screen only through a camera, never through an implicit conversion. `set_camera(const camera&)` (`painter_state.hh`; the `camera` is in `<neutrino/video/painter/camera.hh>`) makes the camera painter state. `draw_sprite` and `draw_picture` at a `world_pos` go through it; a draw at a `point` or `render_pos` does not (painter.md §2.20).
* The existing `to_world_point()` / `to_world_pos()` helpers stay as the explicit escape hatch; there is **no** implicit `world_pos ↔ world_point` conversion, and a `world_pos` draw with no camera set fails.

#### 2.3 Physics Boundary Conversions
* `physics::vec` stays `euler::vec2f` internally; the physics `world` API already speaks `world_pos` (`move_to`, `position_of`).
* For the remaining shape-construction sites (e.g. KE `mechanics.cc` building `aabb` / `circle` from floats and `world_velocity`), add named, constexpr helpers in `<neutrino/physics/geometry/types.hh>`:
  ```cpp
  [[nodiscard]] constexpr vec to_vec(world_pos p) noexcept;
  [[nodiscard]] constexpr vec to_vec(world_delta d) noexcept;
  [[nodiscard]] constexpr vec to_vec(world_velocity v) noexcept;
  [[nodiscard]] constexpr world_pos to_world_pos(vec v) noexcept;
  [[nodiscard]] constexpr aabb to_aabb(world_bounds b) noexcept;
  ```
* No change to `.x()` vs `.x` access: physics internals keep euler syntax, gameplay code keeps the strong types, and the two meet only through these helpers.

---

### Phase 3: Subsystem Integration (Bridging the Islands)

**Goal**: Connect graphics, physics, and screen management into a cohesive ecosystem.

#### 3.1 First-Class Screen & Canvas Operations
* Proposed: global screen operations in `draw.hh` / `globals.hh`:
  ```cpp
  /// @brief Clear the active render target / screen with color (defaults to black).
  void clear(const color& c = colors::black);

  /// @brief Clear the screen with a specific background color and reset the viewport.
  void clear_screen(const color& c);
  ```
* Meant to work whether rendering to the window, an offscreen `render_texture`, or a `simplex::application` canvas.
* **Status** (2026-12-21):
  * `clear()` and `clear(const color&)` exist: `<neutrino/video/painter/layer_ops.hh>` (`clear(c)` done 2026-12-21). Both clear what the scene's draws land on now — a texture bound in `render()`, else the current layer, else the scene's picture — `clear()` to that target's clear colour (transparent; opaque white for a `mod` layer; black straight into the target), `clear(c)` to `c`: every pixel, alpha too, with no blending or layer effect (`painter.md` §2.5). Outside a scene's `render()` they clear the target bound now, as draws land there. There is no default argument: `clear()` is the colourless call. Simplex refuses the engine's drawing in its callbacks (2026-12-26): its programs draw on their screen with the application's members, whose `clear(c = 0)` fills it with palette entry 0, black in the VGA palette (`NEUTRINO_SIMPLEX_DESIGN.md` §3.1).
  * `clear_screen` is dropped: the engine owns and clears the back buffer, and painter calls draw only into a scene being rendered (`render_model.md` R48). `render_texture` is gone too (P3.4).
  * `tutorials/simplex/01_stars/starfield.cc` clears its screen with the application's `clear()` (palette entry 0).

#### 3.2 Physics Debug Rendering
* **Location**: `<neutrino/physics/debug_draw.hh>`.
* **API**:
  ```cpp
  namespace neutrino::physics {
      /// Draw an individual collision shape (AABB, circle, segment, triangle)
      void debug_draw(const aabb& box, const color& c = colors::green);
      void debug_draw(const circle& circ, const color& c = colors::green);
      void debug_draw(const segment& seg, const color& c = colors::green);
      void debug_draw(const triangle& tri, const color& c = colors::green);
      void debug_draw(const shape_t& shape, const color& c = colors::green);

      /// Draw all active colliders, sensors, and velocities in the physics world
      void debug_draw(const world& phys_world, const camera& cam,
                      const debug_draw_options& options = {});
  }
  ```
* **Impact**: Eliminates hundreds of lines of bespoke collider-visualization code across user games and tests.

#### 3.3 Authoring Colliders on Visual Sprites
* Let a sprite's frames declare hitboxes, relative to the picture's pivot.
* Expose them so games can configure physics bodies from sprite data.
* **Superseded** (2026-12-21): the `sprite_def` / `sprite_def_builder` this targeted were deleted in RM2 step 6 (06ba246). An atlas entry carries pixels and the game's id only; hit boxes are the game's side tables keyed by id, and a game that wants pixel-perfect collision keeps its own masks (`images_atlases_sprites.md` §3.2, §3.3). The engine part, `make_bitmask(image, rect)` (P3.6b), is built (2026-12-21).

#### 3.4 First-Class Textures (`neutrino::texture`)
* **Problem**: neutrino has no first-class texture. Textures exist only as hidden sprite-atlas storage (`texture_registry`) or as `render_texture` (target-only, `compose()` + `blit()` only). Everything else falls to raw SDL and loses what `draw.hh` adds (`pixel_snap`, `DRAW_CHECK` / `draw_failure_count()`, render-space types). brix (planned port) uses five texture patterns, none expressible today: static image textures drawn by sub-rect with flip (backdrops, wallpapers, tileset and font atlases), a render target bound across begin/end and then used as a source, screen read-back into a texture, palette framebuffers streamed every frame, and textured quads (`SDL_RenderGeometry`) for rotation effects.
* **Decisions** (2026-10-26):
  * **One type with an access mode**, not three types:
    ```cpp
    enum class texture_access : std::uint8_t { fixed, streaming, target };

    class texture {   // move-only RAII; replaces the P1.7 alias of sdlpp::texture
      public:
        static std::optional<texture> from_image(const image& img);              // fixed
        static std::optional<texture> create(dim size, texture_access access,
                                             pixel_format fmt = pixel_format::RGBA8888);
        dim size() const noexcept;  texture_access access() const noexcept;
        void set_scale_mode(scale_mode m);    // nearest (pixel art) / linear
        void set_blend_mode(blend_mode m);

        // streaming only (ENFORCE otherwise)
        void update(std::span<const std::uint32_t> pixels);                     // whole texture
        [[nodiscard]] pixel_lock lock();                                       // RAII write view

        // target only (ENFORCE otherwise)
        template<class Fn> void compose(Fn&& draw, std::optional<color> clear = colors::transparent);
        [[nodiscard]] target_scope bind(std::optional<color> clear = {});      // begin/end flows
        [[nodiscard]] image to_image() const;                                   // read-back

        const sdlpp::texture& native() const noexcept;                           // escape hatch
    };
    ```
    `std::nullopt` as the clear colour composes onto the existing contents (a picture drawn over several frames).
  * **One way to draw any texture**, in `draw.hh`, with the same contract as the rest of it (float render space, `pixel_snap`, `DRAW_CHECK`):
    ```cpp
    struct texture_draw_params { std::optional<rect> src; flip_mode flip{}; float rotation_degrees{};
                                 std::optional<render_pos> pivot; color tint{colors::white}; };
    void draw_texture(const texture& t, const render_rect& dst, const texture_draw_params& p = {});
    void draw_texture(const texture& t);                                   // fill the current target
    void draw_texture_quad(const texture& t, const std::array<render_pos, 4>& corners,
                           std::optional<rect> src = {});                  // rotor-style mapping
    [[nodiscard]] image capture_frame();   // read the current target; valid before present only
    ```
  * `get_renderer()` / `get_window()` stay public as the escape hatch; with this in place a game should rarely need them. (Superseded: `get_window()` left the public API in painter milestone RM12 on 2026-12-20; `get_renderer()` stays.)
* **Migration -- every site found in the review** (2026-10-26):
  * Engine:
    * `render_texture` (`include/neutrino/video/render_texture.hh`, `src/.../render_texture.cc`) becomes `texture` with `texture_access::target`; `compose()` moves out of line (it calls `get_renderer()` in the header today). `render_texture` is removed.
    * `texture_registry` / `gpu_texture_atlas` (`src/neutrino/video/sprite/texture_registry.*`): sprite atlases are backed by `neutrino::texture` (fixed); the sprite draw paths in `draw.cc` (`copy_ex`, `render_geometry`) read it through `native()`. Its `create(format, access, w, h)` overload is the seed of `texture::create`.
    * simplex adapter (`src/neutrino/simplex/detail/application_adapter.cc`): its hand-made target canvas + `target_guard` scope + `copy` become a `texture` (target, nearest, no-clear) + `bind()` + `draw_texture`.
  * Clients:
    * KE `games/ke/assets/backdrop.cc` + `scenes/play_game_scene.cc:221` (`render_texture::create`, `blit`) -> `texture::create(..., target)`, `draw_texture`.
    * KE `games/ke/tests/enemies.cc:172` (`SDL_RenderReadPixels` screenshot) -> `capture_frame()` (+ `image` save).
    * demoscene `demos/demoscene/vga_canvas.cc` (streaming texture + raw `copy`) -> streaming `texture` + `lock()` + `draw_texture` now; replaced by `palette_canvas` in P3.5.
    * `tutorials/drawing/04_render_textures.cc` + `website/docs/tutorial/drawing/04-render-textures.md` + `concepts/drawing.md` §4 -> the texture API.
  * Tests (raw `SDL_CreateTexture` targets + `SDL_RenderReadPixels`): `test/video/test_draw.cc`, `test_window_presentation.cc`, `test/simplex/test_entry_point.cc` -> `texture` targets + `to_image()` / `capture_frame()`.
  * brix (future port), for the design check: `video/video_assets.cc` + `video/video_system.cc` (static textures, ~12 sub-rect draws, flip) -> `texture::from_image` + `draw_texture`; `game/view/game_board_painter.cc` (target begin/end, `get_texture()`) -> `bind()`; `game/view/view.cc:177` (read screen back to rotate it) -> rotate the board target directly with `draw_texture_quad`; `game/view/rotor.cc` (textured `SDL_RenderGeometry`) -> `draw_texture_quad`; `libs/gfx/*framebuffer*` -> `palette_canvas`.

* **As implemented** (2026-10-26):
  * `video/texture.hh` / `src/neutrino/video/texture.cc`: `texture` + `texture_access` + `texture_filter` (named so because `scale_mode` is already the presentation fit enum), `target_scope` (moveable; sdlpp's `target_guard` is not), `pixel_lock`, `capture_frame()`. `blend_mode` moved here from `draw.hh`. Defaults for created textures: alpha blend, nearest filter.
  * `texture::adopt(sdlpp::texture, access)` wraps an existing SDL texture without applying defaults -- interop, and how sprite atlases are now backed by `texture` while keeping SDL's default (linear) filtering. Whether sprites should switch to nearest is an open decision, deliberately not changed here.
  * `draw.hh`: `texture_draw_params` (`src`, `flip`, `rotation_degrees`, `pivot`, `tint`), `draw_texture(tex, render_rect | rect, params)`, `draw_texture(tex)`, `draw_texture_quad(tex, corners, src, tint)`. Tint is applied around one draw and the texture restored to white; a diagonal flip is rejected (use the quad).
  * `image_loader.hh`: `save_bmp(image, path)` (throws), the counterpart of `load_image`.
  * Migrated: `render_texture` (removed), sprite atlases, simplex canvas (keeps its float draw colour and still stops + throws if presenting the canvas fails), KE backdrop + screenshot, tutorial drawing/04, demoscene `vga_canvas` (streaming `texture`, palette lookup written straight into `lock()` rows -- its intermediate RGBA buffer is gone), docs (concepts/drawing.md section 4 rewritten for the three modes), tests (`test_draw`, `test_window_presentation`; new `test_texture`, 12 cases, mutation-checked). Not migrated: `test/simplex/test_entry_point.cc`'s capture helper -- it sits next to the two pre-existing simplex pixel failures and is left alone until those are diagnosed. `games/ke/tests/enemies.cc` has no build target; it was syntax-checked by hand.

#### 3.5 Palette Canvas (`neutrino::palette_canvas`)
* **Why in the engine**: brix's `libs/gfx` (static/dynamic framebuffers: 8-bit indexed buffer, 256-colour palette, fades, blur) and the demoscene `vga_canvas` (indexed buffer, 6-bit DAC palette, palette cycling) are two independent copies of the same machine.
* **Shape**: an indexed `std::vector<std::uint8_t>` buffer plus a 256-entry `color` palette, uploaded through a streaming `texture` once per frame (palette lookup on upload), drawn with `draw_texture`. Palette ops: `set_color`, 6-bit DAC helpers, `cycle(start, count, step)`, `fade_in/out(step, steps)`. Pixel ops: `put_pixel`, `get_pixel`, h/v lines, `clear`, `fill`, raw `pixels()` span; effect helpers (brix's blur) come over with the port.
* **Builds on** P3.4 (`texture_access::streaming`). Migrates `demos/demoscene/vga_canvas` first, then brix `libs/gfx`.
* **Merged with painter RM9** (palette animation, `render_model.md` §14) into one item by the user on 2026-12-21. *Settled 2026-12-26* by the user: INDEX8 textures with a live palette on the GPU, and no CPU lookup (`render_model.md` §6.2), so the lookup at upload in **Shape** above is gone. Texture palette support starts in lib_sdlpp: *done 2026-12-26* (lib_sdlpp `f70391e`, `20c4c3b`: `texture::create_indexed`, palette `create`, a sharing `set_palette`, palette `cycle` / `copy_from` / `mix`, `get_texture_formats`; `render_model.md` §6.2). Its first user is the simplex screen (P3.15, `NEUTRINO_SIMPLEX_DESIGN.md` §3.1, neutrino `aca0205`): CPU pixels on an INDEX8 streaming texture that shares the screen's palette, so `cycle_palette` and `fade_palette` recolour it without an upload. The engine CPU canvas type (`canvas<indexed>`) was dropped on 2026-12-26 and is postponed until a game needs one, so how such a canvas and `palette_canvas` relate waits for it. What remains here is neutrino's palette policy (the open questions of §6.2), then `vga_canvas` and brix. `vga_canvas` already draws through a streaming `texture` (P3.4) and spells no sdlpp.
* **Status** (2027-01-02): the palette canvas is built as `indexed_canvas`
  (`<neutrino/video/canvas/canvas.hh>`, 2026-12-26), and the demoscene's `vga_canvas` is gone.
  RM9's INDEX8 atlas pages are not started.

#### 3.6 Custom Image Formats and Atlases (decoders, image banks, palettes)
* **Why**: retro games ship their own image formats, and every port so far parses them ad hoc. KE's `.bob` decoder takes an onyx output surface and does its own shelf packing, so both call sites need `sdlpp::image::sdl_surface_adapter`; brix (`~/proj/ares/brix`, `resources/classic_loader.cc`) hand-rolls its formats on raw `SDL_Surface`s; Crystal Caves / Secret Agent (`~/games/cc/cc1/native/modern`, `formats/prographx.*`) decode EGA planes with a mask plane by hand. The recurring needs:

  | Game | Asset | Needs |
  |---|---|---|
  | brix | backdrop | embedded 6-bit palette (768 bytes) + `u16` width/height + 8-bit indexed pixels |
  | brix | `.pal` | standalone 6-bit palette, consumed by other assets |
  | brix | blocks | headerless 16x16 indexed tiles, external palette, index 0 transparent |
  | brix | font | 64 1-bit 8x8 glyphs, coloured per row by a ramp of palette indices, in 6 colour variants |
  | KE | `.bob` | multi-frame sprites: 4 colour planes + an RLE opacity mask, hotspot per frame, palette from a sibling `.pal` / `.gif` / default |
  | KE | `.pal`, `.gif` | standalone palette; standard GIF |
  | CC1 / SA | ProGraphx `.GFX` | EGA tiles: per 8-pixel group `[mask, B, G, R, I]` -- 16 colours plus a 1-bit mask plane used for drawing and collision |

  That is: sniffable and headerless formats, palettes from another file, transparency as an index *or* as a separate mask plane, multi-frame files with per-frame pivots, and the same pixels drawn with different palettes.
* **What already exists**:
  * `onyx_image`: the single-image plugin system (`decoder`, `codec_registry`, the `surface` sink). Its multi-image support (`set_subrect`, `decode_options` packing fields) is weak: each multi-image codec (ICO, DCX) packs on its own and the packing options are read by nobody.
  * Neutrino's atlas machinery, now in `video/atlas/` (moved from `video/sprite/`, done): `pack_atlas` (stb_rect_pack skyline into the full renderer cap, then trimmed; multiple pages; gutter margin), `pack_regions` / `pack_surfaces` / `pack_atlases` (allocate pages, blit, extrude gutters, convert format, generate masks), `packed_atlas` (pages + placements), the one-page `image_atlas` (image + frames `{atlas_rect, optional bitmask}`), `atlas_mask_options`, and `atlas_texture_format::indexed8` in the texture registry. Users: `tileset_bundle` (through `pack_regions`), `sprite_set`; `pack_atlas` is only called by the `pack_*` functions, and `pack_surfaces` / `pack_atlases` have no users outside their tests.
* **Vocabulary**: `docs/images_atlases_sprites.md` is the reference for every name below (one meaning per word: *image* = pixels, *region* = a rect on a page, *atlas* = pages + regions, *frame* = an animation step only) and holds the full current -> target rename table.
* **Design**: three layers, dependencies pointing one way: `image/{image, image_builder, image_bank}.hh` <- `video/atlas/` <- `image/image_loader.hh` <- `sprite/`, `world/`.
  * **Pixels: one type, `image`.** A parser builds its pictures with a builder instead of a second pixel type:
    ```cpp
    // video/image/image_builder.hh
    class image_builder {
        static image_builder indexed(dim, const palette&, std::optional <std::uint8_t> transparent_index = {});
        static image_builder rgba(dim);
        void set(int x, int y, std::uint8_t index);   // indexed
        void set(int x, int y, color c);              // rgba
        std::span <std::uint8_t> row(int y);          // fast path for planar / RLE decoders
        image build() &&;                             // hides lock, pitch and format
    };
    ```
    An indexed builder produces an INDEX8 `image` that references the palette (SDL palettes are refcounted, so every image of a bank shares one) and carries `transparent_index` as the surface's colour key; an RGBA builder produces RGBA32.
    ```cpp
    // video/image/image_bank.hh -- many pictures; plain data, no loading or atlas dependency
    struct image_bank {
        struct entry { image pixels; std::uint32_t id = 0; };    // id = the game's opaque key
        std::vector <entry> entries;
    };
    // video/image/image_bank_builder.hh -- one format/palette/key for the whole bank (done)
    indexed_image_bank_builder bank(pal, transparent_index);  // or rgba_image_bank_builder bank;
    auto img  = bank.next(dim);                    // an image_builder set up for the bank
    bank.add(std::move(img), id);                  // id required; throws on a mismatched picture
    image_bank b = std::move(bank).build();
    ```
    The bank sits with `image` and `image_builder`, below `video/atlas/` (whose `build_atlas` takes it) and below `image_loader.hh` (whose `load_atlas` = decode + `build_atlas`). Putting it in `image_loader.hh` would make the atlas depend on the loader while the loader depends on the atlas; `tileset_bundle` and procedural generators fill banks without loading anything.
  * **`video/atlas/`: atlas building and management** (no decoders, no files):
    ```cpp
    // image_atlas.hh -- pages + a flat list of regions
    // (superseded: the address is atlas_address {atlas, picture_idx}, images_atlases_sprites.md §3.4;
    //  atlas_region dropped 2026-12-04)
    class atlas_id;                          // detail::id_strong_type, minted by build_atlas (no GPU)
    struct atlas_region {                    // a picture's complete address, valid from load time
        atlas_id                  atlas;     // which atlas
        unsigned                  page = 0;  // which page of it
        rect                      dest;      // where on that page
        std::uint32_t             id = 0;    // carried from image_bank::entry::id
    };
    class image_atlas {
        atlas_id id() const;                 // kept on move
        std::vector <image>        pages;
        std::vector <atlas_region> regions;  // regions[i] = bank entry i
        const atlas_region& region(std::size_t i) const;
        std::optional <atlas_region> find_by_id(std::uint32_t id) const;   // first match
    };

    // atlas_builder.hh -- max_page defaults to the renderer's max texture size; shelf placement is private
    image_atlas build_atlas(const image_bank&, atlas_texture_format = atlas_texture_format::automatic,
                            std::optional <dim> max_page = {});
    image_atlas with_palette(const image_atlas&, const palette&);   // recolour every indexed page

    // bitmask.hh -- collision masks on demand, not stored in the atlas
    bitmask make_bitmask(const image&, rect);   // alpha 0 or the colour key = transparent
    ```
  * **`image/image_loader.hh`: loading**:
    ```cpp
    // one picture (onyx_image plugins; a game parser just returns an image)
    image load_image(path | bytes);
    void  register_image_decoder(std::unique_ptr <image_decoder>);
    image decode_image(bytes, const image_decoder&, opts = {});
    // many pictures
    using image_bank_decoder = std::function <image_bank(std::span <const std::uint8_t>, const image_decode_options&)>;
    image_atlas load_atlas(bytes, const image_bank_decoder&, opts = {});   // decode + build_atlas
    ```
    A decoder returns a value and throws on corrupt input, like the rest of the loading API.
    *Note, 2026-12-04:*
    - Since the video layer order, `load_atlas` cannot live in this header: it returns an
      `image_atlas`, which is in `atlas/`, above `image/`.
    - `load_picture(path | bytes)` takes one image to a drawable `atlas_address` (decode,
      `build_atlas`, `register_atlas`). It is done, in `atlas/picture_loader.hh`.
  * **GPU**: `register_atlas(image_atlas&&)` uploads every page and stores the textures in the registry **under the atlas's existing `atlas_id`** (registry: hash map `atlas_id` -> page textures); one handle per atlas, pages internal. `draw_sprite(pos, region)` = `registry[region.atlas].pages[region.page]` + `region.dest`; a region of an unregistered atlas fails through `DRAW_CHECK`. This replaces the earlier per-page `atlas_texture_id` (and `gpu_texture_atlas_id`): regions carry their page, so nobody outside the registry needs a per-page handle. `atlas_id` reuses `detail::id_strong_type` / `id_access`, whose header moves from `video/sprite/detail/` to `neutrino/detail/` (atlas sits below sprite).
  * **`palette.hh`**: `palette` (= `sdlpp::palette`), `palette_encoding { vga6, rgb8 }`, `load_palette(bytes, enc)`. Shared with P3.5. Done. Added 2026-12-26 (the user chose the shape): the ready palettes `ega_palette()` (16 colours) and `vga_palette()` (the VGA BIOS's mode 13h 256), and `palette_builder.hh` — `palette_builder(count)` shaped like `image_builder` (move-only, 1 to 256 entries starting opaque black, `std::move(b).build()`), with `set(index, colour)`, `set(first, colours)`, `ramp(first, last, from, to)` (each channel rounded to nearest), `place(first, palette)` for banks and `load(first, bytes, encoding)`; `load_palette` is built on it. Also `cga_palette(cga_set, bright = false, background = 0)`: CGA's 4-colour graphics mode, `cga_set { green_red_brown, cyan_magenta_white, cyan_red_white }`, the background an EGA colour index (the user chose it the same day).
  * **sdlpp**: add `surface::set_color_key` / `color_key` (no wrapper for `SDL_SetSurfaceColorKey` today).
* **Rules**:
  * **One pixel type.** An image from onyx codecs and an image from a game parser are the same thing; only the way they are loaded differs. The earlier plain buffers (`indexed_image` / `rgba_image`, later `pixmap<T>`) existed only to make setting pixels convenient, which is a builder's job, not a type's. With one type, the decoder output is just images, compositing is a surface blit (what `pack_regions` already does), masks come from the existing `evaluate_bitmask`, and `tileset_bundle` passes crops of its source images. The cost, one SDL surface per picture, is paid once at load time.
  * **The only split is one picture vs. many.** One picture: `image` (onyx registry for sniffable formats; a game parser simply returns an `image`). Many pictures with the file's numbering: `image_bank`. There is no indexed/RGBA variant: the format is the image's own pixel format.
  * **Decoders return values; there is no sink protocol and no streaming.** The `atlas_sink` design (`set_frames` + `write_pixels`, `frame_info`, `frame_format`, stateful sinks with `take()`) existed to write pixels straight into place; at retro sizes holding the pictures twice until the build is irrelevant. Streaming (one picture per call) was rejected: shelf placement needs every size before placing any, so a stream either buffers everything or declares sizes first, and it turns each decoder into a resumable state machine (C++20 has no `std::generator`). Selecting pictures ("10..20") is a decoder option.
  * **Decoders emit their native format; the caller picks the output.** `build_atlas(bank, indexed8)` keeps indices (palette effects, recolouring) and requires every entry to be INDEX8 with the same palette (the same refcounted SDL palette, or equal colours), else throws. `rgba` expands. `automatic` gives indexed pages when the bank qualifies and RGBA otherwise. `load_atlas` uses `automatic`.
  * **Transparency has two sources**: alpha in the pixels, or the colour key of an INDEX8 image (`transparent_index`; exact, survives palette swaps). Both give an exact collision `bitmask` through `make_bitmask`. There is no mask channel: a format with a separate mask plane (ProGraphx, BOB) folds it in during decode, because the decoder owns the palette and so owns the choice of which index means invisible. It writes masked pixels as a reserved index and declares it transparent -- for EGA, a 17th palette entry (index 16). With a full 256-entry palette and no free index, the decoder builds RGBA images with alpha 0 (losing palette swaps). Compositing fills each page with the key (indexed) or alpha 0 (RGBA) first, so keyed pixels stay transparent. A helper such as `palette with_transparent_entry(const palette&)` waits for the first decoder that needs it.
  * **Recolouring is a palette operation.** brix's 6 font variants are one INDEX8 sheet (`index = 1 + row` for set bits, 0 transparent) plus 6 small palettes taken from the game palette; KE's per-level palettes work the same way. The font is an ordinary `image_bank_decoder`.
  * **One compositing path.** `build_atlas` is the only place that places pictures, writes page pixels and extrudes gutters. `tileset_bundle` crops its tiles into an `image_bank` and builds; its tests must pass unchanged. Care point carried over from `pack_regions`: the colour-key / INDEX8 semantics.
  * **No collision masks in the atlas.** Today `pack_regions` evaluates a `bitmask` for every region (every tile of every tileset), and nothing reads it: `texture_registry` uploads only the pixels, `sprite_sheet` copies only the rect, and the CPU atlas -- masks included -- is dropped after upload; nothing calls `bitmask::overlaps`, and only the atlas's own tests check masks (the `tileset_bundle` tests do not). A mask is gameplay data, like a pivot or a hit box, so it follows the side-table rule: a game that wants pixel-perfect collision calls `make_bitmask(image, rect)` on its bank images and keeps the masks in its own tables (by id or region). This drops the per-picture cost from every load, `atlas_mask_options`, `atlas_frame::evaluate_bitmask`, and the "masks from source pixels before conversion" ordering in the builder. `bitmask` itself (with `overlaps`) stays in `video/atlas/`.
  * **A region is the address; the id is the game's.** Region `i` is bank entry `i`, whichever page it landed on, and it names its atlas, so a game keeps regions from load time on and draws them after upload without resolving anything later. `id` is the game's opaque key (block number, character code, cell index): `image_bank_builder::add(img, id)` requires it, ids may be sparse and may repeat (the engine never enforces uniqueness), and `find_by_id(id)` returns the first region carrying it. There are no placeholder entries (`add_empty` was removed): a file with blocks 1, 2, 5 gives three entries. No region kind: the caller knows what it loaded.
  * **Per-picture data only the game reads stays with the game.** A bank entry is pixels + `id`, and `id` stays only because the atlas acts on it (`find_by_id`). A decoder is a game-owned callable, so it returns its own typed side table next to the bank (keyed by id or position), e.g. BOB's hotspot and second offset pair, CC tile flags. The pivot is the exception since RM2 (`sprite_layer_plan.md` S3): it is given to `image_bank_builder::add` with the image and kept in the atlas's placement, where `draw_picture` reads it. Durations of animated formats (GIF, ANI) follow the same path into sprite clips. A typed `load_atlas<Extra>` waits for a second game using the pattern.
  * **Placement is shelf, private to `build_atlas`.** What an atlas must deliver is few textures, pages under the max texture size, and gutters; tight packing only saves memory, and only for mixed sizes. Real content is mostly uniform (glyphs, tiles, animation frames), where shelf is optimal, and the mixed cases (KE BOBs, Tiled image-collection tilesets) are small and packed once at load, so shelf's loss there (~10-20% area) never costs a page. Today's skyline also gives uniform pictures the wrong shape: it fills the full renderer cap and trims, so 300 16x16 tiles become a ~5400x18 strip. So:
    * **Order**: stable sort by height, descending, then rows left to right (next-fit decreasing height). Uniform pictures keep input order.
    * **Width**: about sqrt(total area including gutters), clamped to [widest picture, max texture size].
    * **Pages**: when a page reaches the height cap, start a new one; each page is trimmed to its used extent.
    * A picture larger than a page (with its gutter) throws.
    * `stb_rect_pack` is dropped.
  * **No public packer.** `atlas_packer.hh` (`pack_atlas`, `pack_result`, `placement`, `pack_region`, `pack_regions` / `pack_surfaces` / `pack_atlases`) duplicated the builder's job in public. Placement becomes ~40 lines inside the builder's `.cc`; `test_atlas_packer.cc` is rewritten as builder tests keeping the useful assertions (no overlap, gutters extruded, page split at the cap, collision masks, position round-trip) and dropping skyline geometry.
  * **No layout parameter**, only `max_page`. A grid is shelf for uniform sizes; nothing computes UVs from a tile id.
  * **Single image + external layout is slicing, not decoding** (`slice_grid`, or `slice_image` with explicit rects, in `image/image_slicer.hh`; TMX has its own loader).
* **Order**: (1) move `atlas_packer`, `image_atlas`, `bitmask` to `video/atlas/` (done); (2) sdlpp `set_color_key` / `color_key`; (3) `image_builder`; `image_bank`; `image_atlas` reshaped to pages + regions (`atlas_frame` -> `atlas_region` without a mask, `packed_atlas` and `frame_ref` merged in; `atlas_mask_options` / `evaluate_bitmask` replaced by `make_bitmask`, their test cases moving to `test_bitmask.cc`); `build_atlas` with private shelf placement and `with_palette`; `image_bank_decoder` and `load_atlas` in `image_loader.hh`; `atlas_id` on the atlas and its regions, `find_by_id` -> `optional<atlas_region>`; `register_atlas(image_atlas&&)` attaching the page textures to the atlas's id; builder tests replacing `test_atlas_packer.cc`; (4) `tileset_bundle` on `build_atlas`, its tests unchanged; (5) delete `atlas_packer.hh` / `.cc` and `stb_rect_pack`; (6) port KE `.bob` to a `bob_decoder`: its RLE mask folded into a reserved transparent index if KE's palettes leave one free, else RGBA images; hotspots in its side table (removes its packer, `sdl_surface_adapter`, the palette helpers); (7) brix decoders (backdrop, blocks, `.pal`, font) arrive with the port. Later: a generic 1-bit glyph decoder (brix font, onyx BIOS font).
* **Sprite layer**: redesigned with the user on 2026-12-17 as painter milestone RM2 (`docs/archive/sprite_layer_plan.md`, `docs/painter.md` §2.20, `render_model.md` R62): atlases as owners with pivots on images, sprite objects and instances, the camera as painter state; the old sprite layer is deleted step by step.
* **Builds on** P1.7 (`image`, `pixel_format`), P1.1 (`color`); shares `palette` with P3.5.
* **Status** (2027-01-02): built, except `with_palette`, `image_bank_decoder` and `load_atlas`,
  which are not in the code.

---

#### 3.7 Sprite Layer Redesign (`atlas`, `sprite`, `sprite_instance`)
* Replace the sheet / visual / appearance / animation / state stack with atlases as owners,
  `sprite` objects (pictures of atlases and their timing, owned as a font is) and
  `sprite_instance` values (a sprite playing, advanced by the game in its scene's
  `fixed_update`).
* Scene groundwork: `scene_flags { hides_below, pauses_below }` replaces `is_opaque()`;
  every application has at least one scene (simplex gets a built-in one).
* Builds on 3.6 (`atlas_address`, texture registry). Plan, in the seven steps of painter
  milestone RM2: [`sprite_layer_plan.md`](archive/sprite_layer_plan.md).

### Phase 4: Scene Ergonomics & Migration

**Goal**: Remove unnecessary ceremony and migrate all tutorials, games, and tests.

#### 4.1 Streamlining `base_scene`
* **Done** (2026-12-21 review), by other means than sketched below:
  * The scene calls are free functions, as the application is one per program: `push_scene`, `pop_scene`, `replace_scene` (each also with a `transition`), `pin_scene` and `unpin_scene` in `<neutrino/scene/scene_stack.hh>`; `render_size()` in `<neutrino/video/device.hh>`; a scene also gets `on_resize(dim)`.
  * The stubs are P1.4: `handle_event(const event&)` and `on_enter` / `on_exit` / `on_pause` / `on_resume` have defaults; `is_opaque()` became `flags()`, returning `scene_flags` (`hides_below`, `pauses_below`, `passes_input`; `base_scene.hh`). Only `fixed_update` and `render` stay pure.
* Proposed: default implementations for pure virtual stubs:
  ```cpp
  class base_scene {
  public:
      virtual ~base_scene() = default;

      // Pure virtual hooks that scenes MUST implement:
      virtual void fixed_update(sim_duration dt, const input_snapshot& in) = 0;
      virtual void render() = 0;

      // Sensible defaults (no longer pure virtual):
      virtual void handle_action(const sdlpp::event&) {} // Default: ignore raw SDL events
      [[nodiscard]] virtual bool is_opaque() const { return true; } // Default: opaque
  };
  ```
* Proposed: scene-level convenience methods:
  ```cpp
  void pop_this_scene();
  void push_next_scene(std::unique_ptr<base_scene> scene);
  dim scene_render_size() const;
  ```

#### 4.2 Migration of Tutorials and Games
Trello splits this into P4.2 (tutorials) and P4.3 (games and demos). *Status 2026-12-21:* every tutorial is on the current API; what is left is tutorial 01's headers (precise or the umbrella, undecided) and the starfield's fixes (P4.2), and in the games KE's palette and `ke_collage` SDL spellings, Luxor's `pixel_format` masks and the demoscene's `vga_canvas` (P4.3).
1. Update `tutorials/01_window_and_scene`:
   * Replace 7 `#include`s with `#include <neutrino/neutrino.hh>`.
   * Replace `SDLPP_MAIN` with `NEUTRINO_MAIN`.
   * Delete empty `handle_action` stub.
   * Use `neutrino::colors::*` and `in.pressed(key::escape)`.
2. Update `tutorials/02_one_sprite`:
   * Remove `static_cast<int>(m_player_x)` from `draw_sprite`.
   * Pass float coordinates directly.
3. Update `games/ke` (`krypton_egg`):
   * Adopt `neutrino::clear(...)` and direct physics debug drawing.

---

## 4. Work Breakdown & Effort Matrix

| Phase | Task | Effort | Files Affected | Breaking Change? |
| :--- | :--- | :---: | :--- | :---: |
| **P1.1** | `neutrino::color` & `colors::*` | **S** (½ day) | `include/neutrino/video/color.hh`, `draw.hh` | No (type alias) |
| **P1.2** | `key::*` enum & fluent `input_snapshot` queries | **S** (½ day) | `include/neutrino/input/keys.hh`, `input_snapshot.hh` | No (additive) |
| **P1.3** | `NEUTRINO_MAIN` macro | **S** (1 hr) | `include/neutrino/entry_point.hh` | No (additive) |
| **P1.4** | Default stubs in `base_scene` | **S** (1 hr) | `include/neutrino/scene/base_scene.hh` | No (additive) |
| **P1.5** | Umbrella header `<neutrino/neutrino.hh>` | **S** (2 hrs) | `include/neutrino/neutrino.hh` | No (additive) |
| **P1.6** | Draw calls return `void`; getters return values; failures logged + counted | **S** (½ day) | `include/neutrino/video/draw.hh`, `src/neutrino/video/draw.cc`, `video/world/world_renderer.*` | No for callers that ignore results (all client code) |
| **P1.7** | Seal sdlpp out of the client-facing API: vocabulary aliases, private `application` inheritance + own `NEUTRINO_MAIN`, guard (warn → fail), migration | **M+** (1-2 days) | `include/neutrino/**`, `src/neutrino/application.cc`, `entry_point.hh`, `test/`, clients, docs | No for clients (aliases name the same types); yes for code calling the dropped `application` re-exports / `render_scene(renderer&)` |
| **P2.1** | Float render-space drawing: float `render_pos` overloads, int overloads forward to float, optional `pixel_snap` policy | **M+** (1-2 days) | `include/neutrino/video/draw.hh`, `src/neutrino/video/draw.cc`, presentation config | No for source (overloads); output changes for sprites with a fractional `scale` (size/origin no longer rounded) |
| **P2.2** | Camera-aware world drawing (`set_camera`; `draw_sprite` / `draw_picture` at a `world_pos`) | **S** (½ day) | `video/painter/camera.hh`, `painter_state.hh`, `draw_sprite.hh`, `draw_picture.hh` | Yes: `camera` is in `video/painter/camera.hh`, its `target` a `world_pos` |
| **P2.3** | Physics boundary helpers (`to_vec`, `to_aabb`) | **S** (2 hrs) | `include/neutrino/physics/geometry/types.hh` | No (additive) |
| **P3.1** | `clear()` and `clear(const color&)` (done 2026-12-21); `clear_screen` dropped (§3.1) | **S** (2 hrs) | `include/neutrino/video/painter/layer_ops.hh` | No (additive) |
| **P3.2** | Physics debug renderer | **M** (2 days) | `include/neutrino/physics/debug_draw.hh`, `src/...` | No (additive) |
| **P3.3** | Sprite hitbox integration (superseded, §3.3; `make_bitmask` is P3.6b) | — | — | — |
| **P3.4** | First-class `texture` (one type, `fixed`/`streaming`/`target` access) + `draw_texture` / `draw_texture_quad` / `capture_frame`; migrate `render_texture`, sprite atlases, simplex canvas, KE, tests | **L** (3-4 days) | `video/texture.hh` (new), `draw.hh`, `render_texture.*` (removed), `sprite/texture_registry.*`, simplex adapter, KE, tests, docs | Yes: `render_texture` is replaced by `texture`; the P1.7 `texture` alias becomes the engine class |
| **P3.5** | `palette_canvas` (8-bit indexed + palette, fades/cycling) on a streaming `texture`; migrate demoscene `vga_canvas`; one item with painter RM9 (§3.5) | **M** (1-2 days) | `video/palette_canvas.hh` (new), `demos/demoscene` | No (additive) |
| **P3.6** | Custom image formats and atlases: `video/atlas/` (`bitmask` moved; `image_bank`; `image_bank_builder`; `image_atlas` = `atlas_id` + pages + `atlas_region {atlas, page, dest, id}`, `find_by_id` -> region; masks on demand via `make_bitmask`; `build_atlas` with private shelf placement, `with_palette`; `atlas_packer` removed), `image_builder`, loading (`image_bank_decoder`, `load_atlas`, `register_image_decoder`, `decode_image`), `register_atlas(image_atlas&&)` attaching textures to the atlas's id, sprite layer redesign (now `sprite_layer_plan.md`, RM2), `palette` + `load_palette`, sdlpp colour key; `tileset_bundle` on `build_atlas`; port KE `.bob` | **L** (3-5 days) | `video/atlas/*` (new), `image_builder.hh`, `image_loader.hh`, `palette.hh`, `texture_atlas.hh`, `video/sprite/*`, `tileset_bundle.cc`, sdlpp `surface.hh`, KE `format/bob.*`, `resources.cc`, `ke_collage.cc` | Include paths of the moved headers; KE's `bob_image` API |
| **P4.1** | Scene utilities (done as free functions, §4.1) | **S** | `include/neutrino/scene/scene_stack.hh`, `video/device.hh` | No |
| **P4.2** | Migrate tutorials 01–03 & simplex | **S** (½ day) | `tutorials/*` | No |
| **P4.3** | Migrate `games/ke` and demos | **M** (1 day) | `games/ke/*`, `demos/*` | No |

*Total Estimated Effort*: ~1.5 to 2 weeks of focused implementation.

---

## 5. Verification & Testing Strategy

1. **Unit Testing**:
   * Test float draw overloads round once at submission, and that `draw_sprite({x, y}, ...)` brace-init resolves unambiguously.
   * Static-assert that `world_pos` does **not** implicitly convert to `world_point`, `render_pos` or `physics::vec`.
   * Test `input_snapshot` fluent methods against synthetic input events.
   * Test `neutrino::clear(color)` on a layer, a scene without layers and a `texture_access::target` texture (`render_texture` is gone, P3.4). Done 2026-12-21 (`test/scene/test_compositor.cc`).
2. **Headless & Display Regression Testing**:
   * Ensure `cmake-build-release/bin/neutrino_tests` (623 cases / 293,523 assertions) remains 100% green at every step.
   * Verify all existing games (`games/ke`, `games/luxor`) compile and run without regression.
3. **Ergonomic Audit ("The Blank File Test")**:
   * Create a new test tutorial file from scratch using only `#include <neutrino/neutrino.hh>` and `NEUTRINO_MAIN`.
   * Verify that not a single `sdlpp` or `euler` identifier is required to open a window, update game state, play sound, and render sprites.
