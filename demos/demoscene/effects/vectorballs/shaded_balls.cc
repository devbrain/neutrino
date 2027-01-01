#include "vectorballs.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/spin.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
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
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Vectorballs: the points of a shape drawn as shaded balls, sized by their depth and drawn
 *        far to near.
 *
 * Each ball is a point of the shape with a radius. A frame turns every point by the spin, projects
 * it in perspective, scales its radius by the same focal / depth, and draws the balls from the
 * farthest to the nearest, so the near ones cover the far. A ball is a disc whose pixels each take
 * the normal of a sphere there, lit by 0.2 + 0.6·max(0, N·L) + 0.45·max(0, N·H)^14, a diffuse
 * light and a Blinn-Phong highlight, which picks an entry from 20 to 250 up the palette's ramp.
 *
 * After: the gallery's own. M changes the shape (a hollow cube of 26 balls, a double helix of 64,
 * a trefoil knot of 60), C the colours (steel, magenta, green), the arrows steer the spin, W and
 * S zoom, and R starts over.
 */
class vectorballs_effect final : public canvas_effect {
public:
    vectorballs_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P'_i = q · P_i · q⁻¹; x_s = x·D/z, r_s = R·D/z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own vectorballs: a cube, a double helix and a torus knot of shaded spheres turning "
               "with a quaternion, sorted by depth.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct ball {
        euler::vec3 <float> local_pos;
        float radius = 10.0f;
    };

    void init_palette();
    void build_shape(int shape_idx);
    void draw_shaded_ball(euler::point2 <int> centre, float radius, std::uint8_t base_col,
                          const neutrino::canvas_lock <neutrino::image_kind::indexed>& pixels);

    std::vector <ball> m_balls;

    spin m_spin{euler::vec3 <float>{0.6f, 0.9f, 0.4f}};
    float m_zoom = 220.0f;

    int m_shape_idx = 0;   // 0 a hollow cube, 1 a double helix, 2 a trefoil knot
    int m_color_theme = 0; // 0 steel, 1 magenta, 2 green
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Steel blue to silver to white
constexpr neutrino::palette_stop metallic_chrome[] = {
    {0, {30, 40, 60}}, {166, {180, 205, 255}}, {255, {255, 255, 255}}
};
// Purple to magenta to white
constexpr neutrino::palette_stop synthwave_magenta[] = {
    {0, {70, 0, 90}}, {152, {239, 40, 209}}, {153, {255, 40, 210}}, {255, {255, 255, 255}}
};
// Moss green to jade to white
constexpr neutrino::palette_stop emerald_gold[] = {
    {0, {0, 50, 20}}, {152, {89, 219, 80}}, {153, {90, 255, 80}}, {255, {255, 255, 255}}
};

constexpr std::array <palette_theme, 3> themes{metallic_chrome, synthwave_magenta, emerald_gold};

} // namespace

vectorballs_effect::vectorballs_effect() {
    build_shape(0);
    reset();
}

void vectorballs_effect::build_shape(int shape_idx) {
    m_balls.clear();

    switch (shape_idx) {
    case 0: {
        // A hollow cube: the 26 outer balls of a block of 3x3x3
        constexpr float spacing = 38.0f;
        constexpr float ball_r = 11.0f;
        for (int z = -1; z <= 1; ++z) {
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    if (x == 0 && y == 0 && z == 0) continue;
                    m_balls.push_back({
                        euler::vec3 <float>{static_cast <float>(x) * spacing,
                                          static_cast <float>(y) * spacing,
                                          static_cast <float>(z) * spacing},
                        ball_r
                    });
                }
            }
        }
        break;
    }
    case 1: {
        // A double helix: two strands of 32 balls, two turns
        constexpr int pairs = 32;
        constexpr float ball_r = 9.0f;
        constexpr float radius = 42.0f;
        constexpr float height_span = 140.0f;

        for (int i = 0; i < pairs; ++i) {
            const float t = static_cast <float>(i) / static_cast <float>(pairs - 1);
            const float y = (t - 0.5f) * height_span;
            const euler::radian <float> angle{t * (2.0f * euler::constants <float>::two_pi)};

            // Strand A, and strand B across the axis from it: points of the rings in x and z
            const auto a = euler::point2 <float>::polar(radius, angle);
            const auto b = euler::point2 <float>::polar(radius, angle + euler::angle_constants::pi_rad <float>);
            m_balls.push_back({euler::vec3 <float>{a.x, y, a.y}, ball_r});
            m_balls.push_back({euler::vec3 <float>{b.x, y, b.y}, ball_r});
        }
        break;
    }
    case 2: {
        // A trefoil knot of 60 balls on a torus
        constexpr int count = 60;
        constexpr float ball_r = 10.0f;

        for (int i = 0; i < count; ++i) {
            const float phi = static_cast <float>(i) * (euler::constants <float>::two_pi / static_cast <float>(count));
            const float r = 50.0f + 20.0f * euler::cos(3.0f * phi);
            const float x = r * euler::cos(2.0f * phi);
            const float y = r * euler::sin(2.0f * phi);
            const float z = 25.0f * euler::sin(3.0f * phi);

            m_balls.push_back({euler::vec3 <float>{x, y, z}, ball_r});
        }
        break;
    }
    default:
        break;
    }
}

void vectorballs_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(6, 8, 16)); // the background
}

void vectorballs_effect::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    m_spin.reset();
    m_zoom = 220.0f;
    reset_time();
    m_shape_idx = 0;
    build_shape(0);
}

void vectorballs_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_shape_idx = cycle(m_shape_idx, 3);
        build_shape(m_shape_idx);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 100.0f, 400.0f);

    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_spin.advance(delta);
}

void vectorballs_effect::draw_shaded_ball(euler::point2 <int> centre, float radius, std::uint8_t base_col,
                                          const neutrino::canvas_lock <neutrino::image_kind::indexed>& pixels) {
    const int ir = static_cast <int>(radius);
    if (ir <= 0) return;

    // A diffuse light and a Blinn-Phong highlight
    const blinn_phong_params lighting{.light = {-0.45f, -0.55f, 0.70f}, .ambient = 0.20f, .diffuse = 0.60f,
                                      .specular = 0.45f, .exponent = 14.0f};

    const euler::point2 <float> middle{static_cast <float>(centre.x), static_cast <float>(centre.y)};
    shade_sphere(pixels, neutrino::rect{centre.x - ir, centre.y - ir, 2 * ir + 1, 2 * ir + 1}, middle,
                 {radius, radius}, [&lighting, base_col](const euler::vec3 <float>& n) {
        return static_cast <std::uint8_t>(base_col + static_cast <int>(blinn_phong(n, lighting) * 230.0f));
    });
}

void vectorballs_effect::draw() {
    canvas().clear(0);

    // The camera 210 from the shapes' centre: they reach 82 from it, so stay in front
    const perspective_params view{.focal = m_zoom, .camera = 210.0f};

    struct projected_ball {
        euler::point2 <int> centre;
        float screen_radius;
    };

    std::vector <projected_ball> proj_balls;
    std::vector <float> depths;
    proj_balls.reserve(m_balls.size());
    depths.reserve(m_balls.size());

    // Each ball turned and projected
    for (const auto& b : m_balls) {
        const euler::vec3 <float> rot_pos = m_spin.orientation().rotate(b.local_pos);
        if (const std::optional <projected_point> p = perspective(rot_pos, view)) {
            proj_balls.push_back({euler::floor(p->position), b.radius * p->scale});
            depths.push_back(rot_pos.z());
        }
    }

    // Drawn from the farthest to the nearest, as a painter paints
    WITH_PIXELS(canvas(), pixels) {
        for (const std::size_t i : back_to_front(depths)) {
            draw_shaded_ball(proj_balls[i].centre, proj_balls[i].screen_radius, 20, pixels);
        }
    }
}

std::unique_ptr <effect_base> make_shaded_balls() {
    return std::make_unique <vectorballs_effect>();
}

} // namespace demoscene
