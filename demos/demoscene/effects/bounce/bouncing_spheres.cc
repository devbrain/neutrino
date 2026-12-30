#include "bounces.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's Bouncing Spheres (BOUNCE.PAS).
 *
 * Demonstrates:
 * - Kinematic bouncing physics with gravity integration, velocity damping, and restitution.
 * - Dynamic squash & stretch deformation upon floor impact preserving sphere volume.
 * - Real-time perspective elliptical shadow projection scaling with altitude.
 * - 3D spherical Lambertian diffuse shading with specular highlight.
 */
class bouncing_spheres final : public canvas_effect {
public:
    bouncing_spheres();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "y(t) = y₀ + v·t - ½g·t²; v' = -e·v; Squash: rx·ry = R²";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "BOUNCE: realistic bouncing spheres with restitution physics, squash & stretch, dynamic shadows, and 3D "
               "specular shine.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct ball {
        euler::point2 <float> pos{0.0f, 0.0f};
        euler::vec2 <float> vel{0.0f, 0.0f};    // pixels a second
        float radius = 16.0f;
        float squash = 0.0f;
        std::uint8_t base_color_idx = 40;
    };

    void init_palette();
    void reset_balls();
    void render_shaded_sphere(const neutrino::canvas_lock <neutrino::image_kind::indexed>& pixels,
                              int cx, int cy, float rx, float ry, std::uint8_t base_col);

    std::vector <ball> m_balls;

    float m_gravity = 480.0f;
    float m_restitution = 0.82f;
    float m_floor_y = 168.0f;
};

} // namespace

bouncing_spheres::bouncing_spheres() {
    reset();
}

void bouncing_spheres::init_palette() {
    // 1..30: Floor tile dark / light ramps (the dark one from entry 0, which the backdrop then takes)
    set_palette_gradient(canvas(), {{0, {20, 22, 30}}, {15, {50, 57, 75}}});
    set_palette_gradient(canvas(), {{16, {40, 45, 60}}, {30, {90, 100, 130}}});

    // 0: Deep room backdrop
    canvas().set_palette_color(0, neutrino::color(12, 14, 24));

    // 31..40: Floor shadow ramp (dimmed floor)
    set_palette_gradient(canvas(), {{31, {8, 8, 14}}, {40, {20, 22, 32}}});

    // 41..80: Red Rubber Sphere ramp
    set_palette_gradient(canvas(), {{41, {80, 0, 0}}, {80, {255, 70, 70}}});

    // 81..120: Cyan Glass Sphere ramp
    set_palette_gradient(canvas(), {{81, {0, 90, 140}}, {120, {60, 255, 255}}});

    // 121..160: Golden Yellow Sphere ramp
    set_palette_gradient(canvas(), {{121, {140, 110, 0}}, {160, {255, 255, 80}}});

    // 161..200: Emerald Green Sphere ramp
    set_palette_gradient(canvas(), {{161, {0, 120, 40}}, {200, {70, 255, 130}}});

    // 201..240: Purple Velvet Sphere ramp
    set_palette_gradient(canvas(), {{201, {130, 0, 160}}, {240, {255, 60, 255}}});
}

void bouncing_spheres::reset_balls() {
    m_balls.clear();
    // Initialize 5 bouncing spheres with varied radii, initial velocities, and positions
    m_balls.push_back({{ 50.0f, 30.0f}, { 95.0f,   0.0f}, 18.0f, 0.0f,  41}); // Red
    m_balls.push_back({{120.0f, 60.0f}, {-80.0f,  40.0f}, 15.0f, 0.0f,  81}); // Cyan
    m_balls.push_back({{190.0f, 20.0f}, { 70.0f, -20.0f}, 20.0f, 0.0f, 121}); // Gold
    m_balls.push_back({{260.0f, 50.0f}, {-90.0f,  10.0f}, 14.0f, 0.0f, 161}); // Emerald
    m_balls.push_back({{160.0f, 80.0f}, { 60.0f,  50.0f}, 16.0f, 0.0f, 201}); // Purple
}

void bouncing_spheres::reset() {
    init_palette();
    reset_balls();
    m_gravity = 480.0f;
    m_restitution = 0.82f;
    m_floor_y = 168.0f;
}

void bouncing_spheres::step(float delta, const neutrino::input_snapshot& in) {
    // Interactive Drop New Ball
    if (in.pressed(neutrino::key::d)) {
        const std::uint8_t colors[] = {41, 81, 121, 161, 201};
        const std::uint8_t col = colors[m_balls.size() % 5];
        m_balls.push_back({{160.0f, 20.0f}, {(m_balls.size() % 2 == 0 ? 100.0f : -100.0f), 0.0f}, 16.0f, 0.0f, col});
    }

    // Gravity controls
    m_gravity = euler::clamp(
        m_gravity + 150.0f * delta * held_axis(in, neutrino::key::up, neutrino::key::down), 100.0f, 900.0f);

    // Elasticity / Restitution controls
    m_restitution = euler::clamp(
        m_restitution + 0.3f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 0.4f, 0.96f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Step physics for all active spheres
    for (auto& b : m_balls) {
        b.vel.y() += m_gravity * delta;
        b.pos += b.vel * delta;

        // Ground collision with restitution & squash deformation
        if (b.pos.y + b.radius >= m_floor_y) {
            b.pos.y = m_floor_y - b.radius;
            b.vel.y() = -b.vel.y() * m_restitution;
            b.squash = euler::min(0.40f, euler::abs(b.vel.y()) / 500.0f);

            // Floor friction
            b.vel.x() *= 0.985f;

            // Keep alive threshold: the ball is on the floor here, so a weak rebound is enough
            if (euler::abs(b.vel.y()) < 25.0f) {
                b.vel.y() = -260.0f; // Re-bounce when nearly stopped for continuous demoscene loop
            }
        }

        // Sidewall collision
        if (b.pos.x - b.radius < 10.0f) {
            b.pos.x = 10.0f + b.radius;
            b.vel.x() = -b.vel.x() * m_restitution;
        } else if (b.pos.x + b.radius > 310.0f) {
            b.pos.x = 310.0f - b.radius;
            b.vel.x() = -b.vel.x() * m_restitution;
        }

        // Squash decay back to spherical rest shape
        b.squash = euler::max(0.0f, b.squash - 5.0f * delta);
    }
}

void bouncing_spheres::render_shaded_sphere(const neutrino::canvas_lock <neutrino::image_kind::indexed>& pixels,
                                         int cx, int cy, float rx, float ry, std::uint8_t base_col) {
    const int irx = static_cast <int>(rx);
    const int iry = static_cast <int>(ry);

    // Lambertian diffuse and a Blinn-Phong specular highlight, the light from the top left front
    const blinn_phong_params lighting{.light = {-0.45f, -0.55f, 0.70f}, .ambient = 0.20f, .diffuse = 0.65f,
                                      .specular = 0.40f, .exponent = 14.0f};

    const euler::point2 <float> centre{static_cast <float>(cx), static_cast <float>(cy)};
    shade_sphere(pixels, neutrino::rect{cx - irx, cy - iry, 2 * irx + 1, 2 * iry + 1}, centre, {rx, ry},
                 [&lighting, base_col](const euler::vec3 <float>& n) {
        return static_cast <std::uint8_t>(base_col + static_cast <int>(blinn_phong(n, lighting) * 38.0f));
    });
}

void bouncing_spheres::draw() {
    canvas().clear(0);

    WITH_PIXELS(canvas(), pixels) {
        // 1. Draw Checkerboard Floor
        const int floor_start_y = static_cast <int>(m_floor_y - 12.0f);
        shade_pixels(pixels, neutrino::rect{0, floor_start_y, screen_width, screen_height - floor_start_y},
                     [floor_start_y](int x, int y) -> std::uint8_t {
            return checker(x, y - floor_start_y, 16, 8) ? 10 : 25;
        });

        // 2. Render dynamic projected shadows under each sphere on the floor
        for (const auto& b : m_balls) {
            const float altitude = euler::max(0.0f, m_floor_y - (b.pos.y + b.radius));
            const float shadow_rx = b.radius * (1.0f + altitude * 0.005f);
            const float shadow_ry = 5.0f * (1.0f / (1.0f + altitude * 0.02f));

            const int scx = static_cast <int>(b.pos.x);
            const int scy = static_cast <int>(m_floor_y + 2.0f);
            const int isrx = static_cast <int>(shadow_rx);
            const int isry = static_cast <int>(shadow_ry);

            // The shadow stays on the floor
            const int top = euler::max(scy - isry, floor_start_y);
            shade_pixels(pixels, neutrino::rect{scx - isrx, top, 2 * isrx + 1, scy + isry + 1 - top},
                         [&](int x, int y) -> std::optional <std::uint8_t> {
                const euler::vec2 <float> rel{static_cast <float>(x - scx) / shadow_rx,
                                             static_cast <float>(y - scy) / shadow_ry};
                if (euler::length_squared(rel) <= 1.0f) {
                    return std::uint8_t{35}; // Shadow color
                }
                return std::nullopt;
            });
        }

        // 3. Render 3D Shaded Spheres with squash & stretch deformation
        for (const auto& b : m_balls) {
            // Roughly volume-preserving squash & stretch: rx * ry ≈ R^2
            const float rx = b.radius * (1.0f + b.squash);
            const float ry = b.radius * (1.0f - b.squash * 0.75f);

            render_shaded_sphere(pixels, static_cast <int>(b.pos.x), static_cast <int>(b.pos.y), rx, ry,
                                 b.base_color_idx);
        }
    }
}

std::unique_ptr <effect_base> make_bouncing_spheres() {
    return std::make_unique <bouncing_spheres>();
}

} // namespace demoscene
