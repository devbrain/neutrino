//
// Created by igor on 08/11/2026.
//

#include <neutrino/video/text/font.hh>

#include <exception>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <onyx_font/bios_font.hh>
#include <onyx_font/font_registry.hh>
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
                                     texture_filter filter) {
            auto converted = convert_bitmap_font(font);
            return add_font(std::move(converted.glyphs), converted.mapping, format, filter, nullptr, 0.0f);
        }

        font_id register_scalable_font(std::shared_ptr <const scalable_face> face, float pixel_size) {
            auto converted = convert_scalable_font(*face, pixel_size);
            const auto& options = face->options();
            return add_font(std::move(converted.glyphs), converted.mapping, options.format, options.filter,
                            std::move(face), pixel_size);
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
        switch (which) {
            case xlib_font::tiny4:
                return font(register_bitmap_font(onyx_font::xlib_font_tiny4(), format, filter));
            case xlib_font::smalthin:
                return font(register_bitmap_font(onyx_font::xlib_font_smalthin(), format, filter));
            case xlib_font::fixed6x8:
                return font(register_bitmap_font(onyx_font::xlib_font_fixed6x8(), format, filter));
            case xlib_font::var6x8:
                return font(register_bitmap_font(onyx_font::xlib_font_var6x8(), format, filter));
            case xlib_font::crisp6x9:
                return font(register_bitmap_font(onyx_font::xlib_font_crisp6x9(), format, filter));
            case xlib_font::varswisl:
                return font(register_bitmap_font(onyx_font::xlib_font_varswisl(), format, filter));
            case xlib_font::varswisb:
                return font(register_bitmap_font(onyx_font::xlib_font_varswisb(), format, filter));
            case xlib_font::modernb:
                return font(register_bitmap_font(onyx_font::xlib_font_modernb(), format, filter));
            case xlib_font::timpani:
                return font(register_bitmap_font(onyx_font::xlib_font_timpani(), format, filter));
        }
        THROW_RUNTIME("Unknown XLIB font", static_cast <int>(which));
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
