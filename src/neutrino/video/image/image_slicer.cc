//
// Created by igor on 17/12/2026.
//

#include <neutrino/video/image/image_slicer.hh>

#include <cstdint>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>
#include <sdlpp/video/pixels.hh>

#include <neutrino/video/color.hh>

namespace neutrino {
    namespace {
        // A copy of @p sheet that blits exactly: no colour key, no blending and no colour or
        // alpha modulation, so every pixel is copied as it is, an index or a colour with its
        // alpha. The sheet itself is not changed. Copying turns the keyed pixels of a sheet with
        // an alpha channel to alpha 0 (SDL's surface conversion), which is how they draw.
        [[nodiscard]] image exact_source(const image& sheet) {
            // NB: ENFORCE the has_value(), not the expected itself -- ENFORCE moves the value out.
            auto copy = sheet.duplicate();
            ENFORCE(copy.has_value(), "Can not copy the sheet to slice it");
            if (copy->color_key()) {
                ENFORCE(copy->clear_color_key().has_value());
            }
            ENFORCE(copy->set_blend_mode(sdlpp::blend_mode::none).has_value());
            ENFORCE(copy->set_color_mod(color{255, 255, 255, 255}).has_value());
            ENFORCE(copy->set_alpha_mod(255).has_value());
            return std::move(*copy);
        }

        // Area @p area of @p sheet as a picture of its own, in the sheet's format, with its
        // palette and colour key. @p source is exact_source(sheet).
        [[nodiscard]] image piece_of(const image& source, const image& sheet, const rect& area) {
            auto piece = image::create_rgb(area.w, area.h, sheet.format());
            ENFORCE(piece.has_value(), "Can not create a picture of", area.w, "x", area.h);
            if (const auto pal = sheet.get_palette()) {
                if (const auto set = piece->set_palette(pal); !set) {
                    THROW_RUNTIME("Can not set the palette of a slice:", set.error());
                }
            }
            ENFORCE(source.blit_to <rect>(*piece, area, point{0, 0}).has_value(),
                    "Can not copy the area", area.x, area.y, area.w, area.h, "of the sheet");
            if (const auto key = sheet.color_key()) {
                ENFORCE(piece->set_color_key(*key).has_value());
            }
            return std::move(*piece);
        }

        // How many cells of @p cell, @p spacing apart, lie whole in @p extent past the margin:
        // Tiled's count (Tileset::columnCountForWidth), which needs no margin at the far edge.
        [[nodiscard]] std::int64_t whole_cells(int extent, int cell, int margin, int spacing) noexcept {
            const std::int64_t usable = std::int64_t{extent} - margin;
            if (usable < cell) {
                return 0;
            }
            return (usable + spacing) / (std::int64_t{cell} + spacing);
        }
    }

    image_bank slice_image(const image& sheet, std::span <const rect> areas, anchor pivot) {
        // SDL blits into nothing under 8 bits per pixel. Checked first, so such a sheet fails
        // whatever is asked of it, no areas included.
        ENFORCE(sdlpp::bytes_per_pixel(sheet.format()) >= 1,
                "A sheet of under 8 bits per pixel cannot be sliced; convert it first");
        const auto width = static_cast <int>(sheet.width());
        const auto height = static_cast <int>(sheet.height());
        for (std::size_t i = 0; i < areas.size(); ++i) {
            const rect& a = areas[i];
            ENFORCE(a.w > 0 && a.h > 0, "Area", i, "is empty:", a.w, "x", a.h);
            ENFORCE(a.x >= 0 && a.y >= 0 && std::int64_t{a.x} + a.w <= width && std::int64_t{a.y} + a.h <= height,
                    "Area", i, "at", a.x, a.y, "of", a.w, "x", a.h, "is not inside the sheet of", width, "x", height);
        }
        image_bank bank;
        if (areas.empty()) {
            return bank;
        }
        const image source = exact_source(sheet);
        bank.entries.reserve(areas.size());
        for (std::size_t i = 0; i < areas.size(); ++i) {
            bank.entries.push_back({piece_of(source, sheet, areas[i]), static_cast <std::uint32_t>(i), pivot});
        }
        return bank;
    }

    image_bank slice_grid(const image& sheet, const grid_params& grid, anchor pivot) {
        ENFORCE(grid.cell.width > 0 && grid.cell.height > 0, "The cell is empty:", grid.cell.width, "x",
                grid.cell.height);
        ENFORCE(grid.margin >= 0 && grid.spacing >= 0, "The margin", grid.margin, "and the spacing", grid.spacing,
                "must not be negative");
        const auto width = static_cast <int>(sheet.width());
        const auto height = static_cast <int>(sheet.height());
        const std::int64_t columns = whole_cells(width, grid.cell.width, grid.margin, grid.spacing);
        const std::int64_t rows = whole_cells(height, grid.cell.height, grid.margin, grid.spacing);
        const auto whole = static_cast <std::size_t>(columns * rows);
        if (grid.count) {
            ENFORCE(*grid.count <= whole, "The sheet of", width, "x", height, "holds", whole, "cells, not",
                    *grid.count);
        } else {
            ENFORCE(whole > 0, "The sheet of", width, "x", height, "holds no whole cell of", grid.cell.width, "x",
                    grid.cell.height);
        }
        const std::size_t count = grid.count.value_or(whole);
        std::vector <rect> areas;
        areas.reserve(count);
        // Every cell lies whole in the sheet, so its corner fits an int; the strides may not.
        const std::int64_t stride_x = std::int64_t{grid.cell.width} + grid.spacing;
        const std::int64_t stride_y = std::int64_t{grid.cell.height} + grid.spacing;
        for (std::size_t i = 0; i < count; ++i) {
            const auto column = static_cast <std::int64_t>(i) % columns;
            const auto row = static_cast <std::int64_t>(i) / columns;
            areas.push_back(rect{static_cast <int>(grid.margin + column * stride_x),
                                 static_cast <int>(grid.margin + row * stride_y),
                                 grid.cell.width, grid.cell.height});
        }
        return slice_image(sheet, areas, pivot);
    }
}
