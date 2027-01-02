---
sidebar_position: 0
title: "Simplex"
description: Two small programs on Simplex, the one-class application — a starfield in perspective, and an oldschool intro with a plasma, copper bars and a sine scroller, all done with the palette.
---

# Simplex

A Simplex program is one class: it draws on one screen of pixels with its own calls, as a BGI or
DOS VGA program did, and its `on_update()` runs once a frame. There are no scenes, no layers and
no painter. This track builds two such programs, each a single source file that needs no assets.

:::tip[Companion concept pages]
- **[Simplex](../../concepts/simplex.md)** — the application, its settings, its callbacks, and
  its screen: palette entries or true colour, the palette calls, the drawing calls and the pixel
  modes
- **[The canvas and palettes](../../concepts/drawing/canvas.md)** — the CPU canvas the screen
  is, and how palettes are made
- **[Input](../../concepts/input.md)** — the snapshot `on_update()` is given
:::

---

## The parts

| Part | Title | What you build | Key engine APIs |
|---|---|---|---|
| **1** | [**A starfield**](./01-starfield.md) | 250 stars flying at the viewer in perspective, on a 640 × 480 screen cleared every frame | `simplex::application`, `SIMPLEX_MAIN`, `on_create`, `on_update`, `canvas_size`, `clear`, `draw_point`, `random::between` |
| **2** | [**An oldschool intro**](./02-intro.md) | A 320 × 200 intro in 256 colours: a plasma that flows, copper bars that move, a sine scroller, a fade in and out; the plasma and the bars are drawn once and moved by the palette | `set_palette`, `palette_builder`, `indexed_image_builder`, `draw_image`, `cycle_palette`, `set_palette_color`, `fade_palette`, `draw_text` |

---

## Running the parts

Each part is a program of its own: `simplex_starfield` and `simplex_intro`. They are built with
the tutorials (the CMake option `NEUTRINO_NEUTRINO_BUILD_TUTORIALS`, on by default), and land in
`build/bin/` with the other programs.

```bash
cmake --build build --target simplex_starfield simplex_intro
./build/bin/simplex_starfield
./build/bin/simplex_intro
```

Escape quits either program (the intro fades out first), and so does the window's close
button.

---

## Prerequisites

The track starts from nothing but a built engine ([Build](../../get-started/build.md)). It
needs neither the platformer nor the drawing tutorials: a Simplex program uses no scenes and no
painter.

Let's begin with **[Part 1: A starfield](./01-starfield.md)**!
