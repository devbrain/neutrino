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
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/mesh_clamp.hh"
#include "video/painter/mesh_lay.hh"

namespace neutrino {
    using namespace detail::drawing;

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

        // A grid laid over a rectangle and changed by the effects.
        [[nodiscard]] laid_mesh lay(const render_rect& dst, uv_span uv, std::span <const mesh_effect> effects,
                                    const mesh_params& params) {
            const int cols = params.grid.cols;
            const int rows = params.grid.rows;
            laid_mesh m;
            m.corners.reserve(static_cast <std::size_t>(cols + 1) * static_cast <std::size_t>(rows + 1));
            for (int row = 0; row <= rows; ++row) {
                for (int col = 0; col <= cols; ++col) {
                    m.corners.push_back(vertex{
                        .position = {lerp_exact(dst.x, dst.x + dst.w, col, cols),
                                     lerp_exact(dst.y, dst.y + dst.h, row, rows)},
                        .color = params.tint,
                        .uv = {lerp_exact(uv.from.u, uv.to.u, col, cols), lerp_exact(uv.from.v, uv.to.v, row, rows)}});
                }
            }
            apply_effects(m, cols, rows, effects, "draw_mesh: a corner is not finite after the effects");
            return m;
        }

    }

    // --- A picture's clamp and a layer's cut -----------------------------------------------------
    //
    // A picture's clamp: a triangle whose points leave the picture is cut along its edges (u and
    // v at 0 and 1), and each piece's points are clamped: inside, the picture as the effects left
    // it; beyond an edge, its edge pixels, stretched -- as a texture's clamp draws per pixel.
    // Clamping the corners alone would squeeze the picture into the cells that cross an edge.
    //
    // A layer's cut: a triangle laid partly past the pixels the layer's texture holds is cut
    // along their edges by the points its corners were laid on, before the effects, and the
    // pieces past them are dropped. What the effects did is kept: a point they moved past the
    // texture's edge is still clamped by the texture.
    //
    // A triangle is affine in all it carries, so a cut is exact either way.
    namespace {
        // A corner as the cuts see it: the vertex drawn, and the point it is cut by -- its own
        // point of the picture for a picture's clamp, the point it was laid on for a layer's cut.
        struct cut_corner {
            vertex drawn;
            uv_pos at;
        };

        // What a cut is by: the drawn point itself (a picture's clamp), or a point of its own (a
        // layer's cut).
        enum class cut_by : bool { drawn_point, laid_point };

        // A piece of a triangle. A crossing's coordinate along its cut is set to the cut exactly,
        // so the cuts along u leave at most 5 corners (a triangle cut twice). Its other coordinate
        // is rounded, and for points far outside the picture a piece can come out of the u cuts
        // no longer convex in v: the two cuts along v then leave at most 9 corners (each corner
        // pattern of a piece of 5, counted). Never more, so add() cannot fail.
        struct piece {
            std::array <cut_corner, 9> corners{};
            std::size_t n{};

            void add(const cut_corner& c) {
                ENFORCE(n < corners.size(), "draw_mesh: a cut piece has more than", corners.size(), "corners");
                corners[n++] = c;
            }
        };

        enum class uv_axis : bool { u, v };

        [[nodiscard]] float along(const cut_corner& c, uv_axis axis) noexcept {
            return axis == uv_axis::u ? c.at.u : c.at.v;
        }

        // Where the edge a-b crosses @p axis = @p value, worked out in double from the edge's
        // lesser end: the same point from either end, so an edge two triangles share is cut at
        // one point in both and no crack opens between them; and finite for any finite points.
        [[nodiscard]] cut_corner crossing(const cut_corner& a, const cut_corner& b, uv_axis axis, float value,
                                          cut_by by) noexcept {
            const auto key = [](const cut_corner& x) {
                return std::tuple{x.drawn.position.x, x.drawn.position.y, x.drawn.uv.u, x.drawn.uv.v, x.at.u,
                                  x.at.v};
            };
            const bool a_first = key(a) < key(b);
            const cut_corner& p = a_first ? a : b;
            const cut_corner& q = a_first ? b : a;
            const double from = along(p, axis);
            const double t = (static_cast <double>(value) - from) / (static_cast <double>(along(q, axis)) - from);
            const auto at = [t](float f, float to) {
                return static_cast <float>(static_cast <double>(f) + (static_cast <double>(to) - f) * t);
            };
            const auto mix = [t](std::uint8_t f, std::uint8_t to) {
                const double c = f + (static_cast <double>(to) - f) * t;
                return static_cast <std::uint8_t>(std::clamp(std::lround(c), 0L, 255L));
            };
            cut_corner x;
            x.at = axis == uv_axis::u ? uv_pos{value, at(p.at.v, q.at.v)} : uv_pos{at(p.at.u, q.at.u), value};
            vertex& d = x.drawn;
            d.position = {at(p.drawn.position.x, q.drawn.position.x), at(p.drawn.position.y, q.drawn.position.y)};
            d.color = color{mix(p.drawn.color.r, q.drawn.color.r), mix(p.drawn.color.g, q.drawn.color.g),
                            mix(p.drawn.color.b, q.drawn.color.b), mix(p.drawn.color.a, q.drawn.color.a)};
            d.uv = by == cut_by::drawn_point ? x.at : uv_pos{at(p.drawn.uv.u, q.drawn.uv.u), at(p.drawn.uv.v, q.drawn.uv.v)};
            return x;
        }

        // Whether any of @p in lies below, and any above, @p axis = @p value.
        struct sides {
            bool below{false};
            bool above{false};
        };

        [[nodiscard]] sides sides_of(const piece& in, uv_axis axis, float value) noexcept {
            sides s;
            for (std::size_t i = 0; i < in.n; ++i) {
                s.below = s.below || along(in.corners[i], axis) < value;
                s.above = s.above || along(in.corners[i], axis) > value;
            }
            return s;
        }

        // @p in, which the line crosses, split along @p axis = @p value into what lies on each
        // side.
        void split(const piece& in, uv_axis axis, float value, cut_by by, piece& lo, piece& hi) {
            for (std::size_t i = 0; i < in.n; ++i) {
                const cut_corner& a = in.corners[i];
                const cut_corner& b = in.corners[(i + 1) % in.n];
                const float ca = along(a, axis);
                const float cb = along(b, axis);
                if (ca <= value) {
                    lo.add(a);
                }
                if (ca >= value) {
                    hi.add(a);
                }
                if ((ca < value && cb > value) || (ca > value && cb < value)) {
                    const cut_corner x = crossing(a, b, axis, value, by);
                    lo.add(x);
                    hi.add(x);
                }
            }
        }

        // @p in cut along @p axis = @p value into what lies on each side, or kept whole when the
        // line misses it.
        void cut(const piece& in, uv_axis axis, float value, std::vector <piece>& out) {
            const sides s = sides_of(in, axis, value);
            if (!(s.below && s.above)) {
                out.push_back(in);
                return;
            }
            piece lo;
            piece hi;
            split(in, axis, value, cut_by::drawn_point, lo, hi);
            out.push_back(lo);
            out.push_back(hi);
        }

        // What of @p in lies on the kept side of @p axis = @p value, above it if @p keep_above,
        // else below; the line itself is on both.
        void keep_side(const piece& in, uv_axis axis, float value, bool keep_above, std::vector <piece>& out) {
            const sides s = sides_of(in, axis, value);
            if (!(s.below && s.above)) {
                if (keep_above ? !s.below : !s.above) {
                    out.push_back(in);
                }
                return;
            }
            piece lo;
            piece hi;
            split(in, axis, value, cut_by::laid_point, lo, hi);
            out.push_back(keep_above ? hi : lo);
        }

        // Adds @p p's corners to @p corners and its triangles, a fan, to @p kept.
        void add_piece(const piece& p, std::vector <vertex>& corners, std::vector <int>& kept) {
            const auto first = static_cast <int>(corners.size());
            for (std::size_t k = 0; k < p.n; ++k) {
                corners.push_back(p.corners[k].drawn);
            }
            for (std::size_t k = 1; k + 1 < p.n; ++k) {
                kept.insert(kept.end(), {first, first + static_cast <int>(k), first + static_cast <int>(k) + 1});
            }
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
                    whole.add({corner(k), corner(k).uv});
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
                    for (std::size_t k = 0; k < p.n; ++k) {
                        clamp_uv(p.corners[k].drawn);
                    }
                    add_piece(p, corners, kept);
                }
            }
            for (std::size_t k = 0; k < laid; ++k) {
                clamp_uv(corners[k]);
            }
            indices = std::move(kept);
        }

        void keep_laid_within(std::vector <vertex>& corners, std::vector <int>& indices,
                              std::span <const uv_pos> laid, uv_pos from, uv_pos to) {
            ENFORCE(laid.size() == corners.size(), "a layer's cut: laid points for", laid.size(), "of",
                    corners.size(), "corners");
            const auto inside = [&](int k) {
                const uv_pos& p = laid[static_cast <std::size_t>(k)];
                return p.u >= from.u && p.u <= to.u && p.v >= from.v && p.v <= to.v;
            };
            // Each edge, and whether what is kept lies above it.
            const std::array <std::tuple <uv_axis, float, bool>, 4> edges{
                {{uv_axis::u, from.u, true}, {uv_axis::u, to.u, false}, {uv_axis::v, from.v, true},
                 {uv_axis::v, to.v, false}}};
            std::vector <int> kept;
            kept.reserve(indices.size());
            std::vector <piece> pieces;
            std::vector <piece> next;
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
                const std::array <int, 3> tri{indices[i], indices[i + 1], indices[i + 2]};
                if (std::ranges::all_of(tri, inside)) {
                    kept.insert(kept.end(), tri.begin(), tri.end());
                    continue;
                }
                piece whole;
                for (const int k : tri) {
                    const auto at = static_cast <std::size_t>(k);
                    whole.add({corners[at], laid[at]});
                }
                pieces.assign(1, whole);
                for (const auto& [axis, value, keep_above] : edges) {
                    next.clear();
                    for (const piece& p : pieces) {
                        keep_side(p, axis, value, keep_above, next);
                    }
                    std::swap(pieces, next);
                }
                for (const piece& p : pieces) {
                    add_piece(p, corners, kept);
                }
            }
            indices = std::move(kept);
        }
    }

    namespace detail {
        void draw_mesh(const render_rect& dst, atlas_address picture, std::span <const mesh_effect> effects,
                       const mesh_params& params) {
            check_args(dst, effects, params);
            (void) gpu_target_draws("draw_mesh");
            if (!picture.atlas.valid() || !has_area(dst)) {
                return; // no picture, or nowhere to draw it
            }
            const auto found = require_texture_registry().picture(picture.atlas, picture.picture_idx);
            const rect& place = found.where.place;
            const rect part = shown_part(params.source, dim{place.w, place.h}); // none is inside an empty picture
            if (!found.page) {
                return; // an empty picture
            }
            const texture& page = *found.page;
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
            (void) gpu_target_draws("draw_mesh");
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
