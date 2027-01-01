#include "particles.hh"
#include "../../gallery/keys.hh"
#include "../../pictures/picture.hh"
#include "../../raster/circles.hh"
#include "../../raster/draw_picture.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A particle system: an emitter sends particles, each with a mass and a life, up into a
 *        cone, and one steady acceleration bends all their paths.
 *
 * Time runs in units of 20 ms. Each frame takes the time dt since the last and emits dt times
 * the emitter's rate in new particles, rounded up, from one point near the bottom, each with a
 * random mass, speed and direction within ±22.5° of straight up. Every particle loses the death
 * rate times dt from a life of 255, and the living move: v += a·dt, then p += v·dt. In the flow,
 * from the bottom's middle, a = (0, 0.03) pulls them back down; in the wind, from a quarter of
 * the way across, a = (0.2, 0) blows them to the right, and they age 2.5 times as fast. The
 * screen is cleared each frame, and each particle drawn as a 24x24 radial brush added in, or
 * by the share of its life left: a disc of its mass times that share with an outline, or such a
 * disc added in a brightness of that share.
 *
 * Port notes: particle by Pierre-Jean Turpeau (oldskewlish). A dead particle is replaced by the
 * last, as the sample's list does. M changes the flow and D the drawing, as Space and Enter did.
 */
class particle_flows final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    particle_flows();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "v += a·dt, p += v·dt; life -= rate·dt; radius = mass·life / 255";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_wind ? "particle: a spray blown sideways by a steady wind, each particle aging two and a half "
                        "times as fast as in the flow."
                      : "particle: a liquid flow rising from the bottom and falling back.";
    }

private:
    struct particle {
        euler::point2f position;
        euler::vec2f velocity, acceleration;
        float speed, angle, lifespan, remaining_life, mass;
    };
    struct emitter {
        float angle_min, angle_max, speed_min, speed_max, mass_min, mass_max;
        float death_rate, emitter_rate;
        euler::vec2f acceleration;
        int pos_min_x, pos_min_y, pos_max_x, pos_max_y;
    };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void configure_liquid_flow();
    void configure_steady_wind();
    void push_particle();
    void update_particles(float dt);
    void draw_particle(const particle& p);

    static constexpr std::size_t max_particles = 256 * 8;
    static constexpr int brush_size = 24;
    glibc_random m_random;
    picture m_brush = radial_sprite(brush_size, brush_size, 32, 0, 0);
    emitter m_emitter{};
    std::array <particle, max_particles> m_particles{};
    std::size_t m_count = 0;
    bool m_wind = false;
    enum class look { brush, outlined_circles, added_circles, count };
    look m_rendering_mode = look::brush;
    float m_last_time = 0;
};

particle_flows::particle_flows()
    : screen_effect(mode_13h_framework, frame_start::clear) {
    screen().set_palette(0, lit_gradient(0, 255, {0.05f, 0.05f, 0.05f}, {0.8f, 0.2f, 0.2f},
                                         {0.9f, 0.9f, 0.9f}, 20));
    configure_liquid_flow();
}

void particle_flows::configure_liquid_flow() {
    m_count = 0;
    m_emitter.angle_min = static_cast <float>(euler::constants <double>::half_pi - euler::constants <double>::pi / 8);
    m_emitter.angle_max = static_cast <float>(euler::constants <double>::half_pi + euler::constants <double>::pi / 8);
    m_emitter.speed_min = 2;
    m_emitter.speed_max = 4;
    m_emitter.mass_min = 4;
    m_emitter.mass_max = 12;
    m_emitter.acceleration = {0, static_cast <float>(0.03)};
    m_emitter.pos_min_x = m_emitter.pos_max_x = width / 2;
    m_emitter.pos_min_y = m_emitter.pos_max_y = height - 10;
    m_emitter.death_rate = 1.2f;
    m_emitter.emitter_rate = 5.f;
}

void particle_flows::configure_steady_wind() {
    m_count = 0;
    m_emitter.angle_min = static_cast <float>(euler::constants <double>::half_pi - euler::constants <double>::pi / 8);
    m_emitter.angle_max = static_cast <float>(euler::constants <double>::half_pi + euler::constants <double>::pi / 8);
    m_emitter.speed_min = 3;
    m_emitter.speed_max = 5;
    m_emitter.mass_min = 4;
    m_emitter.mass_max = 12;
    m_emitter.acceleration = {.2f, 0};
    m_emitter.pos_min_x = m_emitter.pos_max_x = width / 4;
    m_emitter.pos_min_y = m_emitter.pos_max_y = height - 10;
    m_emitter.death_rate = 3.0f;
    m_emitter.emitter_rate = 10.0f;
}

void particle_flows::push_particle() {
    if (m_count >= max_particles) {
        return;
    }
    const float angle = random_between(m_random, m_emitter.angle_min, m_emitter.angle_max);
    const float speed = random_between(m_random, m_emitter.speed_min, m_emitter.speed_max);
    const float mass = random_between(m_random, m_emitter.mass_min, m_emitter.mass_max);
    const int x = random_between(m_random, m_emitter.pos_min_x, m_emitter.pos_max_x);
    const int y = random_between(m_random, m_emitter.pos_min_y, m_emitter.pos_max_y);
    particle& p = m_particles[m_count++];
    p.position = {static_cast <float>(x), static_cast <float>(y)};
    p.acceleration = m_emitter.acceleration;
    p.angle = angle;
    p.speed = speed;
    p.mass = mass;
    p.lifespan = 255;
    p.remaining_life = 255;
    p.velocity = {static_cast <float>(static_cast <double>(speed) * std::cos(static_cast <double>(angle))),
                  static_cast <float>(static_cast <double>(-speed) * std::sin(static_cast <double>(angle)))};
}

void particle_flows::update_particles(float dt) {
    for (int i = 0; static_cast <float>(i) < dt * m_emitter.emitter_rate; ++i) {
        push_particle();
    }
    for (std::size_t i = 0; i < m_count; ++i) {
        particle& p = m_particles[i];
        p.remaining_life -= m_emitter.death_rate * dt;
        if (p.remaining_life > 0) {
            p.velocity += p.acceleration * dt;
            p.position += p.velocity * dt;
        } else {
            --m_count;
            if (i < m_count) {
                p = m_particles[m_count];
                --i;                        // the one moved here is updated next
            }
        }
    }
}

void particle_flows::draw_particle(const particle& p) {
    const auto buffer = screen().pixels();
    const float life_ratio = p.remaining_life / p.lifespan;
    const float radius = p.mass * life_ratio;
    const auto color = static_cast <std::uint8_t>(32 * life_ratio);
    const auto x = static_cast <int>(p.position.x);
    const auto y = static_cast <int>(p.position.y);
    switch (m_rendering_mode) {
        case look::brush:
            draw_picture(buffer, width, static_cast <int>(p.position.x - brush_size / 2),
                         static_cast <int>(p.position.y - brush_size / 2), m_brush,
                         {.op = picture_op::add_saturated, .ceiling = 255});
            break;
        case look::outlined_circles:
            fill_circle(buffer, x, y, static_cast <int>(radius), 64);
            draw_circle_outline(buffer, x, y, static_cast <int>(radius), 255);
            break;
        default:
            add_circle(buffer, x, y, static_cast <int>(radius), color, 255);
            break;
    }
}

void particle_flows::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_wind = !m_wind;
        if (m_wind) {
            configure_steady_wind();
        } else {
            configure_liquid_flow();
        }
    }
    if (in.pressed(neutrino::key::d)) {
        m_rendering_mode = cycle(m_rendering_mode, look::count);
    }
}

void particle_flows::frame() {
    const float elapsed_time = static_cast <float>(milliseconds_since_start(time())) * 0.05f;
    update_particles(elapsed_time - m_last_time);
    for (std::size_t i = 0; i < m_count; ++i) {
        draw_particle(m_particles[i]);
    }
    m_last_time = elapsed_time;
}

} // namespace

std::unique_ptr <effect_base> make_particle_flows() {
    return std::make_unique <particle_flows>();
}

} // namespace demoscene
