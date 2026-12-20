---
sidebar_position: 2
title: "Part 2: Drawing Order"
description: Order a top-down scene with declared layers, call order and your own depth sort, and see what plain call order gets wrong.
---

# Part 2: Drawing Order

In [Part 1: Primitives & UI](./01-primitives-and-ui.md) everything was drawn in call order, and that was enough: the HUD was drawn last, so it lay on top.

A top-down scene needs more. A walker north of a tree must go behind it, and the same walker south of it in front. Shadows must stay under everyone, a spark must fly over everyone, and the HUD must cover the world whichever order the code draws them in.

Neutrino does not sort draws for you: drawing is immediate, and nothing is recorded or reordered. It gives you three tools instead, and this part uses each for what it is good at:

| What is ordered | Tool | Engine API |
|---|---|---|
| The world and the HUD over it | Declared layers: they stack in declaration order, whatever order the code draws them in | `declare_layer`, `WITH_LAYER` |
| Floor, shadows, what stands, the spark | Call order within a layer: each category is drawn over the ones before it | the draw calls themselves |
| Trees and walkers among each other | The game's own sort, by where their feet are | `std::stable_sort`, `draw_picture` |

Tab or Space switches the walkers and trees to plain call order, so you can see what goes wrong without the sort.

The full source is `tutorials/drawing/02_drawing_order.cc`. The reference is [Drawing order](../../concepts/drawing/painter.md#drawing-order) on the Painter concept page, and the [Layers](../../concepts/drawing/layers.md) and [Compositor](../../concepts/drawing/compositor.md) concept pages.

---

## The theory

### Why call order is not depth

If you draw everything that stands in a loop over your arrays, the order on screen is the order of the arrays: when something spawned, or which list it lives in. A walker drawn after the trees covers them even when it stands behind them.

What decides "in front" in a top-down view is where something touches the floor. Its feet: the further down the screen (the larger the y), the nearer the viewer, so the later it must be drawn.

### Categories are not depths

A common shortcut is to give each category a depth offset, `y + 1000` for actors and `y + 2000` for effects, and sort everything together. It breaks as soon as the map is taller than the offset: a shadow at the bottom of a tall map sorts above an actor at the top.

Categories that always lie under or over each other need no depths at all. Draw them in that order: the floor, then every shadow, then everything that stands, then the effects. Only things in the same category that pass each other need a sort.

### Layers for planes

The HUD is not a category of the world; it is a plane over it. A declared layer is a texture the scene draws into, and the scene's layers are combined in the order they were declared. So a scene that declares the world first and the HUD second has the HUD on top even if `render()` draws the HUD first: a helper can draw into the HUD whenever it likes.

---

## The mechanics

### Step 1: The pictures

Three cells of the tutorials' sheet become an atlas. Each picture is held by its bottom centre, so a picture drawn at a point stands on it: the point is where its feet are.

```cpp
constexpr std::size_t walker_picture = 0;
constexpr std::size_t tree_picture = 1;
constexpr std::size_t spark_picture = 2;

[[nodiscard]] neutrino::atlas load_pictures() {
    const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
    const neutrino::rect cells[] = {
        {0, 0, 32, 32},     // walker_picture
        {208, 0, 48, 48},   // tree_picture
        {128, 112, 16, 16}, // spark_picture
    };
    return neutrino::atlas::create(
        neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre)),
        neutrino::atlas_texture_format::rgba);
}
```

`slice_image` cuts the cells into an `image_bank`, `build_atlas` packs it onto a page, and `atlas::create` uploads it. The scene keeps the atlas as a member, `neutrino::atlas m_sheet = load_pictures();`, and names a picture by its address, `m_sheet.address(tree_picture)`. Pictures and atlases are described under [Pictures and atlases](../../concepts/sprites.md#1-pictures-and-atlases).

### Step 2: Declare the layers

The layers are declared in the scene's constructor, bottom to top:

```cpp
// The layers are declared bottom to top: the world, then the HUD over it.
drawing_order_scene()
    : m_world(declare_layer()),
      m_hud(declare_layer()) {
}
```

Both use the default `layer_settings`: the size of the scene's picture, and redrawn every frame, so each is cleared at its first push in a frame.

### Step 3: Render, HUD first

`render()` draws the HUD before the world, on purpose:

```cpp
void render() override {
    // 1. The HUD first, in code: its layer is declared after the world's, so it is
    //    still drawn over the world when the layers are combined.
    WITH_LAYER(m_hud) {
        render_hud();
    }

    WITH_LAYER(m_world) {
        // 2. Call order: each category is drawn over the ones before it.
        render_floor();
        render_shadows();
        if (m_sorted) {
            render_sorted();
        } else {
            render_unsorted();
        }
        // The spark flies over everything, so it is drawn last.
        neutrino::draw_picture(m_spark, m_sheet.address(spark_picture),
                               {.pivot = neutrino::anchor::centre, .scale = 2.5f});
    }
}
```

`WITH_LAYER(id) { ... }` pushes the layer for the block and pops it when the block ends, also on `return` or an exception. What is drawn inside goes onto that layer. After `render()` returns, the scene's compositor combines the layers in declaration order: the world, then the HUD.

The spark overrides the picture's pivot with `anchor::centre`, so it is centred on its position rather than standing on it.

### Step 4: Categories by call order

Inside the world layer each category is a function, called in order. The floor is a fill and a grid of lines:

```cpp
void render_floor() {
    neutrino::draw_rect_fill(neutrino::rect{0, 0, logical_width, logical_height}, neutrino::color{40, 50, 60, 255});
    // Grid lines to show the floor's depth.
    for (int y = 80; y <= 300; y += 40) {
        neutrino::draw_line(neutrino::point{40, y}, neutrino::point{600, y}, neutrino::color{55, 68, 82, 255});
    }
    for (int x = 80; x <= 560; x += 60) {
        neutrino::draw_line(neutrino::point{x, 80}, neutrino::point{x, 300}, neutrino::color{50, 62, 75, 255});
    }
}
```

The shadows come next. Each is the spark picture under a walker's feet, and because every shadow is drawn before anything that stands, no shadow ever covers a walker or a tree:

```cpp
// A spark under each walker's feet stands for its shadow: drawn before anything that
// stands, so always under it.
void render_shadows() {
    for (const walker& w : m_walkers) {
        neutrino::draw_picture(w.feet, m_sheet.address(spark_picture),
                               {.pivot = neutrino::anchor::centre, .scale = 1.8f});
    }
}
```

### Step 5: The game's own sort

Trees and walkers do pass each other, so they go into one list and are sorted by the y of their feet, back (smaller y) to front:

```cpp
// One thing that stands on the floor: where its feet are, and how it is drawn.
struct standing {
    neutrino::render_pos feet;
    std::size_t picture;
    float scale;
};
```

```cpp
// 3. The game's own sort: everything that stands, in one list, drawn from the back (the
//    smallest y) to the front.
void render_sorted() {
    std::vector <standing> list;
    for (const neutrino::render_pos& t : m_trees) {
        list.push_back({t, tree_picture, 1.5f});
    }
    for (const walker& w : m_walkers) {
        list.push_back({w.feet, walker_picture, 2.0f});
    }
    std::stable_sort(list.begin(), list.end(),
                     [](const standing& a, const standing& b) { return a.feet.y < b.feet.y; });
    for (const standing& s : list) {
        neutrino::draw_picture(s.feet, m_sheet.address(s.picture), {.scale = s.scale});
    }
}
```

The sort is `std::stable_sort`: things with the same y keep the order they were listed in, so two things at one depth never swap from frame to frame. Here the trees are listed first, so a walker exactly level with a tree is drawn after it, in front.

The pictures are drawn with no pivot in `quad_params`, so each is held by its own pivot, the bottom centre given to `slice_image`. The scale grows the picture about that point, so a scaled tree still stands on its feet.

The sort is the game's because only the game knows what "in front" means: feet in a top-down view, a column in an isometric one, a z in a game with height. Any sort works, and any key.

### Step 6: Plain call order

With the sort switched off, the walkers are drawn first and the trees after them, whatever their y:

```cpp
// 4. Plain call order: the walkers, then the trees, whatever their y.
void render_unsorted() {
    for (const walker& w : m_walkers) {
        neutrino::draw_picture(w.feet, m_sheet.address(walker_picture), {.scale = 2.0f});
    }
    for (const neutrino::render_pos& t : m_trees) {
        neutrino::draw_picture(t, m_sheet.address(tree_picture), {.scale = 1.5f});
    }
}
```

A walker that steps south of a tree is still covered by it. The HUD's banner turns red in this mode:

```cpp
void render_hud() {
    // The banner says which order is shown: green sorted, red plain call order.
    const neutrino::color banner = m_sorted ? neutrino::color{39, 174, 96, 220}
                                            : neutrino::color{192, 57, 43, 220};
    neutrino::draw_rect_fill(neutrino::rect{16, 16, 360, 28}, banner);
    neutrino::draw_rect(neutrino::rect{16, 16, 360, 28}, neutrino::colors::white);

    neutrino::draw_rect_fill(neutrino::rect{16, 320, 420, 24}, neutrino::color{0, 0, 0, 180});
    neutrino::draw_rect(neutrino::rect{16, 320, 420, 24}, neutrino::colors::light_gray);
}
```

### Step 7: The walkers move

Three trees stand on one line, y = 180, and three walkers pace up and down across it, swaying a little. `fixed_update()` moves them and the spark, and toggles the mode:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    if (in.pressed(neutrino::key::escape)) {
        neutrino::pop_scene();
        return;
    }
    if (in.pressed(neutrino::key::tab) || in.pressed(neutrino::key::space)) {
        m_sorted = !m_sorted;
    }

    m_elapsed += dt.count();
    for (walker& w : m_walkers) {
        w.feet.y = w.base_y + 45.0f * std::sin(m_elapsed * w.speed + w.phase);
        w.feet.x = w.base_x + 15.0f * std::cos(m_elapsed * 0.5f + w.phase);
    }
    m_spark = {340.0f + 160.0f * std::cos(m_elapsed * 2.0f), 180.0f + 70.0f * std::sin(m_elapsed * 2.0f)};
}
```

```cpp
// Three trees on one line, and three walkers crossing it.
std::array <neutrino::render_pos, 3> m_trees{{{200.0f, 180.0f}, {340.0f, 180.0f}, {480.0f, 180.0f}}};
std::array <walker, 3> m_walkers{{
    {.feet = {200.0f, 140.0f}, .base_x = 200.0f, .base_y = 180.0f, .speed = 1.2f, .phase = 0.0f},
    {.feet = {340.0f, 220.0f}, .base_x = 340.0f, .base_y = 180.0f, .speed = 1.5f, .phase = 2.0f},
    {.feet = {480.0f, 150.0f}, .base_x = 480.0f, .base_y = 180.0f, .speed = 1.0f, .phase = 4.0f},
}};
```

Positions are `render_pos`, so `draw_picture` draws at fractional positions and the walkers move smoothly.

---

## The engine side

- **Declaration order is z-order.** The scene's layers are combined in the order they were declared, under a base layer that takes whatever is drawn with no layer pushed. Push them in any order, as often as you like: a second push of a layer in the same frame continues drawing on it.
- **Pushes are balanced.** Every push is popped before `render()` returns; `WITH_LAYER` does it for you. A frame left with a layer pushed fails, naming it.
- **A layer does not change the painter state.** Pushing one changes where draws go, not their colour, blend or clip.
- **Nothing is sorted for you.** Within a layer, what is drawn later covers what was drawn before.

---

## Build and run

Part 2 is a program of its own, not a part of the launcher:

```bash
cmake --build build --target neutrino_tutorial_drawing_02_order
./build/bin/neutrino_tutorial_drawing_02_order
```

It opens a 1280 × 720 window showing the 640 × 360 canvas, letterboxed. Escape pops its only scene, which ends the program.

| Key | Action |
|---|---|
| Tab or Space | Switch between the sorted order (green banner) and plain call order (red banner) |
| Escape | Quit |

Watch a walker cross the tree line: sorted, it goes behind a tree while north of it and in front once south of it. In plain call order the trees cover the walkers wherever they stand. The shadows stay under everyone and the spark over everyone in both modes, and the HUD stays on top although it is drawn first.

---

## Summary

- Declared layers stack in declaration order, whatever order the code draws them in: use them for planes such as the world and the HUD.
- Within a layer, call order is the order: draw categories that always lie under or over each other one after another, with no depth values.
- Things in one category that pass each other are sorted by the game, by its own key; `std::stable_sort` keeps ties in a fixed order.
- A picture held by its bottom centre stands on the point it is drawn at, so its feet are its position.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 3: Camera & Parallax](./03-camera-and-parallax.md)**, where the world scrolls.
