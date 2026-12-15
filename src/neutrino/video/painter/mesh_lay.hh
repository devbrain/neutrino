//
// Created by igor on 15/12/2026.
//

#pragma once

// A grid of corners run through mesh effects and cut into triangles: what draw_mesh() and a
// layer combined with effects share (painter.md §2.18, §2.19; render_model.md R60, R61).
// Internal.

#include <span>
#include <vector>

#include <neutrino/video/painter/draw_mesh.hh>

namespace neutrino::detail {
    // mesh_grid is made only by the engine: an effect is given one and cannot make its own.
    struct mesh_grid_access {
        [[nodiscard]] static mesh_grid make(int cols, int rows, std::span <vertex> corners) noexcept {
            return {cols, rows, corners};
        }
    };
}

namespace neutrino::detail::drawing {
    // A grid's corners, row by row, and its triangles.
    struct laid_mesh {
        std::vector <vertex> corners;
        std::vector <int> indices;
    };

    // @p a to @p b, @p i steps of @p n along: exact at both ends (i == n gives b, not a + (b - a)
    // rounded).
    [[nodiscard]] float lerp_exact(float a, float b, int i, int n) noexcept;

    // Runs @p effects in order on @p m's corners, laid row by row, (cols + 1) × (rows + 1) of
    // them; ENFORCE that every corner's position and point are finite after them, with
    // @p not_finite as the message; then adds the cells' triangles to @p m.indices: each cell
    // top-left / top-right / bottom-right and top-left / bottom-right / bottom-left, as a quad is
    // drawn.
    void apply_effects(laid_mesh& m, int cols, int rows, std::span <const mesh_effect> effects,
                       const char* not_finite);

    // Gives each triangle its own three corners. SDL's software renderer takes two triangles in
    // a row that share two corners and make an axis-aligned rectangle for a copy (painter.md
    // §2.17): it truncates the copy's position and size apart, so cells at fractional places
    // leave a pixel between them, and it leaves the corners' colour on the texture. A mesh's
    // cells are drawn as triangles everywhere. GPU renderers expand indices into vertices
    // anyway, so this costs them nothing.
    void separate(laid_mesh& m);
}
