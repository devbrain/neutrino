#include "environment_maps.hh"
#include "../../geometry/fixed_math.hh"
#include "../../geometry/vollmer_object.hh"
#include "../../raster/vollmer_spans.hh"
#include "../../runtime/turbo_pascal_real.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include "BOINGTOR_666.hh"
#include "CUBOID_666.hh"
#include "FACE_666.hh"
#include "TEXTURE_002.hh"
#include "TOR4_666.hh"
#include "VDOPC_666.hh"
#include "X_666.hh"
#include "Y_666.hh"
#include "_128X256_RAW.hh"

#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr int angles = 512;                 // the sine table's angles a turn
constexpr std::size_t map_bytes = 65536;    // a segment: the maps and the shade table
constexpr std::size_t row_bytes = 256;
constexpr int textures = 10;                // the texture's values, 118 to 127 in the file
constexpr int texture_base = 118;
constexpr int shades = 128;                 // the environment's values
constexpr int objects = 8;                  // Boingtor, the cube and the other six .666 files

/// The shade table, PalConv, as the program works it out in Reals: a texel's value t and the
/// environment's v make Round(28t · v/355) halved for v to 100, and for v from 101
/// Round(28t · v/(355 − (v − 101)/0.26) + (v − 101)/1.6875 + (v − 101)/27 · (9 − t) · 4) halved,
/// or 63 from 127.
[[nodiscard]] std::vector <std::uint8_t> make_shades() {
    namespace tp = turbo_pascal;
    const double point_26 = tp::software_real(0.26);
    std::vector <std::uint8_t> table(map_bytes);
    for (int t = 0; t < textures; ++t) {
        for (int v = 0; v < shades; ++v) {
            std::uint8_t shade = 0;
            if (v <= 100) {
                const long r = std::lround(tp::software_product(t * 28, tp::software_ratio(v, 355)));
                shade = static_cast <std::uint8_t>(r > 0 ? r >> 1 : 0);
            } else {
                const double over = tp::software_sum(355, -tp::software_ratio(v - 101, point_26));
                const double first = tp::software_product(t * 28, tp::software_ratio(v, over));
                const double second = tp::software_ratio(v - 101, 1.6875);
                const double third =
                    tp::software_product(tp::software_product(tp::software_ratio(v - 101, 27), 9 - t), 4);
                const long r = std::lround(tp::software_sum(tp::software_sum(first, second), third));
                shade = static_cast <std::uint8_t>(r < 127 ? r >> 1 : 63);
            }
            table[static_cast <std::size_t>(t) * row_bytes + static_cast <std::size_t>(v)] = shade;
        }
    }
    return table;
}

/// Read4096: TEXTURE.002's first 2047 bytes, less 118, each doubled across, 64 a row, the rows
/// 256 bytes apart; after each row the loop copies its left half down the next five rows, then
/// reads the next into the fourth of them, so each row of the file shows on four. The last copies
/// go past the segment's end and wrap to its start, so the map's first two rows become its last.
[[nodiscard]] std::vector <std::uint8_t> make_texture(std::span <const std::uint8_t> file) {
    std::vector <std::uint8_t> map(map_bytes);
    if (file.size() < 4096) {
        throw std::runtime_error("textured_objects: TEXTURE.002 is short");
    }
    const std::size_t last = file.size() - 1;
    std::size_t c = 1;
    std::size_t read = 0;
    for (std::size_t row = 0; row < 256; row += 4) {
        for (std::size_t column = 0; c < last && column <= 127; column += 2, c += 2) {
            const auto texel = static_cast <std::uint8_t>(file[read++] - texture_base);
            map[row * row_bytes + column] = texel;
            map[row * row_bytes + column + 1] = texel;
        }
        for (std::size_t from = row; from <= row + 4; ++from) {
            std::copy_n(map.begin() + static_cast <std::ptrdiff_t>(from % 256 * row_bytes), 128,
                        map.begin() + static_cast <std::ptrdiff_t>((from + 1) % 256 * row_bytes));
        }
    }
    return map;
}

/**
 * @brief TEX by Daniel Vollmer (1996): an object turning, environment- and texture-mapped over a
 *        depth buffer.
 *
 * Each pass, in mode 13h on a buffer copied to the screen, the program clears the buffer, and the
 * depth buffer to 127, takes its angle a a 512th of a turn on and turns the object by a about x,
 * 2a about y and −a about z, from tables of 65535 times each 512th's sine and cosine, worked out
 * in Turbo Pascal's software Reals and rounded. Its engine turns each point, its normal and each
 * face's normal in 16.16 fixed point, each product bits 16 to 47 of the 64-bit one; a point shows
 * at (160, 100) plus 128 times its x and y over its z + 40, rounded toward 0, its depth z/64. Each
 * face whose turned normal's z is under a fifth is filled a row at a time over the depth buffer:
 * its edges set each row's span with its depth, its place in the texture along fixed corners of
 * it, and its place in the environment, (n + 1) · 16384 for each corner's turned normal n; a pixel
 * nearer than the buffer holds takes the shade of the texel's value and the environment's from a
 * table of Reals, then its depth (vollmer_spans). The texture is TEXTURE.002's first 32 rows, each
 * texel 2 pixels wide and 4 high, the environment the left half of 128X256.RAW. The points'
 * normals are their faces' averaged; a face's normal is the cross product of its first corners.
 *
 * The program asked at its start, in text mode, for an object, then whether to show it twice and
 * in two colours, which change nothing in it; here it starts as after Return, N and N, with the
 * torus BOINGTOR, and O takes the next object, starting the program again with it as that answer
 * would: the cube, then CUBOID, FACE, TOR4, VDOPC, X and Y, then BOINGTOR again. It ran as fast
 * as it could; here a pass takes a retrace. It ran until Esc and then wrote how fast it had run;
 * here it runs until the card is left.
 */
class textured_objects final : public screen_effect {
public:
    textured_objects();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "X = 160 + 128x/(z + 40), Y = 100 + 128y/(z + 40); environment at (n + 1)·16384; colour = "
               "shade[texel][environment], nearest first by the depth buffer";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "TEX: an object turning, its faces texture-mapped and lit from an environment map, over a depth "
               "buffer; O takes the next object.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    /// The program from its start with object @p number: its angle 0.
    void start(int number);
    [[nodiscard]] fixed_angle angle(int a) const;

    std::array <std::int32_t, 2 * angles - 1> m_sin{};  // sint[-511..511]
    std::array <std::int32_t, 2 * angles - 1> m_cos{};  // cost
    std::vector <std::uint8_t> m_shades;                // PalConv
    // EnvTex: 128X256.RAW in its first 32768 bytes; a turned normal whose y is outside −65535 to
    // 65536 reads the rest, which the program never set, as X and Y do three pixels a cycle: 0
    // here, as in its reference runs
    std::vector <std::uint8_t> m_environment;
    std::vector <std::uint8_t> m_texture;               // TexMap
    std::vector <std::int8_t> m_depth;                  // ZBuffer
    vollmer_object m_object;
    vollmer_spans m_spans;
    int m_number = 0;                                   // the object: 0 Boingtor, 1 the cube, ...
    int m_angle = 0;                                    // AngleX
};

textured_objects::textured_objects()
    : screen_effect(mode_13h),
      m_shades(make_shades()),
      m_environment(map_bytes),
      m_texture(make_texture(assets::TEXTURE_002_data())),
      m_depth(screen_pixel_count) {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    for (int k = -(angles - 1); k < angles; ++k) {
        const double a = tp::software_ratio(tp::software_product(k, pi), angles / 2);
        const auto i = static_cast <std::size_t>(k + angles - 1);
        m_sin[i] = static_cast <std::int32_t>(std::lround(tp::software_product(65535, tp::software_sin(a))));
        m_cos[i] = static_cast <std::int32_t>(std::lround(tp::software_product(65535, tp::software_cos(a))));
    }
    const std::span <const std::uint8_t> environment = assets::_128X256_RAW_data();
    if (environment.size() != 2 * 16384) {
        throw std::runtime_error("textured_objects: 128X256.RAW is not 32768 bytes");
    }
    std::ranges::copy(environment, m_environment.begin());
    for (int c = 0; c <= 100; ++c) {
        screen().set_palette_color(c, dac_color(c / 10, c / 15, c / 3));
        screen().set_palette_color(c + 128, dac_color(c / 3, c / 15, c / 3));
    }
    for (int c = 0; c <= 26; ++c) {
        screen().set_palette_color(c + 101, dac_color(7 + c * 2, 10 + c * 2, 33 + c));
        screen().set_palette_color(c + 229, dac_color(33 + c, 7 + c * 2, 33 + c));
    }
    start(0);
}

void textured_objects::start(int number) {
    m_number = number;
    switch (number) {
        case 0:
            m_object = read_vollmer_object(assets::BOINGTOR_666_data());
            break;
        case 1:
            m_object = vollmer_cube();
            break;
        default: {
            const std::array <std::span <const std::uint8_t>, objects - 2> files{
                assets::CUBOID_666_data(), assets::FACE_666_data(), assets::TOR4_666_data(),
                assets::VDOPC_666_data(), assets::X_666_data(), assets::Y_666_data()};
            m_object = read_vollmer_object(files.at(static_cast <std::size_t>(number - 2)));
            break;
        }
    }
    m_angle = 0;
}

fixed_angle textured_objects::angle(int a) const {
    const auto i = static_cast <std::size_t>(a + angles - 1);
    return {m_sin.at(i), m_cos.at(i)};
}

void textured_objects::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::o)) {
        start((m_number + 1) % objects);
    }
}

void textured_objects::frame() {
    const std::span <std::uint8_t> page = screen().pixels();
    std::ranges::fill(page, std::uint8_t{0});
    std::ranges::fill(m_depth, std::int8_t{127});
    m_angle = (m_angle + 1) % angles;
    rotate_vollmer_object(m_object, fixed_turn(angle(m_angle), angle(2 * m_angle % angles), angle(-m_angle)));
    project_vollmer_object(m_object, {});
    m_spans.draw(m_object, page, m_depth, {m_environment, m_texture, m_shades}, 0);
}

} // namespace

std::unique_ptr <effect_base> make_textured_objects() {
    return std::make_unique <textured_objects>();
}

} // namespace demoscene
