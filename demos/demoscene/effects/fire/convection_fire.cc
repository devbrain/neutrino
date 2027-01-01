#include "fires.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A convection fire: each pixel the mean of the heat under it less a cooling, over two
 *        rows of fuel seeded anew every step.
 *
 * The heat is a screen of bytes, shown as colours from black through red and yellow to white.
 * Sixty times a second the emitter seeds the bottom two rows, then every pixel above them becomes
 * the mean of the three under it and the one two under, read w columns over for a wind w of -2 to
 * 2 and wrapping round the sides, less the cooling and 0 or 1 at random, 0 at least. The rows are
 * done top down, so each reads the rows under it before they change and the heat climbs a row a
 * step, cooling as it goes. The emitters: the whole floor, each column 190 to 255 with a chance
 * of 78 in 101; a fire in the middle, its chance and heat falling off in a bell
 * e^-((x - 160)/45)²; or three torches 29 columns wide swinging on sines. A burst fills the
 * bottom four rows with 190 to 255 for 0.45 s.
 *
 * After: the gallery's own; not a translation. Left and Right set the wind, Up and Down the
 * cooling from 1 to 5, B bursts, 1 to 3 choose the emitter, R starts again.
 */
class convection_fire final : public canvas_effect {
public:
    convection_fire();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "heat(x, y) = max(0, avg(heat(x±wind, y+1..2)) - decay)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a thermal convection fire with wind, cooling, spark bursts and three "
               "emitters.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    /// A frame, 60 a second: the fuel seeded, then the heat moved up a row.
    void frame() override;
    void draw() override;

    void reset();
    void step_simulation();
    void seed_fuel();

    std::array <std::uint8_t, screen_pixel_count> m_fire_buffer{};

    int m_wind = 0;              // the columns the heat is read over from, -2 to 2
    int m_cooling = 2;           // the heat lost a row up, 1 to 5, before the flicker
    enum class emitter { whole_floor, middle_fire, three_torches, count };
    emitter m_emitter_mode = emitter::whole_floor;
    bool m_burst_active = false;
    float m_burst_timer = 0.0f;

    static constexpr std::uint64_t fuel_seed = 1337;
    neutrino::random_generator m_rng{fuel_seed};
};

} // namespace

convection_fire::convection_fire()
    : canvas_effect(frame_rate{60}) {
    reset();
}

void convection_fire::reset() {
    // The fire ramp: black to red over 0..63, red to yellow over 64..127, yellow to white over 128..191,
    // then white.
    set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {63, {255, 0, 0}}, {64, {255, 0, 0}}, {127, {255, 255, 0}},
                                    {128, {255, 255, 0}}, {191, {255, 255, 255}}, {255, {255, 255, 255}}});
    m_fire_buffer.fill(0);
    m_wind = 0;
    m_cooling = 2;
    m_emitter_mode = emitter::whole_floor;
    reset_time();
    m_burst_active = false;
    m_burst_timer = 0.0f;
    m_rng.seed(fuel_seed);
}

void convection_fire::seed_fuel() {
    constexpr int last_row = screen_height - 1;
    constexpr int prev_row = screen_height - 2;

    if (m_burst_active) {
        // A burst: the bottom four rows all hot
        for (int y = screen_height - 4; y < screen_height; ++y) {
            for (int x = 0; x < screen_width; ++x) {
                m_fire_buffer[static_cast <std::size_t>(y * screen_width + x)] =
                    static_cast <std::uint8_t>(m_rng.between(190, 255));
            }
        }
        return;
    }

    switch (m_emitter_mode) {
    case emitter::whole_floor: {
        // The whole floor: each column hot with a chance of 78 in 101
        for (int x = 0; x < screen_width; ++x) {
            const std::uint8_t heat =
                (m_rng.between(0, 100) < 78) ? static_cast <std::uint8_t>(m_rng.between(190, 255)) : 0;
            m_fire_buffer[static_cast <std::size_t>(last_row * screen_width + x)] = heat;
            m_fire_buffer[static_cast <std::size_t>(prev_row * screen_width + x)] = heat;
        }
        break;
    }
    case emitter::middle_fire: {
        // A fire in the middle: the chance and the heat fall off in a bell from the centre
        for (int x = 0; x < screen_width; ++x) {
            const float dx = static_cast <float>(x - 160) / 45.0f;
            const float bell = euler::exp(-dx * dx);
            std::uint8_t heat = 0;
            if (m_rng.between(0, 100) < static_cast <int>(bell * 95.0f)) {
                heat = static_cast <std::uint8_t>(180.0f + bell * 75.0f);
            }
            m_fire_buffer[static_cast <std::size_t>(last_row * screen_width + x)] = heat;
            m_fire_buffer[static_cast <std::size_t>(prev_row * screen_width + x)] = heat;
        }
        break;
    }
    case emitter::three_torches: {
        // Three torches, each 29 columns wide, hotter towards its middle
        std::fill(m_fire_buffer.begin() + static_cast <std::size_t>(prev_row * screen_width), m_fire_buffer.end(), 0);

        // The torches swing across the screen, the third against the first
        constexpr std::array <orbit_axis, 3> swings{{
            {.centre = 160.0f, .amplitude = 110.0f, .rate = 1.5f},
            {.centre = 160.0f, .amplitude = 85.0f, .rate = 2.2f, .shape = wave::cosine},
            {.centre = 160.0f, .amplitude = -95.0f, .rate = 0.9f},
        }};
        std::array <int, 3> torches{};
        for (std::size_t i = 0; i < torches.size(); ++i) {
            torches[i] = static_cast <int>(orbit(time(), swings[i]));
        }
        for (int center_x : torches) {
            for (int dx = -14; dx <= 14; ++dx) {
                const int px = center_x + dx;
                if (px < 0 || px >= screen_width) continue;
                const float intensity = 1.0f - euler::abs(static_cast <float>(dx)) / 15.0f;
                if (m_rng.between(0, 100) < static_cast <int>(intensity * 90.0f)) {
                    const std::uint8_t heat = static_cast <std::uint8_t>(180.0f + intensity * 75.0f);
                    m_fire_buffer[static_cast <std::size_t>(last_row * screen_width + px)] = heat;
                    m_fire_buffer[static_cast <std::size_t>(prev_row * screen_width + px)] = heat;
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
    // Each pixel above the fuel rows: the mean of the three under it and the one two under,
    // read the wind's columns over, less the cooling. Top down, so the rows read have not changed.
    for (int y = 0; y < screen_height - 2; ++y) {
        const int row_y = y * screen_width;
        const int row_next1 = (y + 1) * screen_width;
        const int row_next2 = (y + 2) * screen_width;

        for (int x = 0; x < screen_width; ++x) {
            const int sample_center = euler::mod(x + m_wind, screen_width);
            const int sample_left = euler::mod(sample_center - 1, screen_width);
            const int sample_right = euler::mod(sample_center + 1, screen_width);

            const int p0 = m_fire_buffer[static_cast <std::size_t>(row_next1 + sample_left)];
            const int p1 = m_fire_buffer[static_cast <std::size_t>(row_next1 + sample_center)];
            const int p2 = m_fire_buffer[static_cast <std::size_t>(row_next1 + sample_right)];
            const int p3 = m_fire_buffer[static_cast <std::size_t>(row_next2 + sample_center)];

            const int avg = (p0 + p1 + p2 + p3) >> 2;

            // 0 or 1 more at random, so the flames flicker
            const int decay = m_cooling + m_rng.between(0, 1);
            const int new_heat = euler::max(0, avg - decay);

            m_fire_buffer[static_cast <std::size_t>(row_y + x)] = static_cast <std::uint8_t>(new_heat);
        }
    }
}

void convection_fire::step(float delta, const neutrino::input_snapshot& in) {
    // A burst lasts 0.45 s
    if (m_burst_active) {
        m_burst_timer -= delta;
        if (m_burst_timer <= 0.0f) {
            m_burst_active = false;
        }
    }

    if (in.pressed(neutrino::key::left)) m_wind = euler::clamp(m_wind - 1, -2, 2);
    if (in.pressed(neutrino::key::right)) m_wind = euler::clamp(m_wind + 1, -2, 2);

    if (in.pressed(neutrino::key::up)) m_cooling = euler::clamp(m_cooling - 1, 1, 5);     // Hotter, taller flames
    if (in.pressed(neutrino::key::down)) m_cooling = euler::clamp(m_cooling + 1, 1, 5);   // Colder, shorter flames

    if (in.pressed(neutrino::key::b)) {
        m_burst_active = true;
        m_burst_timer = 0.45f;
    }

    if (in.pressed(neutrino::key::num_1)) m_emitter_mode = emitter::whole_floor;
    if (in.pressed(neutrino::key::num_2)) m_emitter_mode = emitter::middle_fire;
    if (in.pressed(neutrino::key::num_3)) m_emitter_mode = emitter::three_torches;

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void convection_fire::frame() {
    seed_fuel();
    step_simulation();
}

void convection_fire::draw() {
    // The heat is the colour
    WITH_PIXELS(canvas(), px) {
        copy_rows(px, m_fire_buffer);
    }

}

std::unique_ptr <effect_base> make_convection_fire() {
    return std::make_unique <convection_fire>();
}

} // namespace demoscene
