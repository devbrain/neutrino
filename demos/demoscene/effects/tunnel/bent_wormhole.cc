#include "tunnels.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr int texture_width = 16;
using palette = std::array <std::uint32_t, 256>;

/**
 * GenerateWormholeMap: each of @p divs rings, @p spokes points round, at the ring's share of the
 * screen's size, bent off the middle by @p stretch·(log(5j / divs) - 0.5), down where
 * @p vertical and left otherwise; a point on the screen takes the texture cell of its spoke and
 * ring, both divided by 8 and wrapped to 16. What no point reaches is 0, as the sample's maps
 * have it.
 */
std::vector <std::uint8_t> wormhole_map(int stretch, bool vertical) {
    constexpr int width = oldskewlish_gfx::width;
    constexpr int height = oldskewlish_gfx::height;
    constexpr int spokes = 2304;
    constexpr int divs = 2304;
    constexpr int divisor = 8;
    std::vector <std::uint8_t> map(width * height);
    for (int j = 1; j < divs + 1; ++j) {
        // C's double logarithm of a float quotient, kept in a float
        const double depth = std::log(static_cast <double>(5.0f * static_cast <float>(j) / divs));
        const auto z = static_cast <float>(-0.5f + depth);
        const float div_calc_x = static_cast <float>(width) * static_cast <float>(j) / static_cast <float>(divs);
        const float div_calc_y = static_cast <float>(height) * static_cast <float>(j) / static_cast <float>(divs);
        for (int i = 0; i < spokes; ++i) {
            const auto angle = static_cast <float>(2.0f * std::numbers::pi * i / spokes);
            auto x = static_cast <float>(div_calc_x * std::cos(static_cast <double>(angle)));
            auto y = static_cast <float>(div_calc_y * std::sin(static_cast <double>(angle)));
            if (vertical) {
                y -= static_cast <float>(stretch) * z;
            } else {
                x -= static_cast <float>(stretch) * z;
            }
            x += width / 2;
            y += height / 2;
            if (x >= 0 && x < width && y >= 0 && y < height) {
                const int u = (i / divisor) % texture_width;
                const int v = (j / divisor) % texture_width;
                map[static_cast <std::size_t>(static_cast <int>(x) + static_cast <int>(y) * width)] =
                    static_cast <std::uint8_t>(u + texture_width * v);
            }
        }
    }
    return map;
}

/// The textures, made here (the sample's are pictures of unknown origin): 16x16 cells of 16
/// shades, a diamond, a ring and a cross, each shade k a k/15 share of its colour.
struct texture {
    std::array <std::uint8_t, texture_width * texture_width> pixels{};
    palette colors{};
};

texture make_texture(int kind) {
    texture t;
    for (int y = 0; y < texture_width; ++y) {
        for (int x = 0; x < texture_width; ++x) {
            const int dx = std::abs(2 * x - 15);
            const int dy = std::abs(2 * y - 15);
            int shade = 0;
            if (kind == 0) {
                shade = std::max(0, 15 - (dx + dy) / 2);
            } else if (kind == 1) {
                const auto r = static_cast <int>(std::sqrt(dx * dx + dy * dy));
                shade = std::max(0, 15 - 2 * std::abs(r - 10));
            } else {
                shade = 15 - std::min(dx, dy);
            }
            t.pixels[static_cast <std::size_t>(y * texture_width + x)] = static_cast <std::uint8_t>(shade);
        }
    }
    constexpr std::array <std::array <std::uint32_t, 3>, 3> tints{{{255, 96, 192}, {96, 255, 128}, {96, 160, 255}}};
    const auto& [r, g, b] = tints[static_cast <std::size_t>(kind)];
    for (std::uint32_t k = 0; k < 16; ++k) {
        t.colors[k] = (r * k / 15) << 16 | (g * k / 15) << 8 | (b * k / 15);
    }
    return t;
}

/**
 * @brief wormhole by Pierre-Jean Turpeau (oldskewlish), after Calogiuri Enzo Antonio: a 16x16
 *        texture scrolled through a map of bent rings, the texture's cell at each pixel the
 *        map's plus the scroll, so the tunnel's mouth sits off the middle; every ten seconds the
 *        palette fades to black and back on another of two maps and three textures. M shows the
 *        map itself, in greys.
 *
 * The maps are the sample's generator's; its textures are made here. The scroll's steps are
 * added to unsigned ints, a step back wrapping, as the conversion did on x86. The sample's Space
 * is the card's here, so M shows the map.
 */
class bent_wormhole final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    bent_wormhole();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = tex[(u/256 + 16·(v/256) + map(x, y)) mod 256], u += 30Δt·cos(t/3024)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_display_map ? "wormhole: the map of bent rings the texture is scrolled through."
                             : "wormhole: a texture scrolled through a map of bent rings, the mouth off the middle.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void set_palette(const palette& colors);
    void switch_map_and_texture();
    void animate_timeline(std::uint32_t system_time);
    void fade_palette_time(std::uint32_t start_time, std::uint32_t duration, const palette& from, const palette& to);

    std::array <std::vector <std::uint8_t>, 2> m_maps{wormhole_map(25, true), wormhole_map(30, false)};
    std::array <texture, 3> m_textures{make_texture(0), make_texture(1), make_texture(2)};
    palette m_black{};
    int m_map = 0;
    int m_texture = 0;
    std::uint32_t m_startu = 0;
    std::uint32_t m_startv = 0;
    float m_previous_time = 0;
    bool m_display_map = false;
    // the timeline's times in milliseconds, -1 for a start still to come
    std::int32_t m_start_time = -1;
    std::int32_t m_start_shift = 0;
    std::int32_t m_current_time = 0;
    std::int32_t m_previous_timeline_time = 0;
};

bent_wormhole::bent_wormhole()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    set_palette(m_textures[0].colors);
}

void bent_wormhole::set_palette(const palette& colors) {
    for (std::size_t i = 0; i < colors.size(); ++i) {
        screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(colors[i]));
    }
}

void bent_wormhole::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_display_map = !m_display_map;
        if (m_display_map) {
            const auto greys = oldskewlish_gfx::linear_gradient(0, 0, 255, 0xffffff);
            for (std::size_t i = 0; i < greys.size(); ++i) {
                screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(greys[i]));
            }
        } else {
            set_palette(m_textures[static_cast <std::size_t>(m_texture)].colors);
        }
    }
}

void bent_wormhole::switch_map_and_texture() {
    m_map = (m_map + 1) % 2;
    m_texture = (m_texture + 1) % 3;
}

void bent_wormhole::fade_palette_time(std::uint32_t start_time, std::uint32_t duration, const palette& from,
                                      const palette& to) {
    const auto elapsed = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_current_time) - start_time);
    if (elapsed >= 0 && static_cast <std::uint32_t>(elapsed) <= duration) {
        const float factor = static_cast <float>(elapsed) / static_cast <float>(duration);
        set_palette(oldskewlish_gfx::fade_palette(from, to, factor));
    }
}

void bent_wormhole::animate_timeline(std::uint32_t system_time) {
    // UpdateTimelineTime
    if (m_start_time == -1) {
        m_start_time = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start_shift));
    }
    m_previous_timeline_time = m_current_time;
    m_current_time = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start_time));
    fade_palette_time(3000, 250, m_textures[static_cast <std::size_t>(m_texture)].colors, m_black);
    // ExecuteActionOnTime(3250, switch_map_and_texture)
    if (static_cast <std::uint32_t>(m_previous_timeline_time) < 3250 &&
        static_cast <std::uint32_t>(m_current_time) >= 3250) {
        switch_map_and_texture();
    }
    fade_palette_time(3250, 250, m_black, m_textures[static_cast <std::size_t>(m_texture)].colors);
    // JumpTimelineTo(3000, 13000)
    if (m_current_time >= 3000 + 2500 * 4) {
        m_start_time = -1;
        m_start_shift = 3000;
    }
}

void bent_wormhole::frame() {
    // UpdateWormhole, its float time, the steps in double added to unsigned ints
    const auto elapsed_time = static_cast <float>(static_cast <float>(oldskewlish_milliseconds(time())) * 0.8);
    const float dt = elapsed_time - m_previous_time;
    const auto add = [](std::uint32_t to, double step) {
        return static_cast <std::uint32_t>(static_cast <std::int64_t>(static_cast <double>(to) + step));
    };
    m_startu = add(m_startu, dt * 30 * std::cos(static_cast <double>(elapsed_time / 3024)));
    m_startv = add(m_startv, texture_width * dt * 2 * std::sin(static_cast <double>(elapsed_time / 4024)));
    m_previous_time = elapsed_time;
    const auto video = screen().pixels();
    if (m_display_map) {
        const std::vector <std::uint8_t>& map = m_maps[static_cast <std::size_t>(m_map)];
        std::copy(map.begin(), map.end(), video.begin());
        return;
    }
    // the timeline first: the frame it switches on draws the new map and texture
    animate_timeline(oldskewlish_milliseconds(time()));
    const std::vector <std::uint8_t>& map = m_maps[static_cast <std::size_t>(m_map)];
    const auto& pixels = m_textures[static_cast <std::size_t>(m_texture)].pixels;
    const std::uint32_t scroll = (m_startu >> 8) + (m_startv >> 8) * texture_width;
    for (std::size_t i = 0; i < video.size(); ++i) {
        video[i] = pixels[(scroll + map[i]) & 0xffu];
    }
}

} // namespace

std::unique_ptr <effect_base> make_bent_wormhole() {
    return std::make_unique <bent_wormhole>();
}

} // namespace demoscene
