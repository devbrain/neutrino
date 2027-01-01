#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Canonical Procedural UV Deformations & Fly-Throughs.
 *
 * Origin: uvmapgen.h (Pierre-Jean Turpeau / oldskewlish & Iñigo Quílez).
 *
 * Demonstrates:
 * - 4 canonical demoscene procedural UV coordinate transformations:
 *   1. Dual Symmetric Planes: Flying between infinite parallel floor and ceiling planes (u = x/|y|, v = 1/|y|).
 *   2. Logarithmic Swirl Tunnel: Polar spiral vortex with harmonic twisting.
 *   3. Concentric Harmonic Waves: Radial ripple wave mapping (v = r + r·sin(10r - 4t)).
 *   4. TV CRT Barrel Warp: Non-linear magnetic tube pincushion curvature and edge vignette.
 * - Distance fog attenuation and texture repeat wrapping.
 */
class uv_deformations_effect final : public canvas_effect {
public:
    uv_deformations_effect();

    enum class DeformType {
        SymmetricPlanes = 0,
        SwirlTunnel,
        ConcentricWaves,
        TvBarrelWarp,
        Count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    static constexpr int tex_size = 64;

    void init_palette();
    void generate_textures();

    static constexpr int num_textures = 3;
    std::array <std::array <std::uint8_t, tex_size * tex_size>, num_textures> m_textures{};

    DeformType m_deform_type = DeformType::SymmetricPlanes;
    int m_texture_idx = 0;

    euler::vec2 <float> m_scroll{0.0f, 0.0f}; // added to the texture coordinates
    float m_fly_speed = 1.0f;
    euler::vec2 <float> m_pan{0.0f, 0.0f};    // moves the view, in units of 100 pixels
};

} // namespace

uv_deformations_effect::uv_deformations_effect() {
    init_palette();
    generate_textures();
    reset();
}

void uv_deformations_effect::init_palette() {
    // Bank 0 (0..63): Gold / Amber Brick Gradient for Texture 0, black at entry 0
    set_palette_curve(canvas(), 0, 63, power_ramp{{290.0f}, {210.0f}, {110.0f, 2.0f}});

    // Bank 1 (64..127): Cyber Cyan Neon Gradient for Texture 1
    set_palette_curve(canvas(), 64, 127, power_ramp{{70.0f, 2.0f}, {225.0f, 1.0f, 30.0f}, {155.0f, 1.0f, 100.0f}});

    // Bank 2 (128..191): Psychedelic Magenta / Purple Gradient for Texture 2
    set_palette_curve(canvas(), 128, 191, power_ramp{{195.0f, 1.0f, 60.0f}, {90.0f, 2.0f}, {145.0f, 1.0f, 110.0f}});

    // Bank 3 (192..255): Chrome / White Ramp
    set_palette_gradient(canvas(), {{192, {0, 0, 0}}, {255, {255, 255, 255}}});
}

void uv_deformations_effect::generate_textures() {
    // ------------------------------------------------------------------------
    // Texture 0: Aztec Stone Brick
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[0], tex_size), [](int x, int y) -> std::uint8_t {
        const int brick_row = y / 16;
        const int offset_x = (brick_row % 2 == 0) ? 0 : 16;
        const int bx = (x + offset_x) % 32;
        const int by = y % 16;

        const bool mortar = (bx == 0 || by == 0);
        return mortar ? 15 : static_cast <std::uint8_t>(40 + ((x ^ y) % 20));
    });

    // ------------------------------------------------------------------------
    // Texture 1: Demoscene Checkerboard
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[1], tex_size), [](int x, int y) -> std::uint8_t {
        return checker(x, y, 8) ? 120 : 75;
    });

    // ------------------------------------------------------------------------
    // Texture 2: Cyber Circuit Lattice
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[2], tex_size), [](int x, int y) -> std::uint8_t {
        const bool trace = (x % 16 == 0 || y % 16 == 0 || (x + y) % 32 == 0);
        return trace ? 185 : 135;
    });
}

void uv_deformations_effect::reset() {
    canvas().clear(0);
    m_scroll = euler::vec2 <float>{0.0f, 0.0f};
    m_fly_speed = 1.0f;
    m_pan = euler::vec2 <float>{0.0f, 0.0f};
    reset_time();
}

void uv_deformations_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_deform_type = cycle(m_deform_type, DeformType::Count);
    }

    if (in.pressed(neutrino::key::t)) {
        m_texture_idx = cycle(m_texture_idx, num_textures);
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_fly_speed = euler::clamp(m_fly_speed + 1.0f * delta * held_plus_minus(in), 0.1f, 3.0f);

    m_pan += 0.8f * delta * held_arrows(in);

    // The scrolls are read through the texture's repeat of 64, so they wrap by it
    m_scroll = euler::mod(m_scroll + euler::vec2 <float>{12.0f, 35.0f} * m_fly_speed * delta,
                          static_cast <float>(tex_size));
}

void uv_deformations_effect::draw() {
    const std::uint8_t* tex = m_textures[m_texture_idx].data();
    constexpr float pi = euler::constants <float>::pi;
    const euler::vec2 <float> centre{160.0f, 100.0f};

    WITH_PIXELS(canvas(), pixels) {
        shade_pixels(pixels, [&](int x, int y) -> std::uint8_t {
            // The pixel in units of 100 from the centre
            const euler::vec2 <float> p =
                (euler::vec2 <float>{static_cast <float>(x), static_cast <float>(y)} - centre) / 100.0f + m_pan;

            euler::vec2 <float> uv{0.0f, 0.0f};
            float fog = 1.0f;

            switch (m_deform_type) {
            // ----------------------------------------------------------------
            // Mode 0: Dual Symmetric Infinite Planes (Floor & Ceiling)
            // ----------------------------------------------------------------
            case DeformType::SymmetricPlanes: {
                const float abs_y = euler::abs(p.y());
                if (abs_y < 0.04f) {
                    return 0; // Horizon gap
                }
                uv = euler::vec2 <float>{(0.5f * p.x() / abs_y) * 32.0f + m_scroll.x(),
                                        (0.5f / abs_y) * 32.0f + m_scroll.y()};
                fog = euler::clamp(abs_y / 0.35f, 0.15f, 1.0f);
                break;
            }

            // ----------------------------------------------------------------
            // Mode 1: Logarithmic Swirl Tunnel
            // ----------------------------------------------------------------
            case DeformType::SwirlTunnel: {
                const float r = euler::length(p);
                if (r < 0.03f) {
                    return 0;
                }
                const float a = euler::atan2(p.y(), p.x()).value() + 0.15f * euler::sin(r * 8.0f - time() * 2.0f);
                const float s = 0.8f * euler::cos(6.0f * a);
                // The depth r + 0.2·s reaches 0 and below near the centre; held above a minimum
                // so small that u there is far past the texture's repeats but well within an int
                const float depth = euler::max(r + 0.2f * s, 1e-7f);
                // The depth along u, scrolled by the flight's v; two texture widths a turn along v,
                // so the texture meets itself across the angle's cut
                uv = euler::vec2 <float>{(0.85f / depth) * 28.0f + m_scroll.y(), (a / pi) * 64.0f + m_scroll.x()};
                fog = euler::clamp(r / 0.45f, 0.2f, 1.0f);
                break;
            }

            // ----------------------------------------------------------------
            // Mode 2: Concentric Harmonic Waves
            // ----------------------------------------------------------------
            case DeformType::ConcentricWaves: {
                const float r = euler::length(p);
                const float a = euler::atan2(p.y(), p.x()).value();
                uv = euler::vec2 <float>{(a / pi) * 32.0f + m_scroll.x(),
                                        (r + r * euler::sin(r * 10.0f - time() * 4.0f)) * 32.0f + m_scroll.y()};
                fog = 1.0f;
                break;
            }

            // ----------------------------------------------------------------
            // Mode 3: TV CRT Barrel Warp & Vignette
            // ----------------------------------------------------------------
            case DeformType::TvBarrelWarp:
            default: {
                // Each coordinate stretched by the square of the other
                const euler::vec2 <float> squares = p * p;
                const euler::vec2 <float> warped = p * euler::vec2 <float>{1.0f + squares.y() * 0.32f,
                                                                         1.0f + squares.x() * 0.42f};

                uv = (warped * 0.5f + 0.5f) * 64.0f + m_scroll;

                const float r2 = euler::length_squared(warped);
                fog = (r2 < 1.4f) ? (1.0f - r2 * 0.55f) : 0.0f;
                break;
            }
            }

            const int iu = static_cast <int>(euler::floor(uv.x())) & 63;
            const int iv = static_cast <int>(euler::floor(uv.y())) & 63;

            // Fogged inside the texel's bank of 64, a darker shade of its own colour; no light is black
            const std::uint8_t base_c = tex[iv * tex_size + iu];
            const int level = static_cast <int>(static_cast <float>(base_c & 0x3f) * fog);
            return fog > 0.0f ? static_cast <std::uint8_t>((base_c & 0xc0) + euler::clamp(level, 0, 63))
                              : std::uint8_t{0};
        });
    }
}

namespace {
const registration card{{
    .number = 47,
    .name = "Procedural UV Deformations",
    .summary = "Planes, swirls, waves and a CRT barrel",
    .original_file = "uvmapgen.h (P-J Turpeau & Iñigo Quílez)",
    .author = "Iñigo Quílez & Pierre-Jean Turpeau",
    .math_formula = "u = x / |y|; v = 1 / |y|; c = tex[(u + t) & 63, (v + t) & 63] · fog(y)",
    .description = "Canonical 2D procedural UV coordinate transformations: Dual Infinite Planes, Swirl Tunnel, Waves, "
                   "and CRT Barrel.",
    .controls_hint = "Space: Deformation Type | T: Texture | +/-: Fly Speed | Arrows: Pan/Tilt | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <uv_deformations_effect>();
    }}};
} // namespace

} // namespace demoscene
