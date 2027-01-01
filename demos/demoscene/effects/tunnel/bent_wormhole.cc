#include "tunnels.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/millisecond_timeline.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr int texture_width = 16;

/**
 * GenerateWormholeMap: each of the 2304 rings, 2304 spokes round, at the ring's share of the
 * screen's size, bent off the middle by @p stretch·(0.5 - log(5j / 2304)), down where
 * @p vertical and right otherwise; a point on the screen takes the texture cell of its spoke and
 * ring, both divided by 8 and wrapped to 16. What no point reaches is 0, as the sample's maps
 * have it.
 */
std::vector <std::uint8_t> wormhole_map(int stretch, bool vertical) {
    constexpr int width = mode_13h_framework.size.width;
    constexpr int height = mode_13h_framework.size.height;
    constexpr int spokes = 2304;
    constexpr int rings = 2304;
    constexpr int divisor = 8;
    std::vector <std::uint8_t> map(width * height);
    for (int j = 1; j < rings + 1; ++j) {
        // C's double logarithm of a float quotient, kept in a float
        const double depth = std::log(static_cast <double>(5.0f * static_cast <float>(j) / rings));
        const auto z = static_cast <float>(-0.5f + depth);
        const float ring_half_width =
            static_cast <float>(width) * static_cast <float>(j) / static_cast <float>(rings);
        const float ring_half_height =
            static_cast <float>(height) * static_cast <float>(j) / static_cast <float>(rings);
        for (int i = 0; i < spokes; ++i) {
            const auto angle = static_cast <float>(euler::constants <double>::two_pi * i / spokes);
            const auto [sine, cosine] = euler::sincos(static_cast <double>(angle));
            auto x = static_cast <float>(ring_half_width * cosine);
            auto y = static_cast <float>(ring_half_height * sine);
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
    palette_colors colors{};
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
                const int r = euler::length(euler::vec2i{dx, dy});
                shade = std::max(0, 15 - 2 * std::abs(r - 10));
            } else {
                shade = 15 - std::min(dx, dy);
            }
            t.pixels[static_cast <std::size_t>(y * texture_width + x)] = static_cast <std::uint8_t>(shade);
        }
    }
    constexpr std::array <std::array <int, 3>, 3> tints{{{255, 96, 192}, {96, 255, 128}, {96, 160, 255}}};
    const auto& [r, g, b] = tints[static_cast <std::size_t>(kind)];
    for (int k = 0; k < 16; ++k) {
        const auto shade = [k](int c) { return static_cast <std::uint8_t>(c * k / 15); };
        t.colors[static_cast <std::size_t>(k)] = neutrino::color(shade(r), shade(g), shade(b));
    }
    return t;
}

/**
 * @brief A tunnel from a map made once: each pixel holds a texture cell, and adding a scroll to
 *        every cell flies through it.
 *
 * The map is plotted from rings: ring j of 2304, 2304 points round, is an ellipse whose half-axes
 * are j/2304 of the screen's width and height, moved off the middle by
 * stretch·(0.5 - log(5j/2304)), along y in one map and x in the other, which bends the tunnel and
 * puts its small, far rings toward the bottom or the right. Each point holds the texture cell of
 * its spoke and ring, each divided by 8 and wrapped to 16, as u + 16v. A frame draws each pixel
 * as texel (map + scroll) mod 256 of a 16x16 texture, the scroll u/256 + 16·(v/256), with u and v
 * moving at speeds that follow slow cosines and sines of the time, so the flight turns back and
 * forth. Every ten seconds the palette fades to black, the map and the texture change (two maps,
 * three textures) and it fades back. M shows the map itself in greys.
 *
 * Port notes: wormhole by Pierre-Jean Turpeau (oldskewlish), after Calogiuri Enzo Antonio. The
 * maps are the sample's generator's; its textures, pictures of unknown origin, are made here. The
 * scroll's steps are added to unsigned ints, a step back wrapping, as the conversion did on x86.
 * The sample's Space is the card's, so M shows the map. The wormhole card's index_wormhole is the
 * same technique, with one map and a 15x15 tile of five nested squares.
 */
class bent_wormhole final : public screen_effect {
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
    void switch_map_and_texture();
    void animate_timeline(std::uint32_t system_time);

    std::array <std::vector <std::uint8_t>, 2> m_maps{wormhole_map(25, true), wormhole_map(30, false)};
    std::array <texture, 3> m_textures{make_texture(0), make_texture(1), make_texture(2)};
    palette_colors m_black{};
    int m_map = 0;
    int m_texture = 0;
    std::uint32_t m_scroll_u = 0;
    std::uint32_t m_scroll_v = 0;
    float m_previous_time = 0;
    bool m_display_map = false;
    millisecond_timeline m_timeline;
};

bent_wormhole::bent_wormhole()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    screen().set_palette(0, m_textures[0].colors);
}

void bent_wormhole::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_display_map = !m_display_map;
        if (m_display_map) {
            screen().set_palette(grey_palette());
        } else {
            screen().set_palette(0, m_textures[static_cast <std::size_t>(m_texture)].colors);
        }
    }
}

void bent_wormhole::switch_map_and_texture() {
    m_map = (m_map + 1) % 2;
    m_texture = (m_texture + 1) % 3;
}

void bent_wormhole::animate_timeline(std::uint32_t system_time) {
    m_timeline.update(system_time);
    fade_palettes_over_time(screen(), m_timeline, 3000, 250,
                            m_textures[static_cast <std::size_t>(m_texture)].colors, m_black);
    if (m_timeline.reached(3250)) {
        switch_map_and_texture();
    }
    fade_palettes_over_time(screen(), m_timeline, 3250, 250, m_black,
                            m_textures[static_cast <std::size_t>(m_texture)].colors);
    m_timeline.jump(3000, 3000 + 2500 * 4);
}

void bent_wormhole::frame() {
    // UpdateWormhole, its float time, the steps in double added to unsigned ints
    const auto elapsed_time = static_cast <float>(static_cast <float>(milliseconds_since_start(time())) * 0.8);
    const float time_step = elapsed_time - m_previous_time;
    const auto add = [](std::uint32_t to, double step) {
        return static_cast <std::uint32_t>(static_cast <std::int64_t>(static_cast <double>(to) + step));
    };
    m_scroll_u = add(m_scroll_u, time_step * 30 * std::cos(static_cast <double>(elapsed_time / 3024)));
    m_scroll_v = add(m_scroll_v, texture_width * time_step * 2 * std::sin(static_cast <double>(elapsed_time / 4024)));
    m_previous_time = elapsed_time;
    const auto video = screen().pixels();
    if (m_display_map) {
        const std::vector <std::uint8_t>& map = m_maps[static_cast <std::size_t>(m_map)];
        std::copy(map.begin(), map.end(), video.begin());
        return;
    }
    // the timeline first: the frame it switches on draws the new map and texture
    animate_timeline(milliseconds_since_start(time()));
    const std::vector <std::uint8_t>& map = m_maps[static_cast <std::size_t>(m_map)];
    const auto& pixels = m_textures[static_cast <std::size_t>(m_texture)].pixels;
    const std::uint32_t scroll = (m_scroll_u >> 8) + (m_scroll_v >> 8) * texture_width;
    std::array <std::uint8_t, 256> scrolled{};
    for (std::uint32_t k = 0; k < scrolled.size(); ++k) {
        scrolled[k] = pixels[(scroll + k) & 0xffu];
    }
    gather(video, map, scrolled);
}

} // namespace

std::unique_ptr <effect_base> make_bent_wormhole() {
    return std::make_unique <bent_wormhole>();
}

} // namespace demoscene
