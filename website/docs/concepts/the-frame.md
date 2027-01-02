---
sidebar_position: 1
title: The frame
description: One clock for the simulation, rendering as an event, why your update sees a constant dt, and random numbers a run can replay.
---

# The frame

Neutrino's default scene scheduler advances simulation in fixed time steps. A scene's
`fixed_update` receives a **constant** `dt` and may run zero, one, or several times per frame.
Rendering follows the updates and draws the latest state.

Once per frame the application captures a fresh input snapshot and runs the scheduler
described here with the elapsed seconds. Every application runs it. Simplex's
`on_update(dt, input)` does not run on it: it runs once per frame with the frame's elapsed
seconds, as olcPixelGameEngine's `OnUserUpdate` does. See [Input](./input.md#where-input-is-delivered).

## Why not just use the frame delta?

Passing the real elapsed time straight into your logic is simpler, and it is what most small games
start with. It breaks in three ways that compound:

- **Physics stops being reproducible.** The same input on a 144 Hz machine and a 60 Hz machine
  produces different trajectories, because the integration steps differ. Bugs become unreproducible.
- **A stall becomes a teleport.** One long frame — a shader compile, the window being dragged,
  a breakpoint — hands your simulation a `dt` of half a second. Fast-moving bodies jump straight
  through walls that a smaller step would have caught.
- **Tuning stops transferring.** Jump heights and acceleration values found on one machine feel
  wrong on another.

A fixed step keeps the integration interval consistent; only the number of steps per frame
varies. This makes simulation easier to tune and reproduce, but reproducibility still depends
on the initial state, input sequence, randomness, and the simulation's numerical behavior; see
[random numbers and replay](#random-numbers-and-replay).

## The loop

Each frame, the scheduler adds elapsed time to an accumulator, then drains it
in whole ticks. Before it, the [global actions](./input.md#global-actions) fire and take the
presses they fire on out of the snapshot, and a Simplex program's `on_update()` runs. In this
simplified pseudocode, `input` is the frame snapshot, and `kept` the edges of earlier frames
that ran no step:

```text
input = input without the presses the global actions fired on
simplex_on_update(frame_delta, input)      # a Simplex program only: once, not clamped

accumulator += min(frame_delta, max_frame)
steps = 0

while accumulator >= period and steps < max_substeps:
    step_input = kept + input if steps == 0 else input.without_edges()
    fixed_update(period, step_input)
    accumulator -= period
    steps += 1

kept = edges of (kept + input) if steps == 0 else nothing   # for the next step that runs

if steps == max_substeps and accumulator >= period:
    accumulator = 0

render()
```

A remainder smaller than one tick carries into the next frame. The frame-delta clamp and
substep cap deliberately discard excess time during stalls, as described below.

```mermaid
flowchart TD
    Start(["Display Frame Begins"]) --> Sample["Measure frame_delta"]
    Sample --> Global["Global actions fire<br/>Simplex: on_update(frame_delta, in)"]
    Global --> Clamp["Clamp: min(frame_delta, max_frame)"]
    Clamp --> Accum["accumulator += clamped_delta"]
    Accum --> Check{"accumulator >= period<br/>and steps < max_substeps?"}
    
    Check -- Yes --> Substep{"steps == 0?"}
    Substep -- Yes --> FullIn["fixed_update(period, kept + in)<br/>Edges intact (pressed/released)"]
    Substep -- No --> StripIn["fixed_update(period, in.without_edges())<br/>Held state only"]
    FullIn --> Drain["accumulator -= period<br/>steps += 1"]
    StripIn --> Drain
    Drain --> Check
    
    Check -- No --> NoStep{"steps == 0?"}
    NoStep -- Yes --> Keep["kept += edges of in<br/>For the next step that runs"]
    NoStep -- No --> CapCheck{"Hit max_substeps<br/>with time still owed?"}
    Keep --> Render
    CapCheck -- "Yes (Stall)" --> Drop["Discard backlog: accumulator = 0<br/>Prevents spiral of death"]
    CapCheck -- "No" --> Render["render()<br/>Draw latest committed state"]
    Drop --> Render
    Render --> Present(["Present to Display"])
```

See [Tutorial Step 1: A window and an empty scene](../tutorial/step-01-window-and-scene.md) to see this
loop running in a minimal application.

## Configuring it

```cpp
neutrino::application_config cfg;
cfg.fixed.period = neutrino::sim_duration{1.0f / 60.0f};  // 60 Hz simulation
cfg.fixed.max_substeps = 5;
cfg.fixed.max_frame = neutrino::sim_duration{0.25f};
```

| Field | Default | What it controls |
|---|---|---|
| `period` | 1/120 s | The simulation tick. Every `fixed_update` receives exactly this `dt` |
| `max_substeps` | 5 | Most ticks one frame may run, capping catch-up after a stall |
| `max_frame` | 0.25 s | Clamp applied to the frame delta before it reaches the accumulator |

All three are validated once at construction. A non-positive or non-finite value is rejected there
rather than silently producing a frozen or exploding simulation.

### Why two separate guards

They protect against different things, which is why neither replaces the other.

`max_frame` clamps a single pathological frame — the debugger pause, the window drag. Without it,
one such frame dumps a huge delta into the accumulator and the loop tries to run it all at once.

`max_substeps` caps sustained inability to keep up. When the loop hits the cap with time still
owed, the engine **discards the backlog** rather than carrying it. That choice matters: carrying it
means that below `1 / (period * max_substeps)` frames per second, the debt grows every frame,
the simulation falls further and further behind real time, and input latency climbs without bound.
That is the spiral of death the cap exists to prevent. Dropping the debt makes the game run in slow
motion during the stall — visibly degraded, but responsive and recoverable.

### How often frames come

The simulation's clock is `fixed`. How often frames come is set by two other fields:

```cpp
cfg.target_fps = 60;   // at most 60 frames a second
cfg.vsync = 1;         // present in step with the display
```

| Field | Default | What it controls |
|---|---|---|
| `target_fps` | 60 | The most frames a second: a frame done in less than `1 / target_fps` waits out the rest. 0 sets no limit |
| `vsync` | 1 | Presenting in step with the display, so a frame never tears: 1 on, 0 off, -1 adaptive |

Neither changes the simulation: it advances by `period` however many frames come. On a display
faster than `target_fps` the game draws at most `target_fps` frames a second; raise it, or set 0
and leave the pace to `vsync`, to draw one frame per refresh.

`neutrino::frame_rate()`, in `<neutrino/window.hh>`, is how many frames a second the window
showed, counted over each second the application has run: 0 during its first second. A Simplex
program sets `vsync` with `set_vsync()`, and draws at most 60 frames a second.

## Input across substeps

The application samples input **once per frame**. The default scene scheduler derives each
substep's input from that snapshot. A button press is a transition, and passing its edge to
every substep would let one-shot actions repeat within the frame.

So the engine splits the snapshot:

- **Substep 0** receives the full snapshot, including edges and wheel movement.
- **Later substeps** receive `without_edges()`: edges and wheel movement are cleared, while
  held state, axes, modifiers, and pointer position are preserved.
- **A frame that runs no substep** keeps its edges and wheel movement for the next substep
  that runs, which receives them with its own frame's snapshot.

The snapshot is the engine's only input API, so there is no live-polling path that could bypass
this filtering and repeat an edge across substeps.

Frames that come faster than the simulation run no substep: with `target_fps` above 120, or 0 on
a fast display, at 144 frames a second with the default 120 Hz simulation, one frame in six. The
default `target_fps`, 60, gives every frame at least one substep. Their edges are kept for the next substep that
runs, so a press in such a frame is neither lost nor seen twice. Simplex's `on_update()` runs once
per frame, so each call sees the edges of its frame; see
[Input](./input.md#input-across-simulation-substeps).

## Rendering

`render()` is called once per frame, after any substeps. It draws the latest committed simulation
state.

There is deliberately **no interpolation factor**. A renderer that blends between the previous and
current simulation states produces smoother motion for continuous-resolution graphics — but
Neutrino's first target is integer-scaled pixel art, where a sub-pixel blend rounds away to nothing
at draw time. The parameter would be noise in every signature for a benefit the intended output
cannot show. If you are drawing at continuous resolution and want it, that is a reasonable feature
request, not a limitation you should work around by re-deriving positions in `render`.

## Before the first frame and after the last

The frames run between an `application`'s two one-time hooks:

1. The program's arguments are kept: `arguments()` gives those after the program's name, as
   given on the command line. `my_game 3` gives `{"3"}`; a program given none gets an empty list.
2. `ready()` runs. The window, the renderer and the [player's storage](./player-files.md) are up,
   so it can load assets and read the settings.
3. `create_initial_scene()` gives the first scene, which is pushed at once: the first frame has a
   scene.
4. The frames run until the scene stack is empty, the application calls `quit()`, or a request
   to close — the window's close button, the system — is answered true by
   [`on_close_requested()`](./window-and-pointer.md#closing).
5. Every scene's `on_exit` runs, then `teardown()`, which releases what the application made.

```cpp
class my_game final : public neutrino::application {
    std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
        const std::vector<std::string>& args = arguments();    // `my_game 3` gives {"3"}
        return std::make_unique<level_scene>(args.empty() ? 1 : std::stoi(args[0]));
    }
};
```

A [Simplex](./simplex.md#the-callbacks) program has `on_create()` before its first frame and
`on_destroy()` after its last, and its own `arguments()`, from `on_create()` on.

## Random numbers and replay

The fixed step makes every tick the same length; a run replays only if its random numbers are
the same too. `<neutrino/random.hh>`, which comes with `<neutrino/neutrino.hh>`, gives them. A
`random_generator` made from a seed gives that seed's sequence:

```cpp
#include <neutrino/random.hh>

class arena_scene final : public neutrino::base_scene {
  public:
    explicit arena_scene(std::uint64_t seed) : m_spawns{seed} {}

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        if (m_spawns.chance(0.02f)) {                               // one step in fifty
            spawn_enemy(m_spawns.between(0, 319), m_spawns.between(0.5f, 1.5f));
        }
    }

    void render() override {
        draw_enemies();                                             // takes no random number
    }

  private:
    neutrino::random_generator m_spawns;   // the same seed, the same enemies
};
```

| Call | Gives |
|---|---|
| `between(min, max)`, ints | An int in [min, max], both ends included: `between(1, 6)` throws a die |
| `between(min, max)`, floats | A float in [min, max); `min` when they are equal |
| `unit()` | A float in [0, 1) |
| `chance(p)` | True with probability `p`: `chance(0.25f)` one time in four, `chance(0)` never |
| `normal(mean, stddev)` | Normally distributed around `mean`: about two thirds within `stddev` of it, none further than 8 `stddev` |
| `seed(s)` | The sequence of `s` from its start again |

- The same seed gives the same sequence on every platform and compiler, bit for bit for
  `between`, `unit` and `chance`. `normal` goes through the platform's math library, whose last
  bits differ between platforms: a replayed run branches on it with care.
- A `random_generator` made with no seed is seeded from the system's entropy source: a
  different sequence every run.
- An argument outside a call's rules (a `min` above `max`, a `p` outside 0 to 1) is the game's
  error and throws.
- A generator is not thread-safe: one per thread. A copy goes on with the same sequence.

For a number that need not replay, the free functions in `neutrino::random` draw from a
generator of the calling thread: `neutrino::random::between(0, 319)`,
`neutrino::random::chance(0.25f)`. It is seeded from the system the first time the thread uses
it; `neutrino::random::seed(42)` makes what follows on that thread `random_generator{42}`'s
sequence.

Take the simulation's numbers in `fixed_update()`, from generators of its own. `render()` runs
once per frame and the steps do not, so a number `render()` takes from the simulation's generator
shifts the simulation's sequence by the frame rate. One generator per system (the enemies, the
particles) keeps one system's draws from shifting another's.

## Common pitfalls

- **Advancing state in `render()`:** A frame rate variation, screen tear, or monitor refresh change
  alters your game's speed if state moves inside `render()`. Rendering is not a clock — it is an
  event that happens when the display hardware is ready.
- **Exceeding the catch-up budget:** Below `1 / (period * max_substeps)` frames per second
  (24 FPS with the default 5 substeps at 120 Hz), a frame can owe more simulation steps than
  the scheduler permits. Remaining backlog is discarded and simulation falls behind wall time.
- **Measuring time inside `fixed_update`:** Do not call system clocks like
  `std::chrono::steady_clock::now()` inside update logic. Physics and simulations rely strictly on
  integrating the constant `dt` provided by the engine.

## What this means for your code

- Put simulation in `fixed_update` and drawing in `render`. Simplex calls `on_update(dt, input)`
  once per frame instead, with the frame's elapsed seconds, not clamped: cap `dt` yourself where
  a stall must not move things far.
- Treat the `dt` you are handed as authoritative. Do not measure elapsed time yourself.
- Do not assume `fixed_update` runs once per frame. It may run zero times, or five.
- Do not assume `render` runs between every pair of substeps. It does not.

## Next

[Scenes](./scenes.md) — what `fixed_update` and `render` are called *on*, and how the stack decides
which scenes receive them.
