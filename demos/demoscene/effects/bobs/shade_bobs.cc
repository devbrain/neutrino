#include "bobs.hh"
#include "../../screen/display.hh"

#include <euler/angles/radian.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>
#include <cmath>
#include <algorithm>

#include <string_view>

#include <memory>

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
class shade_bobs final : public effect_base {
public:
    shade_bobs();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(x, y) ← (P(x, y) + Stamp(u, v)) mod 64; Lissajous: (A·cos(ω₁t), B·sin(ω₂t))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SHADEBOB: additive translucent pixel accumulation weaving self-intersecting glowing ribbons.";
    }

private:
    void reset();
    void stamp_bob(int center_x, int center_y);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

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
    m_canvas.clear(0);

    // Setup 64-color smooth translucent ramp (indices 0..63)
    // 0 = Void black
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0));

    for (int i = 1; i <= 63; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        uint8_t r = 0, g = 0, b = 0;

        if (t < 0.33f) {
            // Indigo to Neon Purple
            const float k = t / 0.33f;
            r = static_cast<uint8_t>(40 + k * 140);
            g = static_cast<uint8_t>(k * 20);
            b = static_cast<uint8_t>(100 + k * 140);
        } else if (t < 0.66f) {
            // Purple to Burning Orange
            const float k = (t - 0.33f) / 0.33f;
            r = static_cast<uint8_t>(180 + k * 75);
            g = static_cast<uint8_t>(20 + k * 140);
            b = static_cast<uint8_t>(240 * (1.0f - k));
        } else {
            // Orange to Golden White
            const float k = (t - 0.66f) / 0.34f;
            r = 255;
            g = static_cast<uint8_t>(160 + k * 95);
            b = static_cast<uint8_t>(k * 230);
        }
        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
    }
}

void shade_bobs::stamp_bob(int center_x, int center_y) {
    // 17x17 circular kernel (radius 8) with soft additive falloff
    constexpr int radius = 8;
    WITH_PIXELS(m_canvas, pixels) {
        for (int dy = -radius; dy <= radius; ++dy) {
            const int py = center_y + dy;
            if (py < 0 || py >= screen_height) continue;
            const auto row = pixels.row(py);

            for (int dx = -radius; dx <= radius; ++dx) {
                const int px = center_x + dx;
                if (px < 0 || px >= screen_width) continue;

                const int dist_sq = dx * dx + dy * dy;
                if (dist_sq <= radius * radius) {
                    // Additive stamp value: 2 in center, 1 near boundary, wrapping at 64
                    const uint8_t delta = (dist_sq < 16) ? 2 : 1;
                    uint8_t& v = row[static_cast<size_t>(px)];
                    v = static_cast<uint8_t>((v + delta) & 63);
                }
            }
        }
    }
}

void shade_bobs::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    // Controls
    if (in.pressed(neutrino::key::c)) m_canvas.clear(0);
    if (in.pressed(neutrino::key::d)) m_decay_enabled = !m_decay_enabled;

    if (in.held(neutrino::key::up)) m_speed = std::min(3.0f, m_speed + 1.0f * dt_sec);
    if (in.held(neutrino::key::down)) m_speed = std::max(0.2f, m_speed - 1.0f * dt_sec);

    if (in.pressed(neutrino::key::r)) {
        m_canvas.clear(0);
        m_speed = 1.0f;
        m_decay_enabled = false;
    }

    // Optional decay simulation: gently diminish pixel values
    if (m_decay_enabled) {
        WITH_PIXELS(m_canvas, pixels) {
            for (int y = 0; y < pixels.height(); ++y) {
                for (auto& px : pixels.row(y)) {
                    if (px > 0 && m_rng.between(0, 5) == 0) {
                        px--;
                    }
                }
            }
        }
    }

    // Update 4 harmonic phases using euler::radian
    m_phase_a += euler::radian<float>(1.8f * m_speed * dt_sec);
    m_phase_b += euler::radian<float>(2.4f * m_speed * dt_sec);
    m_phase_c += euler::radian<float>(1.3f * m_speed * dt_sec);
    m_phase_d += euler::radian<float>(2.9f * m_speed * dt_sec);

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

void shade_bobs::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

std::unique_ptr <effect_base> make_shade_bobs() {
    return std::make_unique <shade_bobs>();
}

} // namespace demoscene
