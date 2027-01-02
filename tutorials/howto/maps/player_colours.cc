//
// Neutrino How-to Recipe 36: Colour Pictures by Player
//
// Four players' cities and shields, coloured three ways, a row each. Top: the whole picture
// tinted, right for the shield and wrong for the city, whose stone takes the colour too.
// Middle: the stone drawn as it is, then a mask of the team parts tinted over it. Bottom: each
// player's own variant of the city, the same palette indices with that player's palette.
//
// A game decodes its pictures from its indexed sheets; here the city and the shield are drawn
// in code, a character a pixel, at the end of this file.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {
    struct player {
        neutrino::color tint;                     // for the tinted pictures
        std::array <neutrino::color, 3> ramp;     // for the palette variants: dark, middle, light
    };

    constexpr std::array <player, 4> players{{
        {{230, 60, 50, 255}, {{{110, 20, 24, 255}, {186, 40, 40, 255}, {240, 104, 84, 255}}}},
        {{70, 120, 240, 255}, {{{20, 40, 120, 255}, {44, 86, 204, 255}, {110, 160, 244, 255}}}},
        {{250, 210, 60, 255}, {{{140, 90, 10, 255}, {214, 164, 30, 255}, {252, 226, 100, 255}}}},
        {{48, 48, 56, 255}, {{{26, 26, 32, 255}, {60, 60, 72, 255}, {112, 112, 128, 255}}}},
    }};

    // The game's pictures: the city in grey, its base, its mask, then the shield; and the
    // city's 32 x 32 palette indices. A game decodes them from its indexed sheet; here they
    // are drawn in code, at the end of this file.
    [[nodiscard]] neutrino::image_atlas unit_pictures();
    [[nodiscard]] std::vector <std::uint8_t> city_indices();

    // The colours every player's city shares: the transparent index 0, then the stone.
    constexpr std::array <neutrino::color, 5> stone{{
        {0, 0, 0}, {24, 20, 22}, {96, 96, 104}, {146, 146, 154}, {188, 188, 196},
    }};

    // Each player's city, from the same palette indices with that player's palette: one atlas,
    // picture p for player p.
    [[nodiscard]] neutrino::image_atlas city_variants(std::span <const std::uint8_t> indices) {
        neutrino::image_bank bank;
        for (std::size_t p = 0; p < players.size(); ++p) {
            // The shared colours, then the player's ramp at indices 5, 6 and 7, then the wood.
            neutrino::palette_builder colours(9);
            colours.set(0, stone);
            colours.set(5, players[p].ramp);
            colours.set(8, neutrino::color{80, 52, 30});
            const neutrino::palette pal = std::move(colours).build();

            neutrino::indexed_image_builder b(neutrino::dim{32, 32}, pal, 0);   // index 0 is transparent
            for (int y = 0; y < 32; ++y) {
                for (int x = 0; x < 32; ++x) {
                    b.set(x, y, indices[static_cast <std::size_t>(y * 32 + x)]);
                }
            }
            bank.entries.push_back({std::move(b).build(), static_cast <std::uint32_t>(p)});
        }
        return neutrino::build_atlas(bank, neutrino::pixel_format::RGBA8888);   // RGBA pages: one palette each
    }

    class player_colours_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{60, 110, 56, 255});
                for (int p = 0; p < 4; ++p) {
                    const neutrino::color tint = players[static_cast <std::size_t>(p)].tint;
                    const int x = 200 + p * 110;

                    // 1. The whole picture tinted: right for a shield, wrong for a city's stone.
                    neutrino::draw_picture(neutrino::point{x, 40}, m_pictures.address(shield),
                                           {.scale = 2.0f, .tint = tint});
                    neutrino::draw_picture(neutrino::point{x + 36, 24}, m_pictures.address(city_grey),
                                           {.scale = 2.0f, .tint = tint});

                    // 2. The stone as it is, then the team parts tinted over it.
                    neutrino::draw_picture(neutrino::point{x + 36, 124}, m_pictures.address(city_base),
                                           {.scale = 2.0f});
                    neutrino::draw_picture(neutrino::point{x + 36, 124}, m_pictures.address(city_mask),
                                           {.scale = 2.0f, .tint = tint});

                    // 3. The player's own variant: one picture, any colours.
                    neutrino::draw_picture(neutrino::point{x + 36, 224}, m_cities.address(static_cast <std::size_t>(p)),
                                           {.scale = 2.0f});
                }
                draw_labels();
            }

        private:
            enum picture : std::size_t { city_grey, city_base, city_mask, shield };

            void draw_labels() const {
                neutrino::draw_text(neutrino::point{16, 52}, "tint the\nwhole picture", m_font);
                neutrino::draw_text(neutrino::point{16, 152}, "base, then\ntinted mask", m_font);
                neutrino::draw_text(neutrino::point{16, 252}, "palette\nvariant", m_font);
            }

            neutrino::atlas m_pictures = neutrino::atlas::create(unit_pictures(), neutrino::atlas_texture_format::rgba,
                                                                 neutrino::texture_filter::nearest, unit_pictures);
            neutrino::atlas m_cities = neutrino::atlas::create(city_variants(city_indices()),
                                                               neutrino::atlas_texture_format::rgba,
                                                               neutrino::texture_filter::nearest,
                                                               [] { return city_variants(city_indices()); });
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    // The pictures, a character a pixel; a character's place in art_key is its palette index:
    // . transparent, # the outline, - = o the stone from dark to light, 1 2 3 the team colour
    // from dark to light, w the wooden door.
    constexpr std::string_view art_key = ".#-=o123w";

    constexpr std::array <std::string_view, 32> city_art{{
        "................................",
        "................................",
        ".....#3333...............#3333..",
        ".....#2222...............#2222..",
        ".....#2222...............#2222..",
        ".....#1111...............#1111..",
        ".....#.........11........#......",
        "..####.###....1321....####.###..",
        "..#==#.#=#...133221...#==#.#=#..",
        "..#==#.#=#..13332221..#==#.#=#..",
        "..#=-=#=-#.1333322221.#=-=#=-#..",
        "..#=-===-=133333222221o=-===-#..",
        "..#=-===-13333332222221=-===-#..",
        "..#------13333332222221------#..",
        "..#==#-==13333332222221==#-==#..",
        "..#==#-==11111111111111==#-==#..",
        "..#==#-===o=-===-===-=o==#-==#..",
        "..#-------o=-===-===-=o------#..",
        "..#=-===-=o=-===-===-=o=-===-#..",
        "..#=-===-=o-----------o=-===-#..",
        "..#=-===-=o===-===-===o=-===-#..",
        "..#-------o===-===-===o------#..",
        "..#===-===o===-===-===o===-==#..",
        "..#===-===o-----------o===-==#..",
        "..#===-===o=-=####==-=o===-==#..",
        "..#-------o=-#wwww#=-=o------#..",
        "..#=-===-=o=-#wwww#=-=o=-===-#..",
        "..#=-===-=o--#wwww#---o=-===-#..",
        "..#=-===-=o==#wwww#===o=-===-#..",
        "..#-------o==#wwww#===o------#..",
        "..#===-===o==#wwww#===o===-==#..",
        "..############wwww############..",
    }};

    constexpr std::array <std::string_view, 16> shield_art{{
        "##############",
        "#oooooo======#",
        "#ooooo33=====#",
        "#ooooo33=====#",
        "#o3333333333=#",
        "#o3333333333=#",
        "#ooooo33=====#",
        "#ooooo33=====#",
        "#ooooo33=====#",
        ".#oooo33====#.",
        ".#oooo33====#.",
        "..#ooo33===#..",
        "...#oo33==#...",
        "....#o33=#....",
        ".....#33#.....",
        "......##......",
    }};

    // The palette indices of a picture drawn in characters, row by row.
    [[nodiscard]] std::vector <std::uint8_t> indices_of(std::span <const std::string_view> art) {
        std::vector <std::uint8_t> indices;
        for (const std::string_view row : art) {
            for (const char pixel : row) {
                indices.push_back(static_cast <std::uint8_t>(art_key.find(pixel)));
            }
        }
        return indices;
    }

    std::vector <std::uint8_t> city_indices() {
        return indices_of(city_art);
    }

    // What a grey picture keeps: everything, all but the team parts, or the team parts only.
    enum class parts { all, base, mask };

    // A picture of @p indices, @p size large, with the team colour in greys, so that a tint
    // colours it; the team colour is indices 5 to 7.
    [[nodiscard]] neutrino::image grey_picture(std::span <const std::uint8_t> indices, neutrino::dim size, parts kept) {
        neutrino::palette_builder colours(9);
        colours.set(0, stone);
        colours.set(5, std::array <neutrino::color, 3>{{{112, 112, 120}, {184, 184, 192}, {244, 244, 250}}});
        colours.set(8, neutrino::color{80, 52, 30});
        const neutrino::palette pal = std::move(colours).build();

        neutrino::indexed_image_builder b(size, pal, 0);   // index 0 is transparent
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                const std::uint8_t index = indices[static_cast <std::size_t>(y * size.width + x)];
                const bool team = index >= 5 && index <= 7;
                bool keep = true;
                if (kept == parts::base) {
                    keep = !team;
                } else if (kept == parts::mask) {
                    keep = team;
                }
                b.set(x, y, keep ? index : std::uint8_t{0});
            }
        }
        return std::move(b).build();
    }

    neutrino::image_atlas unit_pictures() {
        const std::vector <std::uint8_t> city = city_indices();
        const std::vector <std::uint8_t> shield = indices_of(shield_art);
        neutrino::image_bank bank;
        bank.entries.push_back({grey_picture(city, neutrino::dim{32, 32}, parts::all), 0});
        bank.entries.push_back({grey_picture(city, neutrino::dim{32, 32}, parts::base), 1});
        bank.entries.push_back({grey_picture(city, neutrino::dim{32, 32}, parts::mask), 2});
        bank.entries.push_back({grey_picture(shield, neutrino::dim{14, 16}, parts::all), 3});
        return neutrino::build_atlas(bank, neutrino::pixel_format::RGBA8888);
    }

    const tutorials::registration card{{
        .part = 36,
        .title = "Colour pictures by player",
        .summary = "Tint, a tinted mask, and palette variants",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <player_colours_scene>();
        }}};
}
