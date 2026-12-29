#include "metaballs.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief metaball by Pierre-Jean Turpeau (oldskewlish): eight metaballs on Lissajous paths, each
 *        pixel the sum of their fields, mass²/r² in 20.12 fixed point, through a lit palette. T
 *        moves through the sample's six styles: a white core, hard edges, a black core, an
 *        outline, terraces and contour lines; L through its three shininesses.
 *
 * The sample's Space is the card's here, so T moves to the next style.
 */
class styled_metaballs final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    styled_metaballs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "f(x, y) = Σ (m²·2¹² / ((x - xₖ)² + (y - yₖ)²)) >> 12, xₖ = 160 + aₖ·cos(sₖt + φₖ)";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    struct metaball {
        int x = 0, y = 0;
        int mass = 0;
        float speed_x = 0, speed_y = 0;
        float shift_x = 0, shift_y = 0;
        int amplitude_x = 0, amplitude_y = 0;
    };

    enum style : std::uint8_t { basic, brut, black, outline, elevations, lines, last };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void init_palette();
    [[nodiscard]] static std::uint32_t potential(const metaball& m, int x, int y) noexcept;

    glibc_random m_random;
    std::array <metaball, 8> m_metaballs{};
    int m_style = basic;
    float m_shininess = 100;
};

styled_metaballs::styled_metaballs()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    for (metaball& m : m_metaballs) {
        m.mass = 150 + m_random.rand() % 450;
        m.x = oldskewlish_int_random(m_random, 0, width);
        m.y = oldskewlish_int_random(m_random, 0, height);
        m.speed_x = oldskewlish_float_random(m_random, 0, 2.0f);
        m.speed_y = oldskewlish_float_random(m_random, 0, 2.0f);
        m.shift_x = oldskewlish_float_random(m_random, 0, static_cast <float>(std::numbers::pi));
        m.shift_y = oldskewlish_float_random(m_random, 0, static_cast <float>(std::numbers::pi));
        m.amplitude_x = width / 2 - oldskewlish_int_random(m_random, 0, 50);
        m.amplitude_y = height / 2 - oldskewlish_int_random(m_random, 0, 50);
    }
    init_palette();
}

void styled_metaballs::init_palette() {
    const auto colors = oldskewlish_gfx::lighting_gradient(0, 255, {0, 0, 0.05f}, {0.8f, 0.2f, 0.8f},
                                                           {0.8f, 0.8f, 0.9f}, m_shininess);
    for (std::size_t i = 0; i < colors.size(); ++i) {
        screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(colors[i]));
    }
}

std::string_view styled_metaballs::description() const noexcept {
    switch (m_style) {
        case brut: return "metaball: eight metaballs, their field cut hard at a threshold.";
        case black: return "metaball: eight metaballs, their cores black.";
        case outline: return "metaball: eight metaballs, only their outline lit.";
        case elevations: return "metaball: eight metaballs, their field in terraces.";
        case lines: return "metaball: eight metaballs, their field as contour lines.";
        default: return "metaball: eight metaballs, their field lit, the cores white.";
    }
}

void styled_metaballs::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        m_style = (m_style + 1) % last;
    }
    if (in.pressed(neutrino::key::l)) {
        m_shininess = m_shininess == 100 ? 10 : m_shininess == 10 ? 1 : 100;
        init_palette();
    }
}

std::uint32_t styled_metaballs::potential(const metaball& m, int x, int y) noexcept {
    const int xx = x - m.x;
    const int yy = y - m.y;
    if (xx == 0 && yy == 0) {
        return 255;
    }
    return static_cast <std::uint32_t>(((m.mass * m.mass) << 12) / (xx * xx + yy * yy) >> 12);
}

void styled_metaballs::frame() {
    // MoveMetaballs, its time in seconds as a float, the cosines in double as C has them
    const float t = static_cast <float>(oldskewlish_milliseconds(time())) * 0.001f;
    for (metaball& m : m_metaballs) {
        m.x = static_cast <int>(width / 2 + m.amplitude_x * std::cos(static_cast <double>(m.speed_x * t + m.shift_x)));
        m.y = static_cast <int>(height / 2 + m.amplitude_y * std::sin(static_cast <double>(m.speed_y * t + m.shift_y)));
    }
    const auto video = screen().pixels();
    std::size_t at = 0;
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width; ++i, ++at) {
            std::uint32_t f = 0;
            for (const metaball& m : m_metaballs) {
                f += potential(m, i, j);
            }
            switch (m_style) {
                case basic:
                    if (f > 240) f = 255;
                    break;
                case brut:
                    f = f > 225 ? 255 : 0;
                    break;
                case black:
                    if (f > 225) f = 0;
                    break;
                case outline:
                    if (f > 255) f = 0;
                    else if (f > 220) f = 255;
                    break;
                case elevations:
                    if (f > 50 && f < 90) f = 50;
                    else if (f > 90 && f < 140) f = 90;
                    else if (f > 140 && f < 200) f = 140;
                    else if (f > 200 && f < 255) f = 200;
                    else if (f > 255) f = 255;
                    break;
                default:
                    if (f > 50 && f < 60) f = 255;
                    else if (f > 90 && f < 100) f = 255;
                    else if (f > 140 && f < 150) f = 255;
                    else if (f > 180 && f < 200) f = 255;
                    else f = 0;
                    break;
            }
            // the field's u32 kept to its low byte, as the sample's store keeps it
            video[at] = static_cast <std::uint8_t>(f);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_styled_metaballs() {
    return std::make_unique <styled_metaballs>();
}

} // namespace demoscene
