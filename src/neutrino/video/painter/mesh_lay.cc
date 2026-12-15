//
// Created by igor on 15/12/2026.
//

#include "video/painter/mesh_lay.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include <failsafe/enforce.hh>

namespace neutrino::detail::drawing {
    float lerp_exact(float a, float b, int i, int n) noexcept {
        if (i == n) {
            return b;
        }
        return a + (b - a) * (static_cast <float>(i) / static_cast <float>(n));
    }

    void apply_effects(laid_mesh& m, int cols, int rows, std::span <const mesh_effect> effects,
                       const char* not_finite) {
        auto grid = mesh_grid_access::make(cols, rows, m.corners);
        for (const mesh_effect& effect : effects) {
            effect(grid);
        }
        const bool finite = std::ranges::all_of(m.corners, [](const vertex& v) {
            return std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.uv.u)
                   && std::isfinite(v.uv.v);
        });
        ENFORCE(finite, not_finite);
        m.indices.reserve(static_cast <std::size_t>(cols) * static_cast <std::size_t>(rows) * 6);
        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < cols; ++col) {
                const int tl = row * (cols + 1) + col;
                const int tr = tl + 1;
                const int bl = tl + cols + 1;
                const int br = bl + 1;
                m.indices.insert(m.indices.end(), {tl, tr, br, tl, br, bl});
            }
        }
    }

    void separate(laid_mesh& m) {
        std::vector <vertex> corners;
        corners.reserve(m.indices.size());
        for (const int k : m.indices) {
            corners.push_back(m.corners[static_cast <std::size_t>(k)]);
        }
        m.corners = std::move(corners);
        for (std::size_t i = 0; i < m.indices.size(); ++i) {
            m.indices[i] = static_cast <int>(i);
        }
    }
}
