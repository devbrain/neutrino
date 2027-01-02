---
sidebar_position: 2
title: Scenes
description: The scene stack, lifecycle hooks, what a scene does to the scenes below it, and how transitions are applied.
---

# Scenes

A scene is one screen of your game: a menu, the gameplay, a pause overlay. The engine keeps them in
a **stack**, and each frame it dispatches updates and drawing to some slice of that stack.

You implement [`base_scene`](pathname:///api/). Two members are pure virtual, so the
compiler makes you supply them:

```cpp
class my_scene : public neutrino::base_scene {
  public:
    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render() override;
};
```

Everything else has a default, so override only what you need:

- `flags()` returns `hides_below | pauses_below`: a full screen (see below).
- `handle_event(ev)` ignores raw events.
- The lifecycle hooks — `on_enter`, `on_exit`, `on_pause`, `on_resume`, `on_resize` — do nothing.

See [Tutorial Step 1: A window and an empty scene](../tutorial/step-01-window-and-scene.md) for a working
minimal scene implementation.

## Full screen or overlay: `scene_flags`

`flags()` is the single most consequential thing a scene declares: what it does to the scenes
beneath it. The bits are independent; the scene carrying them is always updated and drawn itself.

| Flag | The scenes below |
|---|---|
| `hides_below` | are not drawn: this scene covers the display |
| `pauses_below` | are not updated: each gets `on_pause` when it stops being updated and `on_resume` when it starts again |
| `passes_input` | see the live input and events after this scene: input runs from the top down through such scenes |
| `none` | keep updating and are drawn: an overlay |

The default, `hides_below | pauses_below`, is a full screen. Override `flags()` for the rest:

```cpp
// A pause menu: the game stays visible but stops.
neutrino::scene_flags flags() const override { return neutrino::scene_flags::pauses_below; }

// A loading spinner: what is below keeps running and drawing; its async work completes.
neutrino::scene_flags flags() const override { return neutrino::scene_flags::none; }
```

Each frame the engine draws from the topmost scene with `hides_below` upward, and updates from the
topmost scene with `pauses_below` upward.

```text
stack (top last)     flags                         updated?   drawn?   gets input?
──────────────────────────────────────────────────────────────────────────────────
main_menu            hides_below | pauses_below    no         no       no
gameplay             hides_below | pauses_below    yes        yes      no
spinner_overlay      none                          yes        yes      yes   ← top
```

`gameplay` is below an overlay, so it still runs — that is the entire point of an overlay. A
spinner shown over a loading screen must not freeze the work it is waiting on.

A scene's flags are fixed while it is on the stack: they are read when it is pushed, replaced or
pinned, and a scene whose `flags()` later returns something else fails. A scene that needs other
flags is another scene. A console, for example, is pinned while it is open (`pauses_below`, so it
freezes the game and takes the keyboard) and toggled by a `global_action` (see the input page),
which fires even under a pausing scene.

## Input runs from the top down

Updating and input are deliberately *not* the same question.

Live input and raw events go to the top scene, and on down through scenes with `passes_input`,
stopping at the first scene without it — and never reaching a scene paused by `pauses_below`.
Every other scene that is updated receives a **neutral input snapshot**: nothing held, nothing
pressed, pointer off-screen.

Without this, a background scene would react to clicks *through* a modal — the player dismisses a
dialog and the button behind it also fires. Because covered scenes get a genuinely empty snapshot
rather than being skipped, they need no "am I on top?" checks: code that steers from the pointer
simply sees `on_screen == false` and does nothing.

:::tip[This is why `pointer_state::on_screen` exists]

A scene that moves something to follow the pointer **must** check `on_screen` before acting on the
position. It is false both when the cursor is outside the window and when the scene is covered.
Acting on the position regardless snaps your object to a meaningless coordinate.
:::

## How scenes are drawn

A scene is a logical part of the game, and the engine draws each visible one as it is over
the scenes below, bottom to top. Its flags alone decide how: a scene with `hides_below` is
a plain copy, an overlay is blended over what is below. A full screen costs little: a
full-screen scene at the bottom that declares no layers draws straight into the window, and
one with layers is combined onto its picture, which is copied into the window once.

- **An overlay is isolated.** It is drawn on its own, then blended over the scenes below, so
  what it draws translucent lets them show through, and where it draws nothing they show
  as they are. To cover what is below, draw opaque colour. Its `mul` or `mod` draws see only
  the overlay's own pixels; to dim the scenes below, draw a translucent rectangle.
- **Fades, shakes and transitions are the scene's layers' business**, not settings on the
  scene: a pause menu fades in by fading its layer, `style_of(m_menu).opacity = t`. See
  [Layers: the style](./drawing/layers.md#the-style).

## Lifecycle

| Hook | Fires when |
|---|---|
| `on_enter` | The scene has been added to the stack |
| `on_exit` | The scene is being removed |
| `on_pause` | The scene stopped being updated: a scene above it with `pauses_below` was pushed, replaced in or pinned, or a [transition](#through-a-transition) holds it. A scene that enters under one, or through a transition, gets it right after `on_enter`; one a pop uncovers through a transition gets it then, unless it is paused already |
| `on_resume` | The scene is updated again: no scene above it has `pauses_below` any more, and no transition holds it |
| `on_resize` | The scene becomes the top scene; and, while it is the top or the pinned scene, whenever the render space changes |

### Pause and resume are for mode changes, not overlays

Pushing or popping a scene without `pauses_below` does not fire `on_pause` / `on_resume` on the
scene below.

This looks like an inconsistency and is a deliberate choice. Refresh logic naturally hangs off
`on_resume` — "I was away, re-sync my state." If dismissing a spinner fired `on_resume`, every
overlay dismissal would kick off a fresh background sync, including while the first one was still
in flight. An overlay is not a mode change; the scene below never stopped running.

### `on_resize` fires on activation too

You do not need to poll the render size. A scene is told its size when it becomes active and again
whenever the render space changes, so laying out in `on_resize` and caching the result is the
intended pattern. A scene under the top one, even one still drawn under an overlay, is not told
of a change: it gets the size when it is the top again. The pinned scene is told every time.

## Transitions

```cpp
neutrino::push_scene(std::make_unique<pause_scene>());
neutrino::pop_scene();
neutrino::replace_scene(std::make_unique<game_over_scene>());
```

These are free functions because the application is effectively a singleton.

A scene can also be **pinned** above the stack — a console, an FPS counter:
`neutrino::pin_scene(std::make_unique<console_scene>())`, and `unpin_scene()` to drop it. Push,
pop and replace act on the stack below it; otherwise the pinned scene is the topmost one, drawn
and updated last.

**They are queued, not immediate.** Each posts a request to the SDL event queue, applied on the
next event pump. That is what makes them safe to call from inside a scene callback — including from
the scene being replaced. A scene can call `pop_scene()` on itself from `fixed_update` without
destroying the object it is currently executing in.

The consequence to remember: **the stack does not change on the line you call it.** Code after a
`push_scene()` still runs in the current scene, and the pushed scene's `on_enter` has not happened
yet.

### Through a transition

`push_scene`, `pop_scene` and `replace_scene` also take a transition, drawn over the new scene
until it ends:

```cpp
#include <neutrino/scene/builtin_transitions.hh>

neutrino::replace_scene(std::make_unique<level_scene>(), neutrino::melt{.seed = 7});
neutrino::pop_scene(neutrino::crossfade{.duration = neutrino::sim_duration{0.3f}});
neutrino::push_scene(std::make_unique<map_scene>(),
                     neutrino::slide{.direction = neutrino::transition_direction::up});
```

- **The old picture is the window's last frame** before the change, the pinned scene excepted:
  at the change the visible scenes are drawn again into a texture of the window's size, and the
  window's pixels in the render area are kept, on the window's pixel grid, so the picture
  lands where it was on every renderer. Where the render area reaches past the window (an
  overscan, an integer scale on a smaller window), the picture holds nothing, and a slide or
  a melt that moves that part into view shows the new scene there. It is freed when the
  transition ends.
- **A translucent clear shows darker in the old picture.** The texture the scenes are drawn
  again into is premultiplied, as every target is, while the window holds colour as it is
  drawn. A bottom scene that clears to a translucent colour is stored there times its alpha,
  so wherever that clear shows, the transition's first frame is darker than the window was.
  `screenshot()` shows it as the window does. This is a known limit; an opaque clear avoids
  it.
- **The change is made at once.** A replaced or popped scene gets `on_exit` as without a
  transition; only its picture stays. The new scene — pushed, replacing, or uncovered by a
  pop — is drawn every frame under the transition, but **held**: no `fixed_update()` and no
  input. It gets `on_pause` at the change — a pushed or replacing scene right after
  `on_enter`; one a pop uncovers stays paused if it was — and `on_resume` when the transition
  ends, and is updated from the next step, as Doom's game starts when its melt has finished.
- **A change while one runs ends it first.** The new change's old picture is the screen as it
  shows then, the running transition included. Nothing queues and nothing is refused. A
  change that leaves no scene drops its transition.
- **The pinned scene** takes no part: `pin_scene` and `unpin_scene` take no transition, and the
  pinned scene is drawn above a running one.

| Built-in | Fields (defaults) | What it does |
|---|---|---|
| `crossfade` | `duration` (0.5 s) | the old picture fades out over the new scene |
| `fade_through` | `duration` (1 s), `color` (black) | the old picture fades to the colour in the first half; the colour fades to the new scene in the second |
| `wipe` | `duration` (0.5 s), `direction` (left) | an edge moving in the direction uncovers the new scene |
| `slide` | `duration` (0.5 s), `direction` (left) | the whole old picture slides out in the direction |
| `melt` | `columns` (160), `speed` (1), `seed` (0) | Doom's: columns that fall after random delays, each within one step of its neighbour's; the same seed falls the same way on every platform |

The timed ones are linear in time, summed from the fixed steps, and end at the step nearest
their duration. Each
built-in checks its fields when it is given — a duration not finite or below 0, a speed not
above 0, `columns` outside 1 to 4096, a `fade_through` colour that is not opaque, a direction not
one of the four — and a check
that fails throws, which ends the application. A game's own transition is any movable type with
`update(sim_duration)`, `draw(const transition_frame&) const` and `finished() const`; it draws
the old picture, or parts of it, with `transition_frame::draw_old`. Drawing [part
16](../tutorial/drawing/16-layer-effects-and-transitions.md) switches two scenes through each
built-in.

## A scene that throws ends the application

An exception from any call into a scene ends the application: `on_enter`, `on_exit`, `on_pause`,
`on_resume`, `on_resize`, `handle_event`, `fixed_update`, `render` and its compositor, and a
scene whose `flags()` changed while it is on the stack. The engine logs which call threw and lets
the exception reach SDL, which ends the application with `SDL_APP_FAILURE`, in order: every
scene's `on_exit`, then the application's `teardown()`. A `global_action` callback that throws
does the same.

Nothing is rolled back or dropped to keep a broken game running: a throw is a bug, and carrying on
past it hides it. A failure the game expects, such as a missing save file, is the scene's to
catch and handle.

**At shutdown, every scene exits.** The application is ending already, so there a throwing
`on_exit` is logged and the other scenes still exit: one scene failing to exit cannot strand the
rest. This matters more than it looks: the application's `teardown()` runs immediately after and
may release assets the scenes were using, so a scene surviving shutdown would be holding freed
resources. A scene whose `on_enter` threw is on the stack, so it gets `on_exit` here too.

## Worked shape

```cpp
class gameplay_scene : public neutrino::base_scene {
  public:
    void on_enter() override {
        m_level.load();                 // a throw here ends the application
    }

    void on_exit() override {
        m_level.clear();                // release what this scene owns, not what it borrowed
    }

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        if (in.pointer().on_screen) {   // false when covered or off-window
            m_player.aim_at(in.pointer().render);
        }
        m_world.step(dt);
    }

    void render() override {
        m_level.draw();
    }

    // handle_event() and flags() keep their defaults: continuous input is read
    // from the snapshot in fixed_update, and a gameplay scene is a full screen.
};
```

With the default application hooks, `fixed_update()` receives a snapshot containing both
held state and button edges, while `handle_event()` receives raw event payloads such as text
input. The application can replace the event route through `event()`.
See [Input](./input.md) for the hook boundaries and substep delivery rules.

## Common pitfalls

- **Expecting immediate stack changes:** Calling `push_scene()` or `pop_scene()` queues an event;
  it does *not* switch scenes on that exact line of code. Never write code that assumes the stack
  has changed before the current callback finishes.
- **Dropping `hides_below` on full screens:** If your gameplay or title scene's `flags()` leaves it
  out, the engine keeps drawing whatever scene is underneath — and without `pauses_below`, keeps
  updating it — burning CPU/GPU cycles.
- **Polling window dimensions in `render()`:** Laying out your HUD or UI every frame is wasteful. Override
  `on_resize(neutrino::dim size)` instead, which fires whenever the scene becomes active and, while it is the
  top or the pinned scene, whenever the render size changes.

## Next

[Input](./input.md) — the frame snapshot, why edges and held state are different things, and the
two coordinate spaces a pointer position can be in.
