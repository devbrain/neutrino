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
 * @brief Voxel space: a height map drawn column by column as vertical spans, from near to far,
 *        each span only where it rises above the nearer terrain.
 *
 * The map is 256 by 256 heights, four sine terms of rising frequency summed, and wraps round at
 * its edges; a height is also the palette index of its colour. The camera flies at an altitude
 * above the terrain under it. A frame walks depths d from 6 to 139: the line across the view at
 * distance d, from d ahead and d to the left to d ahead and d to the right (a 90° view), is read
 * at 320 points, one a column, and a height h there shows at row 75 + (camera height - h)·80/d.
 * Each column keeps the topmost row drawn so far; a point higher on the screen than that fills
 * the column from its row down to it, so nearer terrain hides what lies behind it and the terrain
 * draws no pixel twice. Nearer slices are shaded up to 14 entries higher in the palette.
 *
 * After: the gallery's own, after the idea of VOXEL.PAS (Jeroen Bouwens and Bas van Gaalen); not
 * a translation. Up and Down change the altitude, Left and Right the heading, W and S the speed,
 * and R starts over.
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

    euler::point2 <float> m_camera{128.0f, 0.0f};
    float m_camera_altitude = 35.0f;
    euler::radian <float> m_camera_angle = euler::angle_constants::half_pi_rad <float>; // facing +Y
    float m_speed = 45.0f;
};

} // namespace

voxel_effect::voxel_effect() {
    reset();
}

void voxel_effect::generate_heightmap() {
    constexpr float two_pi = euler::constants <float>::two_pi;
    // Four sine terms, each of twice the frequency and about half the weight of the one before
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
    m_camera = euler::point2 <float>{128.0f, 0.0f};
    m_camera_altitude = 35.0f;
    m_camera_angle = euler::angle_constants::half_pi_rad <float>; // facing +Y
    m_speed = 45.0f;
    generate_heightmap();

    // The palette: 1 to 40 the sky, dark blue to blue; 41 to 120 the lowlands' greens; 121 to 200
    // the hills' browns; 201 to 255 the peaks, grey to white. The sky begins at entry 0, which
    // black then takes.
    set_palette_gradient(canvas(), {
        {0, {15, 20, 40}}, {40, {55, 80, 180}},         // sky
        {41, {20, 60, 30}}, {120, {70, 150, 60}},       // lowlands
        {121, {110, 80, 40}}, {200, {180, 130, 70}},    // hills
        {201, {180, 180, 190}}, {255, {255, 255, 255}}, // peaks / snow
    });
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void voxel_effect::step(float delta, const neutrino::input_snapshot& in) {
    // On along the heading, the position wrapped into the map
    const auto [sin_a, cos_a] = euler::sincos(m_camera_angle);
    const euler::point2 <float> ahead = m_camera + euler::vec2 <float>{cos_a, sin_a} * m_speed * delta;
    m_camera = euler::point2 <float>{euler::mod(ahead.x, static_cast <float>(map_size)),
                                     euler::mod(ahead.y, static_cast <float>(map_size))};

    m_camera_altitude = euler::clamp(
        m_camera_altitude + 40.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 12.0f, 150.0f);
    m_camera_angle += euler::radian <float>(1.2f * delta * held_axis(in, neutrino::key::right, neutrino::key::left));

    m_speed = euler::clamp(m_speed + 30.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 0.0f, 150.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void voxel_effect::draw() {
    constexpr int horizon_y = 75;

    WITH_PIXELS(canvas(), px) {
        // The sky, a gradient down to the horizon, and below it entry 41
        fill_rows(px, 0, horizon_y, [](int y) {
            return static_cast <std::uint8_t>(1 + (y * 39) / horizon_y);
        });

        fill_rows(px, horizon_y, screen_height, 41);

        // Each column's topmost row drawn so far, from the screen's bottom
        std::array <int, screen_width> old_y;
        old_y.fill(screen_height);

        // The camera's height: the terrain's under it plus the altitude
        const float terrain_under_cam = m_heightmap.bilinear(m_camera);
        const float cam_h = terrain_under_cam + m_camera_altitude;

        // The heading, and the direction to the right of it
        const auto [sin_a, cos_a] = euler::sincos(m_camera_angle);
        const euler::vec2 <float> fwd{cos_a, sin_a};
        const euler::vec2 <float> right{fwd.y(), -fwd.x()};

        // The slices across the view, from near to far
        constexpr int min_depth = 6;
        constexpr int max_depth = 140;
        constexpr float fov_scale = 1.0f;
        constexpr float height_scale = 80.0f;

        for (int d = min_depth; d < max_depth; ++d) {
            const float depth = static_cast <float>(d);
            const float inv_depth = height_scale / depth;

            // The slice's ends: as far to each side as it is ahead
            const float half_w = depth * fov_scale;
            const euler::point2 <float> left = m_camera + depth * fwd - half_w * right;
            const euler::point2 <float> right_end = m_camera + depth * fwd + half_w * right;

            const euler::vec2 <float> step = (right_end - left) / static_cast <float>(screen_width);

            euler::point2 <float> cur = left;

            // Nearer slices up to 14 entries higher, the farthest not at all
            const int fog_shade = (max_depth - d) * 15 / max_depth;

            for (int x = 0; x < screen_width; ++x) {
                const std::uint8_t height_val = m_heightmap.nearest(cur);

                // The point's row: below the horizon where it is lower than the camera, above where higher
                const int proj_y =
                    horizon_y + static_cast <int>(euler::floor((cam_h - static_cast <float>(height_val)) * inv_depth));

                // Drawn only where it rises above what nearer slices drew, down to it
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
    .name = "Voxel Space",
    .summary = "Flying over a voxel heightfield",
    .original_file = "the gallery's own, after VOXEL.PAS (1994)",
    .author = "the gallery, after Jeroen Bouwens & Bas van Gaalen",
    .math_formula = "y_proj = horizon + (cam_h - h_map) · scale / depth; Occlusion: y < old_y[x]",
    .description = "A flight over a height map drawn as columns from near to far, each only where it rises above "
                   "the terrain in front of it.",
    .controls_hint = "Arrows: Altitude & Heading | W/S: Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <voxel_effect>();
    }}};
} // namespace

} // namespace demoscene
