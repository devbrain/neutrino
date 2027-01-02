# Design notes

This folder holds neutrino's internal design notes: the plans, the decisions taken with the
owner, and the surveys behind them. User documentation is the website, in `website/docs`. The
API reference is built from the headers by the `neutrino_api_docs` target.

A note names its decisions (R40, F21, U11 and so on) and keeps those names after the work is
done, so that a decision can be looked up by its name. Where a note and the code differ, the
code is right.

## Live notes

These notes describe open work, or the contract of code that is built.

| Note | What it covers | Status |
|---|---|---|
| [painter.md](painter.md) | The painter: its model, public contract, internals and milestones RM1 to RM12 | Built, except the atlas half of RM9 and RM11 (maps on the painter) |
| [render_model.md](render_model.md) | How the painter's design was reached, with the decisions R1 to R62 | Decision record; O7, O8, O11, O13 and O15 are open |
| [font_plan.md](font_plan.md) | Fonts: vocabulary, decisions, API and milestones FM0 to FM7 | Built through FM5; the rest waits for a game that needs it |
| [images_atlases_sprites.md](images_atlases_sprites.md) | One meaning for each word, from a picture file to a drawn sprite | Reference; §8 holds its open questions |
| [video_module.md](video_module.md) | Where the files of the video module live, and the rules that keep them there | Reference; it matches the tree |
| [coordinates.md](coordinates.md) | Typed coordinate spaces for lib_sdlpp, neutrino and lib_nuklearpp | Phase 1 and phase 3's vertex are built; phases 2 to 5 are not started |
| [NEUTRINO_SIMPLEX_DESIGN.md](NEUTRINO_SIMPLEX_DESIGN.md) | Simplex, the one-screen application for small programs | Built; three questions are open, and three programs of §6 are proposed |
| [input_actions.md](input_actions.md) | Input actions, their bindings and the bindings' text form | Built |
| [neutrino_ergonomics_roadmap.md](neutrino_ergonomics_roadmap.md) | The roadmap that gave the engine one public API (P1 to P4) | Mostly done. Not built: P2.3, P3.2, the atlas half of P3.5, and P3.6's `with_palette`, `image_bank_decoder` and `load_atlas` |
| [assets_design.md](assets_design.md) | An asset cache, manifests and background loading | Draft, low priority, not scheduled |
| [image_texture_survey.md](image_texture_survey.md) | How other engines split CPU images from GPU textures, and proposals | Survey; only palettised textures were decided |
| [refactoring_backlog.md](refactoring_backlog.md) | Duplication found in a review of the whole code base | Partly done; the open items are the unchecked boxes |

## Archive

The [archive](archive/) folder holds the notes of finished work. They stay for their
decisions and for the reasons behind them.

| Note | What it planned | Done |
|---|---|---|
| [fs.md](archive/fs.md) | The DOS file layer: folders, archives, case folding and file streams | 2026-12-24 |
| [sprite_layer_plan.md](archive/sprite_layer_plan.md) | RM2: atlases, sprites, sprite instances and the camera | 2026-12-19; the world renderer's port went to RM11 |
| [window_presentation.md](archive/window_presentation.md) | Window resize, fullscreen and HiDPI (W1 to W5) | Built |
| [world_sprite_integration.md](archive/world_sprite_integration.md) | The tile world and its sprites, in 13 phases | Phases done; the backlog of §5 waits for RM11, which redesigns the world |
| [demoscene_plan.md](archive/demoscene_plan.md) | The gallery's completeness: milestones M0 to M8 and cards 49 to 58 | 2026-12-29 |
| [demoscene_unification_plan.md](archive/demoscene_unification_plan.md) | One screen, one palette API and shared libraries for the gallery's ports | 2026-12-30 |
| [demoscene_paspago_plan.md](archive/demoscene_paspago_plan.md) | What the gallery takes from the PasPaGo archives: ports and fonts | Ports 2027-01-01, fonts 2027-01-02 |
| [demoscene_readability_plan.md](archive/demoscene_readability_plan.md) | Concept names, and technique first in each effect's documentation | 2027-01-02 |
| [website_review.md](archive/website_review.md) | What the website got wrong against the engine, and the fixes | 2027-01-02 |
