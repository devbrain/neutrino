# CPU images and GPU textures — survey and proposals

Research of 2026-12-04: how mature engines handle the two stages neutrino has (pixels in RAM,
pixels on the GPU), what Gregory's *Game Engine Architecture* (3rd ed.) says about resource
loading, and what neutrino could take from both. Engines read: Godot 4, Unity 6, cocos2d-x v4
(and Cocos Creator 3.8), libGDX, SFML 3, raylib 5.5 / master, ClanLib 4. Sources are the
official docs and the engines' sources; the links are in §7.

**Status: a survey.** §5's proposals were not decided as a set. One was settled later:
palettised textures (§5.3, item 5), decided on 2026-12-26 and built for the indexed canvas. The vocabulary and the
pipeline stay those of [`images_atlases_sprites.md`](images_atlases_sprites.md); device reset
stays as decided in [`render_model.md`](render_model.md) §8.3.

---

## 1. Where neutrino stands

| Stage | Types | What exists |
|---|---|---|
| CPU | `image` (= `sdlpp::surface`), `image_builder<indexed \| rgba>`, `image_bank`, `palette`, `palette_builder`, `bitmask` | `load_image(path \| bytes)`, `decode_image(bytes, decoder)`, `register_image_decoder`, `save_bmp`, `load_palette`, `ega_palette`, `vga_palette`, `cga_palette`, `make_bitmask`; on the surface: `fill`, `fill_rect`, `get_pixel` / `put_pixel` (locked), `blit_to`, `blit_scaled_to`, `convert`, `duplicate`, `rotate(turns)`, colour key, palette, clip rect |
| bridge | `image_atlas`, `atlas_address` | `build_atlas(bank \| image)` (pages capped at the renderer's max texture size, 1 px gutter with edge extrusion), `register_atlas(atlas&&, format, filter)` — the registry keeps the CPU pages for device reset |
| GPU | `texture` (`fixed` / `streaming` / `target`), `alpha_mode` | `from_image`, `create`, `adopt`, `set_filter`, `update(span)` and `lock()` (streaming only, whole texture), `bind` / `compose` (target), `to_image`, `screenshot()`; `draw_texture`, `draw_picture` |

How the games use it today (counted in the tree):

- **No game calls `texture::from_image`.** Pixels reach the GPU through atlases (sprites, tiles,
  `draw_picture`) or through `texture::create` for streaming textures drawn on the CPU and baked targets.
- **One picture costs three nested calls.** The render demo draws a single image with
  `register_atlas(build_atlas(load_image(bytes)))`.
- **Hand-written pixel code in games.** Luxor merges a separate alpha image into its diffuse
  image (`apply_alpha`, ~40 lines of locked raw-pointer code reaching into sdlpp's format
  details). KE duplicates whole sheets to work on them.
- `to_image`, `lock()`, `screenshot()` have no game users yet (tests only).

Already decided elsewhere, and kept here: one blend for every draw with the `alpha_mode` a
texture carries (render_model R49); filter per atlas, default linear (font_plan FM0);
atlases live for the application (§8.1); device reset re-uploads registered atlases from their
CPU pages and tells owners of game textures to re-create them (§8.3).

---

## 2. What the engines do

| | Godot 4 | Unity | cocos2d-x | libGDX | SFML | raylib | ClanLib |
|---|---|---|---|---|---|---|---|
| CPU / GPU types | `Image` / `ImageTexture` (+ `CompressedTexture2D`, `AtlasTexture`) | one `Texture2D` with an optional CPU copy (`isReadable`); `RenderTexture` | `Image` / `Texture2D` | `Pixmap` / `Texture` + `TextureData` | `sf::Image` / `sf::Texture` | `Image` / `Texture2D` (C structs) | `PixelBuffer` (+`Set`) / `Texture2D` (+`Subtexture`) |
| one call to a texture | `load()` (imported files only) | `ImageConversion.LoadImage(tex, bytes)` | `TextureCache::addImage(path)` | `new Texture(path)` | `Texture(path, sRgb, area)` | `LoadTexture` = load + upload + unload | `Texture2D(gc, file, ImageImportDescription)` |
| cache by path | `ResourceLoader`, ref-counted, cache modes reuse / ignore / replace | Addressables, ref-counted | `TextureCache`, retain count, `removeUnusedTextures` | `AssetManager`, ref-counted, dependencies | — | — | `DisplayCache` in the resource layer |
| async | `load_threaded_request` / `_get_status` / `_get` | worker decode; time-sliced upload for non-readable assets | `addImageAsync`: worker decodes, main thread uploads each frame; `unbindImageAsync` cancels | `AssetManager.update(millis)`: `prepare()` on a worker, upload on the GL thread | — | — | — |
| CPU operations | large (§3 list) | pixels, encode, compress, `PackTextures`; conversion on the GPU | premultiply, save — almost none | drawing, scaled `drawPixmap`, PNG | mask from colour, copy with alpha, flip, save | ~60 `Image*` functions | `to_format`, `set_subimage`, flip, premultiply, one-pass `PixelConverter` |
| CPU copy after upload | dropped (readback from GPU) | optional; Read/Write "doubles the memory", off for imports | dropped (kept on Android for restore) | dropped for files (re-decoded on loss) | dropped | dropped | dropped |
| sub-rect update | none in Godot 4 | none (`Apply` uploads everything) | `updateWithData(x, y, w, h)` | `Texture.draw(pixmap, x, y)` (not on managed textures) | `update(image, dest)` — unchecked | `UpdateTextureRec` — unchecked | `set_subimage` |
| readback | `get_image()` sync; `RenderingDevice` async | `ReadPixels` (stall), `AsyncGPUReadback` | `RenderTexture::newImage` (async in v4), `saveToFileAsNonPMA` | `Pixmap.createFromFrameBuffer` | `copyToImage` | `LoadImageFromTexture` / `FromScreen` | `get_pixeldata` |
| device loss | none (Android restarts the app, Vulkan crashes) | `RenderTexture.IsCreated()`; reloads from the CPU copy when readable | `VolatileTextureMgr` records a recipe per texture (file, image, data, text), Android only | managed textures reload their `TextureData`; Pixmap textures are not restored; FBOs come back empty | — | — | — |
| sampler state | on the drawing node + project default | per texture | per texture | per texture, Nearest / Clamp by default | `setSmooth`, `setRepeated` | `SetTextureFilter` / `Wrap` | per texture |
| premultiplied alpha | import option + premul blend | — | flag per texture; PNGs premultiplied at load by default | not tracked (straight) | no preset | `BLEND_ALPHA_PREMULTIPLY` | import flag |

Godot's 2D-relevant `Image` set: `get_region`, `crop`, `blit_rect` / `blend_rect` (with
mask), `fill_rect`, `flip_x/y`, `rotate_90/180`, `convert`, `resize` (nearest … Lanczos),
`premultiply_alpha`, `fix_alpha_edges`, `get_used_rect`, `detect_alpha`,
`compute_image_metrics`, `save_png`. raylib adds generators (`GenImageChecked`, gradients,
noise), `ImageAlphaCrop`, `ImageColorReplace`, `ImageResizeCanvas`, `ImageDither`,
`ExportImageAsCode`, and 3D-ish operations (blur, convolution, mipmaps).

---

## 3. What the book says

Gregory, *Game Engine Architecture*, 3rd ed.:

- **§7.2.2.1 — the runtime resource manager** keeps one copy of each unique resource, manages
  lifetimes, loads composite resources with their references, runs per-type post-load
  initialisation, and handles streaming.
- **§7.2.2.5 — the registry** maps a unique id (usually the path or its hash) to the loaded
  resource. Loading on a cache miss during play causes hitches, so engines either load
  everything a level needs up front (behind a loading screen) or stream asynchronously.
- **§7.2.2.6 — lifetime classes:** global (whole game), per level, shorter (a cinematic),
  streamed. Shared resources survive level changes by reference-counting *sets*: add the new
  level's set, release the old one's, unload what fell to zero, then load what rose from zero
  (Table 7.2).
- **§7.2.2.10 — post-load initialisation:** RAM → VRAM is the unavoidable kind. Hydro Thunder
  loaded into temporary memory and discarded it once initialised — the "drop the CPU copy
  after upload" choice.
- **§7.2.1.4, §11.2.3 — the asset conditioning pipeline:** do as much as possible offline
  (convert, compress, pack) so the runtime does little.
- **§7.1.3 — asynchronous I/O:** a request queue, an I/O thread, a callback (or a semaphore to
  wait on), and priorities.
- **§11.1.2.5 — textures:** memory-saving formats (RGB565, RGBA5551), block compression (smaller
  and faster, with artefacts), addressing modes (wrap, mirror, clamp, border colour), filtering
  (nearest, bilinear, trilinear, anisotropic) and mipmaps (texel density; mostly irrelevant to
  pixel-art 2D).

For neutrino this maps onto what is already planned: "load, run, exit" today
(render_model §8.1), group release later (§8.2), and the asset system with ref-counted groups
([P3.10], `assets_design.md`).

---

## 4. Where the engines agree

1. **Two types, named conversions both ways, readback documented as a slow synchronous stall.**
   Unity's merged type is the counterexample: the forgotten `Apply()`, whole-texture uploads,
   stale CPU copies. *neutrino: already so.*
2. **Two steps, plus one-call sugar built on them.** raylib's `LoadTexture` is literally load,
   upload, unload. *neutrino: two steps only; a single picture takes three nested calls.*
3. **Upload options as a value passed per call**, never a global mutable default (cocos's
   `setDefaultAlphaPixelFormat`, swapped around plist loads, is the warning).
4. **Sampler state: a global default with a per-texture override, and a pixel-art preset**
   (nearest, no mipmaps, lossless). *neutrino: per texture; atlases default linear, textures
   nearest (open since #19).*
5. **Premultiplied alpha as a flag that travels with the data and picks the blend.** *neutrino:
   `alpha_mode` (R49).*
6. **Bounds-checked sub-rect updates.** SFML and raylib leave overflow undefined; Godot 4 and
   Unity have none at all. `SDL_UpdateTexture` takes a rect and is meant for static textures.
   *neutrino: `update` is streaming-only and whole-texture.*
7. **Check the maximum texture size and say so** (SFML `getMaximumSize`, cocos refuses).
   *neutrino: atlas pages are capped; `texture::from_image` just returns empty.*
8. **Decode on a worker thread, upload on the main thread within a per-frame budget, with
   cancellation** (cocos, libGDX, Unity, Godot). SDL's renderer is main-thread-only.
9. **Device loss: a recipe per texture** (path, kept image, regenerate function, or none) —
   libGDX's `TextureData`, cocos's `VolatileTextureMgr`. Most C/C++ libraries ignore it.
   *neutrino: decided for atlases and the painter's targets; game textures are re-created by
   their owners.*
10. **A small set of CPU operations for 2D, and no silent changes to 2D art** (Unity / Godot
    importers rescale non-power-of-two images, downscale to a max size, block-compress).
    Bleed or extrude edges when packing (libGDX TexturePacker, Godot `fix_alpha_edges`, Cocos
    Creator "fix alpha transparency artifacts"). *neutrino: `build_atlas` extrudes a 1 px
    gutter.*
11. **The path-keyed, ref-counted cache belongs to the asset layer, not to the texture**
    (Godot `ResourceLoader`, libGDX `AssetManager`, cocos `TextureCache`).

---

## 5. Proposals for neutrino

### 5.1 CPU operations (proposed)

Free functions in `video/image/`, taking and returning `image` by value (`image` is
move-only). SDL 3.4 has most of them; sdlpp is missing the wrappers for `SDL_FlipSurface`,
`SDL_ScaleSurface`, `SDL_PremultiplySurfaceAlpha`, `SDL_LoadPNG` / `SDL_SavePNG`,
`SDL_BlitSurface9Grid`, `SDL_BlitSurfaceTiled` and `SDL_ReadSurfacePixel` — those go into
lib_sdlpp first (no raw SDL in neutrino).

| Function | Does | Who has it | Underneath |
|---|---|---|---|
| `sub_image(img, rect)` | copy of a region | Godot `get_region`, raylib `ImageFromImage` | blit |
| `flip(img, flip_mode)` | mirror horizontally / vertically | Godot, SFML, raylib, ClanLib | `SDL_FlipSurface` |
| `rotate_90(img, turns)` | quarter turns | Godot, raylib | `surface::rotate` (exists) |
| `scale(img, dim, texture_filter)` | nearest / linear / pixel-art resize | Godot, raylib, libGDX | `SDL_ScaleSurface` |
| `premultiply(img)` | straight → premultiplied | Godot, cocos, raylib, ClanLib | `SDL_PremultiplySurfaceAlpha` |
| `key_to_alpha(img, color)` | a colour becomes alpha 0 (RGBA out) | SFML `createMaskFromColor`, raylib `ImageColorReplace` | conversion + loop |
| `merge_alpha(img, alpha_img)` | take alpha from a second image | raylib `ImageAlphaMask`, cocos ETC1 alpha file; **Luxor writes it by hand** | loop |
| `used_rect(img, threshold)` | the rectangle holding visible pixels | Godot `get_used_rect`, raylib `GetImageAlphaBorder` | loop |
| `save_png(img, path)` / `encode_png(img)` | write PNG | everyone | `SDL_SavePNG` |

Lower priority: `detect_alpha` (opaque / 1-bit / blended — would let an opaque picture draw
without blending), image comparison for golden tests (Godot `compute_image_metrics`; our
tests compare pixels by hand), placeholder generators (solid, checkerboard), 9-grid and
tiled blits.

Left out on purpose: arbitrary-angle rotation, blur and convolution, colour effects,
dithering, mipmaps, compression — tool or 3D territory. raylib's breadth suits a C library
without a pipeline; neutrino's games use a handful.

### 5.2 One-call front doors

**Done 2026-12-04: `load_picture`**, in `video/atlas/picture_loader.hh` (tests:
`test/video/test_load_picture.cc`).
- `load_picture(path | bytes, atlas_texture_format, texture_filter) → atlas_address`
  is `register_atlas(build_atlas(load_image(…)), format, filter)`, the render demo's three nested
  calls in one.
- It returns picture 0 of a new atlas, drawn with `draw_picture`. Its atlas is `.atlas`, for
  `picture_size` and `unregister_atlas`.
- The filter defaults to linear, like every atlas.
- Failure: it throws, as `load_image` does. An image larger than the maximum texture size fails
  `build_atlas`'s ENFORCE.
- It caches nothing: each call uploads a new atlas.
- It survives a device reset with no work, because the registry keeps atlas pages.
- It is not in `image/`. Its signature and body need `atlas/` and `texture/`, and `image/` sits
  below both, so `video_layers` would refuse it there. `load_image`'s doc comments point to it.

**Still proposed: `load_texture(path | bytes, options) → texture`.** It would be `load_image` +
`texture::from_image`, for a game that wants to own one texture (to `update` it, or bind it as a
source for its own geometry). Its owner re-creates it after a device reset, as decided. It can
wait for a user.

### 5.3 The texture stage (proposed)

1. **Sub-rect updates for fixed textures:** `update(const image&, point at)` and
   `update(const image&, rect src, point at)`, checked with ENFORCE (the region must fit, the
   format must convert). Uses: a minimap, growing a glyph atlas (font_plan FM4 step 2), a
   runtime packer.
2. **One options value per upload:** `texture_options {filter, format override, …}` given to
   `from_image` / `create` / the front doors, instead of `set_filter` afterwards. This matches
   `register_atlas(atlas, format, filter)`.
3. **A maximum-size check** in `from_image` / `create`: fail with the requested size and the
   renderer's limit (`get_max_texture_size()` already exists), not a silent `nullopt`.
4. **Fringes on linear-filtered pictures.** Straight-alpha pixels with alpha 0 still carry a
   colour, and bilinear filtering blends it in at edges (dark halos). Options:
   - (a) premultiply at upload — the texture's `alpha_mode` becomes premultiplied, and R49 already
     picks the right blend;
   - (b) bleed the edge colour into transparent pixels (`fix_alpha_edges`);
   - (c) nothing, and recommend nearest for pixel art.
   
   Recommendation: (a) as an option of the upload, because R49 makes it free at draw time.
5. **Palettised textures (SDL 3.4).** `SDL_SetTexturePalette` (sdlpp wraps it) gives INDEX8
   textures that share one palette. Palette cycling and fades then run on the GPU without
   re-uploading pixels — exactly what RM9 (palette animation) and O11 (the palette handle)
   ask for. Worth a spike before RM9 is designed further. *Spike done 2026-12-26;* results
   and the decisions that followed are in `render_model.md` §6.2.
6. **Wrap / address mode (SDL 3.4).** `SDL_SetRenderTextureAddressMode` is renderer state for
   geometry draws, not texture state. In neutrino it would be painter state or a `quad_params`
   field (tiled backgrounds). There is no user yet, so defer it.
7. **Readback** stays synchronous (`to_image`, `screenshot`). Document both as slow, and keep
   them off the frame path. SDL's renderer has no asynchronous readback.

### 5.4 Lifetime, caching, async (later: P3.10 / `atlas_cache`)

- A cache keyed by path, with reference-counted groups (the book's level sets, libGDX's
  dependencies, Godot's cache modes). It belongs to `atlas_cache` (sprite plan M5) and the
  asset system (P3.10), not to `texture`.
- Asynchronous loading: decode and `build_atlas` on a worker, upload on the main thread within
  a per-frame budget, with progress and cancellation. Check first that `build_atlas` is safe
  off the main thread (it reads `service_locator::get_max_texture_size()`; `atlas_id`
  minting must be thread-safe).
- No implicit loading on a cache miss during play (book §7.2.2.5).

### 5.5 What to avoid

- A merged CPU + GPU object with hidden dirty state (Unity's `Apply()`).
- Global mutable upload defaults (cocos).
- Unchecked updates and pixel access (SFML, raylib).
- Silent rescaling or compression of 2D art (Unity and Godot importers, Unity's `PackTextures`
  shrinking its inputs).
- A format that travels with every image, with each operation round-tripping through RGBA
  (raylib). Better: two canonical CPU formats, RGBA (`ABGR8888`) and INDEX8.
- CPU analysis of GPU textures (ClanLib reads textures back to find alpha-clipped frames):
  analyse the image before upload.
- Raw pointers from sprites to textures (SFML's "white square"). neutrino already uses ids and
  addresses.

---

## 6. Questions to decide

1. Which CPU operations of §5.1 to add, and in what order (lib_sdlpp wrappers first).
2. `load_texture` (`load_picture` is done; it throws on failure).
3. Sub-rect `update` for fixed textures.
4. `texture_options` at upload instead of `set_filter` afterwards.
5. Linear-filtering fringes: premultiply at upload, bleed, or leave it.
6. A palettised-texture spike for RM9. Done 2026-12-26 (`render_model.md` §6.2).
7. Canonical CPU formats (RGBA + INDEX8) as a rule for loaders and operations.

---

## 7. Sources

- Gregory, *Game Engine Architecture*, 3rd ed., CRC Press 2018: §7.1.3, §7.2.1.4,
  §7.2.2.1–7.2.2.10, §11.1.2.5, §11.2.3.
- Godot:
  - class reference: [Image](https://docs.godotengine.org/en/stable/classes/class_image.html), [ImageTexture](https://docs.godotengine.org/en/stable/classes/class_imagetexture.html), [Texture2D](https://docs.godotengine.org/en/stable/classes/class_texture2d.html), [ResourceLoader](https://docs.godotengine.org/en/stable/classes/class_resourceloader.html), [AtlasTexture](https://docs.godotengine.org/en/stable/classes/class_atlastexture.html);
  - manual: [importing images](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/importing_images.html), [runtime file loading](https://docs.godotengine.org/en/stable/tutorials/io/runtime_file_loading_and_saving.html), [thread-safe APIs](https://docs.godotengine.org/en/stable/tutorials/performance/thread_safe_apis.html);
  - source: [image_texture.cpp](https://github.com/godotengine/godot/blob/master/scene/resources/image_texture.cpp).
- Unity (scripting reference, `https://docs.unity.com/en-us/engine/current/script-reference/unityengine/`): `texture2d`, `texture2d/apply`, `texture/isreadable`, `imageconversion/loadimage`, `texture2d/readpixels`, `rendering/asyncgpureadback`, `rendertexture`, `texture2d/packtextures`, `systeminfo/maxtexturesize`; [Addressables](https://docs.unity3d.com/Packages/com.unity.addressables@1.25/manual/AddressableAssetsOverview.html).
- cocos2d-x v4 sources (`https://github.com/cocos2d/cocos2d-x/blob/v4/cocos/`): `platform/CCImage.h`, `renderer/CCTexture2D.h`, `renderer/CCTextureCache.cpp`, `2d/CCRenderTexture.h`, `2d/CCSpriteFrameCache.cpp`; Cocos Creator: [texture](https://docs.cocos.com/creator/3.8/manual/en/asset/texture.html), [release manager](https://docs.cocos.com/creator/manual/en/asset/release-manager.html), [dynamic atlas](https://docs.cocos.com/creator/3.8/manual/en/advanced-topics/dynamic-atlas.html).
- libGDX:
  - wiki: [pixmaps](https://libgdx.com/wiki/graphics/2d/pixmaps), [asset manager](https://libgdx.com/wiki/managing-your-assets), [texture packer](https://libgdx.com/wiki/tools/texture-packer), [threading](https://libgdx.com/wiki/app/threading);
  - sources (`https://github.com/libgdx/libgdx/blob/master/gdx/src/com/badlogic/gdx/`): `graphics/Texture.java`, `graphics/TextureData.java`, `graphics/Pixmap.java`, `graphics/g2d/PixmapPacker.java`, `assets/loaders/TextureLoader.java`.
- SFML 3:
  - docs: [Image](https://www.sfml-dev.org/documentation/3.0.0/classsf_1_1Image.html), [Texture](https://www.sfml-dev.org/documentation/3.0.0/classsf_1_1Texture.html), [Sprite](https://www.sfml-dev.org/documentation/3.0.0/classsf_1_1Sprite.html);
  - source: [Texture.cpp](https://github.com/SFML/SFML/blob/master/src/SFML/Graphics/Texture.cpp).
- raylib sources: [raylib.h](https://github.com/raysan5/raylib/blob/master/src/raylib.h), [rtextures.c](https://github.com/raysan5/raylib/blob/master/src/rtextures.c), [rcore_android.c](https://github.com/raysan5/raylib/blob/master/src/platforms/rcore_android.c).
- ClanLib sources (`https://github.com/sphair/ClanLib/blob/master/Sources/`): `API/Display/Image/pixel_buffer.h`, `API/Display/Render/texture_2d.h`, `API/Display/Image/image_import_description.h`, `API/Display/Image/pixel_converter.h`, `API/Display/2D/texture_group.h`.
- SDL 3.4 headers in `cmake-build-debug/_deps/sdl3-src/include/SDL3/` (`SDL_surface.h`, `SDL_render.h`); [SDL_EventType](https://wiki.libsdl.org/SDL3/SDL_EventType).
