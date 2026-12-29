#include "../gallery/effect_base.hh"
#include "../gallery/effects.hh"
#include "../screen/retro_color.hh"
#include "../raster/retro_gfx.hh"
#include "../text/rom_glyphs.hh"
#include "../assets/retro_image.hh"
#include "../geometry/retro_model.hh"
#include "../screen/screen_effect.hh"

#include "mask_bumpmap_256x256_pcx.hh"
#include "mask_envmap_256x256_pcx.hh"
#include "mask_miniphongmap_256x256_pcx.hh"
#include "mask_obj.hh"
#include "mask_phongmap_256x256_pcx.hh"
#include "mask_texmap_256x256_pcx.hh"

#include <neutrino/input/input_snapshot.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

namespace demoscene {

namespace {

/// A span of the embedded file @p data as the text it holds.
std::string_view text_of(std::span <const std::uint8_t> data) {
    return {reinterpret_cast <const char*>(data.data()), data.size()};
}

/**
 * @brief maskdemo by Johan Gardhage (retro-demoeffects): a mask of 976 vertices and 1612
 *        triangles turning in RETRO's pipeline, drawn as dots, as a wireframe, texture mapped
 *        with flat, Gouraud or Phong shading, or environment mapped, a bump map on a key.
 *
 * Its 32-colour texture is lit 128 ways, and a median cut picks the 256 colours nearest all
 * of them (retro_color); a shade table gives the texel and shade their colour. The Phong
 * shading looks its shade up in a small Phong map where each corner's normal faces; the
 * environment maps are a metal one and a Phong one in their own palettes, and the bump map
 * moves where a pixel looks by its slope. The keys are the program's, its help text on until
 * H. A frame a retrace of a 60 Hz display, as the library waits for vsync; the turning is the
 * frame's time in radians on each axis, the turn keys turning one axis as long as they are
 * held. The model's faces have no colour of their own: the library leaves them as its
 * allocation left them, which glibc's allocator gives zeroed for one so large.
 */
class mask_effect final : public screen_effect {
public:
    mask_effect();

private:
    enum class poly_type { dot, wireframe, texture, environment };
    enum class shade_type { none, table, flat, gouraud, environment };
    // The keys the program reads as pressed, in the order it reads them
    enum pressed_key : std::size_t { h, r, b, t, one, two, three, d, w, p, o, m, pressed_keys };
    // The keys it reads as held
    enum held_key : std::size_t { i, k, x, z, j, l, comma, period, held_keys };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void set_6bit_palette(const std::array <retro_color::rgb, 256>& palette);
    /// A texture mode on the optimal palette: @p shade, the environment map @p envmap, colour
    /// @p color and intensity @p intensity.
    void texture_mode(shade_type shade, std::span <const std::uint8_t> envmap, std::uint8_t color,
                      std::uint8_t intensity);
    /// An environment mode: the map @p envmap, the palette @p palette.
    void environment_mode(std::span <const std::uint8_t> envmap, const std::array <retro_color::rgb, 256>& palette);

    retro_image m_texmap = load_retro_image(assets::mask_texmap_256x256_pcx_data());
    retro_image m_envmap = load_retro_image(assets::mask_envmap_256x256_pcx_data());
    retro_image m_phongmap = load_retro_image(assets::mask_phongmap_256x256_pcx_data());
    retro_image m_miniphongmap = load_retro_image(assets::mask_miniphongmap_256x256_pcx_data());
    retro_image m_bumpmap = load_retro_image(assets::mask_bumpmap_256x256_pcx_data());
    retro_color::optimal_palette m_optimal =
        retro_color::make_optimal_palette(std::span(m_texmap.palette).first(32));
    retro_model m_model = retro_model::load(text_of(assets::mask_obj_data()), 1);

    poly_type m_rendertype = poly_type::texture;
    shade_type m_shadertype = shade_type::table;
    std::span <const std::uint8_t> m_envmap_used;    ///< none at first
    std::span <const std::uint8_t> m_bumpmap_used;
    std::uint8_t m_color = 64;
    std::uint8_t m_colorintensity = 0;
    bool m_bumpmapping = false;
    bool m_rotate = true;
    bool m_usage = true;
    float m_ax = 145;
    float m_ay = 90;
    float m_az = 90;
    float m_distance = 0.5f;

    std::array <bool, pressed_keys> m_pressed{};     ///< pressed since the last frame
    std::array <bool, held_keys> m_held{};           ///< held at the last update
};

mask_effect::mask_effect()
    : screen_effect(retro_320x240, frame_start::clear) {
    set_6bit_palette(m_optimal.palette);
    m_model.set_light_source(0, 0, -1);
}

void mask_effect::keys(const neutrino::input_snapshot& in) {
    static constexpr std::array <neutrino::key, pressed_keys> pressed{
        neutrino::key::h, neutrino::key::r, neutrino::key::b, neutrino::key::t, neutrino::key::num_1,
        neutrino::key::num_2, neutrino::key::num_3, neutrino::key::d, neutrino::key::w, neutrino::key::p,
        neutrino::key::o, neutrino::key::m};
    static constexpr std::array <neutrino::key, held_keys> held{
        neutrino::key::i, neutrino::key::k, neutrino::key::x, neutrino::key::z, neutrino::key::j, neutrino::key::l,
        neutrino::key::comma, neutrino::key::period};
    for (std::size_t n = 0; n < pressed.size(); ++n) {
        m_pressed[n] = m_pressed[n] || in.pressed(pressed[n]);
    }
    for (std::size_t n = 0; n < held.size(); ++n) {
        m_held[n] = in.held(held[n]);
    }
}

void mask_effect::set_6bit_palette(const std::array <retro_color::rgb, 256>& palette) {
    for (std::size_t n = 0; n < palette.size(); ++n) {
        const retro_color::rgb& c = palette[n];
        screen().set_palette_color(static_cast <int>(n), dac_color(c.r, c.g, c.b));
    }
}

void mask_effect::texture_mode(shade_type shade, std::span <const std::uint8_t> envmap, std::uint8_t color,
                               std::uint8_t intensity) {
    m_rendertype = poly_type::texture;
    m_shadertype = shade;
    m_envmap_used = envmap;
    m_color = color;
    m_colorintensity = intensity;
    set_6bit_palette(m_optimal.palette);
}

void mask_effect::environment_mode(std::span <const std::uint8_t> envmap,
                                   const std::array <retro_color::rgb, 256>& palette) {
    m_rendertype = poly_type::environment;
    m_envmap_used = envmap;
    m_color = 128;
    m_colorintensity = 90;
    set_6bit_palette(palette);
}

void mask_effect::frame() {
    const double deltatime = retro_deltatime(time());
    const std::array <bool, pressed_keys> key = m_pressed;
    m_pressed = {};
    if (key[h]) {
        m_usage = !m_usage;
    }
    if (key[r]) {
        m_rotate = !m_rotate;
    }
    if (key[b]) {
        m_bumpmapping = !m_bumpmapping;
        m_bumpmap_used = std::span <const std::uint8_t>(m_bumpmap.data);
        if (!m_bumpmapping) {
            m_bumpmap_used = {};
        }
    }
    if (key[t]) {
        texture_mode(shade_type::table, {}, 64, 0);
    }
    if (key[one]) {
        texture_mode(shade_type::flat, {}, 0, 0);
    }
    if (key[two]) {
        texture_mode(shade_type::gouraud, {}, 0, 128);
    }
    if (key[three]) {
        texture_mode(shade_type::environment, m_miniphongmap.data, 128, 90);
    }
    if (key[d]) {
        texture_mode(shade_type::none, {}, 255, 0);
        m_rendertype = poly_type::dot;
    }
    if (key[w]) {
        texture_mode(shade_type::none, {}, 255, 0);
        m_rendertype = poly_type::wireframe;
    }
    if (key[p]) {
        environment_mode(m_phongmap.data, m_phongmap.palette);
    }
    if (key[o]) {
        environment_mode(m_miniphongmap.data, m_phongmap.palette);
    }
    if (key[m]) {
        environment_mode(m_envmap.data, m_envmap.palette);
    }
    m_model.c = m_color;
    m_model.cintensity = m_colorintensity;

    // The angles and the distance are floats that the frame's double time is added to
    const auto turned = [](float angle, double by) { return static_cast <float>(angle + by); };
    if (m_rotate) {
        m_ax = turned(m_ax, deltatime);
        m_ay = turned(m_ay, deltatime);
        m_az = turned(m_az, deltatime);
    }
    const std::array <std::pair <float*, double>, held_keys> moves{{{&m_ax, deltatime}, {&m_ax, -deltatime},
                                                                    {&m_ay, deltatime}, {&m_ay, -deltatime},
                                                                    {&m_az, deltatime}, {&m_az, -deltatime},
                                                                    {&m_distance, deltatime},
                                                                    {&m_distance, -deltatime}}};
    for (std::size_t n = 0; n < moves.size(); ++n) {
        if (m_held[n]) {
            if (n != comma && n != period) {
                m_rotate = false;
            }
            *moves[n].first = turned(*moves[n].first, moves[n].second);
        }
    }

    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project(m_distance);
    const std::span <std::uint8_t> pixels = screen().pixels();
    const std::span <const std::uint8_t> texmap = m_texmap.data;
    switch (m_rendertype) {
        case poly_type::dot:
            m_model.render_dots(pixels);
            break;
        case poly_type::wireframe:
            m_model.render_wireframe(pixels);
            break;
        case poly_type::texture:
            switch (m_shadertype) {
                case shade_type::none:
                    m_model.render_texture(pixels, texmap);
                    break;
                case shade_type::table:
                    m_model.render_texture_table(pixels, texmap, m_envmap_used, m_optimal.shadetable);
                    break;
                case shade_type::flat:
                    m_model.render_texture_flat_shaded(pixels, texmap, m_envmap_used, m_optimal.shadetable);
                    break;
                case shade_type::gouraud:
                    m_model.render_texture_gouraud(pixels, texmap, m_optimal.shadetable);
                    break;
                case shade_type::environment:
                    m_model.render_texture_environment(pixels, texmap, m_envmap_used, m_bumpmap_used,
                                                       m_optimal.shadetable);
                    break;
            }
            break;
        case poly_type::environment:
            m_model.render_environment(pixels, m_envmap_used, m_bumpmap_used);
            break;
    }

    if (m_usage) {
        static constexpr std::array <std::pair <std::string_view, int>, 16> usage{{
            {"Runtime controls:", 10},
            {"r to toggle rotation", 30},
            {", and . to change object distance", 40},
            {"i and k to change x rotation", 50},
            {"j and l to change y rotation", 60},
            {"z and x to change z rotation", 70},
            {"d to use dots", 90},
            {"w to use wireframe", 100},
            {"t to use texture mapping", 110},
            {"1 to use flat shaded texture mapping", 120},
            {"2 to use gouraud shaded texture mapping", 130},
            {"3 to use phong shaded texture mapping", 140},
            {"m to use metal environment mapping", 150},
            {"p to use phong environment mapping", 160},
            {"b to toggle bumpmapping", 170},
            {"h to toggle this help screen", 190},
        }};
        // RETRO's font is the BIOS's 8x8 one, its rows bit-reversed, but for '!', '"' and DEL,
        // which the help does not use
        const rom_glyphs font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        for (const auto& [line, y] : usage) {
            for_each_text_pixel(font, line, {0, y}, [&](int px, int py) {
                retro_gfx::put_pixel(pixels, px, py, 255);
            });
        }
    }
}

const registration card{{
    .number = 57,
    .name = "Mask",
    .original_file = "maskdemo.cpp (retro-demoeffects)",
    .author = "Johan Gardhage",
    .math_formula = "shade(texel, s) = nearest of 256 median-cut colours to phong(texel, (127 - s)/128 · π/2); "
                    "(e, w) = c + cintensity · (n'x, n'y)/|n|",
    .description = "A 1612-triangle mask in RETRO's pipeline: dots, wireframe, texture mapping shaded flat, "
                   "Gouraud or Phong through a median-cut shade table, metal or Phong environment maps, bump maps.",
    .controls_hint = "D/W/T/1/2/3/M/P/O: Modes, B: Bump Map, R: Rotate, I/K, J/L, Z/X: Turn, ,/.: Distance, "
                     "H: Help",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<mask_effect>();
    }}};

} // namespace

} // namespace demoscene
