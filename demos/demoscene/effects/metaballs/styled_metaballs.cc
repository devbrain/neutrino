#include "metaballs.hh"
#include "../../gallery/keys.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Metaballs in integers: eight balls' fields, m²/d² each, summed per pixel and cut into
 *        one of six styles.
 *
 * Each ball has a random mass m of 150 to 599 and moves on a Lissajous path about the middle,
 * x = 160 + a_x·cos(s_x·t + φ_x), y = 100 + a_y·sin(s_y·t + φ_y), its amplitudes, rates and
 * phases random. A ball's field at a pixel is m²/d² for the squared distance d², worked out in
 * 20.12 fixed point and cut to its whole part, 255 on the centre itself. The sum f picks an entry
 * of a palette shaded as by a light, purple rising to a whitish highlight; a style first changes
 * f: the core white (above 240), hard edges (white above 225, else black), the core black (above
 * 225), an outline (white from 221 to 255, black above), terraces (f snapped down to 50, 90, 140
 * or 200, and 255 above that) or contour lines (white in four narrow bands, else black).
 *
 * Port notes: metaball by Pierre-Jean Turpeau (oldskewlish). T moves to the next style, which
 * the sample's Space did (Space is the card's here); L moves through its three shininesses of
 * the highlight, 100, 10 and 1.
 */
class styled_metaballs final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    styled_metaballs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "f(x, y) = Σ (m²·2¹² / ((x - xₖ)² + (y - yₖ)²)) >> 12, xₖ = 160 + aₖ·cos(sₖt + φₖ)";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    struct metaball {
        euler::point2i at;
        int mass = 0;
        euler::vec2f speed;
        euler::vec2f shift;
        euler::vec2i amplitude;
    };

    enum class style { white_core, hard_edges, black_core, outline, terraces, contour_lines, count };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void init_palette();
    [[nodiscard]] static std::uint32_t potential(const metaball& m, int x, int y) noexcept;

    glibc_random m_random;
    std::array <metaball, 8> m_metaballs{};
    style m_style = style::white_core;
    float m_shininess = 100;
};

styled_metaballs::styled_metaballs()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    for (metaball& m : m_metaballs) {
        m.mass = 150 + random_below(m_random, 450);
        m.at.x = random_between(m_random, 0, width);
        m.at.y = random_between(m_random, 0, height);
        m.speed.x() = random_between(m_random, 0.0f, 2.0f);
        m.speed.y() = random_between(m_random, 0.0f, 2.0f);
        m.shift.x() = random_between(m_random, 0.0f, euler::constants <float>::pi);
        m.shift.y() = random_between(m_random, 0.0f, euler::constants <float>::pi);
        m.amplitude.x() = width / 2 - random_between(m_random, 0, 50);
        m.amplitude.y() = height / 2 - random_between(m_random, 0, 50);
    }
    init_palette();
}

void styled_metaballs::init_palette() {
    screen().set_palette(0, lit_gradient(0, 255, {0, 0, 0.05f}, {0.8f, 0.2f, 0.8f},
                                         {0.8f, 0.8f, 0.9f}, m_shininess));
}

std::string_view styled_metaballs::description() const noexcept {
    switch (m_style) {
        case style::hard_edges: return "metaball: eight metaballs, their field cut hard at a threshold.";
        case style::black_core: return "metaball: eight metaballs, their cores black.";
        case style::outline: return "metaball: eight metaballs, only their outline lit.";
        case style::terraces: return "metaball: eight metaballs, their field in terraces.";
        case style::contour_lines: return "metaball: eight metaballs, their field as contour lines.";
        case style::white_core:
        default: return "metaball: eight metaballs, their field lit, the cores white.";
    }
}

void styled_metaballs::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        m_style = cycle(m_style, style::count);
    }
    if (in.pressed(neutrino::key::l)) {
        m_shininess = m_shininess == 100 ? 10 : m_shininess == 10 ? 1 : 100;
        init_palette();
    }
}

std::uint32_t styled_metaballs::potential(const metaball& m, int x, int y) noexcept {
    const euler::vec2i d = euler::point2i(x, y) - m.at;
    if (d.x() == 0 && d.y() == 0) {
        return 255;
    }
    return static_cast <std::uint32_t>(((m.mass * m.mass) << 12) / euler::length_squared(d) >> 12);
}

void styled_metaballs::frame() {
    // MoveMetaballs, its time in seconds as a float, the cosines in double as C has them
    const float t = static_cast <float>(milliseconds_since_start(time())) * 0.001f;
    for (metaball& m : m_metaballs) {
        m.at.x = static_cast <int>(width / 2 +
                                   m.amplitude.x() * std::cos(static_cast <double>(m.speed.x() * t + m.shift.x())));
        m.at.y = static_cast <int>(height / 2 +
                                   m.amplitude.y() * std::sin(static_cast <double>(m.speed.y() * t + m.shift.y())));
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
                case style::white_core:
                    if (f > 240) f = 255;
                    break;
                case style::hard_edges:
                    f = f > 225 ? 255 : 0;
                    break;
                case style::black_core:
                    if (f > 225) f = 0;
                    break;
                case style::outline:
                    if (f > 255) f = 0;
                    else if (f > 220) f = 255;
                    break;
                case style::terraces:
                    if (f > 50 && f < 90) f = 50;
                    else if (f > 90 && f < 140) f = 90;
                    else if (f > 140 && f < 200) f = 140;
                    else if (f > 200 && f < 255) f = 200;
                    else if (f > 255) f = 255;
                    break;
                case style::contour_lines:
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
