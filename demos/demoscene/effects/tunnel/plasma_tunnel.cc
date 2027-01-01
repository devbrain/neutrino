#include "tunnels.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A tunnel lined with a fractal plasma, the screen's lower half its reflection.
 *
 * The plasma is a repeating 256x256 square of heights grown by midpoint displacement, in diamond
 * and square steps, each step's roughness 0.55 of the one before, and stretched over 127 colours,
 * entries 1 to 127. A table made once holds, for each pixel of the upper half, the point of the
 * tunnel's wall it sees: its angle about the screen's middle, 256 a turn, and its depth, 6000
 * over its distance from the middle; pixels within 6 of the middle are the tunnel's end, black. A
 * frame reads the plasma at the table's angle and depth plus a turn and a depth that grow with
 * time, so the tunnel turns and flies forward. Row 100 + k shows row 99 - k in entries 129 to
 * 255, the same colours darker and bluer, as water would. The colours turn through the 127 a step
 * every 40 ms.
 *
 * After: the gallery's own. P changes the colours, + and - the speed, and R grows a new plasma.
 * rototunnel works out the same angle and depth each frame, around a vanishing point that moves.
 */
class plasma_tunnel final : public canvas_effect {
public:
    plasma_tunnel();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "u = 128·atan2(dy, dx)/π + turn; v = 6000/√(dx² + dy²) + depth; row 100 + k = row 99 - k";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own plasma tunnel: a tunnel lined with a fractal plasma over its own reflection, "
               "its colours turning.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    /// A frame, 25 a second: the colours turned a step.
    void frame() override;
    void draw() override;

    void grow_plasma();
    void set_palette();

    static constexpr int half_height = 100;
    static constexpr int colours = 127;     // the wall's, from entry 1; the reflection's from 129
    static constexpr int reflection = 128;
    static constexpr int themes = 3;

    struct wall_point {
        std::uint8_t u = 0;
        std::uint8_t v = 0;
        bool end = false;                   // the tunnel's end, black
    };

    neutrino::random_generator m_random{26};
    height_map m_plasma;
    std::vector <wall_point> m_wall;        // the upper half's pixels, row by row
    float m_depth = 0.0f;
    float m_turn = 0.0f;
    float m_speed = 1.0f;
    int m_shift = 0;                        // the colours' turn, 0 to 126 entries
    int m_theme = 0;
};

plasma_tunnel::plasma_tunnel()
    : canvas_effect(frame_rate{25}) {
    const int width = canvas().size().width;
    m_wall.resize(static_cast <std::size_t>(width * half_height));
    for (int y = 0; y < half_height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float dx = static_cast <float>(x - width / 2) + 0.5f;
            const float dy = static_cast <float>(y - half_height) + 0.5f;
            const float distance = euler::sqrt(dx * dx + dy * dy);
            const float angle = euler::atan2(dy, dx).value();
            wall_point& p = m_wall[static_cast <std::size_t>(y * width + x)];
            const int turn = static_cast <int>(euler::floor(angle * 128.0f / euler::constants <float>::pi));
            p.u = static_cast <std::uint8_t>(turn & 255);
            p.v = static_cast <std::uint8_t>(static_cast <int>(6000.0f / distance) & 255);
            p.end = distance < 6.0f;
        }
    }
    grow_plasma();
    set_palette();
}

void plasma_tunnel::grow_plasma() {
    fill_fractal(m_plasma, 128, 220.0f, 0.55f, [this] { return m_random.unit(); });
    const auto [low, high] = std::ranges::minmax(m_plasma.cells());
    const int range = std::max(1, high - low);
    for (std::uint8_t& cell : m_plasma.cells()) {
        cell = static_cast <std::uint8_t>((cell - low) * (colours - 1) / range);
    }
}

void plasma_tunnel::set_palette() {
    // Each theme's colours: a ring of stops the 127 colours run through and back to the first
    static constexpr std::array <std::array <neutrino::color, 4>, themes> rings{{
        {{{20, 0, 60}, {200, 30, 120}, {255, 200, 60}, {40, 120, 220}}},
        {{{0, 30, 20}, {20, 180, 90}, {220, 255, 140}, {10, 90, 160}}},
        {{{30, 10, 0}, {190, 60, 10}, {255, 230, 170}, {120, 20, 60}}},
    }};
    const auto& ring = rings[static_cast <std::size_t>(m_theme)];
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
    canvas().set_palette_color(reflection, neutrino::color(0, 0, 0));
    for (int i = 0; i < colours; ++i) {
        const float place = static_cast <float>(i) * static_cast <float>(ring.size()) / colours;
        const int stop = static_cast <int>(place);
        const float t = place - static_cast <float>(stop);
        const neutrino::color a = ring[static_cast <std::size_t>(stop)];
        const neutrino::color b = ring[static_cast <std::size_t>((stop + 1) % static_cast <int>(ring.size()))];
        const auto mix = [t](std::uint8_t from, std::uint8_t to) {
            return static_cast <float>(from) + (static_cast <float>(to) - static_cast <float>(from)) * t;
        };
        const float r = mix(a.r, b.r);
        const float g = mix(a.g, b.g);
        const float bl = mix(a.b, b.b);
        canvas().set_palette_color(1 + i, neutrino::color(static_cast <std::uint8_t>(r), static_cast <std::uint8_t>(g),
                                                          static_cast <std::uint8_t>(bl)));
        canvas().set_palette_color(reflection + 1 + i,
                                   neutrino::color(static_cast <std::uint8_t>(r * 0.35f),
                                                   static_cast <std::uint8_t>(g * 0.4f),
                                                   static_cast <std::uint8_t>(euler::min(255.0f, bl * 0.5f + 40.0f))));
    }
}

void plasma_tunnel::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_theme = cycle(m_theme, themes);
        set_palette();
    }
    if (in.pressed(neutrino::key::r)) {
        grow_plasma();
    }
    m_speed = euler::clamp(m_speed + delta * held_plus_minus(in), 0.0f, 3.0f);
    // Kept within the plasma's 256 cells, which repeat, so the float steps keep their precision
    m_depth = euler::mod(m_depth + 60.0f * m_speed * delta, 256.0f);
    m_turn = euler::mod(m_turn + 12.0f * delta, 256.0f);
}

void plasma_tunnel::frame() {
    m_shift = (m_shift + 1) % colours;
}

void plasma_tunnel::draw() {
    const int width = canvas().size().width;
    const int depth = static_cast <int>(euler::floor(m_depth));
    const int turn = static_cast <int>(euler::floor(m_turn));
    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [&](int x, int y) -> std::uint8_t {
            const bool reflected = y >= half_height;
            const int row = reflected ? 2 * half_height - 1 - y : y;
            const wall_point& p = m_wall[static_cast <std::size_t>(row * width + x)];
            if (p.end) {
                return 0;
            }
            const int colour = 1 + (m_plasma.at(p.u + turn, p.v + depth) + m_shift) % colours;
            return static_cast <std::uint8_t>(reflected ? reflection + colour : colour);
        });
    }
}

} // namespace

std::unique_ptr <effect_base> make_plasma_tunnel() {
    return std::make_unique <plasma_tunnel>();
}

} // namespace demoscene
