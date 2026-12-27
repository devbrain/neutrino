//
// Created by igor on 26/12/2026.
//

#pragma once

#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

#include <neutrino/simplex/application.hh>
#include <neutrino/video/canvas/canvas.hh>

namespace neutrino::simplex::detail {
    // What a simplex program set for its screen before startup.
    struct screen_settings {
        dim size;
        bool true_color = false;
        // The palette's colours, at most 256; empty for the VGA palette.
        std::vector <color> palette;
    };

    // A simplex program's screen: an engine canvas, indexed (256 colours) or RGBA. A 256-colour
    // screen is the canvas's own palette and numbers. On a true colour screen a number draws its
    // colour in the palette as set, which the palette calls change. Every call throws what SDL
    // refuses.
    class screen {
        public:
            explicit screen(const screen_settings& settings);

            screen(const screen&) = delete;
            screen& operator=(const screen&) = delete;

            // Calls @p draw(canvas, colour) with the canvas and @p c as it takes it: as it is on
            // a 256-colour screen; a number's colour in the palette on a true colour one.
            template <typename Draw>
            void draw(const screen_color& c, Draw&& draw) {
                if (indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas)) {
                    std::forward <Draw>(draw)(*indexed, c);
                } else {
                    std::forward <Draw>(draw)(std::get <rgba_canvas>(m_canvas), colour_of(c));
                }
            }

            // Calls @p call(canvas), for what takes no colour.
            template <typename Call>
            decltype(auto) visit(Call&& call) {
                return std::visit(std::forward <Call>(call), m_canvas);
            }

            template <typename Call>
            decltype(auto) visit(Call&& call) const {
                return std::visit(std::forward <Call>(call), m_canvas);
            }

            [[nodiscard]] std::uint8_t get_index(const point& p) const;

            void set_palette_color(int index, const color& c);
            [[nodiscard]] color get_palette_color(int index) const;
            void cycle_palette(int first, int last, int steps);
            void fade_palette(const color& to, std::uint8_t amount);

            // Shows the screen over the target bound now, as it is: no blending. Throws when the
            // renderer refuses the upload or the copy.
            void present();
            // How many uploads present() made: for the tests.
            [[nodiscard]] std::uint64_t upload_count() const;

        private:
            [[nodiscard]] color colour_of(const screen_color& c) const;

            std::variant <indexed_canvas, rgba_canvas> m_canvas;
            // On a true colour screen, the palette as set: the colours its numbers draw. Not
            // valid on a 256-colour screen, whose palette is the canvas's.
            palette m_numbers;
    };
}
