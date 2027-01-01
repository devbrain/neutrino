#include "../gallery/effect_base.hh"
#include "../gallery/effects.hh"
#include "../geometry/obj_model.hh"
#include "../pictures/picture.hh"
#include "../screen/median_cut.hh"
#include "../screen/screen_effect.hh"
#include "../text/rom_glyphs.hh"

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

/**
 * @brief A textured 3D mask: dots, a wireframe, a texture shaded flat, Gouraud or Phong through a
 *        shade table, or an environment map, with a bump map on a key.
 *
 * The mask, 976 vertices and 1612 triangles, is turned and projected each frame, and its faces
 * that face the screen are filled far to near. The texture's 32 colours are each lit at 128
 * levels; a median cut picks 256 colours for all those shades, and a shade table holds the
 * nearest of them for each texel and level, so a shaded texel is one lookup. Flat and Gouraud
 * shading take the level from the cosine between a face's or a corner's normal and the light.
 * Phong shading and the environment maps look up a map at each corner's environment coordinates,
 * 128 + 90 times its turned normal's x and y over its length, where the corner faces on the
 * screen, stepped across the face: the small Phong map gives the level, and the metal and Phong
 * pictures give the colour, in their own palettes. The bump map moves where a pixel looks by its
 * slope.
 *
 * Port notes: a frame is drawn each retrace of a 60 Hz display, as the library waited for vsync;
 * the turn is the frame's time in radians on every axis. The keys are the program's, listed on
 * the screen until H: D, W, T, 1, 2, 3, M, P and O the modes, B the bump map, R the turning, I/K,
 * J/L and Z/X an axis each while held, which stops the turning, and comma and period the
 * distance.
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
    /// A texture mode on the median-cut palette: @p shade, the environment map @p environment_map,
    /// colour @p base_color and shade count @p shade_count.
    void texture_mode(shade_type shade, std::span <const std::uint8_t> environment_map, std::uint8_t base_color,
                      std::uint8_t shade_count);
    /// An environment mode: the map @p environment_map, the palette @p palette.
    void environment_mode(std::span <const std::uint8_t> environment_map, const dac_palette& palette);

    picture m_texture = decode_picture(assets::mask_texmap_256x256_pcx_data());
    picture m_environment_map = decode_picture(assets::mask_envmap_256x256_pcx_data());
    picture m_phong_map = decode_picture(assets::mask_phongmap_256x256_pcx_data());
    picture m_small_phong_map = decode_picture(assets::mask_miniphongmap_256x256_pcx_data());
    picture m_bump_map = decode_picture(assets::mask_bumpmap_256x256_pcx_data());
    dac_palette m_environment_map_palette = unscaled_dac_colors(m_environment_map.palette);
    dac_palette m_phong_map_palette = unscaled_dac_colors(m_phong_map.palette);
    median_cut_palette m_median_cut = make_median_cut_palette(
        std::span <const dac_color>(unscaled_dac_colors(m_texture.palette)).first(32));
    obj_model m_model = obj_model::load(assets::mask_obj_data(), 1);

    poly_type m_drawing = poly_type::texture;
    shade_type m_shading = shade_type::table;
    std::span <const std::uint8_t> m_environment_map_used;    ///< none at first
    std::span <const std::uint8_t> m_bump_map_used;
    std::uint8_t m_base_color = 64;
    std::uint8_t m_shade_count = 0;
    bool m_bump_mapping = false;
    bool m_rotate = true;
    bool m_show_keys = true;
    radian_angles m_angles{145, 90, 90};
    float m_distance = 0.5f;

    std::array <bool, pressed_keys> m_pressed{};     ///< pressed since the last frame
    std::array <bool, held_keys> m_held{};           ///< held at the last update
};

mask_effect::mask_effect()
    : screen_effect(window_320x240, frame_start::clear) {
    screen().set_palette(0, m_median_cut.palette);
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

void mask_effect::texture_mode(shade_type shade, std::span <const std::uint8_t> environment_map,
                               std::uint8_t base_color, std::uint8_t shade_count) {
    m_drawing = poly_type::texture;
    m_shading = shade;
    m_environment_map_used = environment_map;
    m_base_color = base_color;
    m_shade_count = shade_count;
    screen().set_palette(0, m_median_cut.palette);
}

void mask_effect::environment_mode(std::span <const std::uint8_t> environment_map,
                                   const dac_palette& palette) {
    m_drawing = poly_type::environment;
    m_environment_map_used = environment_map;
    m_base_color = 128;
    m_shade_count = 90;
    screen().set_palette(0, palette);
}

void mask_effect::frame() {
    const double seconds = seconds_since_last_frame(time());
    const std::array <bool, pressed_keys> key = m_pressed;
    m_pressed = {};
    if (key[h]) {
        m_show_keys = !m_show_keys;
    }
    if (key[r]) {
        m_rotate = !m_rotate;
    }
    if (key[b]) {
        m_bump_mapping = !m_bump_mapping;
        m_bump_map_used = std::span <const std::uint8_t>(m_bump_map.pixels);
        if (!m_bump_mapping) {
            m_bump_map_used = {};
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
        texture_mode(shade_type::environment, m_small_phong_map.pixels, 128, 90);
    }
    if (key[d]) {
        texture_mode(shade_type::none, {}, 255, 0);
        m_drawing = poly_type::dot;
    }
    if (key[w]) {
        texture_mode(shade_type::none, {}, 255, 0);
        m_drawing = poly_type::wireframe;
    }
    if (key[p]) {
        environment_mode(m_phong_map.pixels, m_phong_map_palette);
    }
    if (key[o]) {
        environment_mode(m_small_phong_map.pixels, m_phong_map_palette);
    }
    if (key[m]) {
        environment_mode(m_environment_map.pixels, m_environment_map_palette);
    }
    m_model.base_color = m_base_color;
    m_model.shade_count = m_shade_count;

    // The angles and the distance are floats that the frame's double time is added to
    const auto turned = [](float angle, double by) { return static_cast <float>(angle + by); };
    if (m_rotate) {
        m_angles.advance(seconds, 1);
    }
    const std::array <std::pair <float*, double>, held_keys> moves{{{&m_angles.x, seconds}, {&m_angles.x, -seconds},
                                                                    {&m_angles.y, seconds}, {&m_angles.y, -seconds},
                                                                    {&m_angles.z, seconds}, {&m_angles.z, -seconds},
                                                                    {&m_distance, seconds},
                                                                    {&m_distance, -seconds}}};
    for (std::size_t n = 0; n < moves.size(); ++n) {
        if (m_held[n]) {
            if (n != comma && n != period) {
                m_rotate = false;
            }
            *moves[n].first = turned(*moves[n].first, moves[n].second);
        }
    }

    m_model.rotate(m_angles);
    m_model.project(m_distance, screen().centre());
    const std::span <std::uint8_t> pixels = screen().pixels();
    const std::span <const std::uint8_t> texture = m_texture.pixels;
    switch (m_drawing) {
        case poly_type::dot:
            m_model.render_dots(pixels);
            break;
        case poly_type::wireframe:
            m_model.render_wireframe(pixels);
            break;
        case poly_type::texture:
            switch (m_shading) {
                case shade_type::none:
                    m_model.render_texture(pixels, texture);
                    break;
                case shade_type::table:
                    m_model.render_texture_table(pixels, texture, m_environment_map_used, m_median_cut.shade_table);
                    break;
                case shade_type::flat:
                    m_model.render_texture_flat_shaded(pixels, texture, m_environment_map_used,
                                                       m_median_cut.shade_table);
                    break;
                case shade_type::gouraud:
                    m_model.render_texture_gouraud(pixels, texture, m_median_cut.shade_table);
                    break;
                case shade_type::environment:
                    m_model.render_texture_environment(pixels, texture, m_environment_map_used, m_bump_map_used,
                                                       m_median_cut.shade_table);
                    break;
            }
            break;
        case poly_type::environment:
            m_model.render_environment(pixels, m_environment_map_used, m_bump_map_used);
            break;
    }

    if (m_show_keys) {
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
            for_each_text_pixel(font, line, {0, y}, [this](int px, int py) { screen().draw_point(px, py, 255); });
        }
    }
}

const registration card{{
    .number = 57,
    .name = "Mask",
    .summary = "A 3D mask from dots to bump maps",
    .original_file = "maskdemo.cpp (retro-demoeffects)",
    .author = "Johan Gardhage",
    .math_formula = "shade(texel, s) = nearest of 256 median-cut colours to phong(texel, (127 - s)/128 · π/2); "
                    "(e, w) = base_color + shade_count · (n'x, n'y)/|n|",
    .description = "A 1612-triangle mask in RETRO's pipeline: dots, wireframe, texture mapping shaded flat, "
                   "Gouraud or Phong through a median-cut shade table, metal or Phong environment maps, bump maps.",
    .controls_hint = "D/W/T/1/2/3/M/P/O: Modes, B: Bump Map, R: Rotate, I/K, J/L, Z/X: Turn, ,/.: Distance, "
                     "H: Help",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <mask_effect>();
    }}};

} // namespace

} // namespace demoscene
