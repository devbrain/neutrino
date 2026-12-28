//
// Created by igor on 22/11/2026.
//

#include "video/painter/composite_draw.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <vector>

#include <failsafe/enforce.hh>

#include <neutrino/video/device.hh>
#include <neutrino/video/texture/texture.hh>

#include "video/sdl/blend_mode_sdl.hh"
#include "video/draw_failures.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/mesh_clamp.hh"
#include "video/painter/mesh_lay.hh"
#include "video/sdl/flip_mode_sdl.hh"

namespace neutrino::detail {
    namespace {
        [[nodiscard]] std::uint8_t times(std::uint8_t v, float factor) noexcept {
            return static_cast <std::uint8_t>(std::lround(static_cast <float>(v) * factor));
        }

        [[nodiscard]] bool valid_scale(float v) noexcept {
            return std::isfinite(v) && v >= 0.0f;
        }

        // The pivot in the target's pixels: @p pivot, in render units from @p frame's top-left,
        // or @p frame's centre.
        [[nodiscard]] fpoint frame_point(const sdlpp::rect <float>& frame, // sdlpp-ok: internal
                                         const std::optional <render_delta>& pivot,
                                         const pixel_mapping& px) noexcept {
            if (!pivot) {
                return {frame.x + frame.w / 2.0f, frame.y + frame.h / 2.0f};
            }
            const fpoint d = px.scaled(*pivot);
            return {frame.x + d.x, frame.y + d.y};
        }

        constexpr int max_cells = 256; // each way, as draw_mesh()'s

        // The pixels of a texture of @p size that mirrors the target that hold the render
        // area: the area itself inside letterbox bars, all of the texture where the area
        // reaches past the target (an overscan, or an integer scale on a smaller target), whose
        // texture holds only the part shown. Empty if they miss.
        [[nodiscard]] sdlpp::rect <float> held_area(dim size, const pixel_mapping& px) noexcept { // sdlpp-ok: internal
            const float x0 = std::max(px.area.x, 0.0f);
            const float y0 = std::max(px.area.y, 0.0f);
            const float x1 = std::min(px.area.x + px.area.w, static_cast <float>(size.width));
            const float y1 = std::min(px.area.y + px.area.h, static_cast <float>(size.height));
            return {x0, y0, std::max(x1 - x0, 0.0f), std::max(y1 - y0, 0.0f)};
        }

        // Whether @p r, in render units, lies on a texture of @p size that mirrors the target:
        // inside the render area, and on the pixels the texture holds (held_area()). Its edges
        // are turned into pixels in doubles, multiplied before divided, so an edge exactly on
        // the texture's is judged exactly.
        [[nodiscard]] bool on_mirrored_texture(const rect& r, dim size, const pixel_mapping& px) noexcept {
            if (r.x < 0 || r.y < 0 || std::int64_t{r.x} + r.w > px.units.width
                || std::int64_t{r.y} + r.h > px.units.height) {
                return false;
            }
            const auto pixel = [](float area_at, float area_side, int units, std::int64_t at) {
                return static_cast <double>(area_at)
                       + static_cast <double>(at) * static_cast <double>(area_side) / units;
            };
            return pixel(px.area.x, px.area.w, px.units.width, r.x) >= 0.0
                   && pixel(px.area.x, px.area.w, px.units.width, std::int64_t{r.x} + r.w) <= size.width
                   && pixel(px.area.y, px.area.h, px.units.height, r.y) >= 0.0
                   && pixel(px.area.y, px.area.h, px.units.height, std::int64_t{r.y} + r.h) <= size.height;
        }

        [[nodiscard]] bool valid_grid(grid_size g) noexcept {
            return g.cols >= 1 && g.cols <= max_cells && g.rows >= 1 && g.rows <= max_cells;
        }

        // An unset grid's cells each way for a layer whose larger side is @p larger render units:
        // the fewest with which it strays under half a render unit, turned any way, as
        // draw_mesh()'s default does for a 128-unit picture: the error grows
        // with the side and falls with the square of the cells.
        [[nodiscard]] int cells_for(double larger) noexcept {
            const double n = std::ceil(9.0 * std::sqrt(larger / 128.0));
            return static_cast <int>(std::clamp(n, 9.0, static_cast <double>(max_cells)));
        }

        // Draws @p t through @p s's effects: a grid over @p grid_part (in
        // the texture's pixels) is laid where @p p puts those points, in render units, run
        // through the effects, and drawn in the target's pixels, clamped. The cells laid past
        // @p held, the pixels the texture holds, are not drawn (keep_laid_within()).
        void draw_through_effects(texture& t, const layer_style& s, const composite_placement& p,
                                  const sdlpp::rect <float>& grid_part, const sdlpp::rect <float>& held, // sdlpp-ok: internal
                                  const pixel_mapping& px) {
            using drawing::laid_mesh;
            using drawing::lerp_exact;
            const auto in_render = [&px](fpoint pixel) {
                return render_pos{(pixel.x - px.area.x) / px.scale_x, (pixel.y - px.area.y) / px.scale_y};
            };
            const auto placed = [&](float tx, float ty) { return target_point(p, fpoint{tx, ty}); };
            const float x0 = grid_part.x;
            const float y0 = grid_part.y;
            const float x1 = grid_part.x + grid_part.w;
            const float y1 = grid_part.y + grid_part.h;

            // The sides of the rectangle the flat settings give, in render units: the larger
            // sizes an unset grid. Measured before the turn and away from the target's corner,
            // so the grid stays as the layer turns or moves.
            // @p shown of the @p part placed on @p on pixels, at @p per_unit pixels a unit.
            const auto side = [](float shown, float part, float on, float per_unit) {
                return static_cast <double>(shown) * static_cast <double>(on)
                       / (static_cast <double>(part) * static_cast <double>(per_unit));
            };
            const double across = side(grid_part.w, p.part.w, p.destination.w, px.scale_x);
            const double down = side(grid_part.h, p.part.h, p.destination.h, px.scale_y);
            const int n = cells_for(std::max(across, down));
            const grid_size grid = s.grid.value_or(grid_size{n, n});

            const float opacity = std::clamp(s.opacity, 0.0f, 1.0f);
            const color start{s.tint.r, s.tint.g, s.tint.b, times(255, opacity)};
            const dim size = t.size();
            const auto w = static_cast <float>(size.width);
            const auto h = static_cast <float>(size.height);
            laid_mesh m;
            m.corners.reserve(static_cast <std::size_t>(grid.cols + 1) * static_cast <std::size_t>(grid.rows + 1));
            for (int row = 0; row <= grid.rows; ++row) {
                for (int col = 0; col <= grid.cols; ++col) {
                    const float tx = lerp_exact(x0, x1, col, grid.cols);
                    const float ty = lerp_exact(y0, y1, row, grid.rows);
                    m.corners.push_back(vertex{.position = in_render(placed(tx, ty)), .color = start,
                                               .uv = {tx / w, ty / h}});
                }
            }
            // A grid laid past the pixels the texture holds: the point each corner is laid on,
            // to cut it by after the effects.
            const bool past_held = x0 < held.x || y0 < held.y || x1 > held.x + held.w || y1 > held.y + held.h;
            std::vector <uv_pos> laid;
            if (past_held) {
                laid.reserve(m.corners.size());
                for (const vertex& v : m.corners) {
                    laid.push_back(v.uv);
                }
            }
            drawing::apply_effects(m, grid.cols, grid.rows, s.effects,
                                   "a layer's effects left a corner that is not finite");
            if (past_held) {
                drawing::keep_laid_within(m.corners, m.indices, laid, uv_pos{held.x / w, held.y / h},
                                          uv_pos{(held.x + held.w) / w, (held.y + held.h) / h});
            }
            drawing::separate(m);

            // Into the target's pixels. The colour is in the corners: the texture's own
            // modulation is left neutral, so nothing multiplies twice.
            auto& native = t.native();
            if (!native.set_blend_mode(composite_blend(s.blend, opacity)).has_value()
                || !native.set_color_mod(color{255, 255, 255, 255}).has_value()
                || !native.set_alpha_mod(255).has_value()) {
                count_draw_failure();
                return;
            }
            std::vector <sdlpp::vertex> out; // sdlpp-ok: internal
            out.reserve(m.corners.size());
            for (const vertex& v : m.corners) {
                out.push_back(sdlpp::vertex{ // sdlpp-ok: internal
                    .position = sdlpp::render_pos{px.area.x + v.position.x * px.scale_x, // sdlpp-ok: internal
                                                  px.area.y + v.position.y * px.scale_y},
                    .color = drawing::vertex_tint(v.color, t.alpha_mode()),
                    .tex_coord = sdlpp::uv_pos{v.uv.u, v.uv.v}}); // sdlpp-ok: internal
            }
            auto& r = get_renderer();
            const drawing::address_mode_scope clamp(r, sdlpp::texture_address_mode::clamp); // sdlpp-ok: internal
            // With separate()'s indices: given none, SDL's software renderer finds shared corners
            // by their values and takes the rectangle shortcut separate() keeps it from.
            if (!r.render_geometry(native, std::span <const sdlpp::vertex>(out), // sdlpp-ok: internal
                                   std::span <const int>(m.indices)).has_value()) {
                count_draw_failure();
            }
        }
    }

    sdlpp::blend_mode premultiplied(blend_mode mode) noexcept { // sdlpp-ok: internal
        return to_sdl_blend(mode, alpha_mode::premultiplied);
    }

    sdlpp::blend_mode composite_blend(blend_mode mode, float opacity) noexcept { // sdlpp-ok: internal
        // SDL's mod (src × dst) ignores alpha, so it cannot fade. Below full opacity a mod
        // layer is drawn with mul (src × dst + dst × (1 − srcA)): with colour and alpha
        // scaled by the opacity o, an opaque pixel c gives dst × (1 − o + c × o), the tint
        // faded by o. A mod layer is cleared to opaque white, so its pixels are opaque.
        if (mode == blend_mode::mod && std::clamp(opacity, 0.0f, 1.0f) < 1.0f) {
            return sdlpp::blend_mode::mul; // sdlpp-ok: internal
        }
        return premultiplied(mode);
    }

    bool apply_style_modulation(texture& t, const layer_style& s) {
        auto& native = t.native();
        const float opacity = std::clamp(s.opacity, 0.0f, 1.0f);
        const color mod{times(s.tint.r, opacity), times(s.tint.g, opacity), times(s.tint.b, opacity), 255};
        return native.set_blend_mode(composite_blend(s.blend, opacity)).has_value()
               && native.set_color_mod(mod).has_value()
               && native.set_alpha_mod(times(255, opacity)).has_value();
    }

    pixel_mapping pixel_mapping::of_bound_target() {
        pixel_mapping m;
        m.target = bound_target_geometry();
        m.area = {0.0f, 0.0f, static_cast <float>(m.target.size.width), static_cast <float>(m.target.size.height)};
        m.units = m.target.size;
        if (m.target.mode != sdlpp::logical_presentation::disabled && !m.target.logical.empty()) { // sdlpp-ok: internal
            if (const auto shown = get_renderer().get_logical_presentation_rect()) {
                m.area = sdlpp::rect <float>{shown->x, shown->y, shown->w, shown->h}; // sdlpp-ok: internal
                m.scale_x = shown->w / static_cast <float>(m.target.logical.width);
                m.scale_y = shown->h / static_cast <float>(m.target.logical.height);
                m.units = m.target.logical;
            }
        }
        return m;
    }

    fpoint pixel_mapping::origin() const noexcept {
        return {std::floor(area.x), std::floor(area.y)};
    }

    sdlpp::rect <float> pixel_mapping::to_pixels(const rect& r) const noexcept { // sdlpp-ok: internal
        return {area.x + static_cast <float>(r.x) * scale_x, area.y + static_cast <float>(r.y) * scale_y,
                static_cast <float>(r.w) * scale_x, static_cast <float>(r.h) * scale_y};
    }

    sdlpp::rect <float> pixel_mapping::to_pixels(const render_rect& r) const noexcept { // sdlpp-ok: internal
        return {area.x + r.x * scale_x, area.y + r.y * scale_y, r.w * scale_x, r.h * scale_y};
    }

    fpoint pixel_mapping::scaled(const render_delta& d) const noexcept {
        return {d.x * scale_x, d.y * scale_y};
    }

    pixel_space::pixel_space()
        : pixel_space(pixel_mapping::of_bound_target()) {
    }

    pixel_space::pixel_space(const pixel_mapping& mapping)
        : m_mapping(mapping) {
        auto& r = get_renderer();
        if (const auto clip = r.get_clip_rect <rect>()) {
            m_clip = *clip;                    // in render units, under the presentation
        } else {
            count_draw_failure();
        }
        apply_presentation(target_geometry{m_mapping.target.size});   // off: the target's own pixels
        if (!r.set_clip_rect(std::nullopt)) {
            count_draw_failure();
        }
    }

    pixel_space::~pixel_space() {
        try {
            apply_presentation(m_mapping.target);
            auto& r = get_renderer();
            const auto put = m_clip ? r.set_clip_rect(*m_clip) : r.set_clip_rect(std::nullopt);
            if (!put) {
                count_draw_failure();
            }
        } catch (...) {
            count_draw_failure();
        }
    }

    const pixel_mapping& pixel_space::mapping() const noexcept {
        return m_mapping;
    }

    bool is_identity_style(const layer_style& s) noexcept {
        // Not add: SDL's add keeps the target's alpha, so onto a transparent target it leaves
        // alpha 0 where the texture had some, which is not the texture.
        const bool copies = s.blend == blend_mode::none || s.blend == blend_mode::blend;
        return copies && s.opacity >= 1.0f && s.tint == colors::white && s.offset == render_delta{}
               && s.scale == layer_scale{1.0f} && s.rotation_degrees == 0.0f && s.flip == flip_mode::none
               && !s.source && !s.destination && s.effects.empty();
    }

    void validate_style(const layer_style& s) {
        ENFORCE(!has_diagonal_flip(s.flip), "a layer or scene canvas cannot be combined with a diagonal flip");
        ENFORCE(std::isfinite(s.rotation_degrees), "a layer's or scene canvas's rotation must be finite");
        ENFORCE(valid_scale(s.scale.x) && valid_scale(s.scale.y),
                "a layer's or scene canvas's scale must be finite and not negative:", s.scale.x, s.scale.y);
        ENFORCE(std::isfinite(s.opacity), "a layer's or scene canvas's opacity must be finite");
        ENFORCE(std::isfinite(s.offset.x) && std::isfinite(s.offset.y),
                "a layer's or scene canvas's offset must be finite:", s.offset.x, s.offset.y);
        ENFORCE(!s.pivot || (std::isfinite(s.pivot->x) && std::isfinite(s.pivot->y)),
                "a layer's or scene canvas's pivot must be finite");
        ENFORCE(!s.destination
                || (std::isfinite(s.destination->x) && std::isfinite(s.destination->y)
                    && std::isfinite(s.destination->w) && std::isfinite(s.destination->h)),
                "a layer's or scene canvas's destination must be finite");
        const grid_size grid = s.grid.value_or(grid_size{});
        ENFORCE(valid_grid(grid), "a layer's grid is 1 to", max_cells, "cells each way, not", grid.cols, "x",
                grid.rows);
        ENFORCE(std::ranges::all_of(s.effects, [](const mesh_effect& e) { return static_cast <bool>(e); }),
                "a layer's effect is empty");
    }

    std::optional <composite_placement> place_composited(dim size, const layer_style& s, in_place where,
                                                         const pixel_mapping& px) {
        validate_style(s);

        if (size.empty()) {
            return std::nullopt;
        }
        if (s.source) {
            // In the units it is given in: the render area's for a texture that mirrors the
            // target, of which it holds only the part shown; the texture's own pixels
            // otherwise.
            const rect& r = *s.source;
            const bool has_area = r.w > 0 && r.h > 0;
            if (where == in_place::mirrored) {
                ENFORCE(has_area && on_mirrored_texture(r, size, px), "a layer's source part", r.x, r.y, r.w, r.h,
                        "is not on the part of the", px.units.width, "x", px.units.height,
                        "render area that the layer holds, or has no area");
            } else {
                ENFORCE(has_area && r.x >= 0 && r.y >= 0 && std::int64_t{r.x} + r.w <= size.width
                        && std::int64_t{r.y} + r.h <= size.height,
                        "a layer's source part", r.x, r.y, r.w, r.h, "is not inside the", size.width, "x", size.height,
                        "layer, or has no area");
            }
        }
        using frect = sdlpp::rect <float>; // sdlpp-ok: internal
        composite_placement placed;
        // The part drawn, in the texture's pixels. A texture that mirrors the target takes its
        // source in render units, like everything else drawn into it; one with a size of its
        // own in its own pixels.
        if (s.source) {
            const rect& r = *s.source;
            placed.source = where == in_place::mirrored
                                ? px.to_pixels(r)
                                : frect{static_cast <float>(r.x), static_cast <float>(r.y),
                                        static_cast <float>(r.w), static_cast <float>(r.h)};
        } else if (s.destination && where == in_place::mirrored) {
            // Stretched onto a destination: the picture the texture holds, not the letterbox
            // bars around it, nor what an overscan cuts off.
            placed.source = held_area(size, px);
            if (placed.source->w <= 0.0f || placed.source->h <= 0.0f) {
                return std::nullopt;
            }
        }
        placed.part = placed.source.value_or(frect{0.0f, 0.0f, static_cast <float>(size.width),
                                                   static_cast <float>(size.height)});
        const frect& part = placed.part;

        // The rectangle the texture is drawn onto, in pixels.
        frect dst;
        if (s.destination) {
            dst = px.to_pixels(*s.destination);
        } else if (where == in_place::mirrored) {
            dst = part;                        // the same pixels: 1:1
        } else {
            const auto& area = px.area;
            const float kx = area.w / static_cast <float>(size.width);
            const float ky = area.h / static_cast <float>(size.height);
            dst = {area.x + part.x * kx, area.y + part.y * ky, part.w * kx, part.h * ky};
        }

        // The rectangle the pivot is measured from: the one the layer is drawn onto, except
        // for a texture that mirrors the target drawn whole, which is copied whole, bars
        // included, so the copy stays exact, but placed as the render area it shows.
        const frect frame = !s.destination && !s.source && where == in_place::mirrored ? px.area : dst;
        fpoint pivot = frame_point(frame, s.pivot, px);

        // Scaled about the pivot, which stays where it is; then moved by the offset.
        dst.x = pivot.x + (dst.x - pivot.x) * s.scale.x;
        dst.y = pivot.y + (dst.y - pivot.y) * s.scale.y;
        dst.w *= s.scale.x;
        dst.h *= s.scale.y;
        const fpoint offset = px.scaled(s.offset);
        dst.x += offset.x;
        dst.y += offset.y;
        if (dst.w <= 0.0f || dst.h <= 0.0f) {
            return std::nullopt;
        }
        // The rotation's centre is measured from the destination's top-left (copy_ex's).
        placed.pivot = {pivot.x + offset.x - dst.x, pivot.y + offset.y - dst.y};
        placed.destination = dst;
        placed.rotation_degrees = s.rotation_degrees;
        placed.flip = s.flip;
        return placed;
    }

    fpoint texture_point(const composite_placement& p, fpoint target_pixel) noexcept {
        const auto& dst = p.destination;
        // Undo the rotation about the pivot: SDL turns a point (x, y) from the centre to
        // (x cos a - y sin a, x sin a + y cos a), clockwise on a target whose y grows down.
        float x = target_pixel.x - dst.x - p.pivot.x;
        float y = target_pixel.y - dst.y - p.pivot.y;
        if (p.rotation_degrees != 0.0f) {
            const double radians = static_cast <double>(p.rotation_degrees) * std::numbers::pi / 180.0;
            const auto sine = static_cast <float>(std::sin(radians));
            const auto cosine = static_cast <float>(std::cos(radians));
            const float turned_x = x * cosine + y * sine;
            const float turned_y = y * cosine - x * sine;
            x = turned_x;
            y = turned_y;
        }
        // From the destination's top-left, as a fraction of it, the flips undone.
        float u = (x + p.pivot.x) / dst.w;
        float v = (y + p.pivot.y) / dst.h;
        if (has(p.flip, flip_mode::horizontal)) {
            u = 1.0f - u;
        }
        if (has(p.flip, flip_mode::vertical)) {
            v = 1.0f - v;
        }
        return {p.part.x + u * p.part.w, p.part.y + v * p.part.h};
    }

    fpoint target_point(const composite_placement& p, fpoint texel) noexcept {
        const auto& dst = p.destination;
        // As a fraction of the drawn part, flipped, then from the pivot in the destination.
        float u = (texel.x - p.part.x) / p.part.w;
        float v = (texel.y - p.part.y) / p.part.h;
        if (has(p.flip, flip_mode::horizontal)) {
            u = 1.0f - u;
        }
        if (has(p.flip, flip_mode::vertical)) {
            v = 1.0f - v;
        }
        float x = u * dst.w - p.pivot.x;
        float y = v * dst.h - p.pivot.y;
        if (p.rotation_degrees != 0.0f) {
            // SDL's turn: (x cos a - y sin a, x sin a + y cos a), clockwise as y grows down.
            const double radians = static_cast <double>(p.rotation_degrees) * std::numbers::pi / 180.0;
            const auto sine = static_cast <float>(std::sin(radians));
            const auto cosine = static_cast <float>(std::cos(radians));
            const float turned_x = x * cosine - y * sine;
            const float turned_y = x * sine + y * cosine;
            x = turned_x;
            y = turned_y;
        }
        return {dst.x + p.pivot.x + x, dst.y + p.pivot.y + y};
    }

    void draw_composited(texture& t, const layer_style& s, in_place where,
                         const pixel_space& space) {
        const auto placed = place_composited(t.size(), s, where, space.mapping());
        if (!placed) {
            return;
        }
        if (!s.effects.empty()) {
            // A texture that mirrors the target, drawn whole, is placed as the render area it
            // shows (its pivot too), and its grid covers the render area, not the bars around
            // it: laid as a layer with a size of its own is, so the same effect on the same
            // grid moves both alike under any presentation. It holds only the pixels the
            // target shows: the cells laid where an overscan or a smaller target cuts the
            // render area off are not drawn.
            const bool whole_mirrored = !s.source && !s.destination && where == in_place::mirrored;
            const auto grid_part = whole_mirrored ? space.mapping().area : placed->part;
            const auto held = whole_mirrored ? held_area(t.size(), space.mapping()) : placed->part;
            if (held.w > 0.0f && held.h > 0.0f) {
                draw_through_effects(t, s, *placed, grid_part, held, space.mapping());
            }
            return;
        }
        if (!apply_style_modulation(t, s)) {
            count_draw_failure();
            return;
        }
        auto& r = get_renderer();
        const auto& native = t.native();
        const bool ok = (placed->rotation_degrees == 0.0f && placed->flip == flip_mode::none)
                            ? r.copy(native, placed->source, placed->destination).has_value()
                            : r.copy_ex(native, placed->source, placed->destination,
                                        static_cast <double>(placed->rotation_degrees),
                                        sdlpp::point <float>{placed->pivot.x, placed->pivot.y}, // sdlpp-ok: internal
                                        to_sdl_flip(placed->flip)).has_value();
        if (!ok) {
            count_draw_failure();
        }
    }
}
