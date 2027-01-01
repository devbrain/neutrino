#include "moires.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Moiré: rings about moving centres, overlaid so that their interference shows as
 *        fringes.
 *
 * A pixel's distance r_k from centre k, times the density, numbers the ring it lies on. Three
 * ways to overlay the rings: two centres' rings, 16 wide, XORed, ((r_1 xor r_2) shr 4) and 1 in
 * two colours, so fringes of hyperbolas and ellipses appear where the rings cross; two waves
 * summed, (sin(2π·r_1/28) + sin(2π·1.33·r_2/28)) / 2, as a ramp, the sines from a table of 1024;
 * or three centres' rings XORed, ((r_1 xor r_2 xor r_3) shr 3) and 31, in 32 shades. The centres
 * move on Lissajous paths.
 *
 * After: the gallery's own, after the idea of moire.c (Pierre-Jean Turpeau); not a translation.
 * M changes the overlay, C the colours, + and - the density, and the arrows take the first centre
 * off its path, where it stays until R resets.
 */
class moire final : public canvas_effect {
public:
    moire();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "r_k = √((x-x_k)² + (y-y_k)²); val = (r₁ ⊕ r₂) or Σ sin(ω_k r_k)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: concentric waves about moving centres, interfering as hyperbolic and "
               "elliptical moiré fringes.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    // The rings' centres; the arrows take the first off its path
    std::array <euler::point2 <float>, 3> m_centres{euler::point2 <float>{160.0f, 100.0f},
                                                  euler::point2 <float>{160.0f, 100.0f},
                                                  euler::point2 <float>{160.0f, 100.0f}};

    int m_mode = 0;          // 0 = two centres' rings XORed, 1 = two waves summed, 2 = three centres' rings XORed
    int m_theme = 0;         // 0 = greys, 1 = a hue wheel, 2 = blue to magenta to cyan, 3 = red to yellow to white
    float m_frequency = 1.0f;
    bool m_manual_control = false;
};

} // namespace

namespace {

constexpr int sine_table_size = 1024;
constexpr int sine_table_mask = sine_table_size - 1;

const auto& get_sine_table() {
    static const auto sines = [] {
        std::array <float, sine_table_size> table{};
        constexpr float pi2 = euler::constants <float>::two_pi;
        for (int i = 0; i < sine_table_size; ++i) {
            table[i] = euler::sin(static_cast <float>(i) / static_cast <float>(sine_table_size) * pi2);
        }
        return table;
    }();
    return sines;
}

} // namespace

moire::moire() {
    reset();
}

void moire::reset() {
    canvas().clear(0);
    init_palette();
    m_frequency = 1.0f;
    m_manual_control = false;
    reset_time();
}

void moire::init_palette() {
    switch (m_theme) {
    case 0: // Near black, near white, and greys tinted blue
        canvas().set_palette_color(0, neutrino::color(5, 8, 15));
        canvas().set_palette_color(1, neutrino::color(240, 245, 255));
        // Grey with its blue lifted by 20, at most 255
        set_palette_gradient(canvas(), {{2, {2, 2, 22}}, {235, {235, 235, 255}}, {255, {255, 255, 255}}});
        break;
    case 1: // The hue wheel
        set_palette_curve(canvas(), 0, 255, hue_wheel);
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    case 2: // Dark blue to magenta to cyan
        set_palette_gradient(canvas(), {{0, {0, 0, 100}}, {127, {239, 20, 254}}, {128, {239, 21, 255}},
                                        {255, {0, 245, 255}}});
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    case 3: // Red, then green, then blue rise in turn, each over a third of the entries
        set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {85, {255, 0, 0}}, {170, {255, 255, 0}},
                                        {255, {255, 255, 255}}});
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    }
}

void moire::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_mode = cycle(m_mode, 3);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_frequency = euler::clamp(m_frequency + 0.6f * delta * held_plus_minus(in), 0.4f, 2.5f);

    // The arrows move the first centre, 120 pixels a second across and 100 down
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        const euler::point2 <float> moved = m_centres[0] + euler::vec2 <float>{120.0f, 100.0f} * delta * arrows;
        m_centres[0] = euler::point2 <float>{euler::clamp(moved.x, 10.0f, 310.0f),
                                             euler::clamp(moved.y, 10.0f, 190.0f)};
        m_manual_control = true;
    }

    // The centres' Lissajous paths
    constexpr std::array <orbit_params, 3> paths{{
        {.x = {.centre = 160.0f, .amplitude = 95.0f, .rate = 1.1f},
         .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 0.7f}},
        {.x = {.centre = 160.0f, .amplitude = 95.0f, .rate = 0.9f, .shape = wave::cosine},
         .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 1.3f, .shape = wave::cosine}},
        {.x = {.centre = 160.0f, .amplitude = 75.0f, .rate = 1.5f, .phase = 1.2f},
         .y = {.centre = 100.0f, .amplitude = 45.0f, .rate = 1.7f, .phase = 0.8f, .shape = wave::cosine}},
    }};
    const float t = time();
    for (std::size_t i = m_manual_control ? 1 : 0; i < paths.size(); ++i) {
        m_centres[i] = orbit(t, paths[i]);
    }
}

void moire::draw() {
    const auto& sine_table = get_sine_table();

    const euler::point2 <float> c1 = m_centres[0];
    const euler::point2 <float> c2 = m_centres[1];
    const euler::point2 <float> c3 = m_centres[2];
    const float freq = m_frequency;

    WITH_PIXELS(canvas(), px) {
        // Two centres' rings XORed: checker() of the rings' numbers is bit 4 of their XOR
        if (m_mode == 0) {
            shade_pixels(px, [&](int x, int y) -> std::uint8_t {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * freq);
                const int r2 = static_cast <int>(euler::distance(c2, p) * freq);

                return checker(r1, r2, 16) ? 1 : 0;
            });
        }
        // Two waves of different wavelengths summed
        else if (m_mode == 1) {
            constexpr float table_scale = static_cast <float>(sine_table_size) / 28.0f;

            shade_pixels(px, [&](int x, int y) {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const float r1 = euler::distance(c1, p) * freq;
                const float r2 = euler::distance(c2, p) * freq;

                const int idx1 = static_cast <int>(r1 * table_scale) & sine_table_mask;
                const int idx2 = static_cast <int>(r2 * (table_scale * 1.33f)) & sine_table_mask;

                const float wave = (sine_table[idx1] + sine_table[idx2]) * 0.5f;
                const int col = static_cast <int>((wave + 1.0f) * 125.0f) + 4;
                return static_cast <std::uint8_t>(euler::clamp(col, 1, 255));
            });
        }
        // Three centres' rings XORed
        else {
            shade_pixels(px, [&](int x, int y) {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * freq);
                const int r2 = static_cast <int>(euler::distance(c2, p) * freq);
                const int r3 = static_cast <int>(euler::distance(c3, p) * freq);

                const int rings_xor = ((r1 ^ r2 ^ r3) >> 3) & 0x1F;
                return static_cast <std::uint8_t>(rings_xor * 8 + 4);
            });
        }
    }
}

std::unique_ptr <effect_base> make_moire() {
    return std::make_unique <moire>();
}

} // namespace demoscene
