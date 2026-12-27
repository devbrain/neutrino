//
// Created by igor on 26/12/2026.
//

#include "simplex/detail/screen.hh"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <failsafe/enforce.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/painter/painter_state.hh>

#include "video/canvas/canvas_core.hh"

namespace neutrino::simplex::detail {
    namespace {
        // A palette has every entry a byte can name.
        constexpr int palette_size = 256;

        template <typename T>
        T checked(sdlpp::expected <T, std::string> result) {
            if (!result) {
                throw std::runtime_error(result.error());
            }
            if constexpr (!std::is_void_v <T>) {
                return std::move(*result);
            }
        }

        void require_entry(int index) {
            ENFORCE(index >= 0 && index < palette_size, "palette entry", index, "is not 0-255");
        }

        // @p colours as entries 0 up of a palette of @p count, black past them.
        [[nodiscard]] palette make_palette(const std::vector <color>& colours, std::size_t count) {
            ENFORCE(colours.size() <= static_cast <std::size_t>(palette_size), "a simplex palette has at most 256 "
                    "colours, not", colours.size());
            palette_builder b(static_cast <int>(count));
            b.set(0, std::span <const color>(colours));
            return std::move(b).build();
        }

        [[nodiscard]] std::variant <indexed_canvas, rgba_canvas> make_canvas(const screen_settings& settings) {
            if (settings.true_color) {
                return rgba_canvas::create(settings.size);
            }
            if (settings.palette.empty()) {
                return indexed_canvas::create(settings.size);
            }
            return indexed_canvas::create(settings.size, make_palette(settings.palette, settings.palette.size()));
        }

        // A true colour screen's numbers: the palette's colours, or the VGA palette's for none.
        [[nodiscard]] palette make_numbers(const screen_settings& settings) {
            if (!settings.true_color) {
                return palette{};
            }
            return make_palette(settings.palette.empty() ? vga_palette().to_vector() : settings.palette,
                                static_cast <std::size_t>(palette_size));
        }
    }

    screen::screen(const screen_settings& settings)
        : m_canvas(make_canvas(settings)),
          m_numbers(make_numbers(settings)) {
    }

    color screen::colour_of(const screen_color& c) const {
        return c.is_index() ? m_numbers.get_color(c.index()) : c.rgba();
    }

    std::uint8_t screen::get_index(const point& p) const {
        const indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas);
        ENFORCE(indexed != nullptr, "get_index() reads a 256-colour screen; this one is true colour: use "
                "get_pixel()");
        return indexed->get_index(p);
    }

    void screen::set_palette_color(int index, const color& c) {
        require_entry(index);
        if (indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas)) {
            indexed->set_palette_color(index, c);
        } else {
            checked(m_numbers.set_color(static_cast <std::size_t>(index), c));
        }
    }

    color screen::get_palette_color(int index) const {
        require_entry(index);
        if (const indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas)) {
            return indexed->get_palette_color(index);
        }
        return m_numbers.get_color(static_cast <std::size_t>(index));
    }

    void screen::cycle_palette(int first, int last, int steps) {
        require_entry(first);
        require_entry(last);
        ENFORCE(first <= last, "cycle_palette: entry", first, "is past entry", last);
        if (indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas)) {
            indexed->cycle_palette(first, last, steps);
        } else {
            checked(m_numbers.cycle(first, last, steps));
        }
    }

    void screen::fade_palette(const color& to, std::uint8_t amount) {
        indexed_canvas* indexed = std::get_if <indexed_canvas>(&m_canvas);
        ENFORCE(indexed != nullptr, "fade_palette() fades what a 256-colour screen shows; this one is true colour");
        indexed->fade_palette(to, amount);
    }

    void screen::present() {
        // The engine logs and counts a draw the renderer refuses; for the screen, the whole
        // frame, it is a failure.
        const std::uint64_t failures = draw_failure_count();
        WITH_STATE() {
            set_draw_blend_mode(blend_mode::none);   // the screen as it is, its alpha too
            visit([](auto& c) { c.present(); });
        }
        if (draw_failure_count() != failures) {
            throw std::runtime_error("the renderer refused to show the screen; the log says why");
        }
    }

    std::uint64_t screen::upload_count() const {
        return visit([](const auto& c) { return neutrino::detail::canvas_access::core(c).upload_count(); });
    }
}
