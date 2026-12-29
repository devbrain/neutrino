#include "effect_base.hh"
#include "../effects.hh"
#include "../oldskewlish_gfx.hh"
#include "../screen/screen_effect.hh"
#include "../tunnel_texture.hh"

#include <neutrino/input/input_snapshot.hh>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief raycast-tunnel by Pierre-Jean Turpeau (oldskewlish), after BlackAxe / KoLOr's free
 *        direction tunnel: a camera flying free inside a cylinder, each pixel's ray meeting it
 *        where a quadratic says.
 *
 * The camera wanders off the tunnel's axis and runs along it, turned by pitch, yaw and roll.
 * A ray through pixel (x, y) is (x - 160, y - 100, 256), turned and normalised (by the fast
 * inverse square root); it meets x² + y² = 256² at the smaller root t of
 * t²(dx² + dy²) + 2t(ox·dx + oy·dy) + ox² + oy² - 256² = 0 -- the camera being inside the
 * tunnel, a negative one: the wall behind it -- and the texture is read at
 * u = |z|·0.15 along the tunnel and v = |atan2(y, x)|·256/π round it. The first algorithm
 * casts the rays on an 8x8 grid only and interpolates u and v between them in 16.16 fixed
 * point; the second casts one a pixel, in doubles where the sample used them. Space moves
 * between them, each going on from where it was.
 *
 * The sample's texture is a picture of unknown origin: the port maps the gallery's organic
 * ribs (card 26's) in its amber palette. Its 16.16 values are ints that overflow after some 7
 * minutes; the port's are 64-bit and do not. A frame a retrace of a 60 Hz display, as the
 * sample's SDL framework waits for vsync, each told its time in milliseconds.
 */
class raycast_tunnel_effect final : public screen_effect {
    static constexpr int width = oldskewlish_x.size.width;
    static constexpr int height = oldskewlish_x.size.height;

public:
    raycast_tunnel_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return m_algorithm == 0 ? "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π, an 8x8 grid"
                                : "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π, every pixel";
    }

private:
    struct vec3 {
        float x, y, z;
    };
    // An algorithm's own state: each of the sample's sources keeps its own
    struct camera {
        float posangle = 0;
        vec3 origin{0, 0, 0};
        std::array <float, 9> rotation{};
    };
    enum class precision {
        floats,                             ///< rt_interpolation's sqrtf and atan2f
        doubles                             ///< rt_not_optimized's sqrt and atan2
    };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    static void move(camera& c, float delta_time);
    [[nodiscard]] static std::pair <int, int> uv(const camera& c, int x, int y, precision p);
    void interpolated(float delta_time);
    void per_pixel(float delta_time);

    static constexpr int grid_size = 8;
    static constexpr int fp_size = 16;
    static constexpr int grid_w = width / grid_size;
    static constexpr int grid_h = height / grid_size;
    std::vector <std::uint8_t> m_texture = tunnel_texture::make(2);
    camera m_interpolated;
    camera m_per_pixel;
    std::array <std::array <std::pair <int, int>, grid_w + 1>, grid_h + 1> m_grid{};
    int m_algorithm = 0;
};

raycast_tunnel_effect::raycast_tunnel_effect()
    : screen_effect(oldskewlish_x, frame_start::keep) {
    const auto colors = tunnel_texture::palette(0);
    for (std::size_t i = 0; i < colors.size(); ++i) {
        screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(colors[i]));
    }
}

void raycast_tunnel_effect::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_algorithm = (m_algorithm + 1) % 2;
    }
}

void raycast_tunnel_effect::move(camera& c, float delta_time) {
    c.posangle += delta_time * 0.0005f;
    c.origin.x = 30 * std::cos(c.posangle - 0.25f) + 90 * std::sin(c.posangle * 2.f);
    c.origin.y = 60 * std::sin(c.posangle + 0.25f) - 110 * std::cos(c.posangle + 0.75f);
    c.origin.z -= delta_time * 0.5f;
    const float xrotangle = std::sin(c.posangle * 2) * 0.5f;
    const float zrotangle = std::cos(c.posangle);
    const float yrotangle = xrotangle * zrotangle * 1.25f;
    // m3f_rotation(xrotangle, yrotangle, -zrotangle): R(y)·R(x)·R(z)
    const float csx = std::cos(xrotangle);
    const float snx = std::sin(xrotangle);
    const float csy = std::cos(yrotangle);
    const float sny = std::sin(yrotangle);
    const float csz = std::cos(-zrotangle);
    const float snz = std::sin(-zrotangle);
    const float snx_sny = snx * sny;
    const float csy_snx = csy * snx;
    c.rotation = {csy * csz + snx_sny * snz, -csy * snz + snx_sny * csz, csx * sny,
                  csx * snz, csx * csz, -snx,
                  -sny * csz + csy_snx * snz, sny * snz + csy_snx * csz, csy * csx};
}

std::pair <int, int> raycast_tunnel_effect::uv(const camera& c, int x, int y, precision p) {
    const vec3 initial{static_cast <float>(x - width / 2), static_cast <float>(y - height / 2), 256.f};
    const auto& m = c.rotation;
    vec3 d{m[0] * initial.x + m[1] * initial.y + m[2] * initial.z,
           m[3] * initial.x + m[4] * initial.y + m[5] * initial.z,
           m[6] * initial.x + m[7] * initial.y + m[8] * initial.z};
    // Vector3fNormalize, by the fast inverse square root
    const float number = d.x * d.x + d.y * d.y + d.z * d.z;
    const float x2 = number * 0.5F;
    auto inverse_length = std::bit_cast <float>(0x5f3759df - (std::bit_cast <std::uint32_t>(number) >> 1));
    inverse_length *= 1.5F - (x2 * inverse_length * inverse_length);
    d = {d.x * inverse_length, d.y * inverse_length, d.z * inverse_length};

    constexpr float radius = 256.0f;
    const vec3& o = c.origin;
    const float a = d.x * d.x + d.y * d.y;
    if (a == 0.0f) {
        // A ray along the axis meets no wall: the sample divides 0 by 0 there, and its build
        // for x86 reads texel 0 from the result.
        return {0, 0};
    }
    const float b = 2 * (o.x * d.x + o.y * d.y);
    const float cc = o.x * o.x + o.y * o.y - radius * radius;
    float delta = b * b - 4 * a * cc;
    float t = 0;
    if (delta < 0) {
        return {128, 128};
    }
    if (delta == 0.0f) {
        t = -b / (2 * a);
    } else {
        delta = p == precision::floats ? std::sqrt(delta)
                                       : static_cast <float>(std::sqrt(static_cast <double>(delta)));
        const float t1 = -b + delta;
        const float t2 = -b - delta;
        t = t1 <= t2 ? t1 : t2;
        t /= 2 * a;
    }
    const vec3 hit{d.x * t + o.x, d.y * t + o.y, d.z * t + o.z};
    const auto u = static_cast <int>(std::fabs(static_cast <double>(hit.z)) * static_cast <double>(0.15f));
    const double angle = p == precision::floats
        ? static_cast <double>(std::atan2(hit.y, hit.x) * 256)
        : std::atan2(static_cast <double>(hit.y), static_cast <double>(hit.x)) * 256;
    const auto v = static_cast <int>(std::fabs(angle / std::numbers::pi));
    return {u, v};
}

void raycast_tunnel_effect::interpolated(float delta_time) {
    move(m_interpolated, delta_time);
    for (int j = 0; j <= grid_h; ++j) {
        for (int i = 0; i <= grid_w; ++i) {
            m_grid[static_cast <std::size_t>(j)][static_cast <std::size_t>(i)] =
                uv(m_interpolated, i * grid_size, j * grid_size, precision::floats);
        }
    }
    const auto buffer = screen().pixels();
    const auto at = [&](int j, int i) -> const std::pair <int, int>& {
        return m_grid[static_cast <std::size_t>(j)][static_cast <std::size_t>(i)];
    };
    for (int j = 0; j < grid_h; ++j) {
        for (int i = 0; i < grid_w; ++i) {
            const auto fixed = [](int n) { return static_cast <std::int64_t>(n) << fp_size; };
            const std::int64_t left_du = fixed(at(j + 1, i).first - at(j, i).first) / grid_size;
            const std::int64_t left_dv = fixed(at(j + 1, i).second - at(j, i).second) / grid_size;
            const std::int64_t right_du = fixed(at(j + 1, i + 1).first - at(j, i + 1).first) / grid_size;
            const std::int64_t right_dv = fixed(at(j + 1, i + 1).second - at(j, i + 1).second) / grid_size;
            std::int64_t left_u = fixed(at(j, i).first);
            std::int64_t left_v = fixed(at(j, i).second);
            std::int64_t right_u = fixed(at(j, i + 1).first);
            std::int64_t right_v = fixed(at(j, i + 1).second);
            for (int n = 0; n < grid_size; ++n) {
                std::int64_t scanline_u = left_u;
                std::int64_t scanline_v = left_v;
                const std::int64_t scanline_du = (right_u - left_u) / grid_size;
                const std::int64_t scanline_dv = (right_v - left_v) / grid_size;
                const auto row = static_cast <std::size_t>((j * grid_size + n) * width + i * grid_size);
                for (int m = 0; m < grid_size; ++m) {
                    const std::int64_t texel = ((scanline_u >> fp_size) + ((scanline_v >> fp_size) << 8)) & 0xFFFF;
                    buffer[row + static_cast <std::size_t>(m)] = m_texture[static_cast <std::size_t>(texel)];
                    scanline_u += scanline_du;
                    scanline_v += scanline_dv;
                }
                left_u += left_du;
                left_v += left_dv;
                right_u += right_du;
                right_v += right_dv;
            }
        }
    }
}

void raycast_tunnel_effect::per_pixel(float delta_time) {
    move(m_per_pixel, delta_time);
    const auto buffer = screen().pixels();
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width; ++i) {
            const auto [u, v] = uv(m_per_pixel, i, j, precision::doubles);
            buffer[static_cast <std::size_t>(j * width + i)] =
                m_texture[static_cast <std::size_t>((u + 256 * v) & 0xFFFF)];
        }
    }
}

void raycast_tunnel_effect::frame() {
    if (m_algorithm == 0) {
        interpolated(oldskewlish_time_step(time()));
    } else {
        per_pixel(oldskewlish_time_step(time()));
    }
}

const registration card{{
    .number = 51,
    .name = "Raycast Tunnel",
    .original_file = "raycast-tunnel (oldskewlish)",
    .author = "Pierre-Jean Turpeau, after BlackAxe / KoLOr",
    .math_formula = "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π",
    .description = "A free-direction tunnel: a camera wandering inside a cylinder under pitch, yaw and roll, each "
                   "ray meeting the wall at a quadratic's root, cast on an 8x8 grid or at every pixel.",
    .controls_hint = "Space: Grid / Every Pixel",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<raycast_tunnel_effect>();
    }}};

} // namespace

} // namespace demoscene
