#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <cmath>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Patterns made by XOR-ing integers per pixel: of two distances, and of the coordinates.
 *
 * Space shows three. XOR-ed rings: r₁ and r₂ are a pixel's distances to two centres, times 1.6
 * and the scale, truncated; each alone, as an index, makes rings about its centre, and their XOR,
 * the low 8 bits its index, breaks the two sets of rings into cells where they cross. Both centres
 * follow one Lissajous path, (160 + 85·cos u, 100 + 50·sin 3.3u) with u = 1.5 t, the second 1.66
 * ahead of the first. The XOR texture: x XOR y of the scaled, moved coordinates, whose every bit
 * is a checkerboard of squares of that bit's size, so together they make nested squares; it
 * drifts 30 pixels a second across and 15 down. Shifted XOR: ((x + k) XOR y) XOR (x XOR (y + k))
 * XOR bits 7 to 14 of x·y, k growing 45 a second.
 *
 * After: the gallery's own, after the idea of xorcircles.cpp (Johan Gardhage, Sean Palmer); not a
 * translation. C changes the colours (violet and pink, red to gold, teal to cyan, black to
 * green), + and - the scale, the arrows pan the texture and the shifted XOR, and R puts the
 * scale, the pan and the time back.
 */
class xor_patterns_effect final : public canvas_effect {
public:
    xor_patterns_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    enum class look { xored_rings, xor_texture, shifted_xor, count };
    look m_mode = look::xored_rings;
    enum class theme { violet_and_pink, red_to_gold, teal_to_cyan, black_to_green, count };
    theme m_theme = theme::violet_and_pink;
    float m_scale = 1.0f;
    euler::vec2 <float> m_pan{0.0f, 0.0f};
};

} // namespace

xor_patterns_effect::xor_patterns_effect() {
    reset();
}

void xor_patterns_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_scale = 1.0f;
    m_pan = euler::vec2 <float>{0.0f, 0.0f};
    reset_time();
}

void xor_patterns_effect::init_palette() {
    switch (m_theme) {
    case theme::violet_and_pink:
        set_palette_curve(canvas(), 0, 255, [](float t) {
            constexpr float pi = euler::constants <float>::pi;
            constexpr float two_pi = euler::constants <float>::two_pi;
            return neutrino::color(static_cast <std::uint8_t>(std::lround(140.0f + euler::sin(t * two_pi) * 110.0f)),
                                   static_cast <std::uint8_t>(std::lround(30.0f + euler::cos(t * pi) * 30.0f)),
                                   static_cast <std::uint8_t>(std::lround(180.0f + euler::cos(t * two_pi) * 75.0f)));
        });
        break;
    case theme::red_to_gold:
        set_palette_curve(canvas(), 0, 255, red_gold_ramp);
        break;
    case theme::teal_to_cyan:
        set_palette_curve(canvas(), 0, 255, power_ramp{{60.0f, 2.0f}, {205.0f, 1.0f, 50.0f}, {135.0f, 1.0f, 120.0f}});
        break;
    case theme::black_to_green:
        set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {255, {40, 255, 40}}});
        break;
    case theme::count:
        break;
    }
}

void xor_patterns_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, look::count);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, theme::count);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_scale = euler::clamp(m_scale + 1.2f * delta * held_plus_minus(in), 0.25f, 4.0f);

    // 120 pixels a second across, 100 down
    m_pan += euler::vec2 <float>{120.0f, 100.0f} * delta * held_arrows(in);
}

void xor_patterns_effect::draw() {
    WITH_PIXELS(canvas(), px) {
        // The XOR-ed rings
        if (m_mode == look::xored_rings) {
            // Two centres on one path, the second 1.66 ahead along it
            constexpr orbit_params path{.x = {.centre = 160.0f, .amplitude = 85.0f, .shape = wave::cosine},
                                        .y = {.centre = 100.0f, .amplitude = 50.0f, .rate = 3.3f}};
            const float frame = time() * 1.5f;
            const euler::point2 <float> c1 = orbit(frame, path);
            const euler::point2 <float> c2 = orbit(frame + 1.66f, path);

            shade_pixels(px, [&](int x, int y) -> std::uint8_t {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * (1.6f * m_scale));
                const int r2 = static_cast <int>(euler::distance(c2, p) * (1.6f * m_scale));

                return static_cast <std::uint8_t>((r1 ^ r2) & 0xFF);
            });
        }
        // The XOR texture, x ⊕ y
        else if (m_mode == look::xor_texture) {
            // The texture drifts 30 pixels a second across and 15 down
            const float t_shift = time() * 30.0f;
            const float scale = m_scale;
            const euler::vec2 <float> offset = m_pan + euler::vec2 <float>{1.0f, 0.5f} * t_shift;

            shade_pixels(px, [scale, offset](int x, int y) -> std::uint8_t {
                const int iy = static_cast <int>(euler::floor((static_cast <float>(y) + offset.y()) * scale));
                const int ix = static_cast <int>(euler::floor((static_cast <float>(x) + offset.x()) * scale));
                return static_cast <std::uint8_t>((ix ^ iy) & 0xFF);
            });
        }
        // The shifted XOR
        else {
            const int shift_t = static_cast <int>(time() * 45.0f);
            const float scale = m_scale;
            const float ox = m_pan.x();
            const float oy = m_pan.y();

            shade_pixels(px, [shift_t, scale, ox, oy](int x, int y) -> std::uint8_t {
                const int iy = static_cast <int>(euler::floor((static_cast <float>(y) + oy) * scale));
                const int ix = static_cast <int>(euler::floor((static_cast <float>(x) + ox) * scale));

                const int p1 = (ix + shift_t) ^ iy;
                const int p2 = ix ^ (iy + shift_t);
                // Bits 7..14 of ix·iy are read, which depend on ix and iy only modulo 2^15: so
                // they are reduced first, and the product never overflows an int
                const int prod = ((ix & 0x7fff) * (iy & 0x7fff)) >> 7;

                const int result = (p1 ^ p2 ^ prod) & 0xFF;
                return static_cast <std::uint8_t>(result);
            });
        }
    }
}

namespace {
const registration card{{
    .number = 36,
    .name = "XOR Fractals & Circles",
    .summary = "The XOR texture and XOR-ed rings",
    .original_file = "the gallery's own, after xorcircles.cpp (1990s Demoresearch)",
    .author = "the gallery, after Johan Gardhage & Sean Palmer",
    .math_formula = "C(x, y) = r₁(x, y) ⊕ r₂(x, y); texture: (x ⊕ y) mod 256",
    .description = "The XOR texture and the XOR of two moving rings' distances.",
    .controls_hint = "Space: Pattern Mode | +/-: Scale / Zoom | Arrows: Pan (Texture, Shifted) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <xor_patterns_effect>();
    }}};
} // namespace

} // namespace demoscene
