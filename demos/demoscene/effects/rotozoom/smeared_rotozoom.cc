#include "rotozooms.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr double ratio = 0.6;               // the 'down' vector's length against the 'right' one's

/// The palette: entries 0 to 127 from black to purple, (c div 4, 0, c div 6); 128 to 255 from
/// black to blue, (c div 6, c div 20, c div 4).
dac_palette make_palette() {
    dac_palette pal{};
    for (int c = 0; c < 128; ++c) {
        pal[static_cast <std::size_t>(c)] = dac_color(c / 4, 0, c / 6);
        pal[static_cast <std::size_t>(c + 128)] = dac_color(c / 6, c / 20, c / 4);
    }
    return pal;
}

/**
 * @brief A rotozoomer that redraws an eighth of its pixels a pass, so the turning picture smears.
 *
 * The texture is 256 by 256, each texel its row XOR its column. A rotozoomer walks it in 8.8
 * fixed point: each drawn pixel steps (u, v) by a 'right' vector, zoom·(cos θ, sin θ), before
 * reading, and each drawn row starts a 'down' vector further on, a quarter turn from it and 0.6 as
 * long. A pass draws only every fourth pixel of every second row, from one of the eight offsets of
 * a 4 by 2 cell, onto a buffer that is never cleared, then copies the buffer to the screen: each
 * pixel is redrawn every eighth pass, and between those it keeps an older frame. The angle, the
 * zoom, the texture's (x, y) and the drawn column and row it lies under (from 0 to 128, past the
 * screen's right and bottom) all follow the pass counter c through the sine table. With two planes
 * a pass draws two offsets of a cell, so a pixel is redrawn every fourth pass, the second from the
 * texture turned the other way, its x and y swapped and its zoom from the cosine: the two planes
 * interleave as a dither.
 *
 * Port notes: LABER (its program orange) by Daniel Vollmer (Fusion), after Paul H. Kahler's
 * rotozoomer. The program asked for one plane or two; here it starts with two, and 1 and 2 start
 * it again with one or two. It counted c on from 65535, where building the texture had left it.
 */
class smeared_rotozoom final : public screen_effect {
public:
    smeared_rotozoom();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "texel(u, v) = u xor v; (u, v) ← (u, v) + zoom·(cos θ, sin θ) a pixel, "
               "(u₀, v₀) ← (u₀, v₀) + 0.6·zoom·(-sin θ, cos θ) a row";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "LABER: an XOR pattern turning and zooming, an eighth of its pixels redrawn a frame, a quarter "
               "with two planes dithered together, so it smears.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // The program from its answer: two planes or one, the buffer black, the counter at 65535.
    void start(bool two);
    // Where a pass's planes start: the texture's (x, y) under drawn column x and drawn row y.
    struct centre {
        std::uint16_t x;
        std::uint16_t y;
    };
    // DrawScreen: every fourth pixel of every second row from @p offset, from the texture at
    // (@p x, @p y) under @p c, turned by @p angle of 256 a turn and zoomed by @p scale over 256.
    void draw_screen(std::uint16_t x, std::uint16_t y, std::uint16_t scale, std::uint8_t angle, centre c, int offset);

    // Round(256·sin) and Round(256·cos) of 256 steps a turn; the 'down' vector's are a quarter
    // turn on and 0.6 as long: sin(a + π/2) = cos a, cos(a + π/2) = -sin a
    std::array <std::int16_t, 256> m_sin{};
    std::array <std::int16_t, 256> m_cos{};
    std::array <std::int16_t, 256> m_down_sin{};
    std::array <std::int16_t, 256> m_down_cos{};
    std::vector <std::uint8_t> m_texture;   // both planes': the program built two the same
    std::vector <std::uint8_t> m_page;      // the program's buffer, a screen's 320x200
    std::uint16_t m_pass = 0;               // c, the pass counter
    bool m_two_planes = true;
};

smeared_rotozoom::smeared_rotozoom()
    : screen_effect(mode_13h),
      m_texture(256 * 256),
      m_page(static_cast <std::size_t>(screen_width * screen_height)) {
    fill_sine_table(m_sin, {.amplitude = 256});
    fill_sine_table(m_cos, {.amplitude = 256, .shape = wave::cosine});
    fill_sine_table(m_down_sin, {.amplitude = 256 * ratio, .shape = wave::cosine});
    fill_sine_table(m_down_cos, {.amplitude = -256 * ratio});
    for (std::size_t c = 0; c < m_texture.size(); ++c) {
        m_texture[c] = static_cast <std::uint8_t>((c >> 8) ^ (c & 0xff));
    }
    start(true);
}

void smeared_rotozoom::start(bool two) {
    new_screen().set_palette(0, std::span <const dac_color>(make_palette()));
    std::ranges::fill(m_page, 0);
    m_pass = 65535;
    m_two_planes = two;
}

void smeared_rotozoom::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::num_1)) {
        start(false);
    } else if (in.pressed(neutrino::key::num_2)) {
        start(true);
    }
}

void smeared_rotozoom::frame() {
    const auto c = m_pass;
    const auto angle = static_cast <std::uint8_t>((m_sin[c >> 1 & 255] + 256) >> 3);
    const auto x = static_cast <std::uint16_t>((m_cos[c & 255] + 256) << 5);
    const auto y = static_cast <std::uint16_t>((m_sin[c & 255] + 256) << 5);
    const auto zoom = static_cast <std::uint16_t>((m_sin[c & 255] + 290) << 2);
    const auto second_zoom = static_cast <std::uint16_t>((m_cos[c & 255] + 290) << 2);
    const centre at{static_cast <std::uint16_t>((m_cos[c >> 2 & 255] + 256) >> 2),
                    static_cast <std::uint16_t>((m_sin[c >> 2 & 255] + 256) >> 2)};
    m_pass = static_cast <std::uint16_t>(c + 1);
    if (m_two_planes) {
        // The offsets of each pass's two planes: a cell's eight over four passes
        constexpr std::array <std::array <int, 2>, 4> offsets{{{0, 1}, {2, 3}, {321, 320}, {323, 322}}};
        const auto& [first, second] = offsets[m_pass & 3];
        draw_screen(x, y, zoom, angle, at, first);
        draw_screen(y, x, second_zoom, static_cast <std::uint8_t>(-angle), at, second);
    } else {
        constexpr std::array <int, 8> offsets{0, 2, 321, 323, 1, 3, 320, 322};
        draw_screen(x, y, zoom, angle, at, offsets[m_pass & 7]);
    }
    std::ranges::copy(m_page, screen().pixels().begin());
}

void smeared_rotozoom::draw_screen(std::uint16_t x, std::uint16_t y, std::uint16_t scale, std::uint8_t angle, centre c,
                                   int offset) {
    // The 'right' and 'down' vectors: each table's entry times the zoom, div 256 to zero
    const auto right_u = static_cast <std::int16_t>(m_cos[angle] * scale / 256);
    const auto right_v = static_cast <std::int16_t>(m_sin[angle] * scale / 256);
    const auto down_u = static_cast <std::int16_t>(m_down_cos[angle] * scale / 256);
    const auto down_v = static_cast <std::int16_t>(m_down_sin[angle] * scale / 256);
    auto i = static_cast <std::uint16_t>(x - right_u * c.x - down_u * c.y);
    auto j = static_cast <std::uint16_t>(y - right_v * c.x - down_v * c.y);
    auto to = static_cast <std::size_t>(offset);
    for (int row = 0; row < screen_height / 2; ++row) {
        std::uint16_t u = i;
        std::uint16_t v = j;
        for (int column = 0; column < screen_width / 4; ++column) {
            u = static_cast <std::uint16_t>(u + right_u);
            v = static_cast <std::uint16_t>(v + right_v);
            m_page[to] = m_texture[static_cast <std::size_t>((v & 0xff00) | u >> 8)];
            to += 4;
        }
        to += screen_width;
        i = static_cast <std::uint16_t>(i + down_u);
        j = static_cast <std::uint16_t>(j + down_v);
    }
}

} // namespace

std::unique_ptr <effect_base> make_smeared_rotozoom() {
    return std::make_unique <smeared_rotozoom>();
}

} // namespace demoscene
