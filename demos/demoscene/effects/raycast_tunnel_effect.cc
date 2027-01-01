#include "../gallery/effect_base.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/tunnel_texture.hh"
#include "../geometry/rotations.hh"
#include "../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/coord_transform.hh>
#include <euler/core/types.hh>
#include <euler/matrix/matrix.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A free-direction tunnel: a ray cast from a camera inside a cylinder for each pixel, the
 *        wall met at a quadratic's root.
 *
 * The camera wanders off the tunnel's axis and runs along it, turned by pitch, yaw and roll. The
 * ray through pixel (x, y) is (x - 160, y - 100, 256), turned by the camera and normalised (by the
 * fast inverse square root). From the camera o it meets the wall x² + y² = 256² where
 * t²(dx² + dy²) + 2t(ox·dx + oy·dy) + ox² + oy² - 256² = 0; the smaller root is taken, which is
 * negative, as the camera is inside: the wall is met along the ray run backwards. The texture is
 * read at u = 0.15·|z| along the tunnel and v = 256·|atan2(y, x)|/π round it. Space changes the
 * algorithm: the first casts rays only on an 8x8 grid and interpolates u and v between them in
 * 16.16 fixed point, down each cell's sides and then along each row; the second casts one a
 * pixel. Each goes on from where it was.
 *
 * Port notes: raycast-tunnel by Pierre-Jean Turpeau (oldskewlish), after BlackAxe / KoLOr's free
 * direction tunnel. The sample's texture is a picture of unknown origin; here it is the gallery's
 * organic ribs (card 26's) in their amber palette. Its 16.16 values are ints that overflow after
 * some 7 minutes; here they are 64-bit and do not. The grid's rays are worked out in floats and
 * the per-pixel ones in doubles, as the sample's two sources did.
 */
class raycast_tunnel_effect final : public screen_effect {
    static constexpr int width = window_320x200.size.width;
    static constexpr int height = window_320x200.size.height;

public:
    raycast_tunnel_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return m_algorithm == algorithm::interpolated
            ? "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π, an 8x8 grid"
            : "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π, every pixel";
    }

private:
    // An algorithm's own state: each of the sample's sources keeps its own
    struct camera {
        float path_angle = 0;
        euler::vec3f origin;
        euler::matrix <float, 3, 3> rotation;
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
    static constexpr int fraction_bits = 16;
    static constexpr int grid_columns = width / grid_size;
    static constexpr int grid_rows = height / grid_size;
    std::vector <std::uint8_t> m_texture = tunnel_texture::make(2);
    camera m_interpolated;
    camera m_per_pixel;
    std::array <std::array <std::pair <int, int>, grid_columns + 1>, grid_rows + 1> m_grid{};
    enum class algorithm { interpolated, per_pixel, count };
    algorithm m_algorithm = algorithm::interpolated;
};

raycast_tunnel_effect::raycast_tunnel_effect()
    : screen_effect(window_320x200, frame_start::keep) {
    screen().set_palette(0, tunnel_texture::palette(0));
}

void raycast_tunnel_effect::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_algorithm = cycle(m_algorithm, algorithm::count);
    }
}

void raycast_tunnel_effect::move(camera& c, float delta_time) {
    c.path_angle += delta_time * 0.0005f;
    c.origin.x() = 30 * std::cos(c.path_angle - 0.25f) + 90 * std::sin(c.path_angle * 2.f);
    c.origin.y() = 60 * std::sin(c.path_angle + 0.25f) - 110 * std::cos(c.path_angle + 0.75f);
    c.origin.z() -= delta_time * 0.5f;
    const float x_turn = std::sin(c.path_angle * 2) * 0.5f;
    const float z_turn = std::cos(c.path_angle);
    const float y_turn = x_turn * z_turn * 1.25f;
    // m3f_rotation(x_turn, y_turn, -z_turn): R(y)·R(x)·R(z), its entries the same products
    const euler::matrix <float, 4, 4> turn = (euler::rotation_matrix3_y(euler::radianf(y_turn)) *
                                              euler::rotation_matrix3_x(euler::radianf(x_turn))) *
                                             euler::rotation_matrix3_z(euler::radianf(-z_turn));
    c.rotation = without_translation(turn);
}

std::pair <int, int> raycast_tunnel_effect::uv(const camera& c, int x, int y, precision p) {
    const euler::vec3f initial{static_cast <float>(x - width / 2), static_cast <float>(y - height / 2), 256.f};
    euler::vec3f d = c.rotation * initial;
    // Vector3fNormalize, by the fast inverse square root
    const float number = euler::length_squared(d);
    const float x2 = number * 0.5F;
    auto inverse_length = std::bit_cast <float>(0x5f3759df - (std::bit_cast <std::uint32_t>(number) >> 1));
    inverse_length *= 1.5F - (x2 * inverse_length * inverse_length);
    d = d * inverse_length;

    constexpr float radius = 256.0f;
    const euler::vec3f& o = c.origin;
    const float a = d.x() * d.x() + d.y() * d.y();
    if (a == 0.0f) {
        // A ray along the axis meets no wall: the sample divides 0 by 0 there, and its build
        // for x86 reads texel 0 from the result.
        return {0, 0};
    }
    const float b = 2 * (o.x() * d.x() + o.y() * d.y());
    const float constant_term = o.x() * o.x() + o.y() * o.y() - radius * radius;
    float delta = b * b - 4 * a * constant_term;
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
    const euler::vec3f hit = d * t + o;
    const auto u = static_cast <int>(std::fabs(static_cast <double>(hit.z())) * static_cast <double>(0.15f));
    const double angle = p == precision::floats
        ? static_cast <double>(std::atan2(hit.y(), hit.x()) * 256)
        : std::atan2(static_cast <double>(hit.y()), static_cast <double>(hit.x())) * 256;
    const auto v = static_cast <int>(std::fabs(angle / euler::constants <double>::pi));
    return {u, v};
}

void raycast_tunnel_effect::interpolated(float delta_time) {
    move(m_interpolated, delta_time);
    for (int j = 0; j <= grid_rows; ++j) {
        for (int i = 0; i <= grid_columns; ++i) {
            m_grid[static_cast <std::size_t>(j)][static_cast <std::size_t>(i)] =
                uv(m_interpolated, i * grid_size, j * grid_size, precision::floats);
        }
    }
    const auto buffer = screen().pixels();
    const auto at = [&](int j, int i) -> const std::pair <int, int>& {
        return m_grid[static_cast <std::size_t>(j)][static_cast <std::size_t>(i)];
    };
    for (int j = 0; j < grid_rows; ++j) {
        for (int i = 0; i < grid_columns; ++i) {
            const auto fixed = [](int n) { return static_cast <std::int64_t>(n) << fraction_bits; };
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
                    const std::int64_t texel = ((scanline_u >> fraction_bits)
                                                + ((scanline_v >> fraction_bits) << 8)) & 0xFFFF;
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
    if (m_algorithm == algorithm::interpolated) {
        interpolated(milliseconds_since_last_frame(time()));
    } else {
        per_pixel(milliseconds_since_last_frame(time()));
    }
}

const registration card{{
    .number = 51,
    .name = "Raycast Tunnel",
    .summary = "A camera wandering down a raycast tunnel",
    .original_file = "raycast-tunnel (oldskewlish)",
    .author = "Pierre-Jean Turpeau, after BlackAxe / KoLOr",
    .math_formula = "t²(dx²+dy²) + 2t(o·d) + |o|² - r² = 0: u = 0.15|z|, v = 256|θ|/π",
    .description = "A free-direction tunnel: a camera wandering inside a cylinder under pitch, yaw and roll, each "
                   "ray meeting the wall at a quadratic's root, cast on an 8x8 grid or at every pixel.",
    .controls_hint = "Space: Grid / Every Pixel",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <raycast_tunnel_effect>();
    }}};

} // namespace

} // namespace demoscene
