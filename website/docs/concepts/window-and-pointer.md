---
sidebar_position: 5
title: The window and the mouse pointer
description: Fullscreen, window size, title and icon while the game runs, focus, frame rate and closing, and what the mouse pointer looks like — hidden, the system's arrow, a picture or an animation.
---

# The window and the mouse pointer

The window is the engine's. `application_config` gives it a title, a size and a fullscreen state
at startup; after that a game changes it with a few free functions in `<neutrino/window.hh>`,
asks them whether the window has the focus and how many frames a second it shows, and chooses
what the mouse pointer looks like with those in `<neutrino/input/mouse_pointer.hh>`. Both
headers come with `<neutrino/neutrino.hh>`. When the player closes the window, the engine asks
the game first: [closing](#closing).

There is no window object to hold. The calls below are all a game has, which keeps the engine's
own bookkeeping (the render size, the scenes' `on_resize`, the pointer's scale) in step with
every change.

## When the calls work

- **While an application runs:** from `ready()` until `teardown()`, scene callbacks and
  `global_action` callbacks included. A call before or after that throws.
- **On the main thread**, except `toggle_fullscreen()`, which any thread may call.
- **A refusal is not an error.** When the window system refuses a change (a size it will not
  give, an icon it cannot show, a pointer it cannot make), the engine logs it and the game goes on
  as before. A refused title or icon changes nothing the game draws.
- **A wrong argument is.** An empty size, an image with no pixels, an `atlas_address` that is
  not a picture of an uploaded atlas, or a sprite whose frames differ in size is the game's bug,
  and the call throws.

## Fullscreen

```cpp
neutrino::toggle_fullscreen();                 // applied at the start of the next cycle
const bool full = neutrino::is_fullscreen();   // the window system's answer, now
```

`toggle_fullscreen()` is **deferred**, as scene changes are: the switch is made at the start of
the next cycle, while events are handled, and the resize that follows reaches the active scene's
`on_resize` like any other. A switch made in the middle of a frame could change the renderer's
view while the frame is being drawn; deferring it keeps every frame drawn in one size.

It flips the state the window is in or is being switched to:

- Two toggles in one cycle cancel each other.
- On window systems that switch asynchronously (Wayland, macOS), a toggle made before the
  previous switch completed still reverses it.
- A switch made by something else, such as the window manager, is followed: the next toggle
  flips the state the window is in.
- A failure is logged when the toggle is applied.

`is_fullscreen()` asks the window system, so after a toggle it changes once the toggle is
applied and, on an asynchronous system, once the switch completes. An `application` subclass has
the same two calls as members.

The engine binds no key to it. A game binds one as a [global action](./input.md#global-actions),
which fires even while a pausing scene or a console has the keyboard:

```cpp
class my_game final : public neutrino::application {
    neutrino::global_action m_fullscreen{
        "Fullscreen",
        {neutrino::mods::alt + neutrino::key::return_key, neutrino::mods::alt + neutrino::key::kp_enter},
        [] { neutrino::toggle_fullscreen(); }};
    // ...
};
```

To start in fullscreen, set `application_config::fullscreen = true`; a Simplex program calls
`set_fullscreen(true)` before startup.

## Size

```cpp
const neutrino::dim size = neutrino::window_size();         // the client area, in window coordinates
const neutrino::dim pixels = neutrino::window_pixel_size(); // the drawable, in pixels
neutrino::set_window_size(neutrino::dim{1280, 720});        // a request
```

`window_size()` is the client area in **window coordinates**, the unit of
`application_config::width` and `height` and of mouse events. On a high-density display the
drawable has more pixels than that: `window_pixel_size()` is the drawable in pixels, what a
screenshot of the window holds. With a logical size the game draws in its own canvas:
`render_size()` is what scenes draw in, and what `on_resize` reports.
[Window and renderer coordinates](./window-and-renderer-coordinates.md) explains how the three
relate. When the window system cannot tell a size, `window_size()` and `window_pixel_size()`
log it and return `{0, 0}`.

`set_window_size()` asks for a client area of that size, in window coordinates. It is a request:

- Some window systems apply it later, and `window_size()` changes then.
- Some keep the window within the desktop, or refuse.
- It does nothing while the window is fullscreen or maximised.

A size that changes reaches `on_resize` like any other resize, so a scene that lays itself out
there needs nothing else. Both sides must be positive.

## Title and icon

```cpp
neutrino::set_window_title("Level 2: The Caves");                 // UTF-8
neutrino::set_window_icon(neutrino::load_image(neutrino::program_folder() / "assets" / "icon.png"));
```

The window system keeps a copy of the icon, so the `image` can go once the call returns. Some
have no window icons (Wayland without the toplevel-icon protocol, SDL's dummy video driver); the
refusal is logged.

## Focus and frame rate

```cpp
const bool focused = neutrino::is_window_focused();   // has the window the keyboard focus?
const float fps = neutrino::frame_rate();             // frames the window showed a second
```

`is_window_focused()` is as the window system last reported it: true from when it gives the
window the focus until it takes it away. A game that pauses while the player is in another window checks it.
When the window loses the focus, the keys and mouse buttons held read as up in the snapshot.

`frame_rate()` is counted over each second the application has run, and is 0 during its first
second. The engine does not show it; a game that wants it in the title bar puts it there:

```cpp
neutrino::set_window_title(std::format("Sky Duel ({:.0f} fps)", neutrino::frame_rate()));
```

What sets the frame rate is in [the frame](./the-frame.md#how-often-frames-come).

## Closing

The window's close button, or the system, asks the program to quit: SDL's quit request, which a
`SIGINT` or a `SIGTERM` also sends. The engine asks the application first, with
`on_close_requested()`. True quits; false goes on running — to ask "save first?", say. The
default is true.

```cpp
class my_game final : public neutrino::application {
  protected:
    bool on_close_requested() override {
        if (!m_unsaved) {
            return true;                       // close now
        }
        m_asking = true;                       // the game asks, and calls quit() on a yes
        return false;
    }
    // ...
};
```

It is not asked when the program ends itself: `quit()`, or a scene stack left empty. An
exception from it ends the application, as one from `event()` does.

A Simplex program has the same hook, answered as olcPixelGameEngine's `OnUserDestroy` is. It is
asked between `on_create()` and the end, not when `on_update()` returns false. It draws nothing:
a question to the player is drawn in `on_update()`. See [Simplex: closing](./simplex.md#closing).

## The mouse pointer

The pointer is the operating system's. It is drawn over the window with no layer and no frame of
lag, so unlike a picture a scene draws at `in.pointer().render`, it never trails behind the
mouse. It is not a scene's either: what one call sets stays set, whichever scene is on top,
until another call changes it.

Where the pointer *is* comes with the [input snapshot](./input.md#pointer-position-two-spaces).
What it looks like is set here.

### Shown or hidden

```cpp
neutrino::set_mouse_pointer_visible(false);           // hide it over the window
const bool shown = neutrino::is_mouse_pointer_visible();
```

Hiding it is the game's choice: it is shown until the game asks otherwise.

### Its picture

Four calls choose it:

| Call | The pointer | Its hotspot |
|---|---|---|
| `set_mouse_pointer(const image& picture, anchor hotspot = anchor::top_left)` | an image | `hotspot`: a fraction of its size or a pixel, as `quad_params::pivot` |
| `set_mouse_pointer(atlas_address picture)` | a picture of an uploaded atlas | the picture's pivot, as `draw_picture()` holds it |
| `set_mouse_pointer(sprite_id pointer)` | a sprite's frames: still or animated | the frames' pivot |
| `reset_mouse_pointer()` | the system's arrow again, as before any `set_mouse_pointer()` | |

The **hotspot** is the pixel that lies over the mouse position: the tip of an arrow, the centre
of a crosshair. A hotspot given outside an image moves to its nearest edge.

The engine **keeps a copy** of the pixels. An atlas picture or a sprite's frames are read from
their atlas when the call is made, so drawing them later changes nothing, and the image, the
sprite or the atlas can go once the call returns.

An image's pixels are taken **as they are**. A colour or alpha modulation set on the image, the
kind a CPU blit applies, is not taken, just as `texture::from_image()` does not take it: tint
the pixels themselves to get a tinted pointer.

A **sprite** plays as it does when drawn: each frame for its duration, from the start again when
it loops, and on its last frame for good when it plays once. A still is a fixed pointer. The
window system plays the animation on its own clock, which keeps running while the scenes are
paused. The durations are rounded to milliseconds (Windows rounds them again, to sixtieths of a
second), and a window system that cannot animate pointers shows the first frame. Its frames must
all be the same size and have the same pivot, because the window system holds a pointer by one
hotspot.

```cpp
using namespace std::chrono_literals;

class editor_scene final : public neutrino::base_scene {
    // pointers.png: 12 x 12 cells; each held by the pixel at (1, 1), the arrow's tip.
    neutrino::atlas m_pointers = neutrino::atlas::create(
        neutrino::build_atlas(neutrino::slice_grid(
            neutrino::load_image(neutrino::program_folder() / "assets" / "pointers.png"),
            {.cell = {12, 12}}, neutrino::anchor::pixel(1, 1))),
        neutrino::atlas_texture_format::rgba, neutrino::texture_filter::nearest);
    // Cells 1 to 4: an hourglass turning, 100 ms a frame.
    neutrino::sprite m_busy = neutrino::sprite::create(m_pointers.address(1), 4, 100ms,
                                                       neutrino::sprite_loop::loop);

    void on_enter() override {
        neutrino::set_mouse_pointer(m_pointers.address(0));   // the arrow
    }

    void start_saving() {
        neutrino::set_mouse_pointer(m_busy);                  // animated by the window system
    }
    // ...
};
```

### Its size

Pointer pictures are in **render pixels**, as the game's art is. The engine scales them to the
window with nearest-neighbour filtering, by the window coordinates one render pixel spans,
rounded to a whole number and at least 1. It makes the pointer again when that number changes:
after a resize, a fullscreen switch, or a move to a display of another density. An animated
pointer goes on from the frame it is on.

With a 320 × 180 logical canvas in a 1280 × 720 window, one render pixel spans 4 window
coordinates, so a 12 × 12 pointer shows 48 × 48. Without a logical size, and without
`high_pixel_density`, a render pixel is one window coordinate and the pointer shows at its own
size. The scaled picture is in window coordinates; on a high-density display the window system
may scale it again.

## Next

- [Window and renderer coordinates](./window-and-renderer-coordinates.md) — window coordinates,
  drawable pixels and the logical canvas.
- [Input](./input.md) — where the pointer is, in the frame's snapshot.
