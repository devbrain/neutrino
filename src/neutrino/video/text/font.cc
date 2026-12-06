//
// Created by igor on 08/11/2026.
//

#include <neutrino/video/text/font.hh>

#include <exception>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <onyx_font/bios_font.hh>
#include <onyx_font/font_registry.hh>

#include "services/service_access.hh"
#include "video/atlas/image_atlas_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/glyph_atlas_access.hh"
#include "video/text/onyx_bitmap_font.hh"

namespace neutrino {
    namespace {
        // RGBA8888 copies of the atlas's pages and its placements, for render_text. A page with
        // a colour key gets its key as alpha 0, as the texture made from it does.
        glyph_pixels copy_glyph_pixels(const image_atlas& atlas) {
            using access = detail::image_atlas_access;
            glyph_pixels out;
            out.pages.reserve(access::page_count(atlas));
            for (std::size_t p = 0; p < access::page_count(atlas); p++) {
                const image& page = access::page(atlas, p);
                auto copy = page.format() == pixel_format::RGBA8888 ? page.duplicate()
                                                                    : page.convert(pixel_format::RGBA8888);
                if (!copy) {
                    THROW_RUNTIME(copy.error());
                }
                out.pages.push_back(std::move(*copy));
            }
            out.places.reserve(atlas.picture_count());
            for (std::size_t i = 0; i < atlas.picture_count(); i++) {
                const auto where = access::place(atlas, i);
                out.places.push_back({where.page, where.dest});
            }
            return out;
        }
    }

    font_id register_font(glyph_atlas&& glyphs, const glyph_mapping& mapping,
                          atlas_texture_format format, texture_filter filter) {
        // Both services first: a missing one must not leave an uploaded atlas behind.
        auto& fonts = require_fonts_manager();
        auto& textures = require_texture_registry();

        const font_properties props = glyphs.get_font_properties();
        // The two extracts move out different members of glyphs.
        image_atlas pictures = detail::glyph_atlas_access::extract_atlas(std::move(glyphs));
        glyph_pixels pixels = copy_glyph_pixels(pictures);
        const atlas_id atlas = textures.add(service_locator::instance().get_renderer(), std::move(pictures),
                                            format, filter);
        try {
            return fonts.add({atlas, props, detail::glyph_atlas_access::extract_glyphs(std::move(glyphs)),
                              mapping, std::move(pixels)});
        } catch (...) {
            unregister_atlas(atlas);
            throw;
        }
    }

    namespace {
        font_id register_bitmap_font(const onyx_font::bitmap_font& font, atlas_texture_format format,
                                     texture_filter filter) {
            auto converted = convert_bitmap_font(font);
            return register_font(std::move(converted.glyphs), converted.mapping, format, filter);
        }
    }

    font_id register_font(glyph_atlas&& glyphs, atlas_texture_format format, texture_filter filter) {
        const auto mapping = glyph_ids_as_code_points(detail::glyph_atlas_access::glyphs(glyphs));
        return register_font(std::move(glyphs), mapping, format, filter);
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

    void unregister_font(font_id font) {
        erase_if_live(font, maybe_fonts_manager());
    }

    void register_font_decoder(std::unique_ptr <bitmap_font_decoder> dec) {
        ENFORCE(dec != nullptr, "register_font_decoder: the decoder is null");
        onyx_font::font_registry::instance().register_decoder(std::move(dec));
    }

    font_id register_font(std::span <const std::uint8_t> data, std::size_t face,
                          atlas_texture_format format, texture_filter filter) {
        const auto* dec = onyx_font::font_registry::instance().find_bitmap_decoder(data);
        ENFORCE(dec != nullptr, "No bitmap font decoder recognises the data (", data.size(), "bytes)");
        return register_font(data, *dec, face, format, filter);
    }

    font_id register_font(std::span <const std::uint8_t> data, const bitmap_font_decoder& dec, std::size_t face,
                          atlas_texture_format format, texture_filter filter) {
        onyx_font::bitmap_font font;
        try {
            font = dec.load(data, face);
        } catch (const std::exception& e) {
            THROW_RUNTIME("font decoder", dec.name(), "failed on face", face, ":", e.what());
        }
        return register_bitmap_font(font, format, filter);
    }

    font_id register_font(bios_font which, atlas_texture_format format, texture_filter filter) {
        switch (which) {
            case bios_font::cga_8x8:
                return register_bitmap_font(onyx_font::bios_font_8x8(), format, filter);
            case bios_font::ega_8x14:
                return register_bitmap_font(onyx_font::bios_font_8x14(), format, filter);
            case bios_font::vga_8x16:
                return register_bitmap_font(onyx_font::bios_font_8x16(), format, filter);
        }
        THROW_RUNTIME("Unknown BIOS font", static_cast <int>(which));
    }
}
