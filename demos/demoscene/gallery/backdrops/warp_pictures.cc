#include "warp_pictures.hh"

#include "../pixels.hh"
#include "../surfaces.hh"
#include "../themes.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/text/draw_text.hh>

#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace demoscene {

void set_warp_palette(neutrino::indexed_canvas& canvas) {
    // Four banks of 64: black to amber, dark blue to pale cyan, purple to magenta, black to white
    set_palette_banks(canvas, {{power_ramp{{290.0f}, {190.0f}, {80.0f, 2.0f}},
                                power_ramp{{60.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {155.0f, 1.0f, 100.0f}},
                                power_ramp{{175.0f, 1.0f, 80.0f}, {80.0f, 2.0f}, {135.0f, 1.0f, 120.0f}}}});
}

warp_pictures::warp_pictures()
    : m_title(neutrino::text_mask("NEUTRINO", m_font, {.scale = 3.0f})),
      m_subtitle(neutrino::text_mask("DEMOSCENE", m_font, {.scale = 3.0f})) {
}

void warp_pictures::draw(warp_picture which, std::span <std::uint8_t> picture) const {
    if (picture.size() != static_cast <std::size_t>(screen_pixel_count)) {
        throw std::invalid_argument("warp_pictures::draw: the picture is not a screen's entries");
    }
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    const pixel_rows rows(picture, w);

    switch (which) {
    // The title and its shadow over copper bands
    case warp_picture::copper_title: {
        fill_rows(rows, 0, h, [](int y) {
            const float fy = static_cast <float>(y);
            const float copper = euler::sin(fy * 0.06f) * 0.5f + 0.5f;
            return static_cast <std::uint8_t>(copper * 25.0f);
        });

        // Each line's shadow 4 pixels down and right, then the line
        stamp_mask(rows, {(w - m_title.width()) / 2 + 4, 64 + 4}, m_title, std::uint8_t{0});
        stamp_mask(rows, {(w - m_title.width()) / 2, 64}, m_title, std::uint8_t{55});

        stamp_mask(rows, {(w - m_subtitle.width()) / 2 + 4, 104 + 4}, m_subtitle, std::uint8_t{0});
        stamp_mask(rows, {(w - m_subtitle.width()) / 2, 104}, m_subtitle, std::uint8_t{115});
        break;
    }

    // A sky over a checkered floor in perspective
    case warp_picture::floor_under_sky: {
        constexpr int horizon_y = 95;
        fill_rows(rows, 0, horizon_y, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(horizon_y);
            return static_cast <std::uint8_t>(64 + static_cast <int>(t * 40.0f));
        });

        const floor_params ground{.horizon = horizon_y, .centre_x = 160, .depth = 140.0f};
        shade_pixels(rows, neutrino::rect{0, horizon_y, w, h - horizon_y}, [&ground](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> uv = floor_uv(x, y, ground).uv;
            return checker(uv.x(), uv.y()) ? 175 : 135;
        });
        break;
    }

    // Lines 20 pixels apart, with a dot where every third of them cross
    case warp_picture::grid:
    default: {
        shade_pixels(rows, [](int x, int y) {
            const bool grid = (x % 20 == 0 || y % 20 == 0);
            const bool node = (x % 60 == 0 && y % 60 == 0);
            std::uint8_t col = 70;
            if (grid) col = 105;
            if (node) col = 250;
            return col;
        });
        break;
    }
    }
}

} // namespace demoscene
