---
title: How-to
description: Common game-drawing tasks solved with the painter and layers — HUDs and text, panels and menus, tile maps, selection and overlays, effects, and whole screens and transitions — each recipe with its code and a screenshot.
---

# How-to

Each page here holds recipes for one kind of task. A recipe names a problem a game meets — a health bar, fog of war, a screen shake, a pause screen — and solves it with the painter and layers: the idea, the code of a scene that does it, a screenshot of that scene running, and the notes that matter. Every recipe is a program in the repository, and its code on the page is an excerpt of it: the folder `tutorials/howto/` holds a folder per page, a file per recipe.

The recipes run in one program, the How-to launcher, with a card for each recipe. A recipe's number is its page's place in this section, then its place on the page: 11 is the first recipe of HUD and text, 64 the fourth of Screens and transitions. `neutrino_howto 11` opens recipe 11 at once, and Escape goes back to the cards:

```bash
cmake --build build --target neutrino_howto
./build/bin/neutrino_howto 11
```

The pictures are the programs running, taken by their tests. The launcher's cards are a UI, so it is built with the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI`, which is on by default ([Build](../get-started/build.md)).

The recipes come from three games: a strategy map like Warlords', a falling-gem puzzle like brix, and a brick breaker like Krypton Egg. For the ideas behind the tools, see the [Drawing concepts](../concepts/drawing/index.md); for planning a whole game's screen, see [Planning a game's picture](../guides/planning-a-games-picture.md).

---

## [HUD and text](./hud-and-text.md)

- [A health bar that drains](./hud-and-text.md#draw-a-health-bar-that-drains), with a lagging damage bar, and pips for lives and ammo
- [A cooldown as a pie that fills](./hud-and-text.md#show-a-cooldown-as-a-pie-that-fills)
- [A score redrawn only when it changes](./hud-and-text.md#redraw-the-score-only-when-it-changes), on an on-demand layer
- [Damage numbers that rise from the world](./hud-and-text.md#pop-up-damage-numbers-in-the-world)
- [A name plate over a moving thing](./hud-and-text.md#keep-a-name-plate-over-a-moving-thing) that stays on screen
- [Blinking text and a bonus count-up](./hud-and-text.md#blink-a-message-and-count-up-a-bonus)
- [Text with a shadow or an outline](./hud-and-text.md#give-text-a-shadow-or-an-outline-and-align-it), aligned in a box

## [Panels and menus](./panels-and-menus.md)

- [A bevelled panel and a button that presses in](./panels-and-menus.md#draw-a-bevelled-panel-and-a-button-that-presses)
- [Frames of any size from one small picture](./panels-and-menus.md#frame-boxes-of-any-size-with-one-small-picture): 9-slice
- [A dialog that opens from its middle](./panels-and-menus.md#open-a-dialog-from-its-middle)
- [Dialogue typed out letter by letter](./panels-and-menus.md#type-out-dialogue-letter-by-letter)
- [Credits that roll](./panels-and-menus.md#roll-the-credits), scrolling and staggered
- [A tooltip that stays on screen](./panels-and-menus.md#show-a-tooltip-that-stays-on-screen)
- [A group box and tabs](./panels-and-menus.md#draw-a-group-box-and-tabs)

## [Maps](./maps.md)

- [A tile map bigger than the screen](./maps.md#draw-a-tile-map-bigger-than-the-screen), drawing only what shows
- [Scrolling and zooming about the cursor](./maps.md#scroll-and-zoom-the-map)
- [A minimap](./maps.md#add-a-minimap), baked once, with the view and click-to-move
- [Fog of war](./maps.md#cover-the-map-with-fog-of-war)
- [Map overlays switched on and off](./maps.md#switch-map-overlays-on-and-off)
- [Pictures coloured by player](./maps.md#colour-pictures-by-player)
- [Coast tiles picked from the neighbours](./maps.md#pick-coast-tiles-from-the-neighbours)

## [Selection and overlays](./selection-and-overlays.md)

- [From the screen to a tile and back](./selection-and-overlays.md#from-the-screen-to-a-tile-and-back)
- [The tile under the mouse](./selection-and-overlays.md#highlight-the-tile-under-the-mouse)
- [A pulsing selection](./selection-and-overlays.md#pulse-a-selection)
- [Marching ants](./selection-and-overlays.md#march-ants-round-a-selection)
- [A drag-select rectangle](./selection-and-overlays.md#drag-a-selection-rectangle)
- [A movement path with costs](./selection-and-overlays.md#show-a-movement-path)
- [A movement range](./selection-and-overlays.md#tint-a-movement-range), tinted on a layer
- [A debug overlay toggled by a key](./selection-and-overlays.md#toggle-a-debug-overlay)

## [Effects](./effects.md)

- [A screen shake that leaves the HUD still](./effects.md#shake-the-world-not-the-hud)
- [A flash on a hit](./effects.md#flash-the-screen-on-a-hit)
- [Darkness round a few lights](./effects.md#darken-the-level-round-a-few-lights)
- [A fading trail](./effects.md#leave-a-fading-trail)
- [Sparks that glow](./effects.md#throw-sparks-that-glow)
- [A laser beam that pulses](./effects.md#draw-a-laser-beam-that-pulses)
- [Fire computed on the CPU](./effects.md#burn-a-fire-on-the-cpu)
- [A starfield](./effects.md#fly-through-a-starfield)

## [Screens and transitions](./screens-and-transitions.md)

- [A pause screen over the frozen game](./screens-and-transitions.md#show-a-pause-screen-over-the-frozen-game)
- [A busy spinner while the game runs on](./screens-and-transitions.md#show-a-busy-spinner-while-the-game-runs-on)
- [Fades in from white and out to black](./screens-and-transitions.md#fade-the-level-in-from-white-and-out-to-black), inside one scene
- [A transition of your own: an iris](./screens-and-transitions.md#write-a-transition-of-your-own-an-iris)
- [The old picture in a circle](./screens-and-transitions.md#the-old-picture-in-a-circle)
- [A level title sliding in letter by letter](./screens-and-transitions.md#slide-a-level-title-in-letter-by-letter)
- [Pixel art at a low resolution under crisp text](./screens-and-transitions.md#draw-pixel-art-at-a-low-resolution-under-crisp-text)
- [Split screen for two players](./screens-and-transitions.md#split-the-screen-between-two-players)
- [A thumbnail for a save slot](./screens-and-transitions.md#take-a-thumbnail-for-a-save-slot)
