# Images, atlases and sprites — the vocabulary and the pipeline

This document is the reference for everything between "bytes of a picture file" and
"`draw_sprite` puts it on screen": pixels, palettes, decoders, atlases, GPU upload, sprite
sheets, animations, the asset cache and the world tile path. It fixes **one meaning per
word** and says which type owns what.

It describes the **target** vocabulary agreed during P3.6 (see
`neutrino_ergonomics_roadmap.md` §3.6). Where the code still uses an older name, the
[rename table](#7-renames-current--target) lists it; until those land, read the old name
through that table.

The **sprite layer** (everything after GPU upload) is redone in RM2: the design is
[`sprite_layer_plan.md`](archive/sprite_layer_plan.md). Sections 3.5–3.8 describe the old sprite
types the world's tile renderer still draws with; they go with the world's refactor (RM11).

---

## 1. The pipeline at a glance

```
                      file bytes
                          │
     ┌────────────────────┴─────────────────────┐
     │ one picture                              │ many pictures
     │ onyx codecs: load_image / decode_image   │ image_bank_decoder
     │ or a game parser using image_builder     │ (game parser using image_bank_builder)
     ▼                                          ▼
   image ──── slice_image / slice_grid ────► image_bank {entries: image + id + pivot}
                                                │
                                                │ build_atlas          (CPU, load time)
                                                ▼
                                          image_atlas {atlas_id, pictures 0..n-1}
                                                (storage: pages + one placement
                                                 {page, rect} per picture)
                                                │            ▲
        LOAD: the game keeps atlas_addresses    │            │ with_palette (recolour)
        {atlas, picture_idx} and defines        │
        sprites from them                       │ atlas::create(std::move(atlas))  -- consumes it
                                                ▼
 ───── atlas (owner) → registry: atlas_id → {page textures, placements, pivots} ─────  GPU
                                                │
                     sprite = frames {address, duration} (+ loop or once); a still = 1 frame
                                                │
                     sprite_instance (per actor playhead) ──► draw_sprite(position, …)
                                       address → registry.get(atlas, picture_idx) → {texture, rect}
```

An atlas is a **list of pictures**: picture `i` is bank entry `i`. Pages are how the
pictures are stored, not how they are named. Loading never touches the GPU: an address
`{atlas, picture_idx}` is valid from the moment `build_atlas` returns, because the atlas's
`atlas_id` is assigned then. `atlas::create` later consumes the CPU atlas and keeps its
page textures, placements and pivots under that same id, so every address taken during
loading becomes drawable. The `atlas` it returns is an owner, as a `font` is: the pictures
are released when it goes.

The sprite half of the diagram is redone in RM2 ([`sprite_layer_plan.md`](archive/sprite_layer_plan.md)). The
world's tile renderer still draws through the old layer, `sprite_sheet` / `sprite_visual` /
`sprite_animation` / `sprite_state`: `world_tileset` → `build_bundle` → `tileset_bundle`,
cached by `resource_cache`. The bundle owns the registered ids. The old layer lives in
`video/world/` with the world until RM11 replaces both.

---

## 2. Reserved words

Each word below means exactly one thing. A new type that does not match the meaning must
pick another word. *Sheet, visual, appearance, animation, state* and *bundle* name the old
sprite types the tile renderer still draws with; they go with it in RM11.

| Word | Means | Never means |
|---|---|---|
| **image** | CPU pixels of any format (`neutrino::image` = `sdlpp::surface`), however they were loaded. INDEX8 images carry a palette and a colour key. | a file, a source descriptor |
| **builder** | A convenience for writing pixels (`image_builder`) or describing a sprite (`sprite_builder`). Not a type of pixels. | — |
| **bank** | Many images, each with the game's id (`image_bank`). | registered resources |
| **palette** | Up to 256 colours for indexed images; refcounted by SDL, so many images share one. Recolouring = swapping the palette. | — |
| **decoder** | A function from bytes to pixels: `image_decoder` (onyx) → `image`, `image_bank_decoder` → `image_bank`. | — |
| **picture** | One entry of an atlas, numbered by position: picture `i` is bank entry `i`. `picture_count()`, `picture_size(i)`. | a page; a sprite |
| **address** | Which picture: `atlas_address {atlas, picture_idx}`. The handle the game keeps; valid from load time, drawable once its atlas is registered. | a rect; a page |
| **placement** | Where a picture is stored: `{page, rect}`. Internal to the atlas and the registry; the game never holds one. | an address |
| **atlas** | An indexed list of pictures (`image_atlas`), identified by an `atlas_id` assigned when it is built. Short-lived on the CPU: load, define sprites, upload. | one page; a GPU object; a JSON descriptor |
| **page** | One image of an atlas = one GPU texture. Storage, not addressing: an index inside a placement. | — |
| **texture** | GPU pixels: `texture` (render targets, streaming) or a registry-owned atlas page (reached through an address). | CPU pixels |
| **sheet** | `sprite_sheet`: indexed visuals over one uploaded atlas. | a CPU image |
| **visual** | One drawable picture: texture rect + pivot + its atlas picture (`sprite_visual`). | — |
| **appearance** | A visual + flip + visibility: *what* to draw, statically. | — |
| **sprite** *(target)* | A sequence of frames plus a loop flag. A still picture is a sprite with one frame; there is no separate animation type. | a playhead; a texture |
| **frame** | **One timed step of a sprite** (`sprite_animation_frame`, `world_image_frame`; RM2: `sprite_frame`, an image's address and a duration). | a region, a bank entry, a visual |
| **animation** | A registered sequence of frames (`sprite_animation_id`). | — |
| **state** | A runtime playhead (`sprite_state_id`): a cursor in an animation. | — |
| **instance** | A sprite playing: its id and a playhead, a copyable value the game advances (`sprite_instance`; sprite_layer_plan.md S10–S14). | the sprite itself |
| **bundle** | Built, registered resources owned as a unit (`tileset_bundle`). | a bank of CPU images |
| **id** | The game's key for a picture (`image_bank::entry::id`; `find_by_id` turns it into an address): opaque to the engine, may repeat. Engine handles are strong types named `*_id` (`atlas_id`, …) and never mix with it. | — |

---

## 3. Layer by layer

### 3.1 Pixels — `video/image/image.hh`, `video/image/image_builder.hh`, `video/image/image_bank.hh`, `video/image/palette.hh`, `video/image/bitmask.hh`

| Name | What |
|---|---|
| `image` | `sdlpp::surface`. Any pixel format; the one CPU pixel type. |
| `pixel_format` | `sdlpp::pixel_format_enum`. |
| `palette` | Up to 256 colours. `load_palette(bytes, palette_encoding::{rgb8, vga6})`. |
| `image_builder` | Writes pixels without locking, pitch or format code. |

```cpp
class image_builder {
    static image_builder indexed(dim, const palette&, std::optional<uint8_t> transparent_index = {});
    static image_builder rgba(dim);
    void set(int x, int y, uint8_t index);      // indexed
    void set(int x, int y, color c);            // rgba
    std::span<uint8_t> row(int y);              // fast path for planar / RLE decoders
    image build() &&;
};
```

An indexed builder produces an INDEX8 image that references the palette and carries
`transparent_index` as the surface's colour key. An RGBA builder produces RGBA32.

**There is no second pixel type.** An image decoded by onyx and one built by a game parser
are the same thing; only the way they were loaded differs. Convenience for parsers is the
builder's job.

### 3.2 Decoding — `video/image/image_loader.hh`

The only split is **one picture vs. many**:

| Shape | API | Result |
|---|---|---|
| **One picture**, standard or magic-detected format (PNG, BMP, PCX, …) | `load_image(path / bytes)`, `decode_image(bytes, image_decoder)`, `register_image_decoder` | `image` |
| **One picture**, game format | a game function using `image_builder` | `image` |
| **Many numbered pictures** in one file (KE BOBs, brix blocks and font, CC tiles) | `image_bank_decoder` = `std::function<image_bank(span<const uint8_t>, const image_decode_options&)>` | `image_bank` |

```cpp
// image/image_bank.hh
struct image_bank {
    struct entry { image pixels; uint32_t id = 0; };    // id = the game's key (usually the file's number)
    std::vector<entry> entries;
};
```

`image_decoder`, `image_sink`, `image_decode_options` and `image_decode_result` are onyx
types re-exported for sniffable single-image formats; game code rarely touches them.

Rules:

- A decoder **returns a value and throws on corrupt input**. There is no sink protocol and
  no streaming.
- It produces images in the file's **native** format: indexed files give INDEX8 images
  sharing one palette.
- **Transparency** has exactly two sources: alpha 0 (RGBA), or the colour key of an INDEX8
  image. A file with a separate mask plane folds it in: it reserves a free index as the
  key, or builds RGBA images when the palette is full.
- An entry carries **pixels and the game's id only**. Pivots, hit boxes and names are
  side tables keyed by id, returned by the decoder next to the bank and read by the layer
  that needs them (the sprite layer).
- **The id is the game's key.** Every entry gets the id its decoder passes
  (`image_bank_builder::add(img, id)` has no default): a block number, a character code,
  a cell index. Ids may be sparse and may repeat; the engine never interprets them. There
  are no empty placeholder entries: a file with blocks 1, 2, 5 gives three entries.

`load_atlas(bytes, decoder, opts)` = decode + `build_atlas`.

`load_picture(path | bytes, format, filter)` = `load_image` + `build_atlas` + `atlas::create`,
returning the new `atlas`, whose one picture is `address(0)` (`atlas/picture_loader.hh`;
an `atlas` since RM2 step 1). It is one
image straight to something `draw_picture` draws. It is not in `image_loader.hh` because it
needs `atlas/` and `texture/`, which sit above `image/` (`docs/video_module.md`).

### 3.3 Atlas — `video/atlas/`

```cpp
using atlas_id = detail::handles::generic_handle <detail::handles::atlas_id_tag>; // atlas/atlas_id.hh, minted by build_atlas

struct atlas_address {            // which picture -- known at load time, before any GPU
    atlas_id    atlas;
    std::size_t picture_idx;      // == bank position
};

class image_atlas {
    atlas_id    id() const;                                     // assigned by build_atlas, kept on move
    std::size_t picture_count() const;                          // == bank size
    dim         picture_size(std::size_t i) const;
    atlas_address                address(std::size_t i) const;
    std::optional<atlas_address> find_by_id(uint32_t id) const; // first match
  private:                        // storage, read only by build_atlas and the upload
    std::vector<image>           pages;
    std::vector<atlas_placement> placements;                    // {page, rect}, placements[i] == picture i
};

image_atlas build_atlas(const image_bank&, std::optional<pixel_format> = {},
                        std::optional<dim> max_page = {});
image_atlas build_atlas(const image&, std::optional<pixel_format> = {});   // one picture, one page
image_atlas with_palette(const image_atlas&, const palette&);
```

| Header | Contents |
|---|---|
| `atlas_id.hh` | `atlas_id`. |
| `image_atlas.hh` | `atlas_address`, `image_atlas`, `build_atlas`. |
| `atlas.hh` | `atlas` (`atlas::create`), `atlas_texture_format`, `atlas_producer`, `picture_properties`, `get_picture_properties` (§3.4). |
| `atlas_builder.hh` | `build_atlas`, `with_palette`. |

`bitmask.hh` (`bitmask`: 1 bit per pixel, `overlaps(other, dx, dy)`; `make_bitmask(image, rect)`
builds one on demand) is CPU pixels, so it lives in `video/image/`.

Rules:

- **An atlas is a list of pictures; pages are storage.** The packer cuts the pictures into
  pages that fit the GPU's texture limit, but nobody addresses by page: a different page
  limit would move pictures between pages without changing any address.
- **The address is `{atlas, picture_idx}`.** The game stores it from load time on and
  draws it after upload. The rect is not in the address: it lives in the atlas's
  placement table (and, after upload, in the registry), which can bounds-check a bad or
  stale address. Picture `i` is bank entry `i`, whatever page it landed on.
- **Placements are one flat table.** `placements[i] = {page, rect}` for every picture, so
  a lookup is O(1) however many pictures each page holds.
- **Sizes.** `picture_size(i)` reads the placement; it needs no renderer, so sprite
  definitions and headless tools use it before upload.
- **The id is the game's key.** `find_by_id(id)` returns the address of the picture
  carrying it, or nullopt; ids are opaque and may repeat, in which case the first picture
  (lowest position) wins. The id is a lookup key only: the address does not carry it.
  Formats whose numbers are their positions (brix tiles) use `address(i)` directly.
- **The CPU atlas is short-lived.** Load, define sprites from its addresses, upload. The
  upload consumes it, so its rects are never kept twice.
- **The atlas id is minted at build time** from an engine-wide counter (no renderer
  needed) and is preserved by moves. It is a `detail::handles::generic_handle`, like every
  other plain engine handle. The handles, their base and their tags have that namespace to
  themselves (decided with the user 2026-12-25): argument-dependent lookup on a handle
  searched all of `neutrino::detail` before, so `draw_text({16, 150}, "big", font,
  text_params{...})` written without `neutrino::` met the internal `world_pos` form and was
  ambiguous (and `draw_sprite` with a `sprite_id`). Only the UI's `to_nk_font(font_id)` and
  `to_nk_id(handle)`, which lib_nuklearpp finds through the handle on purpose, live there too.
- **Output format.** `indexed8` keeps indices and requires every entry to be INDEX8 with
  the same palette (the same refcounted SDL palette, or equal colours), else throws.
  `rgba` expands. `automatic` picks indexed when the bank qualifies, RGBA otherwise.
- **Compositing is a blit.** Each page is first filled with the colour key (indexed) or
  alpha 0 (RGBA), so keyed pixels stay transparent. A page stores each picture's own
  pixels: a colour or alpha modulation or a blend mode the picture carries is how a draw
  would put it down, and is left out, as `texture::from_image` leaves it out. Indexed pages
  keep every index, also of two palette entries of one colour.
- **No collision masks.** The atlas stages pixels for upload; nothing reads a mask from it,
  and the CPU atlas is dropped after upload. A game that wants pixel-perfect collision
  calls `make_bitmask(image, rect)` on its bank images and keeps the masks in its own
  side table, keyed by id.
- **Placement is private** to `build_atlas`: shelf packing (sort by height, fill rows),
  page width ≈ √(total area), clamped to [widest picture, max texture size]; a new page
  starts at the height cap; each page is trimmed to its used extent. Pictures of one size
  keep their input order. A picture larger than a page throws. There is no public packer
  and no layout parameter.
- **Recolouring.** `with_palette` swaps the palette of every indexed page: one brix font
  sheet + six palettes, not six sheets.
- **Slicing is not decoding.** One image with an externally known layout is cut into a
  bank by `slice_grid` (cells, margin, spacing, count, as Tiled's tileset) or `slice_image`
  (explicit rects), in `image/image_slicer.hh`; the bank is then packed as any other.
- **Each picture carries a pivot**, an `anchor` given with it to the bank
  (`image_bank_builder::add(img, id, pivot)`, top-left by default). `draw_picture` holds the
  picture by it unless a call gives its own (sprite_layer_plan.md S3).

### 3.4 GPU upload — `video/atlas/atlas.hh`

| Name | What |
|---|---|
| `atlas::create(image_atlas&&, atlas_texture_format = automatic, texture_filter, atlas_producer)` | **Consumes** the CPU atlas: uploads every page and moves the placement table and pivots into the registry, **under the atlas's existing `atlas_id`**. Every address taken from the atlas during loading becomes drawable; nothing is repacked. The `atlas` returned is move-only and releases the pictures when it goes; it converts to `atlas_id`, and `address(i)` names picture `i`, from an lvalue only. |
| `get_picture_properties(atlas_address)` | A picture's `rect` (`{0, 0, w, h}`) and `pivot` (its own pixels) after upload (before upload: `image_atlas::picture_size`). |
| `draw_picture(point / rect, atlas_address, …)` | Draws one picture (`video/painter/draw_picture.hh`, render_model.md R50): `registry.get(atlas, picture_idx)` → `{page texture, rect}`, one hash lookup by atlas id, then two indexed reads. |

- **One handle per atlas, pages internal.** The registry is
  `unordered_map<atlas_id, gpu_texture_atlas>`; a `gpu_texture_atlas` holds the page
  textures and the placement table. The id is minted by `build_atlas`, not by a registry
  slot.
- **The registry owns the geometry.** Without rects a texture registry could not draw
  anything, so the rects live there for the life of the atlas, and one query returns
  texture and rect together. Because the address is an index, the registry rejects an
  out-of-range or stale address, and an atlas could be reloaded under the same id.
- Drawing an address whose atlas is not registered (yet, or any more), or whose index is
  out of range, fails ENFORCE at the call; an invalid address (an `atlas_id` never minted)
  is "no picture" and draws nothing.

### 3.5 Sprite sheet and visuals — `video/world/sprite_sheet.hh` (old layer, until RM11)

| Name | What |
|---|---|
| `sprite_visual` | `texture_rect` + `origin` (pivot) + the index of its atlas picture. |
| `sprite_sheet` | Indexed visuals over **one** atlas (`atlas_id`), added by hand. |
| `sprite_sheet_id` | Registered sheet (`register_sprite_sheet`). |
| `sprite_visual_id` | A visual inside one sheet. |
| `sprite_visual_ref` | `{sheet, visual}`: a visual addressable anywhere. What everything above this layer stores. |

### 3.6 Appearance, animation, state — `video/world/sprite_appearance.hh`, `sprite_animation.hh`, `sprite_state.hh` (old layer, until RM11)

| Name | What | Owns time? |
|---|---|---|
| `flip_mode` | Horizontal / vertical / diagonal flags; compose with `^`. | no |
| `sprite_appearance` | Visual + flip + visible. | no |
| `sprite_animation_frame` | Appearance + duration. **The** frame. | no |
| `sprite_animation` / `sprite_animation_id` | Ordered frames + loop flag; registered, immutable. | no |
| `sprite_state_id` | Playhead: a cursor in an animation. The application advances it each update. | **yes** |

`create_sprite_state` (plays an animation from zero), `sprite_state_appearance` (its current
frame), `unregister_sprite_state`.

### 3.7 The tile path — `video/world/tileset_bundle.hh`, `resource_cache.hh`

`build_bundle(world_tileset)` crops each tile out of the tileset image(s) into an
`image_bank`, calls `build_atlas`, registers the atlas, makes one sheet over it, and
maps each `world_local_tile_id` to a `sprite_visual_ref` (plus a shared state for animated
tiles). `resource_cache` / `bundle_handle` cache it by content.

### 3.8 Ownership — `tileset_bundle`

`tileset_bundle { atlases[], sheets[], animations[], states[], visuals[] }` owns its
registered ids and releases them in dependency order: **states → animations → sheets →
atlases**; `visuals` and `states` are looked up by tile id. It took in `render_bundle`, its
only user, on 2026-12-19.

---

## 4. Which path do I use?

| I have… | Use |
|---|---|
| One PNG with a uniform grid of sprites | `load_image` → `slice_grid` → `build_atlas` → `atlas::create`; sprites over its addresses (`sprite::create`, `sprite_builder`) |
| One image to draw as it is (a title picture, a backdrop) | `load_picture` → `draw_picture` |
| A custom file with one picture | a parser using `image_builder` → `image` → `build_atlas` → `atlas::create` |
| A custom file with many pictures | an `image_bank_decoder` → `load_atlas` → `atlas::create`; pivots from the decoder's side table |
| An indexed sheet in several colourways | `build_atlas(bank, indexed8)` once, `with_palette` per colourway |
| A Tiled map | the world path; `world_renderer` builds bundles for you |
| A procedural picture | `image_builder` (or any `image`) → `build_atlas` → `atlas::create` |
| Something drawn every frame | a `texture` render target, not an atlas |

---

## 5. Identity: how a picture is named

| Key | Scope | Who assigns | Example |
|---|---|---|---|
| **`id`** | one bank / one atlas | the game (usually the file's number); opaque, may repeat | brix sprite number 0x42 |
| **`atlas_address`** | the whole program | `build_atlas` (atlas id + picture position) | what sprites, side tables and the draw call hold |
| **position** `i` | one bank / one atlas | order of bank entries; it is the address's `picture_idx` | `address(i)` for formats numbered by position |

The game connects its ids to addresses at load time (`find_by_id`, or `address(i)`); the
engine connects addresses to GPU textures and rects at upload (`atlas_id` → pages +
placements). Neither side needs the other's key.

---

## 6. Transparency and masks

| Source | Where it lives | Gives |
|---|---|---|
| RGBA alpha | pixel alpha = 0 | transparency + exact bitmask |
| Indexed colour key | INDEX8 image's colour key (`indexed_image_builder(…, transparent_index)`) | transparency + exact bitmask; survives palette swaps |
| Colour key on an RGB image | `world_image::transparent_color` | transparency + bitmask |

Masks are not stored anywhere by the engine: `make_bitmask(image, rect)` computes one from
either transparency source when a game asks for it. An indexed image (INDEX1, INDEX4, INDEX8)
is read by index: the key's index alone is transparent, also when another entry has its
colour, and the palette is not read. On any other image the key is a colour matched at any
alpha, as SDL draws it, and the image is converted to RGBA once per call, so a game masking
many pictures of one sheet slices it first.

---

## 7. Renames (current → target)

Status: **done** = in the code, **planned** = agreed, not yet applied,
**proposed** = needs a decision.

| Current | Target | Status |
|---|---|---|
| `video/sprite/{bitmask,atlas_packer,cpu_texture_atlas}.hh` | `video/atlas/{bitmask,atlas_packer,image_atlas}.hh` | done |
| `cpu_texture_atlas` → `image_atlas` (one page) | `image_atlas`: a list of pictures over **all pages** | done |
| `packed_atlas`, `frame_ref`, `locate` | merged into `image_atlas` (`placements[i].page`, private) | done |
| `atlas_frame` (`atlas_rect`, `mask`) | `atlas_address {atlas, picture_idx}`; rect in the private `atlas_placement {page, rect}` — no mask; the game's id only in the atlas's lookup (`atlas_region`, the address + `id`, dropped 2026-12-04) | done |
| `image_atlas::surface()`, `frame()`, `frame_count()`, `add_frame()` | `address(i)` (was `region(i)` until 2026-12-04), `picture_count()`, `picture_size(i)`; pages private | done |
| `image_atlas_old` | removed | done |
| `atlas_frame::evaluate_bitmask`, `atlas_mask_options` | `make_bitmask(image, rect)` in `bitmask.hh`, on demand | done (2026-12-21) |
| `atlas_packer.hh`, `pack_*`, stb_rect_pack | removed; placement private to `build_atlas` | done: the files are deleted, and `build_atlas` places pictures with its own shelf packer, not stb_rect_pack |
| frame-image draft (`indexed_image`, `rgba_image`, `frame<T>`, `*_frames`, `decoded_frames`, `to_*_image`, `frame_image.hh`) | `image` + `image_builder` + `image_bank` | done: none of the draft's names is in the code |
| `atlas_decoder` | `image_bank_decoder` | not built: neither name is in the code |
| `load_image_atlas` | `load_atlas` | not built: neither name is in the code |
| `register_atlas(build_atlas(load_image(…)))` for one picture | `load_picture(path \| bytes, format, filter)` → `atlas_address`, in `atlas/picture_loader.hh` | done |
| `atlas_output` (draft) | `atlas_texture_format` | done |
| `gpu_texture_atlas_id` (one page) | `atlas_id`: one per atlas, minted by `build_atlas`; the per-page `atlas_texture_id` is dropped | done; the sprite layer moved to it in RM2 |
| `register_atlas(const image_atlas_old&, format)` → id | `register_atlas(image_atlas&&, format)`: consumes the atlas, keeps textures + placements under its id | done |
| public `register_atlas` / `unregister_atlas`, `picture_size`, `load_picture` → `atlas_address` | `atlas::create` → `atlas` (an owner), the two calls internal; `get_picture_properties`; `load_picture` → `atlas` | done (RM2 step 1) |
| `sprite_instance` (a state and a lease on its set, from `sprite_set_handle::spawn`) | `sprite_instance{sprite_id, start}`: a copyable value the game advances | done (RM2 step 3) |
| `sprite_cache`, `sprite_set_handle`, `acquire_sprite`, `key_for(sprite_def)` | deleted: an atlas and the sprites over it are owners, held by the game | done (RM2 step 4) |
| the old layer in `video/sprite/` (`sprite_sheet`, `sprite_appearance`, `sprite_animation`, `sprite_state`, `sprites_manager`, the old `draw_sprite`) | `video/world/`, where the world draws with it until RM11; draw calls, builders and manager internal | done (2026-12-19) |
| `render_bundle` | merged into `tileset_bundle` | done (2026-12-19) |
| sheet names (`find_visual_ref`, named visuals, `bind`, `find`), `sprite_sheet(const image_atlas&)`, `register_sprite_sheet(image_atlas&&)`, fixed-appearance states and their calls | deleted: only tests used them | done (2026-12-19) |
| `gpu_texture_atlas {texture, format, width, height}` | `gpu_texture_atlas {page textures, placements}`; `texture_registry::get(atlas, picture_idx)` → `{texture, rect}` | done |
| `image_atlas::find_by_id` → `optional<size_t>` | → `optional<atlas_address>` | done |
| `video/sprite/detail/id_strong_type.hh` | `neutrino/detail/id_strong_type.hh` (atlas sits below sprite); `operator<<` for every id | done |
| `image_bank_builder::add_empty`, default `id = 0` on `add` | removed; `add(img, id)` requires the id | done |
| `atlas_sink`, `frame_info`, `frame_format`, `atlas_layout`, `decode_image_atlas` (draft in `image_loader.hh`) | removed | done: none of these names is in the code |
| sdlpp `surface`: no colour key | `set_color_key` / `color_key` | done (`set_color_key`, `color_key`) |
| `sprite.hh` "Vocabulary" section | rewritten to match this document | done |

---

## 8. Open questions

1. ~~**`id` on bank entries and regions vs the `*_id` handles.**~~ Decided: `id` is the
   game's opaque key; engine handles are `*_id` strong types (`atlas_id`), and the address
   field holding one is named after it (`atlas`), so they never read alike.
2. **`world_image`** is a *source descriptor* (disk / memory / surface + declared size +
   colour key), not pixels. It lives in `world/`. Rename to
   `image_source`, or leave it as world vocabulary?
3. **Do the onyx decoder types stay in `image_loader.hh`?** Moving `image_decoder`,
   `image_sink`, `image_decode_result` and `register_image_decoder` to a separate
   `video/codec.hh` would leave `image_loader.hh` as `load_image`, `image_bank_decoder`,
   `load_atlas`.
   - Note (2026-12-04): `load_atlas` returns an `image_atlas`, which lives in `atlas/`.
     `image/` sits below `atlas/` and may not include it, so `load_atlas` cannot be in
     `image_loader.hh`.
   - `atlas/picture_loader.hh` holds `load_picture` and could hold `load_atlas` too.
   - `image_bank_decoder` returns an `image_bank`, which is in `image/`, so it can stay in
     `image_loader.hh`.

