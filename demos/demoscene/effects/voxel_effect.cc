#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/surfaces.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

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

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of the Comanche-style Voxel Space engine (VOXEL.PAS).
 *
 * Demonstrates:
 * - Procedural heightfield (multi-octave sinusoidal synthesis).
 * - Front-to-back raymarched 3D terrain projection.
 * - 1D vertical occlusion horizon buffer (oldy[320]) preventing overdraw.
 * - Interactive flight controls (altitude, heading, speed).
 */
class voxel_effect final : public canvas_effect {
public:
    voxel_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void generate_heightmap();

    static constexpr int map_size = height_map::size;

    height_map m_heightmap;

    euler::point2 <float> m_cam{128.0f, 0.0f};
    float m_cam_altitude = 35.0f;
    euler::radian <float> m_cam_angle = euler::angle_constants::half_pi_rad <float>; // facing +Y
    float m_speed = 45.0f;
};

} // namespace

voxel_effect::voxel_effect() {
    reset();
}

void voxel_effect::generate_heightmap() {
    constexpr float two_pi = euler::constants <float>::two_pi;
    // Generate organic landscape using multi-octave sinusoidal synthesis
    shade_pixels(pixel_rows(m_heightmap.cells(), map_size), [](int x, int y) -> std::uint8_t {
        const float fx = static_cast <float>(x) / static_cast <float>(map_size);
        const float fy = static_cast <float>(y) / static_cast <float>(map_size);

        float val = 0.0f;
        val += 0.500f * (euler::sin(fx * two_pi * 1.0f) * euler::cos(fy * two_pi * 1.0f));
        val += 0.250f * (euler::sin(fx * two_pi * 2.0f + 1.2f) * euler::sin(fy * two_pi * 2.0f + 0.7f));
        val += 0.125f * (euler::cos(fx * two_pi * 4.0f) * euler::sin(fy * two_pi * 4.0f));
        val += 0.065f * (euler::sin((fx + fy) * two_pi * 8.0f));

        // Normalize from [-0.94, 0.94] to about [27, 233]
        const float normalized = (val + 1.0f) * 0.5f;
        return static_cast <std::uint8_t>(euler::clamp(normalized * 220.0f + 20.0f, 10.0f, 250.0f));
    });
}

void voxel_effect::reset() {
    m_cam = euler::point2 <float>{128.0f, 0.0f};
    m_cam_altitude = 35.0f;
    m_cam_angle = euler::angle_constants::half_pi_rad <float>; // facing +Y
    m_speed = 45.0f;
    generate_heightmap();

    // Setup 256-color palette:
    // 0 = black
    // 1..40 = Sky gradient (dark blue to twilight haze)
    // 41..120 = Deep valley river blue / lowlands green
    // 121..200 = Rocky mountain hills (terracotta / canyon brown)
    // 201..255 = Mountain peaks / snow
    // The sky begins at entry 0, which black then takes.
    set_palette_gradient(canvas(), {
        {0, {15, 20, 40}}, {40, {55, 80, 180}},         // sky
        {41, {20, 60, 30}}, {120, {70, 150, 60}},       // lowlands
        {121, {110, 80, 40}}, {200, {180, 130, 70}},    // hills
        {201, {180, 180, 190}}, {255, {255, 255, 255}}, // peaks / snow
    });
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void voxel_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Continuous flight along current heading, over the map's one period
    const auto [sin_a, cos_a] = euler::sincos(m_cam_angle);
    const euler::point2 <float> ahead = m_cam + euler::vec2 <float>{cos_a, sin_a} * m_speed * delta;
    m_cam = euler::point2 <float>{euler::mod(ahead.x, static_cast <float>(map_size)),
                                 euler::mod(ahead.y, static_cast <float>(map_size))};

    // Interactive flight controls
    m_cam_altitude = euler::clamp(
        m_cam_altitude + 40.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 12.0f, 150.0f);
    m_cam_angle += euler::radian <float>(1.2f * delta * held_axis(in, neutrino::key::right, neutrino::key::left));

    m_speed = euler::clamp(m_speed + 30.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 0.0f, 150.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void voxel_effect::draw() {
    constexpr int horizon_y = 75;

    WITH_PIXELS(canvas(), px) {
        // 1. Draw twilight sky gradient down to horizon
        fill_rows(px, 0, horizon_y, [](int y) {
            return static_cast <std::uint8_t>(1 + (y * 39) / horizon_y);
        });

        // Clear terrain space below horizon to distant haze / water color
        fill_rows(px, horizon_y, screen_height, 41);

        // 2. 1D Occlusion Buffer: tracks the lowest screen Y (highest mountain point) drawn per column
        // Initialized to the screen bottom (height)
        std::array <int, screen_width> old_y;
        old_y.fill(screen_height);

        // 3. Camera state & orientation
        const float terrain_under_cam = m_heightmap.bilinear(m_cam);
        const float cam_h = terrain_under_cam + m_cam_altitude;

        // Camera forward and right vectors (Euler direction)
        const auto [sin_a, cos_a] = euler::sincos(m_cam_angle);
        const euler::vec2 <float> fwd{cos_a, sin_a};
        // Right vector is perpendicular to forward: (sin, -cos)
        const euler::vec2 <float> right{fwd.y(), -fwd.x()};

        // 4. Front-to-back raymarching: depth min_depth to max_depth
        constexpr int min_depth = 6;
        constexpr int max_depth = 140;
        constexpr float fov_scale = 1.0f;
        constexpr float height_scale = 80.0f;

        for (int d = min_depth; d < max_depth; ++d) {
            const float depth = static_cast <float>(d);
            const float inv_depth = height_scale / depth;

            // View frustum slice endpoints at this depth
            const float half_w = depth * fov_scale;
            const euler::point2 <float> left = m_cam + depth * fwd - half_w * right;
            const euler::point2 <float> right_end = m_cam + depth * fwd + half_w * right;

            const euler::vec2 <float> step = (right_end - left) / static_cast <float>(screen_width);

            euler::point2 <float> cur = left;

            // Depth-based fog shade (distant terrain blends into haze)
            const int fog_shade = (max_depth - d) * 15 / max_depth;

            for (int x = 0; x < screen_width; ++x) {
                const std::uint8_t height_val = m_heightmap.nearest(cur);

                // Perspective projection of height
                // When terrain is below camera (cam_h > height_val), proj_y is below horizon (> horizon_y)
                // When terrain is above camera (height_val > cam_h), proj_y is above horizon (< horizon_y)
                const int proj_y =
                    horizon_y + static_cast <int>(euler::floor((cam_h - static_cast <float>(height_val)) * inv_depth));

                // Front-to-back occlusion check: only draw if taller than closer terrain
                if (proj_y < old_y[static_cast <std::size_t>(x)]) {
                    const int y_start = euler::max(0, proj_y);
                    const int y_end = euler::min(screen_height, old_y[static_cast <std::size_t>(x)]);

                    if (y_start < y_end) {
                        const std::uint8_t color_idx = static_cast <std::uint8_t>(
                            euler::clamp(static_cast <int>(height_val) + fog_shade, 41, 255)
                        );

                        for (int y = y_start; y < y_end; ++y) {
                            px.row(y)[static_cast <std::size_t>(x)] = color_idx;
                        }
                    }
                    old_y[static_cast <std::size_t>(x)] = y_start;
                }

                cur += step;
            }
        }
    }
}

namespace {
const registration card{{
    .number = 2,
    .name = "Comanche Voxel Space",
    .summary = "Flying over a voxel heightfield",
    .original_file = "VOXEL.PAS (1994)",
    .author = "Jeroen Bouwens & Bas van Gaalen",
    .math_formula = "y_proj = horizon + (cam_h - h_map) · scale / depth; Occlusion: y < old_y[x]",
    .description = "Real-time 2.5D voxel raymarched heightfield with dynamic camera navigation.",
    .controls_hint = "Arrows: Altitude & Heading | W/S: Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <voxel_effect>();
    }}};
} // namespace

} // namespace demoscene
