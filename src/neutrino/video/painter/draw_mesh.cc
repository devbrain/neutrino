//
// Created by igor on 15/12/2026.
//

#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <failsafe/enforce.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/mesh_clamp.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace detail {
        // mesh_grid is made only here: an effect is given one and cannot make its own.
        struct mesh_grid_access {
            [[nodiscard]] static mesh_grid make(int cols, int rows, std::span <vertex> corners) noexcept {
                return {cols, rows, corners};
            }
        };
    }

    std::size_t mesh_grid::index(int col, int row) const {
        ENFORCE(col >= 0 && col <= m_cols && row >= 0 && row <= m_rows, "mesh_grid: corner", col, row,
                "is outside a grid of", m_cols, "x", m_rows, "cells");
        return static_cast <std::size_t>(row) * static_cast <std::size_t>(m_cols + 1) + static_cast <std::size_t>(col);
    }

    vertex& mesh_grid::at(int col, int row) {
        return m_corners[index(col, row)];
    }

    const vertex& mesh_grid::at(int col, int row) const {
        return m_corners[index(col, row)];
    }

    uv_pos mesh_grid::place(int col, int row) const {
        (void) index(col, row);
        return {static_cast <float>(col) / static_cast <float>(m_cols),
                static_cast <float>(row) / static_cast <float>(m_rows)};
    }

    render_rect mesh_grid::bounds() const noexcept {
        float x0 = m_corners.front().position.x;
        float y0 = m_corners.front().position.y;
        float x1 = x0;
        float y1 = y0;
        for (const vertex& v : m_corners) {
            x0 = std::min(x0, v.position.x);
            y0 = std::min(y0, v.position.y);
            x1 = std::max(x1, v.position.x);
            y1 = std::max(y1, v.position.y);
        }
        return {x0, y0, x1 - x0, y1 - y0};
    }

    mesh_effect per_corner(std::function <void(uv_pos place, vertex& corner)> rule) {
        ENFORCE(static_cast <bool>(rule), "per_corner: the rule is empty");
        return [rule = std::move(rule)](mesh_grid& grid) {
            for (int row = 0; row <= grid.rows(); ++row) {
                for (int col = 0; col <= grid.cols(); ++col) {
                    rule(grid.place(col, row), grid.at(col, row));
                }
            }
        };
    }

    namespace {
        constexpr int max_cells = 256; // each way

        void check_args(const render_rect& dst, std::span <const mesh_effect> effects, const mesh_params& params) {
            require_scene();
            // A side or a position that is not finite makes its far edge not finite too.
            ENFORCE(std::isfinite(dst.x + dst.w) && std::isfinite(dst.y + dst.h),
                    "draw_mesh: the rectangle is not finite, or its far edges are not:", dst.x, dst.y, dst.w, dst.h);
            ENFORCE(params.grid.cols >= 1 && params.grid.cols <= max_cells && params.grid.rows >= 1
                    && params.grid.rows <= max_cells,
                    "draw_mesh: a grid is 1 to", max_cells, "cells each way, not", params.grid.cols, "x",
                    params.grid.rows);
            ENFORCE(std::ranges::all_of(effects, [](const mesh_effect& e) { return static_cast <bool>(e); }),
                    "draw_mesh: an effect is empty");
        }

        [[nodiscard]] bool has_area(const render_rect& dst) noexcept {
            return dst.w > 0.0f && dst.h > 0.0f;
        }

        // The part of a source of @p size shown: @p part (in the source's own pixels), checked,
        // or all of it.
        [[nodiscard]] rect shown_part(const std::optional <rect>& part, dim size) {
            if (!part) {
                return {0, 0, size.width, size.height};
            }
            const rect& p = *part;
            ENFORCE(p.w > 0 && p.h > 0 && p.x >= 0 && p.y >= 0 && std::int64_t{p.x} + p.w <= size.width
                    && std::int64_t{p.y} + p.h <= size.height,
                    "draw_mesh: the source part", p.x, p.y, p.w, p.h, "is not inside the", size.width, "x",
                    size.height, "source, or has no area");
            return p;
        }

        // The span of @p part, as fractions of a source of @p size.
        struct uv_span {
            uv_pos from;
            uv_pos to;
        };

        [[nodiscard]] uv_span span_of(const rect& part, dim size) noexcept {
            const auto w = static_cast <float>(size.width);
            const auto h = static_cast <float>(size.height);
            return {{static_cast <float>(part.x) / w, static_cast <float>(part.y) / h},
                    {static_cast <float>(part.x + part.w) / w, static_cast <float>(part.y + part.h) / h}};
        }

        // A grid of corners and its triangles, laid over a rectangle and changed by the effects.
        struct laid_mesh {
            std::vector <vertex> corners;
            std::vector <int> indices;
        };

        [[nodiscard]] float lerp(float a, float b, int i, int n) noexcept {
            // Exact at both ends: i == n gives b, not a + (b - a) rounded.
            if (i == n) {
                return b;
            }
            return a + (b - a) * (static_cast <float>(i) / static_cast <float>(n));
        }

        [[nodiscard]] laid_mesh lay(const render_rect& dst, uv_span uv, std::span <const mesh_effect> effects,
                                    const mesh_params& params) {
            const int cols = params.grid.cols;
            const int rows = params.grid.rows;
            laid_mesh m;
            m.corners.reserve(static_cast <std::size_t>(cols + 1) * static_cast <std::size_t>(rows + 1));
            for (int row = 0; row <= rows; ++row) {
                for (int col = 0; col <= cols; ++col) {
                    m.corners.push_back(vertex{
                        .position = {lerp(dst.x, dst.x + dst.w, col, cols), lerp(dst.y, dst.y + dst.h, row, rows)},
                        .color = params.tint,
                        .uv = {lerp(uv.from.u, uv.to.u, col, cols), lerp(uv.from.v, uv.to.v, row, rows)}});
                }
            }
            auto grid = detail::mesh_grid_access::make(cols, rows, m.corners);
            for (const mesh_effect& effect : effects) {
                effect(grid);
            }
            for (const vertex& v : m.corners) {
                ENFORCE(std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.uv.u)
                        && std::isfinite(v.uv.v),
                        "draw_mesh: a corner is not finite after the effects");
            }
            // Each cell two triangles, top-left / top-right / bottom-right and top-left /
            // bottom-right / bottom-left, as a quad is drawn.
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
            return m;
        }

    }

    // --- A picture's clamp (painter.md §2.18) ---------------------------------------------------
    //
    // A triangle whose points leave the picture is cut along its edges (u and v at 0 and 1), and
    // each piece's points are clamped: inside, the picture as the effects left it; beyond an edge,
    // its edge pixels, stretched -- as a texture's clamp draws per pixel. Clamping the corners
    // alone would squeeze the picture into the cells that cross an edge. A triangle is affine in
    // what it shows, so a cut is exact.
    namespace {
        // A piece of a triangle. A crossing's coordinate along its cut is set to the cut exactly,
        // so the cuts along u leave at most 5 corners (a triangle cut twice). Its other coordinate
        // is rounded, and for points far outside the picture a piece can come out of the u cuts
        // no longer convex in v: the two cuts along v then leave at most 9 corners (each corner
        // pattern of a piece of 5, counted). Never more, so add() cannot fail.
        struct piece {
            std::array <vertex, 9> corners{};
            std::size_t n{};

            void add(const vertex& v) {
                ENFORCE(n < corners.size(), "draw_mesh: a cut piece has more than", corners.size(), "corners");
                corners[n++] = v;
            }
        };

        enum class uv_axis : bool { u, v };

        [[nodiscard]] float along(const vertex& v, uv_axis axis) noexcept {
            return axis == uv_axis::u ? v.uv.u : v.uv.v;
        }

        // Where the edge a-b crosses @p axis = @p value, worked out in double from the edge's
        // lesser end: the same point from either end, so an edge two triangles share is cut at
        // one point in both and no crack opens between them; and finite for any finite points.
        [[nodiscard]] vertex crossing(const vertex& a, const vertex& b, uv_axis axis, float value) noexcept {
            const auto key = [](const vertex& x) {
                return std::tuple{x.position.x, x.position.y, x.uv.u, x.uv.v};
            };
            const bool a_first = key(a) < key(b);
            const vertex& p = a_first ? a : b;
            const vertex& q = a_first ? b : a;
            const double from = along(p, axis);
            const double t = (static_cast <double>(value) - from) / (static_cast <double>(along(q, axis)) - from);
            const auto at = [t](float f, float to) {
                return static_cast <float>(static_cast <double>(f) + (static_cast <double>(to) - f) * t);
            };
            const auto mix = [t](std::uint8_t f, std::uint8_t to) {
                const double c = f + (static_cast <double>(to) - f) * t;
                return static_cast <std::uint8_t>(std::clamp(std::lround(c), 0L, 255L));
            };
            vertex x;
            x.position = {at(p.position.x, q.position.x), at(p.position.y, q.position.y)};
            x.color = color{mix(p.color.r, q.color.r), mix(p.color.g, q.color.g), mix(p.color.b, q.color.b),
                            mix(p.color.a, q.color.a)};
            x.uv = axis == uv_axis::u ? uv_pos{value, at(p.uv.v, q.uv.v)} : uv_pos{at(p.uv.u, q.uv.u), value};
            return x;
        }

        // @p in cut along @p axis = @p value into what lies on each side, or kept whole when the
        // line misses it.
        void cut(const piece& in, uv_axis axis, float value, std::vector <piece>& out) {
            bool below = false;
            bool above = false;
            for (std::size_t i = 0; i < in.n; ++i) {
                below = below || along(in.corners[i], axis) < value;
                above = above || along(in.corners[i], axis) > value;
            }
            if (!(below && above)) {
                out.push_back(in);
                return;
            }
            piece lo;
            piece hi;
            for (std::size_t i = 0; i < in.n; ++i) {
                const vertex& a = in.corners[i];
                const vertex& b = in.corners[(i + 1) % in.n];
                const float ca = along(a, axis);
                const float cb = along(b, axis);
                if (ca <= value) {
                    lo.add(a);
                }
                if (ca >= value) {
                    hi.add(a);
                }
                if ((ca < value && cb > value) || (ca > value && cb < value)) {
                    const vertex x = crossing(a, b, axis, value);
                    lo.add(x);
                    hi.add(x);
                }
            }
            out.push_back(lo);
            out.push_back(hi);
        }

        [[nodiscard]] bool within_picture(const vertex& v) noexcept {
            return v.uv.u >= 0.0f && v.uv.u <= 1.0f && v.uv.v >= 0.0f && v.uv.v <= 1.0f;
        }

        void clamp_uv(vertex& v) noexcept {
            v.uv = {std::clamp(v.uv.u, 0.0f, 1.0f), std::clamp(v.uv.v, 0.0f, 1.0f)};
        }
    }

    namespace detail::drawing {
        void clamp_to_picture(std::vector <vertex>& corners, std::vector <int>& indices) {
            std::vector <int> kept;
            kept.reserve(indices.size());
            std::vector <piece> pieces;
            std::vector <piece> next;
            constexpr std::array <std::pair <uv_axis, float>, 4> edges{
                {{uv_axis::u, 0.0f}, {uv_axis::u, 1.0f}, {uv_axis::v, 0.0f}, {uv_axis::v, 1.0f}}};
            const std::size_t laid = corners.size();
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
                const std::array <int, 3> tri{indices[i], indices[i + 1], indices[i + 2]};
                const auto corner = [&](int k) -> const vertex& { return corners[static_cast <std::size_t>(k)]; };
                if (std::ranges::all_of(tri, [&](int k) { return within_picture(corner(k)); })) {
                    kept.insert(kept.end(), tri.begin(), tri.end());
                    continue;
                }
                piece whole;
                for (const int k : tri) {
                    whole.add(corner(k));
                }
                pieces.assign(1, whole);
                for (const auto& [axis, value] : edges) {
                    next.clear();
                    for (const piece& p : pieces) {
                        cut(p, axis, value, next);
                    }
                    std::swap(pieces, next);
                }
                for (piece& p : pieces) {
                    const auto first = static_cast <int>(corners.size());
                    for (std::size_t k = 0; k < p.n; ++k) {
                        clamp_uv(p.corners[k]);
                        corners.push_back(p.corners[k]);
                    }
                    for (std::size_t k = 1; k + 1 < p.n; ++k) {
                        kept.insert(kept.end(), {first, first + static_cast <int>(k), first + static_cast <int>(k) + 1});
                    }
                }
            }
            for (std::size_t k = 0; k < laid; ++k) {
                clamp_uv(corners[k]);
            }
            indices = std::move(kept);
        }
    }

    namespace {
        // Each triangle given its own three corners. SDL's software renderer takes two triangles in
        // a row that share two corners and make an axis-aligned rectangle for a copy (painter.md
        // §2.17): it truncates the copy's position and size apart, so cells at fractional places
        // leave a pixel between them, and it leaves the corners' colour on the texture. A mesh's
        // cells are drawn as triangles everywhere. GPU renderers expand indices into vertices
        // anyway, so this costs them nothing.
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

    namespace detail {
        void draw_mesh(const render_rect& dst, atlas_address picture, std::span <const mesh_effect> effects,
                       const mesh_params& params) {
            check_args(dst, effects, params);
            if (!picture.atlas.valid() || !has_area(dst)) {
                return; // no picture, or nowhere to draw it
            }
            auto [page, place] = require_texture_registry().get(picture.atlas, picture.picture_idx);
            const rect part = shown_part(params.source, dim{place.w, place.h});
            if (effects.empty()) {
                // One quad: the part's copy, as draw_picture stretches a picture.
                draw_texture(page, dst, {.src = rect{place.x + part.x, place.y + part.y, part.w, part.h},
                                         .tint = params.tint});
                return;
            }
            laid_mesh m = lay(dst, span_of(part, dim{place.w, place.h}), effects, params);
            clamp_to_picture(m.corners, m.indices); // its neighbours on the atlas page never show
            separate(m);
            draw_geometry(m.corners, m.indices, picture);
        }

        void draw_mesh(const render_rect& dst, const texture& source, std::span <const mesh_effect> effects,
                       const mesh_params& params) {
            check_args(dst, effects, params);
            ENFORCE(params.wrap == uv_wrap::clamp || params.wrap == uv_wrap::repeat, "draw_mesh: unknown uv_wrap",
                    static_cast <int>(params.wrap));
            require_not_target(source, "draw_mesh");
            if (!has_area(dst)) {
                return; // nowhere to draw it
            }
            const rect part = shown_part(params.source, source.size());
            if (effects.empty()) {
                // One quad: the part's copy, as draw_texture draws it.
                draw_texture(source, dst, {.src = part, .tint = params.tint});
                return;
            }
            laid_mesh m = lay(dst, span_of(part, source.size()), effects, params);
            separate(m);
            draw_geometry(m.corners, m.indices, source, params.wrap);
        }
    }

    void draw_mesh(const rect& dst, atlas_address picture, std::span <const mesh_effect> effects,
                   const mesh_params& params) {
        detail::draw_mesh(as_render(dst), picture, effects, params);
    }

    void draw_mesh(const rect& dst, atlas_address picture, std::initializer_list <mesh_effect> effects,
                   const mesh_params& params) {
        detail::draw_mesh(as_render(dst), picture,
                          std::span <const mesh_effect>(effects.begin(), effects.size()), params);
    }

    void draw_mesh(const rect& dst, const texture& source, std::span <const mesh_effect> effects,
                   const mesh_params& params) {
        detail::draw_mesh(as_render(dst), source, effects, params);
    }

    void draw_mesh(const rect& dst, const texture& source, std::initializer_list <mesh_effect> effects,
                   const mesh_params& params) {
        detail::draw_mesh(as_render(dst), source,
                          std::span <const mesh_effect>(effects.begin(), effects.size()), params);
    }
}
