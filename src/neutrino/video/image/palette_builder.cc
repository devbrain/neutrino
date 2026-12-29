//
// Created by igor on 26/12/2026.
//

#include <neutrino/video/image/palette_builder.hh>

#include <algorithm>
#include <cstddef>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

namespace neutrino {
    namespace {
        constexpr int max_entries = 256;

        // Channel @p a at step @p k of @p n toward @p b, rounded to nearest (halves up).
        [[nodiscard]] std::uint8_t step_toward(std::uint8_t a, std::uint8_t b, int k, int n) noexcept {
            const int sum = a * (n - k) + b * k;
            return static_cast <std::uint8_t>((2 * sum + n) / (2 * n));
        }
    }

    palette_builder::palette_builder(int count) {
        ENFORCE(count >= 1 && count <= max_entries, "A palette holds 1 to 256 entries, not", count);
        m_colors.assign(static_cast <std::size_t>(count), color{0, 0, 0, 255});
    }

    void palette_builder::check_run(int first, std::size_t count) const {
        const std::size_t size = m_colors.size();
        const bool fits = first >= 0 && static_cast <std::size_t>(first) < size
                          && count <= size - static_cast <std::size_t>(first);
        ENFORCE(fits, "Entries from", first, "for", count, "do not fit in a palette of", size);
    }

    void palette_builder::set(int index, const color& c) {
        check_run(index, 1);
        m_colors[static_cast <std::size_t>(index)] = c;
    }

    void palette_builder::set(int first, std::span <const color> colors) {
        ENFORCE(!colors.empty(), "A run of colours holds at least one");
        check_run(first, colors.size());
        std::copy(colors.begin(), colors.end(), m_colors.begin() + first);
    }

    void palette_builder::ramp(int first, int last, const color& from, const color& to) {
        ENFORCE(first <= last, "A ramp runs from its first entry to a later one, not from", first, "to", last);
        // Both ends in the palette first, so the distance between them cannot overflow.
        check_run(first, 1);
        check_run(last, 1);
        const int n = last - first;
        if (n == 0) {
            m_colors[static_cast <std::size_t>(first)] = from;
            return;
        }
        for (int k = 0; k <= n; ++k) {
            m_colors[static_cast <std::size_t>(first + k)] = color{
                step_toward(from.r, to.r, k, n), step_toward(from.g, to.g, k, n),
                step_toward(from.b, to.b, k, n), step_toward(from.a, to.a, k, n)
            };
        }
    }

    void palette_builder::ramp(std::span <const palette_stop> stops) {
        ENFORCE(!stops.empty(), "A gradient has at least one stop");
        // Every stop checked before any entry is written, so a bad one leaves the builder as it was.
        for (std::size_t i = 0; i < stops.size(); ++i) {
            check_run(stops[i].index, 1);
            if (i > 0) {
                ENFORCE(stops[i - 1].index < stops[i].index, "A gradient's stops go in order of entry; entry",
                        stops[i].index, "follows", stops[i - 1].index);
            }
        }
        if (stops.size() == 1) {
            set(stops.front().index, stops.front().c);
            return;
        }
        for (std::size_t i = 0; i + 1 < stops.size(); ++i) {
            ramp(stops[i].index, stops[i + 1].index, stops[i].c, stops[i + 1].c);
        }
    }

    void palette_builder::ramp(std::initializer_list <palette_stop> stops) {
        ramp(std::span <const palette_stop>(stops.begin(), stops.size()));
    }

    void palette_builder::place(int first, const palette& bank) {
        const std::size_t count = bank.size();
        ENFORCE(count > 0, "The palette placed has no colours");
        check_run(first, count);
        for (std::size_t i = 0; i < count; ++i) {
            m_colors[static_cast <std::size_t>(first) + i] = bank.get_color(i);
        }
    }

    void palette_builder::load(int first, std::span <const std::uint8_t> bytes, palette_encoding enc) {
        ENFORCE(!bytes.empty(), "A table of RGB triples holds at least one entry");
        ENFORCE(bytes.size() % 3 == 0, "A table of RGB triples is a multiple of 3 bytes long, not", bytes.size());
        const std::size_t count = bytes.size() / 3;
        check_run(first, count);
        if (enc == palette_encoding::vga6) {
            // Checked before any entry is written, so a bad table leaves the builder as it was.
            const auto bad = std::find_if(bytes.begin(), bytes.end(), [](std::uint8_t v) { return v > 63; });
            ENFORCE(bad == bytes.end(), "A VGA6 channel holds 0 to 63, not", bad == bytes.end() ? 0 : *bad);
        }
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t r = bytes[3 * i];
            const std::uint8_t g = bytes[3 * i + 1];
            const std::uint8_t b = bytes[3 * i + 2];
            m_colors[static_cast <std::size_t>(first) + i] =
                enc == palette_encoding::vga6 ? from_vga6(r, g, b) : color{r, g, b, 255};
        }
    }

    int palette_builder::size() const noexcept {
        return static_cast <int>(m_colors.size());
    }

    palette palette_builder::build() && {
        auto made = palette::create(static_cast <int>(m_colors.size()));
        if (!made) {
            THROW_RUNTIME("Can not create the palette:", made.error());
        }
        palette pal = std::move(*made);
        if (const auto set = pal.set_colors(m_colors); !set) {
            THROW_RUNTIME("Can not set the palette's colours:", set.error());
        }
        return pal;
    }
}
