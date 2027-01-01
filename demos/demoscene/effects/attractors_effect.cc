#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/matrix/matrix.hh>
#include <euler/quaternion/quaternion.hh>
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
 * @brief Strange attractors: a point stepped through a chaotic system thousands of times, its
 *        path kept as a cloud of points that is turned, projected and added into a fading screen.
 *
 * Three of the systems are flows, stepped by Euler's method, p ← p + f(p)·dt: Lorenz's,
 * Rössler's and Aizawa's; Pickover's is a map, p ← f(p). A ring of 8192 points holds the path: a
 * new system fills it with 8192 steps from its start point, then each update takes 80 more
 * steps, writing over the oldest points. Sixty times a second every pixel's index is scaled by
 * 210/256, so what was drawn fades like a phosphor (or the screen is cleared, with the phosphor
 * off); then the first n points of the ring are turned by the tumbling orientation, scaled and
 * centred for their system, projected in perspective, and each adds a 3 by 3 splat (32 in the
 * middle, 16 at the sides, 8 at the corners) to the pixels, held at 255. The colours run from
 * dark to white, so the parts of the path the point passes most often glow white.
 *
 * After: the gallery's own, after the idea of attractors.c (Pierre-Jean Turpeau); not a
 * translation. Space changes the system, + and - the points drawn (1024 to 8192), the arrows
 * steer the turn, W and S zoom, A turns the phosphor on and off, C changes the colours, R starts
 * again.
 */
class attractors_effect final : public canvas_effect {
public:
    attractors_effect();

    // The formula and description of the attractor shown: Space switches them
    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the phosphor's decay, or a clear, and the trajectory's points.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    void reset_simulation();
    void step_simulation(int steps);

    static constexpr std::size_t max_points = 8192;
    std::vector <euler::vec3 <float>> m_points;
    euler::vec3 <float> m_current_pos{0.1f, 0.0f, 0.0f};
    std::size_t m_write_head = 0;
    std::size_t m_valid_points = 0;
    std::size_t m_active_points = 4096;

    int m_attractor_type = 0; // 0=Lorenz, 1=Pickover, 2=Rossler, 3=Aizawa
    int m_palette_theme = 0;  // 0=cyan, 1=green, 2=red and amber, 3=violet and magenta
    bool m_attenuate = true;

    spin m_spin{euler::vec3 <float>{0.15f, 0.45f, 0.1f}};
    float m_zoom = 180.0f;
};

// The four themes, each a gradient from dark at entry 0 to white at 255; entry 0 is then set to
// black, the background. Dark blue through cyan to white:
constexpr neutrino::palette_stop neon_cyan[] = {{0, {0, 40, 80}}, {153, {30, 220, 255}}, {255, {255, 255, 255}}};
// Dark green through green to white, the knee 70% of the way, between entries 178 and 179
constexpr neutrino::palette_stop phosphor_green[] = {
    {0, {0, 30, 0}}, {178, {20, 254, 40}}, {179, {22, 255, 41}}, {255, {255, 255, 255}}};
// Black through red and amber to white
constexpr neutrino::palette_stop solar_amber[] = {
    {0, {0, 0, 0}}, {102, {180, 0, 0}}, {204, {255, 190, 0}}, {255, {255, 255, 255}}};
// Dark blue through magenta to white: blue jumps to 255 between entries 127 and 128
constexpr neutrino::palette_stop cyberpunk[] = {
    {0, {0, 0, 60}}, {127, {229, 30, 239}}, {128, {230, 31, 255}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 4> themes{neon_cyan, phosphor_green, solar_amber, cyberpunk};

} // namespace

attractors_effect::attractors_effect()
    : m_points(max_points, euler::vec3 <float>{0.0f, 0.0f, 0.0f})
{
    reset();
}

std::string_view attractors_effect::math_formula() const noexcept {
    switch (m_attractor_type) {
    case 0: return "dx/dt = σ(y-x), dy/dt = x(ρ-z)-y, dz/dt = xy-βz (Lorenz 1963)";
    case 1: return "x' = sin(ay) - z·cos(bx), y' = z·sin(cx) - cos(dy), z' = sin x (Pickover 3D)";
    case 2: return "dx/dt = -y-z, dy/dt = x+ay, dz/dt = b+z(x-c) (Rössler 1976)";
    case 3: return "dx/dt = (z-b)x - dy, dy/dt = dx + (z-b)y, dz/dt = c+az-z³/3... (Aizawa)";
    default: return "Chaotic Differential Dynamical System";
    }
}

std::string_view attractors_effect::description() const noexcept {
    switch (m_attractor_type) {
    case 0: return "The gallery's own: Lorenz's attractor, a model of convection whose path winds round two "
                   "lobes, switching between them unpredictably.";
    case 1: return "The gallery's own: Pickover's attractor, a map of sines and cosines iterated point by point.";
    case 2: return "The gallery's own: Rössler's attractor, a band spiralling out and folding back into itself.";
    case 3: return "The gallery's own: Aizawa's attractor, a path spiralling round a ball and through a tube "
                   "along its axis.";
    default: return "3D Strange Attractor";
    }
}

void attractors_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_spin.reset();
    reset_simulation();
}

void attractors_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_palette_theme]);
    canvas().set_palette_color(0, neutrino::color(0, 0, 0)); // Background black
}

void attractors_effect::reset_simulation() {
    switch (m_attractor_type) {
    case 0: // Lorenz
        m_current_pos = {0.1f, 0.0f, 0.0f};
        m_zoom = 160.0f;
        break;
    case 1: // Pickover
        m_current_pos = {0.5f, 0.5f, 0.5f};
        m_zoom = 180.0f;
        break;
    case 2: // Rossler
        m_current_pos = {0.1f, 0.0f, 0.0f};
        m_zoom = 140.0f;
        break;
    case 3: // Aizawa
        m_current_pos = {0.1f, 0.0f, 0.0f};
        m_zoom = 175.0f;
        break;
    }

    m_write_head = 0;
    m_valid_points = 0;
    step_simulation(static_cast <int>(max_points));
}

void attractors_effect::step_simulation(int steps) {
    for (int s = 0; s < steps; ++s) {
        euler::vec3 <float> p = m_current_pos;
        euler::vec3 <float> next_p = p;

        switch (m_attractor_type) {
        case 0: { // Lorenz
            constexpr float sigma = 10.0f;
            constexpr float rho = 28.0f;
            constexpr float beta = 8.0f / 3.0f;
            constexpr float dt = 0.008f;

            const euler::vec3 <float> d{sigma * (p.y() - p.x()),
                                       p.x() * (rho - p.z()) - p.y(),
                                       p.x() * p.y() - beta * p.z()};

            next_p = p + d * dt;
            break;
        }
        case 1: { // Pickover 3D
            constexpr float a = 2.24f;
            constexpr float b = 0.43f;
            constexpr float c = -0.65f;
            constexpr float d = -2.1f;

            const float nx = euler::sin(a * p.y()) - p.z() * euler::cos(b * p.x());
            const float ny = p.z() * euler::sin(c * p.x()) - euler::cos(d * p.y());
            const float nz = euler::sin(p.x());

            next_p = {nx, ny, nz};
            break;
        }
        case 2: { // Rossler
            constexpr float a = 0.2f;
            constexpr float b = 0.2f;
            constexpr float c = 5.7f;
            constexpr float dt = 0.02f;

            const euler::vec3 <float> d{-p.y() - p.z(),
                                       p.x() + a * p.y(),
                                       b + p.z() * (p.x() - c)};

            next_p = p + d * dt;
            break;
        }
        case 3: { // Aizawa
            constexpr float a = 0.95f;
            constexpr float b = 0.7f;
            constexpr float c = 0.6f;
            constexpr float d = 3.5f;
            constexpr float e = 0.25f;
            constexpr float f = 0.1f;
            constexpr float dt = 0.01f;

            const float x = p.x(), y = p.y(), z = p.z();
            const euler::vec3 <float> dp{
                (z - b) * x - d * y,
                d * x + (z - b) * y,
                c + a * z - (z * z * z) / 3.0f - (x * x + y * y) * (1.0f + e * z) + f * z * (x * x * x)};

            next_p = p + dp * dt;
            break;
        }
        }

        m_current_pos = next_p;
        m_points[m_write_head] = next_p;
        m_write_head = cycle(m_write_head, max_points);
        if (m_valid_points < max_points) {
            m_valid_points++;
        }
    }
}

void attractors_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_attractor_type = cycle(m_attractor_type, 4);
        reset_simulation();
        canvas().clear(0);
    }

    if (in.pressed(neutrino::key::a)) {
        m_attenuate = !m_attenuate;
    }

    if (in.pressed(neutrino::key::c)) {
        m_palette_theme = cycle(m_palette_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        m_active_points = euler::min(max_points, m_active_points + 1024);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        m_active_points = euler::max(std::size_t{1024}, m_active_points - 1024);
    }

    m_zoom = euler::clamp(m_zoom + 120.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 60.0f, 400.0f);

    m_spin.steer(held_arrows(in), delta);

    m_spin.advance(delta);
    step_simulation(80);

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void attractors_effect::draw_frame() {
    if (m_attenuate) {
        // About 82% a frame
        static constexpr index_table decayed = attenuate_table(210, 256);
        WITH_PIXELS(canvas(), px) {
            remap_indices(px, decayed);
        }
    } else {
        canvas().clear(0);
    }

    // Each system's centre and scale, to fill the screen
    euler::vec3 <float> center_offset{0.0f, 0.0f, 0.0f};
    float scale = 1.0f;
    constexpr float camera_z = 240.0f;

    switch (m_attractor_type) {
    case 0: // Lorenz
        center_offset = {0.0f, 0.0f, -25.0f};
        scale = 4.6f;
        break;
    case 1: // Pickover
        center_offset = {0.0f, 0.0f, 0.0f};
        scale = 55.0f;
        break;
    case 2: // Rossler
        center_offset = {0.0f, 0.0f, -12.0f};
        scale = 7.0f;
        break;
    case 3: // Aizawa
        center_offset = {0.0f, 0.0f, 0.0f};
        scale = 52.0f;
        break;
    }

    // The turn and scale in one matrix, the centring and the camera in one translation, so the
    // projection adds no depth of its own
    const auto mat = m_spin.orientation().to_matrix3() * scale;
    const euler::vec3 <float> translation = mat * center_offset + euler::vec3 <float>{0.0f, 0.0f, camera_z};
    const perspective_params view{.focal = m_zoom, .min_depth = 10.0f};

    // The splat round each point, added to what is there up to 255
    static constexpr std::array <std::uint8_t, 9> splat_weights{
        8, 16, 8,
        16, 32, 16,
        8, 16, 8
    };
    const footprint splat{3, 3, {1, 1}, splat_weights};

    // A splat at each of the first n points of the ring
    const std::size_t total = euler::min(m_valid_points, m_active_points);
    WITH_PIXELS(canvas(), pixels) {
        for (std::size_t k = 0; k < total; ++k) {
            const std::optional <projected_point> projected = perspective(mat * m_points[k] + translation, view);
            if (!projected) continue;

            const euler::point2 <int> at = euler::floor(projected->position);
            stamp(pixels, {at.x, at.y}, splat, saturating_add);
        }
    }
}

void attractors_effect::draw() {

}

namespace {
const registration card{{
    .number = 28,
    .name = "3D Strange Attractors",
    .summary = "Four 3D strange attractors traced",
    .original_file = "the gallery's own, after attractors.c (oldskewlish, 2020)",
    .author = "the gallery, after Pierre-Jean Turpeau",
    .math_formula = "dx/dt = f(x, y, z): the Lorenz, Pickover, Rössler and Aizawa systems",
    .description = "Four strange attractors, each a point stepped through a chaotic system, its path drawn as a "
                   "turning cloud of points on a fading screen.",
    .controls_hint = "Space: Attractor Type | +/-: Density | Arrows: Rotate 3D | W/S: Zoom | A: Phosphor | C: Theme",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <attractors_effect>();
    }}};
} // namespace

} // namespace demoscene
