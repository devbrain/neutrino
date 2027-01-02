//
// Created by igor on 08/11/2026.
//

#include <neutrino/video/text/font.hh>

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <onyx_font/bios_font.hh>
#include <onyx_font/chen_font.hh>
#include <onyx_font/cygraph_font.hh>
#include <onyx_font/font_registry.hh>
#include <onyx_font/grafx_font.hh>
#include <onyx_font/pix2_font.hh>
#include <onyx_font/spx_font.hh>
#include <onyx_font/xlib_font.hh>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/glyph_atlas_access.hh"
#include "video/text/onyx_bitmap_font.hh"
#include "video/text/onyx_scalable_font.hh"
#include "video/atlas/atlas_registration.hh"

namespace neutrino {
    namespace {
        // Uploads the glyphs and keeps the font; @p face is the scalable face it was drawn from, if
        // any, at @p pixel_size.
        font_id add_font(glyph_atlas&& glyphs, const glyph_mapping& mapping, atlas_texture_format format,
                         texture_filter filter, std::shared_ptr <const scalable_face> face, float pixel_size) {
            // Both services first: a missing one must not leave an uploaded atlas behind.
            auto& fonts = require_fonts_manager();
            auto& textures = require_texture_registry();

            const font_properties props = glyphs.get_font_properties();
            // The two extracts move out different members of glyphs.
            image_atlas pictures = detail::glyph_atlas_access::extract_atlas(std::move(glyphs));
            auto pixels = std::make_shared <glyph_pixels>(copy_glyph_pixels(pictures));
            auto producer = glyph_atlas_producer(pictures, pixels);
            const atlas_id atlas = textures.add(service_locator::instance().get_renderer(), std::move(pictures),
                                                format, filter, std::move(producer));
            try {
                loaded_font loaded(atlas, props, detail::glyph_atlas_access::extract_glyphs(std::move(glyphs)),
                                   mapping, std::move(pixels), std::move(face));
                loaded.pixel_size = pixel_size;
                return fonts.add(std::move(loaded));
            } catch (...) {
                unregister_atlas(atlas);
                throw;
            }
        }

        font_id register_bitmap_font(const onyx_font::bitmap_font& font, atlas_texture_format format,
                                     texture_filter filter, std::span <const std::uint8_t> coverage = {}) {
            auto converted = convert_bitmap_font(font, coverage);
            return add_font(std::move(converted.glyphs), converted.mapping, format, filter, nullptr, 0.0f);
        }

        font_id register_scalable_font(std::shared_ptr <const scalable_face> face, float pixel_size) {
            auto converted = convert_scalable_font(*face, pixel_size);
            const auto& options = face->options();
            return add_font(std::move(converted.glyphs), converted.mapping, options.format, options.filter,
                            std::move(face), pixel_size);
        }

        // The built-in collections: neutrino's value to onyx_font's, by name
        onyx_font::xlib_face to_onyx(xlib_font which) {
            switch (which) {
                case xlib_font::tiny4: return onyx_font::xlib_face::tiny4;
                case xlib_font::smalthin: return onyx_font::xlib_face::smalthin;
                case xlib_font::fixed6x8: return onyx_font::xlib_face::fixed6x8;
                case xlib_font::var6x8: return onyx_font::xlib_face::var6x8;
                case xlib_font::crisp6x9: return onyx_font::xlib_face::crisp6x9;
                case xlib_font::varswisl: return onyx_font::xlib_face::varswisl;
                case xlib_font::varswisb: return onyx_font::xlib_face::varswisb;
                case xlib_font::modernb: return onyx_font::xlib_face::modernb;
                case xlib_font::timpani: return onyx_font::xlib_face::timpani;
            }
            THROW_RUNTIME("Unknown XLIB font", static_cast <int>(which));
        }

        onyx_font::chen_face to_onyx(chen_font which) {
            switch (which) {
                case chen_font::small_6x6: return onyx_font::chen_face::small_6x6;
                case chen_font::small_6x8: return onyx_font::chen_face::small_6x8;
                case chen_font::art_8x8: return onyx_font::chen_face::art_8x8;
                case chen_font::computer_8x8: return onyx_font::chen_face::computer_8x8;
                case chen_font::old_8x8: return onyx_font::chen_face::old_8x8;
                case chen_font::thin_8x8: return onyx_font::chen_face::thin_8x8;
                case chen_font::simple_8x8: return onyx_font::chen_face::simple_8x8;
                case chen_font::space_8x8: return onyx_font::chen_face::space_8x8;
                case chen_font::space2_8x8: return onyx_font::chen_face::space2_8x8;
                case chen_font::thin_8x12: return onyx_font::chen_face::thin_8x12;
                case chen_font::thin_8x14: return onyx_font::chen_face::thin_8x14;
                case chen_font::system_9x12: return onyx_font::chen_face::system_9x12;
                case chen_font::computer_9x16: return onyx_font::chen_face::computer_9x16;
                case chen_font::courier_9x16: return onyx_font::chen_face::courier_9x16;
                case chen_font::old_9x16: return onyx_font::chen_face::old_9x16;
                case chen_font::roman_9x16: return onyx_font::chen_face::roman_9x16;
                case chen_font::system_9x16: return onyx_font::chen_face::system_9x16;
                case chen_font::simple_12x12: return onyx_font::chen_face::simple_12x12;
                case chen_font::roman_12x16: return onyx_font::chen_face::roman_12x16;
                case chen_font::bold_16x16: return onyx_font::chen_face::bold_16x16;
                case chen_font::chinese_16x16: return onyx_font::chen_face::chinese_16x16;
                case chen_font::computer_16x16: return onyx_font::chen_face::computer_16x16;
                case chen_font::cut_16x16: return onyx_font::chen_face::cut_16x16;
                case chen_font::gothic_16x16: return onyx_font::chen_face::gothic_16x16;
                case chen_font::hand_16x16: return onyx_font::chen_face::hand_16x16;
                case chen_font::lcd_16x16: return onyx_font::chen_face::lcd_16x16;
                case chen_font::old_16x16: return onyx_font::chen_face::old_16x16;
                case chen_font::roman_16x16: return onyx_font::chen_face::roman_16x16;
                case chen_font::simple_16x16: return onyx_font::chen_face::simple_16x16;
                case chen_font::space_16x16: return onyx_font::chen_face::space_16x16;
                case chen_font::space2_16x16: return onyx_font::chen_face::space2_16x16;
                case chen_font::bold_24x24: return onyx_font::chen_face::bold_24x24;
                case chen_font::roman_24x24: return onyx_font::chen_face::roman_24x24;
                case chen_font::round_24x24: return onyx_font::chen_face::round_24x24;
            }
            THROW_RUNTIME("Unknown Chen font", static_cast <int>(which));
        }

        onyx_font::cygraph_face to_onyx(cygraph_font which) {
            switch (which) {
                case cygraph_font::alps10: return onyx_font::cygraph_face::alps10;
                case cygraph_font::georgian: return onyx_font::cygraph_face::georgian;
                case cygraph_font::alps7: return onyx_font::cygraph_face::alps7;
                case cygraph_font::alps8: return onyx_font::cygraph_face::alps8;
                case cygraph_font::alps9: return onyx_font::cygraph_face::alps9;
                case cygraph_font::antique: return onyx_font::cygraph_face::antique;
                case cygraph_font::font36: return onyx_font::cygraph_face::font36;
                case cygraph_font::courier: return onyx_font::cygraph_face::courier;
                case cygraph_font::blcksnsf: return onyx_font::cygraph_face::blcksnsf;
                case cygraph_font::block: return onyx_font::cygraph_face::block;
                case cygraph_font::lcd: return onyx_font::cygraph_face::lcd;
                case cygraph_font::bold: return onyx_font::cygraph_face::bold;
                case cygraph_font::alps11: return onyx_font::cygraph_face::alps11;
                case cygraph_font::bigserif: return onyx_font::cygraph_face::bigserif;
                case cygraph_font::modern: return onyx_font::cygraph_face::modern;
                case cygraph_font::ocr: return onyx_font::cygraph_face::ocr;
                case cygraph_font::cntdown: return onyx_font::cygraph_face::cntdown;
                case cygraph_font::computer: return onyx_font::cygraph_face::computer;
                case cygraph_font::future: return onyx_font::cygraph_face::future;
                case cygraph_font::gaelic: return onyx_font::cygraph_face::gaelic;
                case cygraph_font::font44: return onyx_font::cygraph_face::font44;
                case cygraph_font::font8x10: return onyx_font::cygraph_face::font8x10;
                case cygraph_font::alps: return onyx_font::cygraph_face::alps;
                case cygraph_font::cyrillic: return onyx_font::cygraph_face::cyrillic;
                case cygraph_font::alps6: return onyx_font::cygraph_face::alps6;
                case cygraph_font::scribble: return onyx_font::cygraph_face::scribble;
                case cygraph_font::script: return onyx_font::cygraph_face::script;
                case cygraph_font::script2: return onyx_font::cygraph_face::script2;
                case cygraph_font::dragon: return onyx_font::cygraph_face::dragon;
                case cygraph_font::font30: return onyx_font::cygraph_face::font30;
                case cygraph_font::side: return onyx_font::cygraph_face::side;
                case cygraph_font::font3q: return onyx_font::cygraph_face::font3q;
                case cygraph_font::similite: return onyx_font::cygraph_face::similite;
                case cygraph_font::italic: return onyx_font::cygraph_face::italic;
                case cygraph_font::font8x11sns: return onyx_font::cygraph_face::font8x11sns;
                case cygraph_font::sanserif: return onyx_font::cygraph_face::sanserif;
                case cygraph_font::medieval: return onyx_font::cygraph_face::medieval;
                case cygraph_font::font8x8thin: return onyx_font::cygraph_face::font8x8thin;
                case cygraph_font::hollow: return onyx_font::cygraph_face::hollow;
                case cygraph_font::frankfrt: return onyx_font::cygraph_face::frankfrt;
                case cygraph_font::fresno: return onyx_font::cygraph_face::fresno;
                case cygraph_font::oldeng: return onyx_font::cygraph_face::oldeng;
                case cygraph_font::broadway: return onyx_font::cygraph_face::broadway;
                case cygraph_font::hebrew: return onyx_font::cygraph_face::hebrew;
                case cygraph_font::italics: return onyx_font::cygraph_face::italics;
                case cygraph_font::itt: return onyx_font::cygraph_face::itt;
                case cygraph_font::super: return onyx_font::cygraph_face::super;
                case cygraph_font::greek: return onyx_font::cygraph_face::greek;
                case cygraph_font::roman: return onyx_font::cygraph_face::roman;
                case cygraph_font::thai: return onyx_font::cygraph_face::thai;
                case cygraph_font::thin: return onyx_font::cygraph_face::thin;
                case cygraph_font::huge: return onyx_font::cygraph_face::huge;
                case cygraph_font::hylas: return onyx_font::cygraph_face::hylas;
                case cygraph_font::ocr2: return onyx_font::cygraph_face::ocr2;
                case cygraph_font::small_font: return onyx_font::cygraph_face::small_font;
                case cygraph_font::font8x14thi: return onyx_font::cygraph_face::font8x14thi;
                case cygraph_font::smalcaps: return onyx_font::cygraph_face::smalcaps;
                case cygraph_font::stretch: return onyx_font::cygraph_face::stretch;
                case cygraph_font::senapl: return onyx_font::cygraph_face::senapl;
                case cygraph_font::deco: return onyx_font::cygraph_face::deco;
                case cygraph_font::hearst: return onyx_font::cygraph_face::hearst;
            }
            THROW_RUNTIME("Unknown Cyest Graph font", static_cast <int>(which));
        }

        onyx_font::grafx_face to_onyx(grafx_font which) {
            switch (which) {
                case grafx_font::antique: return onyx_font::grafx_face::antique;
                case grafx_font::atrax: return onyx_font::grafx_face::atrax;
                case grafx_font::bold: return onyx_font::grafx_face::bold;
                case grafx_font::broadway: return onyx_font::grafx_face::broadway;
                case grafx_font::computer: return onyx_font::grafx_face::computer;
                case grafx_font::courier: return onyx_font::grafx_face::courier;
                case grafx_font::descent: return onyx_font::grafx_face::descent;
                case grafx_font::dragon: return onyx_font::grafx_face::dragon;
                case grafx_font::frankfrt: return onyx_font::grafx_face::frankfrt;
                case grafx_font::future: return onyx_font::grafx_face::future;
                case grafx_font::hollow: return onyx_font::grafx_face::hollow;
                case grafx_font::hyena: return onyx_font::grafx_face::hyena;
                case grafx_font::italic: return onyx_font::grafx_face::italic;
                case grafx_font::lcd: return onyx_font::grafx_face::lcd;
                case grafx_font::lite: return onyx_font::grafx_face::lite;
                case grafx_font::littn2: return onyx_font::grafx_face::littn2;
                case grafx_font::medieval: return onyx_font::grafx_face::medieval;
                case grafx_font::new_font: return onyx_font::grafx_face::new_font;
                case grafx_font::ocr: return onyx_font::grafx_face::ocr;
                case grafx_font::roman: return onyx_font::grafx_face::roman;
                case grafx_font::sans: return onyx_font::grafx_face::sans;
                case grafx_font::scribble: return onyx_font::grafx_face::scribble;
                case grafx_font::script: return onyx_font::grafx_face::script;
                case grafx_font::stakka: return onyx_font::grafx_face::stakka;
            }
            THROW_RUNTIME("Unknown GrafX font", static_cast <int>(which));
        }

        onyx_font::spx_face to_onyx(spx_font which) {
            switch (which) {
                case spx_font::stop: return onyx_font::spx_face::stop;
                case spx_font::defsfn: return onyx_font::spx_face::defsfn;
                case spx_font::mono8: return onyx_font::spx_face::mono8;
                case spx_font::scifi: return onyx_font::spx_face::scifi;
                case spx_font::west: return onyx_font::spx_face::west;
                case spx_font::sysf: return onyx_font::spx_face::sysf;
                case spx_font::tiny: return onyx_font::spx_face::tiny;
            }
            THROW_RUNTIME("Unknown SPX font", static_cast <int>(which));
        }

        onyx_font::pix2_face to_onyx(pix2_font which) {
            switch (which) {
                case pix2_font::small_font: return onyx_font::pix2_face::small_font;
            }
            THROW_RUNTIME("Unknown Pix2 font", static_cast <int>(which));
        }

#if !defined(ONYX_FONT_HAS_LOADER_TTF)
        // TrueType, OpenType (CFF) or a TrueType collection, by its first four bytes
        bool looks_like_outline_font(std::span <const std::uint8_t> data) {
            if (data.size() < 4) {
                return false;
            }
            const auto tag = static_cast <std::uint32_t>(data[0]) << 24 | static_cast <std::uint32_t>(data[1]) << 16
                             | static_cast <std::uint32_t>(data[2]) << 8 | static_cast <std::uint32_t>(data[3]);
            return tag == 0x00010000 || tag == 0x74727565 /* true */ || tag == 0x4F54544F /* OTTO */
                   || tag == 0x74746366 /* ttcf */;
        }
#endif
    }

    font font::create(glyph_atlas&& glyphs, const glyph_mapping& mapping, atlas_texture_format format,
                      texture_filter filter) {
        return font(add_font(std::move(glyphs), mapping, format, filter, nullptr, 0.0f));
    }

    font font::create(glyph_atlas&& glyphs, atlas_texture_format format, texture_filter filter) {
        const auto mapping = glyph_ids_as_code_points(detail::glyph_atlas_access::glyphs(glyphs));
        return create(std::move(glyphs), mapping, format, filter);
    }

    font font::create(std::span <const std::uint8_t> data, std::size_t face, const font_options& options) {
        const auto& registry = onyx_font::font_registry::instance();
        if (const auto* dec = registry.find_bitmap_decoder(data)) {
            return create(data, *dec, face, options);
        }
        if (const auto* dec = registry.find_vector_decoder(data)) {
            return font(register_scalable_font(scalable_face::load_vector(data, *dec, face, options),
                                               options.pixel_size));
        }
#if defined(ONYX_FONT_HAS_LOADER_TTF)
        if (const auto* dec = registry.find_outline_decoder(data)) {
            return font(register_scalable_font(scalable_face::load_outline(data, *dec, face, options),
                                               options.pixel_size));
        }
#else
        ENFORCE(!looks_like_outline_font(data),
                "TTF support is not built in: onyx_font was built without NEUTRINO_ONYX_FONT_LOADER_TTF");
#endif
        THROW_RUNTIME("No font decoder recognises the data (", data.size(), "bytes)");
    }

    font font::create(std::span <const std::uint8_t> data, const bitmap_font_decoder& dec, std::size_t face,
                      const font_options& options) {
        onyx_font::bitmap_font loaded;
        try {
            loaded = dec.load(data, face);
        } catch (const std::exception& e) {
            THROW_RUNTIME("font decoder", dec.name(), "failed on face", face, ":", e.what());
        }
        const auto own_size = loaded.get_metrics().pixel_height;
        ENFORCE(options.pixel_size == 0.0f || options.pixel_size == static_cast <float>(own_size),
                "Bitmap font", loaded.get_name(), "is", own_size, "pixels high, not", options.pixel_size,
                "; scale it with text_params::scale");
        // Bitmap glyphs are 1-bit
        return font(register_bitmap_font(loaded, options.format, options.filter.value_or(texture_filter::nearest)));
    }

    std::span <const std::uint8_t> bios_font_rows(bios_font which) {
        switch (which) {
            case bios_font::cga_8x8:
                return onyx_font::bios_font_8x8_rows();
            case bios_font::ega_8x14:
                return onyx_font::bios_font_8x14_rows();
            case bios_font::vga_8x16:
                return onyx_font::bios_font_8x16_rows();
        }
        THROW_RUNTIME("Unknown BIOS font", static_cast <int>(which));
    }

    font font::create(bios_font which, atlas_texture_format format, texture_filter filter) {
        switch (which) {
            case bios_font::cga_8x8:
                return font(register_bitmap_font(onyx_font::bios_font_8x8(), format, filter));
            case bios_font::ega_8x14:
                return font(register_bitmap_font(onyx_font::bios_font_8x14(), format, filter));
            case bios_font::vga_8x16:
                return font(register_bitmap_font(onyx_font::bios_font_8x16(), format, filter));
        }
        THROW_RUNTIME("Unknown BIOS font", static_cast <int>(which));
    }

    font font::create(xlib_font which, atlas_texture_format format, texture_filter filter) {
        return font(register_bitmap_font(onyx_font::xlib_font(to_onyx(which)), format, filter));
    }

    font font::create(chen_font which, atlas_texture_format format, texture_filter filter) {
        return font(register_bitmap_font(onyx_font::chen_font(to_onyx(which)), format, filter));
    }

    font font::create(cygraph_font which, atlas_texture_format format, texture_filter filter) {
        return font(register_bitmap_font(onyx_font::cygraph_font(to_onyx(which)), format, filter));
    }

    font font::create(grafx_font which, atlas_texture_format format, texture_filter filter) {
        const auto face = to_onyx(which);
        if (face == onyx_font::grafx_face::littn2) {
            const auto& registry = onyx_font::font_registry::instance();
            const auto* dec = registry.find_vector_decoder(std::string_view{"gscharset"});
            ENFORCE(dec != nullptr, "onyx_font has no GrafX vector decoder");
            font_options options;
            options.pixel_size = static_cast <float>(onyx_font::grafx_vector_font(face).get_metrics().pixel_height);
            options.format = format;
            options.filter = filter;
            return font(register_scalable_font(
                scalable_face::load_vector(onyx_font::grafx_font_file(face), *dec, 0, options), options.pixel_size));
        }
        // HYENA's pixels are grey levels
        std::span <const std::uint8_t> coverage;
        if (face == onyx_font::grafx_face::hyena) {
            coverage = hyena_coverage();
        }
        return font(register_bitmap_font(onyx_font::grafx_font(face), format, filter, coverage));
    }

    font font::create(spx_font which, atlas_texture_format format, texture_filter filter) {
        return font(register_bitmap_font(onyx_font::spx_font(to_onyx(which)), format, filter));
    }

    font font::create(pix2_font which, atlas_texture_format format, texture_filter filter) {
        return font(register_bitmap_font(onyx_font::pix2_font(to_onyx(which)), format, filter));
    }

    font font::at_size(float pixel_size) const {
        // A copy: the face outlives anything done to this font meanwhile
        auto face = require_fonts_manager().get(m_id).face;
        ENFORCE(face != nullptr, "Font", m_id, "has no other sizes: it was not made from a scalable font file"
                "; scale bitmap fonts with text_params::scale");
        return font(register_scalable_font(std::move(face), pixel_size));
    }

    font::font(font_id id) noexcept
        : m_id(id) {
    }

    font::font(font&& other) noexcept
        : m_id(std::exchange(other.m_id, font_id{})) {
    }

    font& font::operator=(font&& other) noexcept {
        if (this != &other) {
            erase_if_live(m_id, maybe_fonts_manager());
            m_id = std::exchange(other.m_id, font_id{});
        }
        return *this;
    }

    font::~font() {
        // Nothing once the fonts are gone (the application torn down), or for a font moved from
        erase_if_live(m_id, maybe_fonts_manager());
    }

    font::operator font_id() const & noexcept {
        return m_id;
    }

    font_properties get_font_properties(font_id font) {
        return require_fonts_manager().get(font).font_props;
    }

    std::optional <glyph_properties> get_glyph_properties(font_id font, char32_t code_point) {
        const auto& f = require_fonts_manager().get(font);
        if (const auto g = f.find_glyph(code_point)) {
            return f.glyph_props[*g];
        }
        return std::nullopt;
    }

    bool has_glyph(font_id font, char32_t code_point) {
        return require_fonts_manager().get(font).own_glyph(code_point).has_value();
    }

    void register_font_decoder(std::unique_ptr <bitmap_font_decoder> dec) {
        ENFORCE(dec != nullptr, "register_font_decoder: the decoder is null");
        onyx_font::font_registry::instance().register_decoder(std::move(dec));
    }

    void register_font_decoder(std::unique_ptr <vector_font_decoder> dec) {
        ENFORCE(dec != nullptr, "register_font_decoder: the decoder is null");
        onyx_font::font_registry::instance().register_decoder(std::move(dec));
    }

    void register_font_decoder(std::unique_ptr <outline_font_decoder> dec) {
        ENFORCE(dec != nullptr, "register_font_decoder: the decoder is null");
        onyx_font::font_registry::instance().register_decoder(std::move(dec));
    }
}
