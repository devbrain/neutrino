#include "dypps.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>

#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A DYPP scroller, different Y pixel position: each pixel column of the scrolling text
 *        drawn at its own height, on a sum of two sines.
 *
 * The message is drawn once into a mask in the 8x8 font. For each screen column x the text's
 * column under it is (scroll + x) mod its width, the font drawn twice as wide, and that column's
 * 8 pixels are drawn 3 high from y = 100 + A₁ sin(0.024x + 2.5t) + A₂ cos(0.045x - 1.6t) - 12.
 * Since every column has its own y, the letters bend along the wave instead of riding it whole.
 * The 24 rows are coloured by their row, pale yellow at the top through gold and magenta to
 * violet, over a dark shadow 5 right and 5 down; 60 stars drift left behind them at three
 * speeds.
 *
 * After: the gallery's own, after the idea of SCR_DYPP.PAS (Bas van Gaalen); not a translation.
 * Up and Down change A₁, Left and Right the speed, T the text; R starts again.
 */
class dypp_scroller final : public canvas_effect {
public:
    dypp_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "y(x, t) = y_0 + A_1 · sin(k_1 x + ω_1 t) + A_2 · cos(k_2 x + ω_2 t)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own, after SCR_DYPP: scrolling text whose every pixel column sits on its own "
               "point of two sines.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    /// The current message's width in screen pixels: each 8 px character drawn 2x wide, 16 px.
    [[nodiscard]] int text_pixel_width() const noexcept {
        return static_cast <int>(m_messages[m_current_text_idx].size() * 16);
    }

    float m_scroll_pos = 0.0f;
    float m_scroll_speed = 90.0f;
    float m_first_amplitude = 28.0f;
    float m_second_amplitude = 14.0f;

    std::size_t m_current_text_idx = 0;
    std::vector <std::string> m_messages;
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    std::vector <neutrino::bitmask> m_masks; // each message's pixels, 1x

    struct star {
        euler::point2 <float> pos;
        float speed; // pixels a second to the left
        std::uint8_t color;
    };
    std::vector <star> m_stars;
};

} // namespace

dypp_scroller::dypp_scroller() {
    m_messages = {
        "THIS THING IS CALLED A DYPP: DIFFERENT-Y-PIXEL-POSITION... UH HUH HUH HUH M... "
        "HEY BEAVIS, YOU SAID 'PIXEL'!           ",
        "GREETINGS TO ALL DEMOMAKERS! NEUTRINO RECONSTRUCTION OF BAS VAN GAALEN'S 1994 DOS DEMOS!           ",
        "COMPOUND SINE WAVES + 256 VGA PALETTE + 8x8 BIOS FONT = THE 90s DEMOSCENE MAGIC!           "
    };
    for (const auto& msg : m_messages) {
        m_masks.push_back(neutrino::text_mask(msg, m_font));
    }

    // 60 stars at scattered places, at three speeds
    for (int i = 0; i < 60; ++i) {
        const float sx = static_cast <float>((i * 73 + 19) % screen_width);
        const float sy = static_cast <float>((i * 47 + 11) % screen_height);
        const float spd = 20.0f + static_cast <float>((i % 3) * 25);
        const std::uint8_t col = static_cast <std::uint8_t>(1 + (i % 5));
        m_stars.push_back({{sx, sy}, spd, col});
    }

    reset();
}

void dypp_scroller::init_palette() {
    // 0: the background
    canvas().set_palette_color(0, neutrino::color(4, 4, 12));

    // 1..5: the stars, dim to white
    canvas().set_palette_color(1, neutrino::color(40, 40, 70));
    canvas().set_palette_color(2, neutrino::color(80, 90, 130));
    canvas().set_palette_color(3, neutrino::color(140, 150, 190));
    canvas().set_palette_color(4, neutrino::color(200, 210, 240));
    canvas().set_palette_color(5, neutrino::color(255, 255, 255));

    // 6: the shadow
    canvas().set_palette_color(6, neutrino::color(12, 10, 25));

    // 10..33: the text's 24 rows, pale yellow at the top through gold and magenta to violet. The
    // knees a quarter and 55% of the way fall between entries 15 and 16 and between 22 and 23.
    set_palette_gradient(canvas(), {{10, {255, 255, 220}}, {15, {255, 212, 29}}, {16, {254, 198, 6}},
                                    {22, {228, 37, 145}}, {23, {219, 19, 163}}, {33, {60, 0, 255}}});
}

void dypp_scroller::reset() {
    init_palette();
    m_scroll_pos = 0.0f;
    m_scroll_speed = 90.0f;
    reset_time();
    m_first_amplitude = 28.0f;
    m_second_amplitude = 14.0f;
}

void dypp_scroller::step(float delta, const neutrino::input_snapshot& in) {
    // The scroll, which the text's own width wraps
    m_scroll_pos = euler::mod(m_scroll_pos + m_scroll_speed * delta, static_cast <float>(text_pixel_width()));

    // The stars drift left
    for (auto& s : m_stars) {
        s.pos.x = euler::mod(s.pos.x - s.speed * delta, static_cast <float>(screen_width));
    }

    if (in.pressed(neutrino::key::up))   m_first_amplitude = euler::min(45.0f, m_first_amplitude + 4.0f);
    if (in.pressed(neutrino::key::down)) m_first_amplitude = euler::max(5.0f,  m_first_amplitude - 4.0f);

    m_scroll_speed = euler::clamp(
        m_scroll_speed + 40.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 30.0f, 220.0f);

    if (in.pressed(neutrino::key::t)) {
        m_current_text_idx = cycle(m_current_text_idx, m_messages.size());
        m_scroll_pos = 0.0f;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void dypp_scroller::draw() {
    canvas().clear(0);

    for (const auto& s : m_stars) {
        canvas().draw_point(static_cast <int>(s.pos.x), static_cast <int>(s.pos.y), s.color);
    }

    const auto& mask = m_masks[m_current_text_idx];
    const int total_pixel_width = text_pixel_width();

    constexpr int glyph_scale_y = 3;  // 8x8 font scaled 3x vertically = 24 pixels tall ribbon
    constexpr int ribbon_height = 8 * glyph_scale_y;
    constexpr float mid_y = 100.0f;

    // Each screen column: a column of the text at its own height
    for (int x = 0; x < screen_width; ++x) {
        const float fx = static_cast <float>(x);
        const float wave_y = mid_y
            + m_first_amplitude * euler::sin(fx * 0.024f + time() * 2.5f)
            + m_second_amplitude * euler::cos(fx * 0.045f - time() * 1.6f);

        const int col_y = static_cast <int>(wave_y - static_cast <float>(ribbon_height) * 0.5f);

        // The text's pixel column under this screen column (unscale 2x horizontally). The
        // trailing spaces are not in the mask: get() is false past its edge.
        const int global_x = (static_cast <int>(m_scroll_pos) + x) % total_pixel_width;
        const int text_x = global_x / 2;

        // The shadow, 5 right and 5 down
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    canvas().draw_point(x + 5, col_y + gy * glyph_scale_y + sy + 5, 6);
                }
            }
        }

        // The column, coloured by its row
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    const int ribbon_y_idx = gy * glyph_scale_y + sy;
                    const std::uint8_t color_idx = static_cast <std::uint8_t>(10 + ribbon_y_idx);
                    canvas().draw_point(x, col_y + ribbon_y_idx, color_idx);
                }
            }
        }
    }
}

std::unique_ptr <effect_base> make_dypp_scroller() {
    return std::make_unique <dypp_scroller>();
}

} // namespace demoscene
