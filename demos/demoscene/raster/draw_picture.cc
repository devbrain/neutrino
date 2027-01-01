#include "draw_picture.hh"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace demoscene {

namespace {

// The part [first, end) of the run of length from at that falls in [0, size)
struct clip {
    long long first = 0;
    long long end = 0;

    [[nodiscard]] bool empty() const noexcept { return first >= end; }
};

clip clipped(long long at, long long length, long long size) noexcept {
    return {std::max(at, 0LL), std::min(at + length, size)};
}

long long rows_of(std::size_t pixels, int width) noexcept {
    return static_cast <long long>(pixels / static_cast <std::size_t>(width));
}

} // namespace

void draw_picture(std::span <std::uint8_t> screen, int width, int x, int y, picture_view picture,
                  const picture_params& params) {
    if (width <= 0) {
        throw std::invalid_argument("draw_picture: rows of no pixels");
    }
    if (picture.width < 0 || picture.height < 0 ||
        picture.pixels.size() < static_cast <std::size_t>(picture.width) * static_cast <std::size_t>(picture.height)) {
        throw std::invalid_argument("draw_picture: a picture of a negative size, or fewer pixels than its size");
    }
    const clip columns = clipped(x, picture.width, width);
    const clip rows = clipped(y, picture.height, rows_of(screen.size(), width));
    if (columns.empty() || rows.empty()) {
        return;
    }
    const auto count = static_cast <std::ptrdiff_t>(columns.end - columns.first);
    for (long long row = rows.first; row < rows.end; ++row) {
        const long long first = (row - y) * picture.width + columns.first - x;
        const auto from = picture.pixels.begin() + static_cast <std::ptrdiff_t>(first);
        const auto to = screen.begin() + static_cast <std::ptrdiff_t>(row * width + columns.first);
        switch (params.op) {
            case picture_op::copy:
                std::copy_n(from, count, to);
                break;
            case picture_op::keyed:
                for (std::ptrdiff_t i = 0; i < count; ++i) {
                    if (from[i] != params.key) {
                        to[i] = from[i];
                    }
                }
                break;
            case picture_op::or_keyed:
                for (std::ptrdiff_t i = 0; i < count; ++i) {
                    if (from[i] != params.key) {
                        to[i] = static_cast <std::uint8_t>(to[i] | from[i]);
                    }
                }
                break;
            case picture_op::add_saturated:
                for (std::ptrdiff_t i = 0; i < count; ++i) {
                    const int sum = from[i] + to[i];
                    to[i] = static_cast <std::uint8_t>(std::min(sum, static_cast <int>(params.ceiling)));
                }
                break;
        }
    }
}

void copy_rect(std::span <std::uint8_t> to, std::span <const std::uint8_t> from, int width,
               const neutrino::rect& area) {
    if (width <= 0) {
        throw std::invalid_argument("copy_rect: rows of no pixels");
    }
    const clip columns = clipped(area.x, area.w, width);
    const clip rows = clipped(area.y, area.h, rows_of(std::min(to.size(), from.size()), width));
    if (columns.empty() || rows.empty()) {
        return;
    }
    for (long long row = rows.first; row < rows.end; ++row) {
        const auto at = static_cast <std::ptrdiff_t>(row * width + columns.first);
        std::copy_n(from.begin() + at, columns.end - columns.first, to.begin() + at);
    }
}

} // namespace demoscene
