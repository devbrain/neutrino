#include "mosaic_scenes.hh"

#include "../orbit.hh"
#include "../pixels.hh"
#include "../surfaces.hh"
#include "../themes.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/text/draw_text.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>

namespace demoscene {

void set_mosaic_palette(neutrino::indexed_canvas& canvas) {
    // 0..15: the VGA's 16 default colours
    canvas.set_palette_color(0, neutrino::color(0, 0, 0));          // Black
    canvas.set_palette_color(1, neutrino::color(0, 0, 168));        // Blue
    canvas.set_palette_color(2, neutrino::color(0, 168, 0));        // Green
    canvas.set_palette_color(3, neutrino::color(0, 168, 168));      // Cyan
    canvas.set_palette_color(4, neutrino::color(168, 0, 0));        // Red
    canvas.set_palette_color(5, neutrino::color(168, 0, 168));      // Magenta
    canvas.set_palette_color(6, neutrino::color(168, 84, 0));       // Brown
    canvas.set_palette_color(7, neutrino::color(168, 168, 168));    // Light Gray
    canvas.set_palette_color(8, neutrino::color(84, 84, 84));       // Dark Gray
    canvas.set_palette_color(9, neutrino::color(84, 84, 252));      // Bright Blue
    canvas.set_palette_color(10, neutrino::color(84, 252, 84));     // Bright Green
    canvas.set_palette_color(11, neutrino::color(84, 252, 252));    // Bright Cyan
    canvas.set_palette_color(12, neutrino::color(252, 84, 84));     // Bright Red
    canvas.set_palette_color(13, neutrino::color(252, 84, 252));    // Bright Magenta
    canvas.set_palette_color(14, neutrino::color(252, 252, 84));    // Yellow
    canvas.set_palette_color(15, neutrino::color(252, 252, 252));   // White

    // 16..79: black to red to gold to white
    set_palette_gradient(canvas, {{16, {0, 0, 0}}, {36, {212, 29, 0}}, {37, {220, 31, 0}}, {63, {255, 208, 40}},
                                  {64, {255, 212, 50}}, {79, {255, 255, 255}}});

    // 80..143: dark blue to sky blue to white
    set_palette_gradient(canvas, {{80, {0, 0, 40}}, {111, {39, 177, 252}}, {112, {43, 181, 255}},
                                  {143, {255, 255, 255}}});

    // 144..207: black to pale green
    set_palette_curve(canvas, 144, 207, power_ramp{{160.0f, 2.0f}, {255.0f}, {200.0f}});

    // 208..255: black to white
    set_palette_gradient(canvas, {{208, {0, 0, 0}}, {255, {255, 255, 255}}});
}

mosaic_scenes::mosaic_scenes()
    : m_title(neutrino::text_mask("NEUTRINO", m_font)) {
}

void mosaic_scenes::draw(mosaic_scene which, float time, std::span <std::uint8_t> picture) const {
    if (picture.size() != static_cast <std::size_t>(screen_pixel_count)) {
        throw std::invalid_argument("mosaic_scenes::draw: the picture is not a screen's entries");
    }
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    const pixel_rows rows(picture, w);

    switch (which) {
    // Copper bars under a title, over twinkling stars
    case mosaic_scene::copper_title: {
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            // A hash of the pixel's place: about one pixel in 250 is a star
            const std::uint32_t hash = coordinate_hash(x, y);
            if ((hash % 1000u) < 4u) {
                // Each star's phase, a thousandth of a radian at most off its hash's, kept small
                // so that the time still moves it
                const float phase = static_cast <float>(hash % 6283u) * 0.001f;
                const float twinkle = 0.5f + 0.5f * euler::sin(time * 6.0f + phase);
                return static_cast <std::uint8_t>(208 + static_cast <int>(twinkle * 45.0f));
            }
            return 0;
        });

        // A row is copper where two waves down the screen sum above 0.4, within a band 72 pixels
        // tall whose middle waves across
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast <float>(y);
            const float wave1 = euler::sin(fy * 0.05f + time * 3.0f);
            const float wave2 = euler::cos(fy * 0.08f - time * 2.0f);
            const float copper_val = 0.5f + 0.5f * (wave1 * 0.6f + wave2 * 0.4f);
            const std::uint8_t copper_col = static_cast <std::uint8_t>(16 + static_cast <int>(copper_val * 60.0f));

            if (copper_val > 0.4f) {
                for (int x = 40; x < 280; ++x) {
                    const float fx = static_cast <float>(x);
                    const float bar_sine = euler::sin(fx * 0.03f + time * 4.0f) * 12.0f;
                    if (euler::abs(fy - (100.0f + bar_sine)) < 36.0f) {
                        picture[y * w + x] = copper_col;
                    }
                }
            }
        }

        // The title, each of its pixels a 3x3 block: a black shadow, then the letters over it in
        // greys that lighten downwards
        constexpr int scale = 3;
        const int title_px = (w - m_title.width() * scale) / 2;
        constexpr int title_py = 88;
        stamp_mask(rows, {title_px + 3, title_py + 3}, m_title, std::uint8_t{0}, scale);
        stamp_mask(rows, {title_px, title_py}, m_title,
                   [](int gy) { return static_cast <std::uint8_t>(208 + (gy * 5)); }, scale);
        break;
    }

    // A plasma of rings spreading outward, five spokes turning and a diagonal wave
    case mosaic_scene::ring_plasma: {
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            const float v1 = euler::sin(r * 0.08f - time * 4.0f);
            const float v2 = euler::cos(angle * 5.0f + time * 2.5f);
            const float v3 = euler::sin((d.x() + d.y()) * 0.04f + time * 1.5f);

            const float sum = 0.5f + 0.5f * (v1 * 0.45f + v2 * 0.35f + v3 * 0.20f);
            return static_cast <std::uint8_t>(80 + static_cast <int>(sum * 63.0f));
        });
        break;
    }

    // A checker floor scrolling towards the viewer, under a shaded ball and its shadow
    case mosaic_scene::ball_over_floor: {
        constexpr int horizon_y = 100;

        // The sky, a blue ramp down to the horizon
        fill_rows(rows, 0, horizon_y, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(horizon_y);
            return static_cast <std::uint8_t>(80 + static_cast <int>(t * 40.0f));
        });

        // The floor, fading with its depth
        const floor_params ground{.horizon = horizon_y, .centre_x = 160, .depth = 160.0f};
        shade_pixels(rows, neutrino::rect{0, horizon_y, w, h - horizon_y},
                     [time, &ground](int x, int y) -> std::uint8_t {
            const floor_point at = floor_uv(x, y, ground);
            const float z = at.depth;
            const float u = at.uv.x();
            const float v = at.uv.y() + time * 3.0f;

            const float fog = euler::clamp(1.0f - (z * 0.04f), 0.1f, 1.0f);
            return checker(u, v)
                ? static_cast <std::uint8_t>(144 + static_cast <int>(fog * 55.0f))
                : static_cast <std::uint8_t>(16 + static_cast <int>(fog * 45.0f));
        });

        // The ball's path
        constexpr orbit_params orb_path{.x = {.centre = 160.0f, .amplitude = 60.0f, .rate = 1.6f},
                                        .y = {.centre = 90.0f, .amplitude = 25.0f, .rate = 2.2f,
                                              .shape = wave::cosine}};
        const euler::point2 <float> orb = orbit(time, orb_path);
        constexpr float orb_radius = 34.0f;

        // Its shadow, an ellipse on the floor below it
        const euler::point2 <float> shadow{orb.x, 150.0f};
        const euler::vec2 <float> shadow_radii{40.0f, 12.0f};

        // The shadow stays below the horizon
        const int shadow_x0 = static_cast <int>(shadow.x - shadow_radii.x());
        const int shadow_y0 = euler::max(static_cast <int>(shadow.y - shadow_radii.y()), horizon_y);
        const int shadow_x1 = static_cast <int>(shadow.x + shadow_radii.x());
        const int shadow_y1 = static_cast <int>(shadow.y + shadow_radii.y());
        shade_pixels(rows, neutrino::rect{shadow_x0, shadow_y0, shadow_x1 - shadow_x0 + 1, shadow_y1 - shadow_y0 + 1},
                     [&](int x, int y) -> std::optional <std::uint8_t> {
            const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
            if (euler::length_squared((p - shadow) / shadow_radii) <= 1.0f) {
                return static_cast <std::uint8_t>(picture[y * w + x] / 2); // the floor's index halved
            }
            return std::nullopt;
        });

        // The ball, lit from the top left and front
        const int orb_x0 = static_cast <int>(orb.x - orb_radius);
        const int orb_y0 = static_cast <int>(orb.y - orb_radius);
        const int orb_x1 = static_cast <int>(orb.x + orb_radius);
        const int orb_y1 = static_cast <int>(orb.y + orb_radius);
        // Light vector (-1, -1, 1) / √3, of unit length, so a normal facing it lights 1
        const euler::vec3 <float> light{-euler::constants <float>::inv_sqrt3, -euler::constants <float>::inv_sqrt3,
                                       euler::constants <float>::inv_sqrt3};
        shade_sphere(rows, neutrino::rect{orb_x0, orb_y0, orb_x1 - orb_x0 + 1, orb_y1 - orb_y0 + 1}, orb,
                     {orb_radius, orb_radius}, [&light](const euler::vec3 <float>& n) {
            const float diff = euler::max(0.0f, euler::dot(n, light));
            // Specular highlight
            const float spec = euler::pow(diff, 12.0f);

            // The shade runs from 0 to 47 and is cut into the ramp's 48 entries in equal
            // bands, so the brightest entry is drawn as widely as the others
            const int chrome_val = static_cast <int>((diff * 35.0f + spec * 12.0f) * (48.0f / 47.0f));
            return static_cast <std::uint8_t>(208 + euler::clamp(chrome_val, 0, 47));
        });
        break;
    }

    // A two-armed spiral turning round a pulsing glow
    case mosaic_scene::spiral_glow:
    default: {
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            const float spiral = euler::sin(angle * 2.0f - (r * 0.05f) + time * 1.8f);
            const float pulse = 0.5f + 0.5f * euler::sin(time * 3.0f);
            const float core = euler::max(0.0f, 1.0f - (r / (60.0f + pulse * 15.0f)));

            const float glow = euler::saturate(core * 1.5f + spiral * 0.35f);
            return static_cast <std::uint8_t>(16 + static_cast <int>(glow * 63.0f));
        });
        break;
    }
    }
}

} // namespace demoscene
