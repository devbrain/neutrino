//
// Created by igor on 06/12/2026.
//

#include "video/text/onyx_scalable_font.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <limits>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <onyx_font/charset.hh>
#include <onyx_font/text/raster_target.hh>
#include <onyx_font/text/text_style.hh>
#if defined(ONYX_FONT_HAS_LOADER_TTF)
#include <onyx_font/ttf_font.hh>
#endif

namespace neutrino {
    namespace {
        scalable_options keep(const font_options& options, texture_filter automatic_filter) {
            return {
                .glyphs = options.glyphs,
                .extra_glyphs = std::u32string(options.extra_glyphs),
                .monochrome = options.monochrome,
                .style = options.style,
                .filter = options.filter.value_or(automatic_filter),
                .format = options.format
            };
        }
    }

    scalable_face::scalable_face(const font_options& options)
        : m_options(keep(options, texture_filter::linear)) {
    }

    scalable_face::~scalable_face() = default;

    std::shared_ptr <const scalable_face> scalable_face::load_vector(std::span <const std::uint8_t> data,
                                                                    const vector_font_decoder& dec,
                                                                    std::size_t face,
                                                                    const font_options& options) {
        std::shared_ptr <scalable_face> f(new scalable_face(options));
        try {
            f->m_vector = std::make_unique <onyx_font::vector_font>(dec.load(data, face));
        } catch (const std::exception& e) {
            THROW_RUNTIME("font decoder", dec.name(), "failed on face", face, ":", e.what());
        }
        // Sizes are scaled from the pixel height
        ENFORCE(f->m_vector->get_metrics().pixel_height > 0, "Vector font", f->m_vector->get_name(),
                "has no height");
        f->m_source.emplace(onyx_font::font_source::from_vector(*f->m_vector));
        return f;
    }

#if defined(ONYX_FONT_HAS_LOADER_TTF)
    std::shared_ptr <const scalable_face> scalable_face::load_outline(std::span <const std::uint8_t> data,
                                                                     const outline_font_decoder& dec,
                                                                     std::size_t face,
                                                                     const font_options& options) {
        std::shared_ptr <scalable_face> f(new scalable_face(options));
        // 1-bit glyphs are drawn without antialiasing: nearest keeps them sharp when scaled
        f->m_options.filter = options.filter.value_or(options.monochrome ? texture_filter::nearest
                                                                         : texture_filter::linear);
        f->m_bytes.assign(data.begin(), data.end());
        try {
            f->m_outline = std::make_unique <onyx_font::ttf_font>(dec.load(f->m_bytes, face));
        } catch (const std::exception& e) {
            THROW_RUNTIME("font decoder", dec.name(), "failed on face", face, ":", e.what());
        }
        ENFORCE(f->m_outline->is_valid(), "font decoder", dec.name(), "failed on face", face);
        f->m_source.emplace(onyx_font::font_source::from_ttf(*f->m_outline));
        ENFORCE(f->m_source->is_valid(), "font decoder", dec.name(), ": face", face, "cannot be drawn");
        f->m_source->set_monochrome(options.monochrome);
        return f;
    }
#endif

    const onyx_font::font_source& scalable_face::source() const {
        return *m_source;
    }

    const scalable_options& scalable_face::options() const noexcept {
        return m_options;
    }

    const onyx_font::vector_font* scalable_face::vector() const noexcept {
        return m_vector.get();
    }

    bool scalable_face::antialiased() const noexcept {
        return m_vector != nullptr || !m_options.monochrome;
    }

    namespace {
        using alpha_builder = glyph_atlas_builder <glyph_atlas_format::alpha>;

        std::int16_t to_int16(long v, const char* what) {
            ENFORCE(v >= std::numeric_limits <std::int16_t>::min() && v <= std::numeric_limits <std::int16_t>::max(),
                    "Scalable font", what, "is out of range:", v);
            return static_cast <std::int16_t>(v);
        }

        // The largest scratch area a glyph is drawn into, per side
        constexpr int max_scratch_side = 8192;

        // Draws code point @p cp into the started glyph of @p builder. draw(target, pen_x, pen_y) draws
        // it with the pen at (pen_x, pen_y) on the baseline. The scratch area is the metrics' box plus a
        // margin, which doubles while the pixels touch its edge (onyx writes only inside its target); the
        // pixels drawn are taken as the box they cover, row by row, relative to the pen.
        template<typename Draw>
        void draw_glyph(alpha_builder& builder, char32_t cp, const onyx_font::glyph_metrics& metrics,
                        float size, Draw&& draw) {
            const int box_left = static_cast <int>(std::floor(metrics.bearing_x));
            const int box_top = -static_cast <int>(std::ceil(metrics.bearing_y));
            const int box_w = std::max(0, static_cast <int>(std::ceil(metrics.width)));
            const int box_h = std::max(0, static_cast <int>(std::ceil(metrics.height)));
            int margin = std::max(4, static_cast <int>(std::ceil(size / 4.0f)));

            std::vector <std::uint8_t> area;
            for (;;) {
                const int left = box_left - margin; // the scratch area's (0, 0), relative to the pen
                const int top = box_top - margin;
                const int w = box_w + 2 * margin;
                const int h = box_h + 2 * margin;
                area.assign(static_cast <std::size_t>(w) * static_cast <std::size_t>(h), 0);
                // Strokes may cross: a pixel keeps its highest coverage
                onyx_font::grayscale_max_target target(area.data(), w, h);
                draw(target, -left, -top);

                int min_x = w;
                int min_y = h;
                int max_x = -1;
                int max_y = -1;
                for (int y = 0; y < h; y++) {
                    const auto* row = area.data() + static_cast <std::size_t>(y) * static_cast <std::size_t>(w);
                    for (int x = 0; x < w; x++) {
                        if (row[x] != 0) {
                            min_x = std::min(min_x, x);
                            max_x = std::max(max_x, x);
                            min_y = std::min(min_y, y);
                            max_y = std::max(max_y, y);
                        }
                    }
                }
                if (max_x < 0) {
                    return; // nothing drawn
                }
                if (min_x == 0 || min_y == 0 || max_x == w - 1 || max_y == h - 1) {
                    ENFORCE(w < max_scratch_side && h < max_scratch_side, "Glyph", static_cast <std::uint32_t>(cp),
                            "reaches further than", max_scratch_side, "pixels");
                    margin *= 2;
                    continue;
                }
                const auto count = static_cast <std::size_t>(max_x - min_x + 1);
                for (int y = min_y; y <= max_y; y++) {
                    const auto* row = area.data() + static_cast <std::size_t>(y) * static_cast <std::size_t>(w)
                                      + static_cast <std::size_t>(min_x);
                    builder.put_span(left + min_x, top + y, std::span <const std::uint8_t>(row, count));
                }
                return;
            }
        }

        // The code points an outline face is drawn for: the glyph set, the extra glyphs and the default
        // character, those the face has, ascending.
        std::vector <char32_t> outline_code_points(const scalable_face& face) {
            const auto& options = face.options();
            std::vector <char32_t> cps;
            for (char32_t cp = 0x20; cp <= 0x7E; cp++) {
                cps.push_back(cp);
            }
            if (options.glyphs == glyph_set::latin1) {
                for (char32_t cp = 0xA0; cp <= 0xFF; cp++) {
                    cps.push_back(cp);
                }
            }
            cps.insert(cps.end(), options.extra_glyphs.begin(), options.extra_glyphs.end());
            cps.push_back(face.source().default_char());
            std::sort(cps.begin(), cps.end());
            cps.erase(std::unique(cps.begin(), cps.end()), cps.end());
            std::erase_if(cps, [&face](char32_t cp) { return !face.source().has_glyph(cp); });
            return cps;
        }

        // The charsets are 8-bit, with every character in the BMP (as for bitmap fonts)
        constexpr char32_t last_charset_code_point = 0xFFFF;
    }

    converted_font convert_scalable_font(const scalable_face& face, float pixel_size) {
        ENFORCE(std::isfinite(pixel_size) && pixel_size > 0.0f, "A scalable font needs a positive pixel size, not",
                pixel_size);
        const auto& source = face.source();
        const auto& options = face.options();

        onyx_font::render_style style;
        if (options.style.bold) {
            style.style = style.style | onyx_font::text_style::bold;
        }
        if (options.style.italic) {
            style.style = style.style | onyx_font::text_style::italic;
        }
        const bool styled = options.style.bold || options.style.italic;
        const auto add_glyph = [&](alpha_builder& builder, std::uint32_t id, char32_t cp) {
            const auto metrics = source.get_glyph_metrics(cp, pixel_size);
            builder.start_glyph(id, {.advance = metrics.advance_x});
            draw_glyph(builder, cp, metrics, pixel_size, [&](auto& target, int pen_x, int pen_y) {
                if (styled) {
                    source.rasterize_styled_glyph(cp, pixel_size, target, pen_x, pen_y, style);
                } else {
                    source.rasterize_glyph(cp, pixel_size, target, pen_x, pen_y);
                }
            });
            builder.end_glyph();
        };

        const auto metrics = source.get_scaled_metrics(pixel_size);
        font_properties props;
        props.line_height = to_int16(std::lround(metrics.line_height), "line height");
        props.baseline = to_int16(std::lround(metrics.ascent), "ascent");
        props.space_advance = to_int16(std::lround(source.get_glyph_metrics(U' ', pixel_size).advance_x),
                                       "space advance");

        glyph_mapping mapping;
        if (const auto* vector = face.vector()) {
            // Glyph ids are the font's byte codes; each is drawn through the first code point reaching it
            props.default_glyph = vector->get_default_char();
            alpha_builder builder(props);
            const auto set = vector->get_charset();
            std::array <std::optional <char32_t>, 256> reached_by{};
            for (char32_t cp = 0; cp <= last_charset_code_point; cp++) {
                if (const auto code = onyx_font::encode_char(set, cp); code && vector->has_glyph(*code)) {
                    mapping.bind(cp, static_cast <std::uint32_t>(*code));
                    if (!reached_by[*code]) {
                        reached_by[*code] = cp;
                    }
                }
            }
            for (std::uint32_t code = 0; code < reached_by.size(); code++) {
                if (reached_by[code]) {
                    add_glyph(builder, code, *reached_by[code]);
                }
            }
            return {std::move(builder).build(), std::move(mapping)};
        }

        // Outline fonts: glyph ids are code points
        props.default_glyph = static_cast <std::uint32_t>(source.default_char());
        alpha_builder builder(props);
        for (const char32_t cp : outline_code_points(face)) {
            mapping.bind(cp, static_cast <std::uint32_t>(cp));
            add_glyph(builder, static_cast <std::uint32_t>(cp), cp);
        }
        return {std::move(builder).build(), std::move(mapping)};
    }
}
