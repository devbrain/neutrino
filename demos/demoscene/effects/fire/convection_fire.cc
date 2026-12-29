#include "fires.hh"
#include "../../screen/display.hh"

#include <array>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own fire, not a port: a convection automaton with wind, cooling and
 *        bursts.
 *
 * Demonstrates:
 * - Upward thermal convection simulation with 4-neighborhood dissipation averaging.
 * - Dynamic wind deflection and cooling decay parameterization.
 * - Classic 256-color heat palette (Black -> Red -> Yellow -> White).
 * - Interactive spark ignition and combustion emitters.
 */
class convection_fire final : public effect_base {
public:
    convection_fire();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "heat(x, y) = max(0, avg(heat(x±wind, y+1..2)) - decay)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a thermal convection fire with wind, cooling, spark bursts and three "
               "emitters.";
    }

private:
    void reset();
    void step_simulation();
    void seed_fuel();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::array<uint8_t, screen_pixel_count> m_fire_buffer{};

    int m_wind = 0;              // Wind offset (-2 to +2 pixels shift)
    int m_cooling = 2;           // Heat loss per convection step
    int m_emitter_mode = 0;      // 0 = Full floor inferno, 1 = Center pyre, 2 = Dancing torches
    float m_sim_timer = 0.0f;
    float m_time = 0.0f;
    bool m_burst_active = false;
    float m_burst_timer = 0.0f;

    static constexpr std::uint64_t fuel_seed = 1337;
    neutrino::random_generator m_rng{fuel_seed};
};

} // namespace

convection_fire::convection_fire() {
    reset();
}

void convection_fire::reset() {
    // The fire ramp in 6-bit DAC values: black to red, red to yellow, yellow to white, white.
    for (int i = 0; i < 64; ++i) {
        const auto v = static_cast<uint8_t>(i);
        m_canvas.set_palette_color(i, neutrino::from_vga6(v, 0, 0));
        m_canvas.set_palette_color(64 + i, neutrino::from_vga6(63, v, 0));
        m_canvas.set_palette_color(128 + i, neutrino::from_vga6(63, 63, v));
        m_canvas.set_palette_color(192 + i, neutrino::from_vga6(63, 63, 63));
    }
    m_fire_buffer.fill(0);
    m_wind = 0;
    m_cooling = 2;
    m_emitter_mode = 0;
    m_time = 0.0f;
    m_burst_active = false;
    m_burst_timer = 0.0f;
    m_sim_timer = 0.0f;
    m_rng.seed(fuel_seed);
}

void convection_fire::seed_fuel() {
    constexpr int last_row = screen_height - 1;
    constexpr int prev_row = screen_height - 2;

    if (m_burst_active) {
        // Full ignition blast across entire bottom 4 rows
        for (int y = screen_height - 4; y < screen_height; ++y) {
            for (int x = 0; x < screen_width; ++x) {
                m_fire_buffer[static_cast<size_t>(y * screen_width + x)] =
                    static_cast<uint8_t>(m_rng.between(190, 255));
            }
        }
        return;
    }

    switch (m_emitter_mode) {
    case 0: {
        // Full floor inferno: continuous turbulent spark line
        for (int x = 0; x < screen_width; ++x) {
            const uint8_t heat = (m_rng.between(0, 100) < 78) ? static_cast<uint8_t>(m_rng.between(190, 255)) : 0;
            m_fire_buffer[static_cast<size_t>(last_row * screen_width + x)] = heat;
            m_fire_buffer[static_cast<size_t>(prev_row * screen_width + x)] = heat;
        }
        break;
    }
    case 1: {
        // Center Campfire / Pyre: bell-shaped heat distribution
        for (int x = 0; x < screen_width; ++x) {
            const float dx = static_cast<float>(x - 160) / 45.0f;
            const float bell = std::exp(-dx * dx);
            uint8_t heat = 0;
            if (m_rng.between(0, 100) < static_cast<int>(bell * 95.0f)) {
                heat = static_cast<uint8_t>(180.0f + bell * 75.0f);
            }
            m_fire_buffer[static_cast<size_t>(last_row * screen_width + x)] = heat;
            m_fire_buffer[static_cast<size_t>(prev_row * screen_width + x)] = heat;
        }
        break;
    }
    case 2: {
        // Dancing Torches: 3 oscillating fire emitters
        std::fill(m_fire_buffer.begin() + static_cast<size_t>(prev_row * screen_width), m_fire_buffer.end(), 0);

        const int t1 = static_cast<int>(160.0f + 110.0f * std::sin(m_time * 1.5f));
        const int t2 = static_cast<int>(160.0f + 85.0f * std::cos(m_time * 2.2f));
        const int t3 = static_cast<int>(160.0f - 95.0f * std::sin(m_time * 0.9f));

        const std::array<int, 3> torches{t1, t2, t3};
        for (int center_x : torches) {
            for (int dx = -14; dx <= 14; ++dx) {
                const int px = center_x + dx;
                if (px < 0 || px >= screen_width) continue;
                const float intensity = 1.0f - std::abs(static_cast<float>(dx)) / 15.0f;
                if (m_rng.between(0, 100) < static_cast<int>(intensity * 90.0f)) {
                    const uint8_t heat = static_cast<uint8_t>(180.0f + intensity * 75.0f);
                    m_fire_buffer[static_cast<size_t>(last_row * screen_width + px)] = heat;
                    m_fire_buffer[static_cast<size_t>(prev_row * screen_width + px)] = heat;
                }
            }
        }
        break;
    }
    default:
        break;
    }
}

void convection_fire::step_simulation() {
    // Upward convection propagation:
    // Pixel (x, y) samples a weighted 4-pixel neighborhood from rows (y + 1) and (y + 2),
    // displaced horizontally by wind, and cooled by decay.
    for (int y = 0; y < screen_height - 2; ++y) {
        const int row_y = y * screen_width;
        const int row_next1 = (y + 1) * screen_width;
        const int row_next2 = (y + 2) * screen_width;

        for (int x = 0; x < screen_width; ++x) {
            // Apply wind deflection to sampling coordinates
            const int sample_center = (x + m_wind + screen_width) % screen_width;
            const int sample_left = (sample_center - 1 + screen_width) % screen_width;
            const int sample_right = (sample_center + 1) % screen_width;

            const int p0 = m_fire_buffer[static_cast<size_t>(row_next1 + sample_left)];
            const int p1 = m_fire_buffer[static_cast<size_t>(row_next1 + sample_center)];
            const int p2 = m_fire_buffer[static_cast<size_t>(row_next1 + sample_right)];
            const int p3 = m_fire_buffer[static_cast<size_t>(row_next2 + sample_center)];

            // Heat convection average: (p0 + p1 + p2 + p3) / 4
            const int avg = (p0 + p1 + p2 + p3) >> 2;

            // Stochastic flicker decay
            const int decay = m_cooling + m_rng.between(0, 1);
            const int new_heat = std::max(0, avg - decay);

            m_fire_buffer[static_cast<size_t>(row_y + x)] = static_cast<uint8_t>(new_heat);
        }
    }
}

void convection_fire::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    // Burst ignition timer
    if (m_burst_active) {
        m_burst_timer -= dt_sec;
        if (m_burst_timer <= 0.0f) {
            m_burst_active = false;
        }
    }

    // Interactive controls
    if (in.pressed(neutrino::key::left)) m_wind = std::max(-2, m_wind - 1);
    if (in.pressed(neutrino::key::right)) m_wind = std::min(2, m_wind + 1);

    if (in.pressed(neutrino::key::up)) m_cooling = std::max(1, m_cooling - 1);     // Hotter, taller flames
    if (in.pressed(neutrino::key::down)) m_cooling = std::min(5, m_cooling + 1);   // Colder, shorter flames

    if (in.pressed(neutrino::key::b)) {
        m_burst_active = true;
        m_burst_timer = 0.45f;
    }

    if (in.pressed(neutrino::key::num_1)) m_emitter_mode = 0;
    if (in.pressed(neutrino::key::num_2)) m_emitter_mode = 1;
    if (in.pressed(neutrino::key::num_3)) m_emitter_mode = 2;

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Step cellular automata simulation
    m_sim_timer += dt_sec;
    constexpr float sim_step = 1.0f / 60.0f;
    while (m_sim_timer >= sim_step) {
        seed_fuel();
        step_simulation();
        m_sim_timer -= sim_step;
    }
}

void convection_fire::render(const neutrino::rect& viewport) {
    // Copy the simulated 8-bit heat buffer, row by row, to the indexed canvas
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < screen_height; ++y) {
            std::memcpy(px.row(y).data(), m_fire_buffer.data() + static_cast<size_t>(y) * screen_width, screen_width);
        }
    }
    m_canvas.present(viewport);
}

std::unique_ptr <effect_base> make_convection_fire() {
    return std::make_unique <convection_fire>();
}

} // namespace demoscene
