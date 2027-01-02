---
sidebar_position: 8
title: Physics
description: The collision world — body kinds, the four passes of a step, move-and-slide, targets versus velocities, owner slots, events and queries.
---

# Physics

`neutrino::physics::world` is a collision world for platformers, top-down games and arcade
action. The game says how each body should move; the world moves it as far as geometry allows
and reports what it met. It keeps every collider, advances them one step at a time with
`run()`, and answers spatial queries between steps.

It is not a rigid-body simulator. There is no mass, no gravity, no force and no rotation: a
body moves exactly as fast as the game says and stops exactly where something solid is. Nothing
in the world adds momentum of its own, so a jump comes out the same every time and its tuning
stays in the game's hands.

The world is plain C++ in `<neutrino/physics/physics.hh>`, which `<neutrino/neutrino.hh>`
includes. It needs no window, renderer or running application. A game owns one, as a member
of a scene or of the class that holds its rules, and steps it from `fixed_update`.

## The colliders

| Kind | Added as | Shape | What a step does with it |
|---|---|---|---|
| Static body | `static_body` | any `shape_t` | Nothing: walls, floors, slopes, free-form level geometry |
| Tile | `tile_body` | any `shape_t`, inside one grid cell | Nothing: a cell of the level's grid |
| Kinematic body, an *actor* | `kinematic_body` | `aabb` or `circle` | Moves it by its velocity or towards its target, sliding along what stops it |
| Carrier, a *solid* | `carrier_body` | `aabb` or `circle` | Moves it rigidly by the velocity the game scripts; it carries, pushes and crushes actors |
| Bullet | `bullet` | `aabb` or `circle` | Sweeps it against the solids; on a hit it stops, bounces or slides |

Each kind is resolved by its own rule, and the type handed to `add()` picks the rule. A crate
that should ride a platform is an actor; a platform that should carry it is a carrier. The
choice is made once, where the collider is made.

```cpp
#include <neutrino/physics/physics.hh>

namespace physics = neutrino::physics;

physics::world_config cfg;
cfg.up = {0, -1};                                  // world y grows down the screen
cfg.bounds = physics::aabb{{0, 0}, {640, 360}};    // the level: a bullet leaving it expires
physics::world level{cfg};

physics::static_body ground;
ground.shape = physics::aabb{{0, 340}, {640, 360}};
level.add(1, ground);

physics::static_body ledge;                         // a floor to jump up through
ledge.shape = physics::aabb{{200, 260}, {320, 268}};
ledge.material.response = physics::response_mode::ONE_WAY;
ledge.material.block_normal = {0, -1};              // solid to what lands on it from above
level.add(2, ledge);

physics::kinematic_body hero;
hero.shape = physics::aabb{{40, 300}, {52, 324}};
const physics::collider_id hero_id = level.add(3, hero);
```

Static bodies, actors and carriers are kept in a dynamic AABB tree, tiles in a uniform grid.
Bullets are in neither: they are swept against the others, and nothing is swept against them.

**Handles.** `add()` returns a `collider_id`. It carries a generation, so a handle kept after
its collider is removed, overwritten or cleared reads as invalid (`is_valid()` is false)
rather than naming whatever took its slot next. `remove()` of a stale handle does nothing;
every call but `is_valid()` and `remove()` throws when given one. `clear()` empties the world
for the next level and keeps its configuration.

**Entity ids.** `add()` also takes an `entity_id_t`, the game's number for the entity the
collider belongs to. `get_eid()` returns it, and `dedup_by_entity()` merges the hits of
colliders that share one.

### The configuration

| Field | Default | What it controls |
|---|---|---|
| `bounds` | unset | The level's extent. A bullet outside it expires. Required with a grid |
| `grid` | unset | The tile grid and its `tile_size`; without it, `add(tile_body)` throws |
| `up` | `{0, 1}` | Which way is up: what counts as ground, what rides a carrier, where the helpers probe |
| `skin` | 0.01 | The gap a mover keeps from the surface that stopped it |
| `max_slide_iter` | 4 | Sweeps one actor's move may take; a corner of floor and wall takes two |
| `max_bullet_responses` | 4 | Hits one bullet may meet in a step: it bounces or slides at all but the last, where it stops (1: it never bounces within a step) |
| `fatten_margin` | 0.1 | Slack around a moving body's box in the tree, so small moves need no update |

## Shapes

`shape_t` is a `segment`, an `aabb`, a `circle` or a `triangle`; static bodies and tiles take
any of them. A mover's shape is a `moving_shape_t`, an `aabb` or a `circle` only. A mover is
swept every step, and a swept segment is a ray, which is a query, not a body. Restricting the
type makes a mover that cannot be swept impossible to add; `set_shape()` takes any `shape_t`,
and throws for a mover given a segment or a triangle.

- A `segment` is a line with no inside. It blocks what would cross it, from either side: a slope
  or a thin wall with nothing solid behind it.
- A `triangle` is a solid region and blocks from every side: a free-standing ramp.
- An `aabb` is two corners, `min` and `max`; `min` must not exceed `max` on either axis.
- A `circle` is a `center` and a `radius` of zero or more.

Everything is in world units, the units of `world_pos`, as floats. The world does not know
which way is down on the screen: `up` tells it, and the default assumes y grows upwards. The
camera does not flip y: a larger world y is lower on the screen (see
[the camera](./drawing/camera.md)). A game drawn through the camera therefore sets
`up = {0, -1}` and gives its one-way floors `block_normal = {0, -1}`.

Ground is a solid surface whose normal is within about 45° of `up`. The helpers for
[standing on things](#standing-on-things) share this one definition, so they cannot disagree
about what a floor is.

## Materials and filters

A collider's `material` says how it responds when something meets it:

| `response` | Blocks a mover | What `run()` reports |
|---|---|---|
| `BLOCK`, the default | always | `COLLISION`, `BULLET_HIT`, and `CRUSH` when it is a carrier |
| `ONE_WAY` | only when crossed through its `block_normal` face (a contact normal within 60° of it) | `COLLISION`, `BULLET_HIT`, and `CRUSH` when it is a carrier |
| `SENSOR` | never | `TRIGGER_BEGIN`, `TRIGGER_END` |
| `IGNORE` | never | nothing |

The response belongs to the surface: it decides what happens to whatever meets the collider,
not how the collider itself moves. So do `friction` and `restitution`. When an actor hits a
surface, the part of its velocity along the surface is multiplied by `1 - friction`, and the
part into the surface is reversed and multiplied by `restitution`. With the defaults, both 0,
an actor lands without bouncing and keeps running along a floor. The surface's values count,
not the mover's. A bullet's bounce does not use them; see [Bullets](#bullets).

A collider's `filter` is a `category`, the layers it is in, and a `mask`, the layers it meets:
16 bits each, all set by default. Two colliders interact only when each one's category is in
the other's mask, so either side can refuse. A query carries a filter too, and the rule is the
same for it.

## A step

`run(dt)` advances the world by `dt` seconds and returns the events of the step. It runs four
passes, always in this order:

```mermaid
flowchart LR
    Run(["run(dt)"]) --> Bake["Bake the mergeable tiles<br/>(first run only)"]
    Bake --> Carriers["1. Carriers<br/>move, carry, push, crush"]
    Carriers --> Movement["2. Movement<br/>actors move and slide"]
    Movement --> Bullets["3. Bullets<br/>swept against the solids"]
    Bullets --> Triggers["4. Triggers<br/>sensor overlaps compared"]
    Triggers --> Events(["the step's events"])
```

The order is the design: each pass sees what the ones before it finished. Actors move after
carriers, so an actor meets a platform where it is in this step, not where it was. Bullets fly
after actors, so a ball meets the paddle where the paddle ended up. Triggers come last, so a
sensor reports where the step leaves everything.

Within the movement pass, the actors move one at a time, in the order of their slots, and each
sweeps against the others as they are at that moment: the actors before it have already moved.
Actors block each other, as any two solids do.

## Move-and-slide

An actor's move in a step is its velocity times `dt`. The world sweeps the actor's shape along
it and finds the first solid surface it would touch. It moves the actor to just short of that
surface, by the `skin`, removes from the rest of the move the part that points into the
surface, and sweeps again with what is left. That repeats up to `max_slide_iter` times.

Sliding is what makes a wall stop only the part of a move that goes into it: a character that
runs into a wall while falling keeps falling, and one running along a floor keeps running. The
skin keeps a real gap between the actor and the surface, so the next sweep starts clear of it
instead of touching it and stopping at once. An actor resting against a surface can always move
away from it.

Every move is swept, so no speed takes an actor through a wall, however thin the wall.

Each contact also changes the actor's velocity through the surface's material, and the result
is what `velocity_of()` reads after the step: a landing removes the fall, a wall removes the
run into it. A move reports its first four contacts as `COLLISION` events; a further slide still
happens, unreported.

## Velocities and targets

There are two ways to drive an actor, and they ask for different things.

**A velocity** is a requested rate: `set_velocity(cid, v)`, in world units a second. It stays
until it is changed, and a contact changes it as above. The world has no gravity; a game that
wants one adds it to the velocity each step:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    // What the last step left: a floor or a wall removed the part that ran into it.
    neutrino::world_velocity v = m_world.velocity_of(m_hero);
    v.x = 0.0f;
    if (in.held(neutrino::key::left))  { v.x -= run_speed; }
    if (in.held(neutrino::key::right)) { v.x += run_speed; }
    v.y += gravity * dt.count();                   // the world has no gravity of its own
    if (in.pressed(neutrino::key::space) && m_world.ground_support(m_hero, 1.0f).grounded()) {
        v.y = -jump_speed;                         // up is -y
    }
    m_world.set_velocity(m_hero, v);

    for (const physics::world_event& e : m_world.run(dt.count())) {
        on_event(e);
    }
}
```

**A target** is a place: `set_target(cid, p)` asks for the actor's centre to be at `p`. Each
step, the world turns the gap between the centre and `p` into this step's move and resolves it
by move-and-slide, so a target beyond a wall leaves the actor at the wall. With nothing in the
way the actor arrives in one step: a target means "be here now", not "walk there". A game that
wants a walk sets a velocity, or moves the target a little each step. The target stays until it
is changed, `clear_target()` drops it, or an immediate move takes over.

Targets exist for controls that know a position but not a speed, such as a paddle that follows
the mouse. Turning the position into a speed by hand, `(target - current) / dt`, gives an
enormous speed the moment the mouse goes past a wall, and a body handed that speed jams against
the wall. [Coordinate spaces](./coordinate-spaces.md) works through the numbers in its section
on effective velocity. A target cannot express that speed: the world derives the move itself
and clamps it to what geometry allows.

After a step towards a target, `velocity_of()` reads the *effective* velocity: the distance
the actor really covered, divided by `dt`. A paddle pinned against a wall reads about 0; one
that covered most of the way before the wall stopped it reads the speed it really moved at.
That is the speed to hand on to a ball it hits.

```cpp
// The mouse's x may be far past the wall; the world stops the paddle at the wall.
m_world.set_target(m_paddle, neutrino::world_pos{mouse.x, m_paddle_y});
for (const physics::world_event& e : m_world.run(dt.count())) {
    on_event(e);
}
const neutrino::world_pos paddle_at = m_world.position_of(m_paddle);
```

**An immediate move**, `move_by(cid, delta, dt)` or `move_to(cid, p, dt)`, moves an actor at
once, outside `run()`, through the same move-and-slide. It returns a `world_move_result`: where
the actor ended up, its effective velocity, the part of the move geometry refused, and the
number of contacts (`blocked()` is true if there were any). It leaves the actor at rest, with
a zero velocity and no target, so the next `run()` neither repeats the move nor walks back
towards an old target. `dt` must be positive, because the effective velocity is measured over
it; the call throws otherwise. An immediate move produces no events.

All of these have forms in the types of [coordinate spaces](./coordinate-spaces.md),
`world_velocity`, `world_pos`, `world_delta` and `world_seconds`, so a position cannot be
passed where a velocity belongs. `set_velocity()` and `set_target()` also take the physics' own
`vec`, and a braced pair, `set_velocity(cid, {vx, vy})`, picks that form. `position_of()` is the centre of the collider's box,
the point `set_target()` steers; `bounds_of()` returns both corners exactly, for a game that
keeps a top-left corner.

## Carriers

A carrier is a moving platform, an elevator, a conveyor or a crusher. Each step it moves by its
`velocity` times `dt`, rigidly, and nothing stops it: it goes where the game scripts it, through
walls if told to. It acts on the actors it meets:

- **It carries** an actor resting on its top: the actor moves with it by
  `(velocity + surface_velocity) * dt`, and stops at walls and ceilings on the way.
- **It pushes** an actor in its path that is not riding it, clear ahead of it.
- **It crushes** an actor that still overlaps it after a carry or a push, because something
  solid held the actor: the step reports `CRUSH`, naming the actor and the carrier.

A platform made an actor would stop at the player standing on it as it rose, and slide out from
under the player as it moved sideways. A carrier reverses that: its motion is given, and the
actors adapt to it.

`surface_velocity` is a conveyor's belt: it moves the riders and not the carrier. A platform
sets `velocity`, a belt `surface_velocity`, a moving belt both. A carrier acts only as its
material lets it: a sensor carrier carries and pushes nothing, and a one-way carrier pushes only
from its blocked face. Only actors ride and are pushed.

```cpp
physics::carrier_body lift;
lift.shape = physics::aabb{{100, 200}, {148, 208}};
lift.velocity = {40, 0};
m_lift = m_world.add(10, lift);

// Each step, before run(): the game scripts the path.
const float x = m_world.position_of(m_lift).x;
if (x > 300.0f) { m_world.set_velocity(m_lift, neutrino::world_velocity{-40, 0}); }
if (x < 124.0f) { m_world.set_velocity(m_lift, neutrino::world_velocity{40, 0}); }
```

## Bullets

A bullet is swept against the solids: static bodies, tiles, actors and carriers, one-way faces
included. On a hit, its `on_hit` decides what it does with the rest of its step:

- `stop`, the default: it stops at the impact and drops the rest of the step. The game answers
  the `BULLET_HIT` with a new velocity, and the bullet leaves on the next step.
- `bounce`: it reflects about the contact normal at the same speed and flies on in the same step.
- `slide`: it drops the part of its motion into the surface and grazes along it.

A bullet meets at most `max_bullet_responses` surfaces in a step and stops at the last, so one
caught in a corner ends its step rather than rattling through it. Each `BULLET_HIT` carries the fraction of the
step at which it happened, counted from the start of the step even after a bounce, so the hits
can be put in order.

Choose `stop` when the game needs the point of impact. After a `bounce` step, the bullet's
position is where the rebound took it, and the event carries the normal and the time of the
hit, not its place. Krypton Egg (`games/ke`) keeps its balls on `stop` for this reason: it
places a spark and works out the paddle's spin from where the ball is after the step.

A bullet that no longer touches `bounds` produces `BULLET_EXPIRED`, each step until the game
removes it. A world without bounds never expires a bullet.

Bullets are not in the tree, and that is what makes them cheap: a hundred shots cost a sweep
each and add nothing to anyone else's. The price is that nothing meets a bullet. Actors pass
through bullets, sensors do not see them, queries do not report them, and two bullets never hit
each other.

```cpp
constexpr std::uint16_t walls = 1 << 0, enemies = 1 << 1, player_shots = 1 << 2;

physics::bullet shot;
shot.shape = physics::circle{{x, y}, 2.0f};
shot.velocity = {400, 0};
shot.on_hit = physics::bullet_on_hit::bounce;
shot.filter = {.category = player_shots, .mask = walls | enemies};
m_world.add(shot_eid, shot);
```

## Tiles

A level made of cells goes in the world's grid. `world_config::grid` sets the `tile_size`, and
`bounds` must then be set and hold a whole number of tiles each way; the constructor throws
otherwise. `add(eid, tile_body)` files a tile in the cell that holds its shape's centre, and
the shape must fit inside that cell. Adding to an occupied cell replaces the tile there, and the
old handle turns invalid. A slope is a `segment` or a `triangle` tile.

A tile map has thousands of cells of one size that never move. A grid finds them by arithmetic
and has no tree to keep balanced; the tree holds the free-form and moving rest.

A row of square tiles has seams between them, and a fast actor sliding along the row can snag on
one. `mergeable = true` opts a tile into a bake: on the first `run()`, neighbouring mergeable
tiles that fill their cells, are `BLOCK` and share a material and a filter become larger static
bodies, and the seams are gone. Merged tiles lose their handles, so leave `mergeable` off for
tiles the game addresses one by one, such as a breakable block or a sensor. Mergeable tiles must
be added before the first `run()`; adding one afterwards throws, and `clear()` lets the next
level bake again.

```cpp
physics::world_config cfg;
cfg.bounds = physics::aabb{{0, 0}, {64 * 16, 32 * 16}};   // 64 x 32 tiles
cfg.grid = physics::world_config::grid_config{{16, 16}};
physics::world level{cfg};

physics::tile_body solid;
solid.shape = physics::aabb{{col * 16.0f, row * 16.0f}, {col * 16.0f + 16, row * 16.0f + 16}};
solid.mergeable = true;                                     // a plain solid: bake it
level.add(0, solid);
```

## Events

`run()` returns a reference to the world's own event buffer. It holds this step's events, in
the order of the passes, and stays valid until the next `run()` or `clear()`.

| `kind` | `mover` | `target` | `normal` | `toi` |
|---|---|---|---|---|
| `COLLISION` | the actor | the surface it hit | the surface's normal | 0 to 1 along the part of the move being swept |
| `CRUSH` | the actor | the carrier | the way the actor was being moved | 0 |
| `BULLET_HIT` | the bullet | what it hit | the surface's normal | the fraction of the step |
| `BULLET_EXPIRED` | the bullet | none | zero | −1 |
| `TRIGGER_BEGIN` | the sensor | what began to overlap it | zero | −1 |
| `TRIGGER_END` | the sensor | what stopped overlapping it | zero | −1 |

Triggers are edges: a begin when an overlap starts, an end when it stops, nothing while it
lasts. A zone that hurts every step it is occupied keeps its own list between the two. An
overlap is known by both handles, generations included, so a body removed from a zone ends its
overlap on the next step, and a new body in the recycled slot begins its own. A sensor sees
static bodies, tiles, actors, carriers and other sensors its filter admits, but not bullets and
not `IGNORE` colliders; a sensor tile sees bodies, not other tiles.

Triggers are sampled where each step ends, so a fast body can cross a thin sensor between two
steps without ever overlapping it. `swept_triggers(mover, delta)` reports the sensors a sweep
crosses, including those it passes right through: use it for a checkpoint or a pickup that a
fast body must not skip.

Handling one event can make the handle in a later one stale. Two balls hit the same brick in one
step, and the first event's handler removes the brick; an end-of-overlap also names a body
already removed. Reading the owner or the shape of a removed collider throws, so check
`is_valid(e.target)` before using it.

## Owner slots

Events and queries answer with handles. The owner slot answers the next question: what is that?
Every body and bullet carries 8 bytes that the world never reads. Stamp them at `add()`, through
the `user_data` field and `to_user_data()`, or later with `set_owner()`, and read them back with
`owner_as<T>()`.

```cpp
enum class kind : std::uint8_t { none, wall, brick, ball };

struct owner {
    kind what{};
    std::uint16_t index{};
};
static_assert(physics::collider_owner<owner>);
```

```cpp
void add_brick(std::uint16_t i, float x, float y) {
    physics::static_body block;
    block.shape = physics::aabb{{x, y}, {x + 16, y + 8}};
    block.user_data = physics::to_user_data(owner{kind::brick, i});
    m_bricks[i] = m_world.add(i, block);
}

void on_event(const physics::world_event& e) {
    if (e.kind != physics::event_kind::BULLET_HIT || !m_world.is_valid(e.target)) {
        return;                                    // removed by an earlier event of this step
    }
    const owner hit = m_world.owner_as<owner>(e.target);
    switch (hit.what) {
        case kind::brick: break_brick(hit.index); break;
        case kind::wall:  play_bounce();          break;
        default:                                  break;
    }
}
```

`T` can be any type `collider_owner` admits: trivially copyable, default-constructible, not an
array, and at most 8 bytes; typically a kind and an index. The slot does not record a type, so
reading it as another type reinterprets the bits: keep one owner type per world. A slot never
stamped reads as all zero bits, so a zero kind that means "nothing", as `kind::none` above,
catches a collider nobody stamped.

The entity id cannot do this job. It is one flat number, and a game with bricks, balls, walls
and a paddle ends up carving ranges out of it (bricks from 0, the paddle at 2²⁰, the balls from
2²¹) and recovering an index by subtraction, with nothing checking that the ranges never meet.
A struct in the slot says what it is. The entity id is still required, and it is what
`dedup_by_entity()` merges on, so give all the colliders of one entity (its hurtbox, hitbox,
shield) the same one.

Tiles have no owner slot: `set_owner()` on a tile throws, because a mergeable tile does not
survive the bake as itself. Owned geometry is a static body; a tile is known by its entity id.
A baked run is one static body with the entity id of its first tile, the lowest row, then the
lowest column.

## Queries

Between steps, the world answers questions about itself. The queries are `const` and see the
world as the last step left it. They take the physics' own `vec` and shapes, not `world_pos`:
`physics::vec{p.x, p.y}` converts a position. A mover in a query, as in `cast` and
`swept_triggers`, is a `moving_shape_t`, an `aabb` or a `circle`.

| Query | What it answers |
|---|---|
| `cast(mover, delta, filter)` | The first collider a shape moving by `delta` would touch: an aim preview, "is this move clear?" |
| `cast_all(mover, delta, filter, max_hits)` | Every collider along that sweep, nearest first |
| `raycast(segment, filter)` | The first collider a line crosses |
| `raycast_all(segment, filter, max_hits)` | Every collider it crosses, nearest first: beams, piercing shots |
| `line_of_sight(from, to, blockers)` | Whether nothing in `blockers` lies between two points |
| `swept_triggers(mover, delta, filter)` | The sensors a sweep crosses |
| `dedup_by_entity(hits)` | One hit per entity id, the nearest |

Queries are geometric. They report whatever their filter lets through, whatever its response: a
sensor, an ignored collider, a one-way platform seen from below. `run()` applies the responses,
and a query leaves that choice to its filter; only `swept_triggers()` picks sensors itself. A
line of sight that should look through trigger zones gives `blockers` a mask without them. A
query reports bodies and tiles; bullets are in neither. Its `toi` runs from 0 at the start of
the query to 1 at its end, and a query that starts inside a collider reports 0.

```cpp
constexpr std::uint16_t walls = 1 << 0, enemies = 1 << 1;

// Can the guard see the hero? Only walls block the view.
const bool sees = m_world.line_of_sight(guard_eye, hero_centre, {.category = 0xFFFF, .mask = walls});

// A laser: every enemy along the beam, each once, nearest first.
const auto hits = m_world.dedup_by_entity(
    m_world.raycast_all(physics::segment{muzzle, beam_end}, {.category = 0xFFFF, .mask = enemies}));
```

## Standing on things

A platformer needs more than sliding: it needs to know where the feet are. Three helpers answer
with the solver's own definition of ground, one-way floors counting from above:

- `ground_support(cid, max_drop)` probes below the actor's left edge, centre and right edge and
  returns a `footing`: `grounded()`, `fully_supported()`, `at_ledge()`, `ledge_left()`,
  `ledge_right()`. That is the state behind teetering, coyote time and ledge grabs. It moves
  nothing.
- `snap_to_ground(cid, max_drop)` moves an actor down onto ground within reach, so an actor
  walking down a slope or a staircase keeps to the floor instead of launching off each lip. Call
  it after `run()`, when the actor was grounded and is not rising. A drop deeper than `max_drop`
  is a cliff, and the actor falls.
- `step_up(cid, step, max_step)` carries an actor moving by `step` up over a lip no higher than
  `max_step` and onto the tread beyond. It *is* the move: give it the whole move in place of a
  slide, or the part a slide did not cover, never a move that is also made elsewhere.

Policy stays with the game: which actors climb steps, when to snap, how long coyote time lasts.
The world only answers.

## The activity region

`run(active_region, dt)` steps only what is near a box. Actors and carriers whose move misses
the box stay where they are; bullets outside it keep flying but pass through geometry. Sensors
are always checked.

This is a gameplay decision, such as enemies that wait until the player comes near, and it is
an argument rather than a setting, so every call that freezes part of the world says so. Do not
pass the camera's view. The same play would then turn out differently at another window size or
zoom, and a shot crossing off-screen geometry would go through it. To save drawing what is off
the screen, cull when drawing and call `run(dt)`.

## The fixed step and determinism

The world has no clock: `run()` advances by the `dt` it is given. Call it from `fixed_update`
with the step's constant `dt`, as `m_world.run(dt.count())`, and the world advances in the same
steps as the rest of the simulation (see [the frame](./the-frame.md)). A paused scene runs no
`fixed_update`, so its world stands still.

The constant step matters more here than anywhere:

- Friction acts once per contact per step. A friction tuned at 120 steps a second slows an
  actor sliding along a floor twice as often as at 60.
- Triggers are sampled once per step. Longer steps let a fast body skip wider sensors. The
  solids are swept, so no step length takes a body through a wall.

Given the same contents and the same calls in the same order, the world produces the same
results. It reads no clock, draws no random numbers and starts no threads. Actors, carriers and
bullets are processed in the order of their slots, and the next `add()` reuses the slot freed
last, so the order follows from the game's own adds and removes. Trigger events come sorted by
their handles, not in the order a search of the tree found them. A replay that feeds the same
inputs to the same build sees the same world. Two things break this: stepping with the frame's
elapsed time instead of the fixed step, and an activity region that follows the camera.

## Geometry on its own

The world is built on `<neutrino/physics/geometry/shapes.hh>`, whose functions work on plain
shapes with no world:

- `intersects(a, b)` and `contains(shape, point)`;
- `overlap(a, b)`, the shortest push that separates two overlapping boxes or circles;
- `swept_intersection(a, a_velocity, b, b_velocity, time)`, when two moving shapes first touch;
- `intersect_param(shape, segment)`, where a line enters and leaves a shape;
- `closest_point`, `squared_distance`, `enclose` (the box around a shape), `translate`, and
  `clip` (a segment cut to a box).

A game that only needs to know whether a falling bonus pickup touches the paddle asks `intersects`
and needs no world for it.

## Common pitfalls

- **Stepping with the frame's elapsed time.** Pass `fixed_update`'s `dt`. Anything else ties
  friction, triggers and replays to the frame rate.
- **Expecting gravity.** The world moves bodies by the velocities it is given and adds none.
- **Keeping the event list.** The reference `run()` returns is reused by the next `run()`.
  Copy what must outlive the step.
- **Using an event's handle unchecked.** An earlier handler may have removed that collider;
  check `is_valid()`.
- **Keeping the y-up defaults in a y-down world.** Set `up` and each one-way `block_normal` to
  `{0, -1}` for a world drawn through the camera, or floors read as ceilings.
- **Expecting a sensor to see bullets.** Bullets are in no tree. Ask `swept_triggers()` with
  the shot's shape and its move for the step.
- **Reading a bounced bullet's position as the impact.** After `bounce` it is past the rebound;
  use `stop` where the point of impact matters.
- **Passing the camera's view as the activity region.** The outcome then depends on the window.
