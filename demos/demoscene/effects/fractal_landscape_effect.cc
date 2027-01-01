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
#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief A voxel landscape: a fractal height map drawn column by column, each column a ray
 *        marched out from the camera, each height on it projected onto the screen, so the
 *        nearer terrain hides the farther.
 *
 * The map is 256 by 256 heights made by diamond-square midpoint displacement: the corner 20 to
 * 100 high, then each square's middle and each of its edges' middles the mean of the four cells
 * half a step away plus a random offset, its range 70 at the first step and 0.53 times the one
 * before's after. The map wraps round its edges, so the flight never ends. A column's ray runs
 * at the camera's heading plus its share of a view of 1.15 radians. Along it the distance d
 * starts at 8 and grows by 1 + 1.6% of itself a step, up to 260; the height H there projects to
 * row horizon + (z - H)·115/d, for the camera z high, and when that row is above the highest yet
 * drawn in the column, the rows between take the height's colour. So the column is drawn near to
 * far, once, and the farther terrain shows only above the nearer. The colour comes from the
 * height's band in the palette: water, sand, grass, rock or snow; past d = 140 a fog table takes
 * it to the entry nearest its colour moved toward the horizon's haze, by up to 60%. The sky is a
 * gradient down to that haze at the horizon, which the pitch moves up and down; the camera stays
 * at least 14 above the ground under it.
 *
 * After: the gallery's own, after the idea of SCAPE.PAS and SCAPE2.PAS (Bas van Gaalen); not a
 * translation. Left and Right turn, Up and Down pitch, W and S change the altitude, + and - the
 * speed; Space makes a new terrain and R resets the flight.
 */
class fractal_landscape_effect final : public canvas_effect {
public:
    fractal_landscape_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    static constexpr int map_size = height_map::size;

    void init_palette();
    void generate_terrain();

    height_map m_heightmap;

    // The far terrain's fog: for each of fog_levels amounts, the palette entry nearest each
    // entry's colour taken toward the horizon's haze
    static constexpr int fog_levels = 32;
    std::array <std::array <std::uint8_t, 256>, fog_levels> m_fog{};

    // Flight camera: its place over the map and its altitude; the pitch moves the horizon, in pixels
    euler::point2 <float> m_camera{0.0f, 0.0f};
    float m_camera_z = 95.0f;
    euler::radian <float> m_camera_yaw{0.0f};
    float m_camera_pitch = 0.0f;
    float m_speed = 35.0f;

    std::uint32_t m_rng_state = 123456789;
    std::uint32_t rand_u32();
    float rand_f();
};

} // namespace

fractal_landscape_effect::fractal_landscape_effect() {
    init_palette();
    generate_terrain();
    reset();
}

std::uint32_t fractal_landscape_effect::rand_u32() {
    m_rng_state ^= m_rng_state << 13;
    m_rng_state ^= m_rng_state >> 17;
    m_rng_state ^= m_rng_state << 5;
    return m_rng_state;
}

float fractal_landscape_effect::rand_f() {
    return static_cast <float>(rand_u32() & 0xFFFF) / 65535.0f;
}

void fractal_landscape_effect::init_palette() {
    set_palette_gradient(canvas(), {
        // 0..31: the sky, navy to a pale blue haze
        {0, {20, 35, 80}}, {31, {110, 145, 220}},
        // 32..63: water, dark to light blue
        {32, {0, 40, 100}}, {63, {30, 160, 240}},
        // 64..79: sand
        {64, {190, 170, 90}}, {79, {240, 210, 120}},
        // 80..143: grass, dark to light green
        {80, {20, 80, 25}}, {143, {80, 220, 65}},
        // 144..191: rock, dark to light grey-brown
        {144, {80, 75, 70}}, {191, {165, 150, 140}},
        // 192..255: snow, light grey to white
        {192, {190, 190, 190}}, {255, {255, 255, 255}}
    });
    // The fog tables below match colours against the palette as set
    std::array <neutrino::color, 256> colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        colors[i] = canvas().get_palette_color(static_cast <int>(i));
    }

    // The colours as points of the RGB cube
    std::array <euler::point3 <float>, 256> entries{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        entries[i] = euler::point3 <float>{static_cast <float>(colors[i].r), static_cast <float>(colors[i].g),
                                          static_cast <float>(colors[i].b)};
    }

    // Fog takes a colour 60% of the way to the haze at the horizon, the sky's entry 31, at most
    const euler::point3 <float> haze = entries[31];
    for (int level = 0; level < fog_levels; ++level) {
        const float k = 0.6f * static_cast <float>(level) / static_cast <float>(fog_levels - 1);
        for (std::size_t c = 0; c < entries.size(); ++c) {
            const euler::point3 <float> fogged = euler::lerp(entries[c], haze, k);
            std::size_t nearest = 0;
            float best = std::numeric_limits <float>::max();
            for (std::size_t candidate = 0; candidate < entries.size(); ++candidate) {
                const float distance = euler::distance_squared(fogged, entries[candidate]);
                if (distance < best) {
                    best = distance;
                    nearest = candidate;
                }
            }
            m_fog[static_cast <std::size_t>(level)][c] = static_cast <std::uint8_t>(nearest);
        }
    }
}

void fractal_landscape_effect::generate_terrain() {
    // The corner 20 to 100 high, the roughness 70 and then 0.53 times the step before's
    const auto corner = static_cast <std::uint8_t>(rand_f() * 80.0f + 20.0f);
    fill_fractal(m_heightmap, corner, 70.0f, 0.53f, [this] { return rand_f(); });
}

void fractal_landscape_effect::reset() {
    m_camera = euler::point2 <float>{0.0f, 0.0f};
    m_camera_z = 95.0f;
    m_camera_yaw = euler::radian <float>(0.0f);
    m_camera_pitch = 0.0f;
    m_speed = 35.0f;
}

void fractal_landscape_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_rng_state += 99991;
        generate_terrain();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_camera_yaw += euler::radian <float>(1.4f * delta * held_axis(in, neutrino::key::left, neutrino::key::right));
    m_camera_pitch = euler::clamp(
        m_camera_pitch + 40.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), -35.0f, 45.0f);

    if (in.held(neutrino::key::w)) m_camera_z = euler::min(220.0f, m_camera_z + 45.0f * delta);
    if (in.held(neutrino::key::s)) m_camera_z = euler::max(20.0f, m_camera_z - 45.0f * delta);

    m_speed = euler::clamp(m_speed + 25.0f * delta * held_plus_minus(in), 5.0f, 90.0f);

    // On along the heading, the place wrapped onto the map, which repeats
    const auto [sin_yaw, cos_yaw] = euler::sincos(m_camera_yaw);
    const euler::point2 <float> ahead = m_camera + euler::vec2 <float>{sin_yaw, cos_yaw} * m_speed * delta;
    m_camera = euler::point2 <float>{euler::mod(ahead.x, static_cast <float>(map_size)),
                                     euler::mod(ahead.y, static_cast <float>(map_size))};

    // At least 14 above the ground under the camera
    const float ground = static_cast <float>(m_heightmap.nearest(m_camera));
    m_camera_z = euler::max(m_camera_z, ground + 14.0f);
}

void fractal_landscape_effect::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    constexpr euler::radian <float> fov{1.15f}; // the view's width, about 66 degrees
    const euler::radian <float> fov_step = fov / static_cast <float>(w);

    const int horizon_y = 100 + static_cast <int>(euler::floor(m_camera_pitch));

    WITH_PIXELS(canvas(), pixels) {
        // The sky, which each column's terrain then covers up to its highest peak
        fill_rows(pixels, 0, h, [horizon_y](int y) {
            return static_cast <std::uint8_t>(euler::clamp((y * 31) / euler::max(1, horizon_y), 0, 31));
        });

        // Each column a ray, marched out from the camera
        for (int x = 0; x < w; ++x) {
            const euler::radian <float> ray_angle = m_camera_yaw + (static_cast <float>(x) - 160.0f) * fov_step;
            const auto [sin_a, cos_a] = euler::sincos(ray_angle);
            const euler::vec2 <float> ray{sin_a, cos_a};

            int old_y = h;
            float d = 8.0f;

            while (d < 260.0f) {
                const std::uint8_t height = m_heightmap.nearest(m_camera + ray * d);

                // Perspective height projection, a height on the row its projection falls in
                const int screen_y =
                    horizon_y + static_cast <int>(euler::floor((m_camera_z - static_cast <float>(height))
                                                               * 115.0f / d));

                if (screen_y < old_y) {
                    const int draw_top = euler::max(0, screen_y);
                    const int draw_bot = euler::min(h, old_y);

                    std::uint8_t col = 80;
                    // Each band's colours from its lowest height up, its last for the heights
                    // past them
                    if (height < 35) {
                        col = static_cast <std::uint8_t>(32 + euler::min(static_cast <int>(height), 31)); // Water
                    } else if (height < 50) {
                        col = static_cast <std::uint8_t>(64 + euler::min(height - 35, 15)); // Sand
                    } else if (height < 115) {
                        col = static_cast <std::uint8_t>(80 + euler::min(height - 50, 63)); // Grass
                    } else if (height < 165) {
                        col = static_cast <std::uint8_t>(144 + euler::min(height - 115, 47)); // Rock
                    } else {
                        col = static_cast <std::uint8_t>(192 + euler::min(height - 165, 63)); // Snow
                    }

                    // Past 140 the fog table takes the colour toward the haze
                    if (d > 140.0f) {
                        const float fog = (d - 140.0f) / 120.0f;    // below 1: d stays under 260
                        const auto level = static_cast <std::size_t>(fog * (fog_levels - 1) + 0.5f);
                        col = m_fog[level][col];
                    }

                    for (int y = draw_top; y < draw_bot; ++y) {
                        pixels.row(y)[static_cast <std::size_t>(x)] = col;
                    }

                    old_y = screen_y;
                    if (old_y <= 0) break; // the column is full
                }

                d += 1.0f + d * 0.016f; // the steps lengthen with the distance
            }
        }
    }
}

namespace {
const registration card{{
    .number = 43,
    .name = "Fractal Landscape Flight",
    .summary = "Flying over fractal mountains",
    .original_file = "the gallery's own, after SCAPE.PAS & SCAPE2.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "y_s = y_h - (H(u,v) - z_cam)·S_z / d; draw_col(y_s, old_y, col)",
    .description = "A flight over a diamond-square fractal terrain, drawn a column at a time by marching a ray out "
                   "from the camera, coloured by height and fogged with distance.",
    .controls_hint = "Space: New Terrain | Arrows: Pitch/Turn | W/S: Altitude | +/-: Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <fractal_landscape_effect>();
    }}};
} // namespace

} // namespace demoscene
