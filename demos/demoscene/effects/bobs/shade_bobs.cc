#include "bobs.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"

#include <euler/angles/radian.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>
#include <array>
#include <cmath>
#include <algorithm>

#include <string_view>

#include <memory>
#include <euler/math/basic.hh>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's Shaded Bobs (SHADEBOB.PAS).
 *
 * Demonstrates:
 * - Pixel accumulation buffer: buffer[p] = (buffer[p] + stamp[u, v]) mod 64.
 * - Multi-harmonic Lissajous orbits creating interwoven ribbon filaments.
 * - Modern euler::radian angle accumulation.
 * - Interactive trail decay and speed tuning.
 */
class shade_bobs final : public canvas_effect {
public:
    shade_bobs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(x, y) ← (P(x, y) + Stamp(u, v)) mod 64; Lissajous: (A·cos(ω₁t), B·sin(ω₂t))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SHADEBOB: additive translucent pixel accumulation weaving self-intersecting glowing ribbons.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void stamp_bob(int center_x, int center_y);

    // The bob: 17 by 17 weights round its centre, added to the pixels under them, wrapping at 64;
    // 2 within 4 pixels of the centre, 1 out to 8
    static constexpr int bob_radius = 8;
    static constexpr int bob_side = 2 * bob_radius + 1;
    static constexpr std::array<uint8_t, bob_side * bob_side> bob_weights = [] {
        std::array<uint8_t, bob_side * bob_side> weights{};
        size_t i = 0;
        for (int dy = -bob_radius; dy <= bob_radius; ++dy) {
            for (int dx = -bob_radius; dx <= bob_radius; ++dx) {
                const int dist_sq = dx * dx + dy * dy;
                weights[i++] = (dist_sq < 16) ? 2 : (dist_sq <= bob_radius * bob_radius) ? 1 : 0;
            }
        }
        return weights;
    }();
    static constexpr footprint bob{bob_side, bob_side, {bob_radius, bob_radius}, bob_weights};

    euler::radian<float> m_phase_a{0.0f};
    euler::radian<float> m_phase_b{1.2f};
    euler::radian<float> m_phase_c{2.4f};
    euler::radian<float> m_phase_d{3.6f};

    float m_speed = 1.0f;
    bool m_decay_enabled = false;
    neutrino::random_generator m_rng{1994}; // the same fade every run
};

} // namespace

shade_bobs::shade_bobs() {
    reset();
}

void shade_bobs::reset() {
    m_phase_a = euler::radian<float>(0.0f);
    m_phase_b = euler::radian<float>(1.2f);
    m_phase_c = euler::radian<float>(2.4f);
    m_phase_d = euler::radian<float>(3.6f);
    m_speed = 1.0f;
    m_decay_enabled = false;
    canvas().clear(0);

    // Setup 64-color smooth translucent ramp (indices 0..63): indigo to neon purple, purple to burning orange,
    // orange to golden white. The knees a third and two thirds of the way fall between entries 20 and 21 and 41 and 42.
    set_palette_gradient(canvas(), {{0, {40, 0, 100}}, {20, {175, 19, 235}}, {21, {181, 21, 238}},
                                    {41, {253, 156, 7}}, {42, {255, 162, 5}}, {63, {255, 255, 230}}});
    // 0 = Void black
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void shade_bobs::stamp_bob(int center_x, int center_y) {
    WITH_PIXELS(canvas(), pixels) {
        stamp(pixels, {center_x, center_y}, bob, [](uint8_t v, uint8_t delta) {
            return static_cast<uint8_t>((v + delta) & 63);
        });
    }
}

void shade_bobs::step(float delta, const neutrino::input_snapshot& in) {
    // Controls
    if (in.pressed(neutrino::key::c)) canvas().clear(0);
    if (in.pressed(neutrino::key::d)) m_decay_enabled = !m_decay_enabled;

    m_speed = euler::clamp(m_speed + 1.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 3.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Optional decay simulation: gently diminish pixel values
    if (m_decay_enabled) {
        WITH_PIXELS(canvas(), pixels) {
            for (int y = 0; y < pixels.height(); ++y) {
                for (auto& px : pixels.row(y)) {
                    if (px > 0 && m_rng.between(0, 5) == 0) {
                        px--;
                    }
                }
            }
        }
    }

    // Update 4 harmonic phases using euler::radian, each within the period it is read at: a is
    // also read at 1.2 times and b at 0.8 times, which repeat with the whole after five turns
    constexpr float five_turns = 5.0f * euler::constants<float>::two_pi;
    m_phase_a = euler::radian<float>(euler::mod(m_phase_a.value() + 1.8f * m_speed * delta, five_turns));
    m_phase_b = euler::radian<float>(euler::mod(m_phase_b.value() + 2.4f * m_speed * delta, five_turns));
    m_phase_c = euler::wrap_positive(m_phase_c + euler::radian<float>(1.3f * m_speed * delta));
    m_phase_d = euler::wrap_positive(m_phase_d + euler::radian<float>(2.9f * m_speed * delta));

    // Compute bob positions along multi-frequency Lissajous paths
    constexpr float mid_x = 160.0f;
    constexpr float mid_y = 100.0f;

    // Bob 1
    const int x1 = static_cast<int>(mid_x + 95.0f * std::sin(m_phase_a.value()) + 30.0f * std::cos(m_phase_c.value()));
    const int y1 = static_cast<int>(mid_y + 65.0f * std::cos(m_phase_b.value()) + 20.0f * std::sin(m_phase_d.value()));
    stamp_bob(x1, y1);

    // Bob 2 (counter-rotating harmonic)
    const int x2 = static_cast<int>(mid_x + 95.0f * std::cos(m_phase_b.value() * 0.8f) -
                                    30.0f * std::sin(m_phase_a.value()));
    const int y2 = static_cast<int>(mid_y + 65.0f * std::sin(m_phase_a.value() * 1.2f) -
                                    20.0f * std::cos(m_phase_c.value()));
    stamp_bob(x2, y2);
}

void shade_bobs::draw() {

}

std::unique_ptr <effect_base> make_shade_bobs() {
    return std::make_unique <shade_bobs>();
}

} // namespace demoscene
