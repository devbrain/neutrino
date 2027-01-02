---
title: Pictures and textures
description: Drawing pictures — atlas pictures with draw_picture and quad_params (pivot, scale, flip, rotation, tint, crop, fit), sprites, and textures in their three kinds (fixed, streaming, target) — drawing into a texture with compose and WITH_TARGET, streaming CPU pixels with WITH_PIXELS, reading back, copying and masking images, alpha modes, filtering and device resets.
---

# Pictures and textures

A game draws two kinds of image:

- **Pictures** are the game's art: one entry of an **atlas**, a set of images packed into GPU pages. A tile, a gem, a character's frame. Draw one with `draw_picture`, or a sprite's frame with `draw_sprite`.
- **Textures** are GPU images the game handles itself: a backdrop loaded whole, a minimap drawn once, video frames written from the CPU. Draw one with `draw_texture`.

Both draw in render units into the current target, with the scene's [painter state](./painter.md#the-painter-state): its blend, clip and camera.

Pixels the game computes itself, a plasma, a fire, a screen of palette entries, usually go on a **canvas**: pixels on the CPU that keep what is drawn on them, with shapes and text of their own and, on an indexed canvas, a palette. `present()` shows one. See [The canvas and palettes](./canvas.md).

---

## Atlas pictures

An uploaded atlas is a `neutrino::atlas` (`<neutrino/video/atlas/atlas.hh>`). It owns its pictures, as a `font` owns its glyphs: move-only, and released when it goes. Keep it as a member of the scene that draws it. `atlas.address(i)` names picture `i`, the `atlas_address` the draw calls take.

**One image, one picture.** `load_picture()` (`<neutrino/video/atlas/picture_loader.hh>`) decodes an image file or its bytes, packs it into an atlas of its own and uploads it:

```cpp
neutrino::atlas m_logo = neutrino::load_picture(neutrino::program_folder() / "assets" / "logo.png");   // one picture: address(0)
```

- `program_folder()` (`<neutrino/program_folder.hh>`) is the folder the program is in, so the file is found wherever the program is started from ([The program's folder](../game-files.md#the-programs-folder)).
- It is filtered linearly when drawn at another size. Pixel art wants `texture_filter::nearest`: `load_picture(path, atlas_texture_format::automatic, texture_filter::nearest)`.
- Each call uploads a new atlas; nothing is cached by path.
- An image that cannot be read or decoded throws.
- `load_picture(...).address(0)` does not compile: the atlas would be gone at the end of the line.

**A sheet, many pictures.** Cut a sheet into a bank of pictures, pack them into pages on the CPU, upload them:

```cpp
const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "hero.png");
neutrino::atlas m_hero = neutrino::atlas::create(
    neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {16, 24}}, neutrino::anchor::bottom_centre)));
// m_hero.address(i) is cell i, row by row; each is held by the middle of its bottom edge.
```

`slice_grid` (`<neutrino/video/image/image_slicer.hh>`) also takes a `margin` round the sheet, a `spacing` between cells and a `count`, as Tiled describes a tileset; `slice_image` cuts rectangles you list. A loader of a multi-picture file fills a bank with `image_bank_builder`, giving each picture its id and pivot. Each picture carries a **pivot**, the point it is held by when drawn: the top-left unless given. `get_picture_properties(address)` gives a picture's size and pivot. See [Sprites](../sprites.md) for the whole path from sheet to animation.

### Drawing a picture

```cpp
// At a point: the picture's pivot lands on (x, y).
neutrino::draw_picture(neutrino::point{x, y}, m_logo.address(0));

// Held by its centre: centred on (x, y), zoomed and turned about its centre, tinted red.
neutrino::draw_picture(neutrino::point{x, y}, m_logo.address(0),
                       {.pivot = neutrino::anchor::centre, .scale = 2.0f, .rotation_degrees = 30.0f,
                        .tint = neutrino::colors::red});

// Fitted into a rectangle.
neutrino::draw_picture(neutrino::rect{0, 0, 320, 200}, m_logo.address(0), neutrino::fit_mode::aspect);

// In the world, through the camera: its scale is multiplied by the camera's zoom.
neutrino::draw_picture(neutrino::world_pos{1200, 340}, m_tiles.address(tree));
```

| Form | Places the picture |
|---|---|
| `draw_picture(point or render_pos, address, params)` | its pivot on the position |
| `draw_picture(world_pos, address, params)` | its pivot where the [camera](./camera.md) shows the world position |
| `draw_picture(rect or render_rect, address, fit, params)` | fitted into the rectangle: `stretch` (the default), `aspect` (proportions kept, centred), or `centre` (its own size, centred; it may overflow) |

`quad_params` says how, for this call only:

| Field | Default | Does |
|---|---|---|
| `pivot` | the picture's own | the point of the picture it is held by: `anchor::centre`, `anchor::bottom_centre`, `anchor::fraction(0.5f, 0.25f)`, or `anchor::pixel(12, 31)` in the picture's own pixels. It may lie outside the picture, which then orbits it |
| `scale` | 1 | grows or shrinks the picture about the pivot; in a rectangle, on top of the fit |
| `rotation_degrees` | 0 | turns clockwise about the pivot; 0 draws exactly as no rotation |
| `flip` | none | mirrors the picture, carrying the pivot with it: held by its top-left and flipped horizontally, a picture lies to the *left* of the point. In a rectangle it stays in its box. `diagonal` swaps the axes, as Tiled does |
| `tint` | white | multiplies colour and alpha |
| `crop` | none | `insets` of pixels taken off the picture's own edges; the rest stays where it would have been drawn |

**Crop makes shapes from pictures.** A gem sinking into a swamp is its picture with rows cropped off the bottom while it moves down; a portal shrinking a gem crops all four sides; a bar filling up crops its fill picture from the right:

```cpp
const int hidden = static_cast <int>(std::lround((1.0f - fill) * 96.0f));   // 96: the picture's width
neutrino::draw_picture(neutrino::point{20, 20}, m_ui.address(bar_full), {.crop = {.right = hidden}});
```

**Nothing and errors.** An invalid address (`atlas_address{}`) is "no picture" and draws nothing; so does a rectangle with no area. An address into an atlas that went, a picture index out of range, a scale that is not finite and positive, or a negative inset throws.

### Sprites

A sprite is a sequence of pictures with timing; a `sprite_instance` is one playing. `draw_sprite` draws a sprite's frame, or an instance's current frame, exactly as `draw_picture` draws a picture, with the same `quad_params` and positions:

```cpp
neutrino::draw_sprite(neutrino::point{100, 150}, m_player, {.scale = 2.0f});           // an instance's current frame
neutrino::draw_sprite(neutrino::point{200, 150}, m_coin, 3);                            // frame 3 of a sprite
neutrino::draw_sprite(m_enemy_pos, m_enemy, {.flip = neutrino::flip_mode::horizontal}); // a world_pos
```

Instances are advanced in `fixed_update()`; drawing never moves them. See [Sprites](../sprites.md).

---

## Textures

A `neutrino::texture` (`<neutrino/video/texture.hh>`) is a GPU image. It is one type with three **access modes**, which decide how pixels get into it:

| `texture_access` | Pixels come from | Made with | Typical use |
|---|---|---|---|
| `fixed` | an `image`, uploaded once | `texture::from_image(img)` | a backdrop, a title picture |
| `streaming` | the CPU, rewritten as often as you like | `texture::create(size, texture_access::streaming)` | video frames, an emulator's screen: packed pixels, drawn as a texture |
| `target` | the painter: draws land in it | `texture::create(size, texture_access::target)` | a minimap, baked scenery, a frame to bend |

```cpp
std::optional <neutrino::texture> m_minimap;          // made in on_enter(): textures need a running application

void on_enter() override {
    m_minimap = neutrino::texture::create(neutrino::dim{160, 90}, neutrino::texture_access::target);
}
```

- **Both makers return `std::optional`**: empty when the upload fails, the size is degenerate, or the driver cannot make that kind (a target on a renderer without render targets).
- **A texture is move-only**, like an atlas: keep it as a member, in a `std::optional` when it is made later.
- **Every texture starts nearest-filtered**, for crisp pixel art: `set_filter(texture_filter::linear)` smooths it when it is drawn at another size.
- **An operation that does not match the access mode throws**: `update()` on a fixed texture, `bind()` on a streaming one.
- `size()` and `access()` tell what a texture is.

### Drawing a texture

```cpp
neutrino::draw_texture(tex);                                          // 1:1 at the target's origin
neutrino::draw_texture(tex, neutrino::rect{50, 50, 160, 120});        // stretched onto a rectangle
neutrino::draw_texture(tex, neutrino::render_rect{x, y, 32.0f, 32.0f},
                       {.src = neutrino::rect{0, 0, 16, 16},          // a part of it, in its pixels
                        .flip = neutrino::flip_mode::horizontal,
                        .rotation_degrees = 45.0f,                    // about the centre, or .pivot
                        .tint = neutrino::colors::red});              // for this draw only

// Onto any four corners: top-left, top-right, bottom-right, bottom-left of the source
neutrino::draw_texture_quad(tex, {tl, tr, br, bl});
```

`texture_draw_params` holds `src`, `flip` (not diagonal: use `draw_texture_quad` for that), `rotation_degrees`, `pivot` (a `render_delta`: render units from the destination's top-left; unset, its centre) and `tint`. A texture keeps no blend of its own: it is drawn with the painter's blend mode. A texture cannot be drawn into itself.

### Drawing into a texture

A **target** texture is drawn into by binding it: while it is bound, every draw call goes into it, in its own pixels.

```cpp
// Once: the draws in the function land in the texture, cleared to transparent first.
m_minimap->compose([&] {
    draw_whole_map_small();
});

// A block in the middle of other code: WITH_TARGET binds it for the block.
WITH_TARGET(*m_board, neutrino::colors::black) {     // cleared to black; WITH_TARGET(*m_board) keeps it
    neutrino::draw_rect_fill(neutrino::rect{0, 0, 8, 8}, neutrino::colors::red);
}

// Every frame: the texture drawn wherever it is wanted.
neutrino::draw_texture(*m_minimap, neutrino::rect{470, 10, 160, 90});
```

| Call | Binds the texture | Clears it |
|---|---|---|
| `compose(fn)` | for `fn` | to transparent; `compose(fn, colour)` to a colour; `compose(fn, std::nullopt)` keeps it |
| `WITH_TARGET(tex) { ... }` | for the block | no; `WITH_TARGET(tex, colour)` clears to the colour |
| `bind()`, `bind(colour)` | until the returned scope ends, for drawing spread over several calls | as `WITH_TARGET` |
| `fill(colour)` | for an instant | to the colour |

- **The previous target comes back** when the binding ends, also on an exception. Bindings nest.
- **A scope from `bind()` can be moved**, to span separate calls: held in a `std::optional` member, say. A scope assigned one begun inside it takes over that one's texture: after `s = other.bind()` the draws land in `other`, and ending `s` binds what was bound before `s` began.
- **Inside a layer**, binding a texture sends draws into it, and the layer is current again when the binding ends.
- **The painter state is the scene's**: the colour, blend and clip set before apply inside, the clip in the texture's own coordinates.
- **The camera follows the target**: `visible_world_bounds` and draws at a `world_pos` use the bound texture's size, so a world drawn into a minimap texture is centred on it.
- **`WITH_TARGET` also takes a canvas**, and `canvas.bind()` returns a scope as `tex.bind()` does: the painter's shapes, lines and fills then draw on the canvas's CPU pixels, and pictures, textures and text throw there ([The painter](./painter.md#where-a-draw-goes)).

### Streaming pixels from the CPU

A **streaming** texture is rewritten from the CPU: a fire effect, a plasma, an emulator's screen. A [canvas](./canvas.md) does the same with less code, as it keeps its pixels, draws shapes on them and, indexed, holds a palette; a streaming texture is the choice when the pixels must be a texture, drawn turned, through a mesh or onto four corners, or come packed, as video frames do.

```cpp
m_fire = neutrino::texture::create(neutrino::dim{160, 100}, neutrino::texture_access::streaming);

// Every pixel at once: width × height values, row by row, RGBA8888.
m_fire->update(m_pixels);                                // std::span<const std::uint32_t>

// Or in place: uploaded when the block ends. Rows may be padded: index through row().
WITH_PIXELS(*m_fire, px) {
    for (int y = 0; y < px.height(); ++y) {
        std::span <std::uint32_t> row = px.row(y);
        for (int x = 0; x < px.width(); ++x) {
            row[x] = neutrino::to_rgba32(palette[heat(x, y)]);
        }
    }
}
neutrino::draw_texture(*m_fire, neutrino::rect{0, 0, 640, 400});   // stretched: 4 × 4 screen pixels each
```

`WITH_PIXELS(tex, px)` is `lock()` as a block: `px` is the `pixel_lock`, which uploads the pixels when the block ends, also on `return` or an exception. `tex.lock()` returns the same lock, for a scope of your own. `WITH_PIXELS` takes a canvas too.

Compute at a low resolution and stretch: a 160 × 100 effect is a sixteenth of the work of a 640 × 400 one, and nearest filtering keeps it crisp. `to_rgba32(colour)` packs a colour in the texture's default format.

### Reading pixels back

`target.to_image()` reads a target texture back into an `image`, as straight colour (below). `save_bmp(image, path)` writes an image to disk. `screenshot()` reads the whole window: see [Scenes, pictures and transitions](./scene-pictures-and-transitions.md#taking-a-picture-of-the-screen). A read-back waits for the GPU: do it on a key press or at a save, not every frame.

### Copying and masking images

An `image` is move-only. `copy_image(img)` (`<neutrino/video/image/image.hh>`) makes an independent copy: the same size, format and pixels, a palette of its own with the same colours, and the same colour key, blend mode and modulation. It is how a game keeps an image and hands another on: a screenshot kept in memory for a texture's producer, say. Changing either afterwards leaves the other as it was. An empty image, or one whose format is not rows of whole pixels, throws.

`make_bitmask(img, area)` (`<neutrino/video/image/bitmask.hh>`) makes the collision mask of a rectangle of an image: a bit for each pixel, set unless the pixel's alpha is 0 or it is the image's colour key. `a.overlaps(b, dx, dy)` tells whether two masks have a set bit in common with `b` placed `dx`, `dy` from `a`'s top-left: collision to the pixel.

```cpp
const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "hero.png");
const neutrino::bitmask hero = neutrino::make_bitmask(sheet, neutrino::rect{0, 0, 16, 24});    // cell 0
const neutrino::bitmask bat = neutrino::make_bitmask(sheet, neutrino::rect{16, 0, 16, 24});    // cell 1
const bool hit = hero.overlaps(bat, bat_x - hero_x, bat_y - hero_y);
```

- **Masks are made on demand**; the engine keeps none. Make them once, where the pictures are loaded.
- **An indexed image is read by index**: only the colour key's index is clear, also where another entry has its colour, and the palette is not read, so the mask holds after a palette swap.
- **Any other image is converted whole at every call.** To mask many pictures of one sheet, cut it first (`slice_image`) and mask each picture.
- An empty area, or one not inside the image, throws.

### Alpha modes

A target texture is cleared to transparent and drawn into with blending, which leaves colour already multiplied by alpha in it: it is **premultiplied**. Images, fixed and streaming textures hold **straight** colour. Each texture knows which (`alpha_mode()`), and the painter blends each in the form its pixels need, so a composed texture keeps its soft edges when it is drawn again. `set_alpha_mode()` says otherwise when the default is wrong: a target drawn into with blend `none` and translucent colour, or an image exported premultiplied. `to_image()` always returns straight colour. See [Colour and blending](./colour-and-blending.md#straight-and-premultiplied-alpha).

### When the GPU loses textures

A GPU can lose its textures: a driver reset, a device change, a lost context on some platforms. Neutrino makes every texture again in place and refills it from what its owner gave:

| Texture | Refilled by |
|---|---|
| an atlas | the producer given to `atlas::create()`; `load_picture` reads its file again (if the file is gone or changed size by then, the picture is lost), and its bytes form keeps a copy of the bytes |
| a fixed texture | the producer given to `texture::from_image(img, producer)` |
| a target texture | its restorer, `on_lost(fn)` |
| a streaming texture | its restorer if it has one; otherwise it stays empty until its owner writes it again |
| a [canvas](./canvas.md) | its pixels, which it keeps on the CPU: they are uploaded again |
| a layer | nothing: an every-frame layer is drawn again anyway, an on-demand one [`needs_redraw`](./layers.md#every-frame-or-on-demand) |

```cpp
m_minimap->compose([this] { draw_whole_map_small(); });
m_minimap->on_lost([this](neutrino::texture& t) { t.compose([this] { draw_whole_map_small(); }); });
```

A texture that cannot be refilled is lost, and a lost texture ends the application with an error naming it and where it was made. `application_config::texture_loss` changes that: `cpu_images` keeps a CPU copy of every atlas and fixed texture made without a producer; `abend` ends the application at any reset. A restorer runs outside every scene, with a painter state of its own.

---

## Next

- [Text](./text.md): fonts, and text drawn, measured and wrapped.
- [Meshes and effects](./meshes-and-effects.md): pictures and textures bent through a grid.
