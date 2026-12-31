#include "chaos_zooms.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/themes.hh"
#include "../../screen/retrace_clock.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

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
 * @brief A feedback zoom: a word stamped on the screen each step, and the screen zoomed into
 *        itself with a jittered blur, so the word streams out of itself as glowing trails.
 *
 * The gallery's own. At 70 steps a second every pixel takes the mean of the four pixels round
 * the point it comes from, (x, y) - c turned by a small angle and scaled by k < 1 about the
 * centre c, so the picture grows outward, each row's point moved by a jitter of -1, 0 or 1
 * pixel in x and y drawn afresh each step, which blurs it unevenly; the mean less 1 fades it to
 * black. Then "NEUTRINO" is drawn twice the BIOS font's size at the palette's top, at c plus a
 * slow Lissajous swing. Points outside the screen read black. The palette rises from black
 * through the theme's colours to its brightest: white in two themes, gold in the flame. P changes
 * the palette, + and - the zoom, and R clears the screen.
 */
class feedback_zoom final : public canvas_effect {
public:
    feedback_zoom();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "p(x) = mean of p(c + k·R(a)·(x - c) + jitter) over 2x2, less 1; k < 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own feedback zoom: a word stamped each step into a screen zoomed into itself with a "
               "jittered blur.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override {}

    void set_palette();
    /// One step: the screen zoomed into itself, then the word stamped
    void feed();

    static constexpr int themes = 3;
    static constexpr std::string_view word = "NEUTRINO";
    static constexpr int scale = 2;
    static constexpr int glyph = 8;         // the BIOS font's cell

    retrace_clock m_steps{70};
    neutrino::random_generator m_random{52};
    std::vector <std::uint8_t> m_previous;
    float m_zoom = 0.96f;                   // k
    int m_step = 0;
    int m_theme = 0;
};

feedback_zoom::feedback_zoom() {
    const neutrino::dim size = canvas().size();
    m_previous.resize(static_cast <std::size_t>(size.width * size.height));
    canvas().clear(0);
    set_palette();
}

void feedback_zoom::set_palette() {
    switch (m_theme) {
        case 1:
            set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {90, {0, 40, 90}}, {170, {20, 170, 200}},
                                            {255, {255, 255, 255}}});
            break;
        case 2:
            set_palette_curve(canvas(), 0, 255, sunset_flame);
            break;
        default:
            set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {80, {50, 0, 90}}, {160, {220, 40, 140}},
                                            {215, {255, 170, 60}}, {255, {255, 255, 255}}});
            break;
    }
}

void feedback_zoom::feed() {
    const neutrino::dim size = canvas().size();
    const float t = static_cast <float>(m_step) / 70.0f;
    const float angle = 0.03f * euler::sin(0.4f * t);
    const float a = m_zoom * euler::cos(angle);
    const float b = m_zoom * euler::sin(angle);
    const float cx = static_cast <float>(size.width) / 2.0f;
    const float cy = static_cast <float>(size.height) / 2.0f;
    WITH_PIXELS(canvas(), px) {
        for (int y = 0; y < size.height; ++y) {
            const auto row = px.row(y);
            std::copy(row.begin(), row.end(), m_previous.begin() + static_cast <std::ptrdiff_t>(y * size.width));
        }
        const auto at = [&](int x, int y) -> int {
            if (x < 0 || y < 0 || x >= size.width || y >= size.height) {
                return 0;
            }
            return m_previous[static_cast <std::size_t>(y * size.width + x)];
        };
        for (int y = 0; y < size.height; ++y) {
            const float jx = static_cast <float>(m_random.between(-1, 1));
            const float jy = static_cast <float>(m_random.between(-1, 1));
            const float dy = static_cast <float>(y) - cy;
            const auto row = px.row(y);
            for (int x = 0; x < size.width; ++x) {
                const float dx = static_cast <float>(x) - cx;
                const int sx = static_cast <int>(euler::floor(cx + a * dx - b * dy + jx));
                const int sy = static_cast <int>(euler::floor(cy + b * dx + a * dy + jy));
                const int mean = (at(sx, sy) + at(sx + 1, sy) + at(sx, sy + 1) + at(sx + 1, sy + 1)) / 4;
                row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(euler::max(0, mean - 1));
            }
        }
    }
    const int width = static_cast <int>(word.size()) * glyph * scale;
    const int x = static_cast <int>(cx + 60.0f * euler::sin(0.7f * t)) - width / 2;
    const int y = static_cast <int>(cy + 40.0f * euler::sin(1.1f * t)) - glyph * scale / 2;
    canvas().draw_text(x, y, word, 255, scale);
    ++m_step;
}

void feedback_zoom::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_theme = cycle(m_theme, themes);
        set_palette();
    }
    if (in.pressed(neutrino::key::r)) {
        canvas().clear(0);
    }
    m_zoom = euler::clamp(m_zoom - 0.03f * delta * held_plus_minus(in), 0.9f, 0.99f);
    for (int i = m_steps.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        feed();
    }
}

} // namespace

std::unique_ptr <effect_base> make_feedback_zoom() {
    return std::make_unique <feedback_zoom>();
}

} // namespace demoscene
