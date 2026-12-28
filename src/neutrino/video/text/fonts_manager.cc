//
// Created by igor on 08/11/2026.
//

#include <algorithm>
#include <utility>
#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include "video/atlas/atlas_registration.hh"
#include "video/atlas/image_atlas_access.hh"
#include "video/image/exact_copy.hh"
#include "fonts_manager.hh"
#include "detail/generic_handle_factory.hh"
#include "video/text/glyph_atlas_access.hh"
#include "video/text/glyph_mapping_access.hh"
#include "video/text/onyx_scalable_font.hh"

namespace neutrino {
    glyph_mapping glyph_ids_as_code_points(const std::vector <glyph_properties>& glyphs) {
        std::vector <std::uint32_t> ids;
        ids.reserve(glyphs.size());
        for (const auto& g : glyphs) {
            ids.push_back(g.glyph);
        }
        std::sort(ids.begin(), ids.end());
        glyph_mapping mapping;
        for (const auto id : ids) {
            mapping.bind(static_cast <char32_t>(id), id); // ascending: each bind appends or merges
        }
        return mapping;
    }

    namespace {
        [[nodiscard]] bool is_indexed(pixel_format format) noexcept {
            switch (format) {
                case pixel_format::INDEX1LSB:
                case pixel_format::INDEX1MSB:
                case pixel_format::INDEX2LSB:
                case pixel_format::INDEX2MSB:
                case pixel_format::INDEX4LSB:
                case pixel_format::INDEX4MSB:
                case pixel_format::INDEX8:
                    return true;
                default:
                    return false;
            }
        }

        // What a font's glyph atlas is made again from after a device reset:
        // the RGBA8888 copies of its pages the font keeps for render_text, each converted back to
        // its page's format. That round trip is exact for a direct-colour page; an indexed page
        // cannot come back from its copy (the indices and the palette are gone), so it is kept as
        // it was.
        struct glyph_atlas_source {
            atlas_id id;
            std::shared_ptr <const glyph_pixels> pixels;
            std::vector <pixel_format> formats;
            std::vector <std::optional <image>> kept; // the indexed pages
        };
    }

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

    atlas_producer glyph_atlas_producer(const image_atlas& atlas, std::shared_ptr <const glyph_pixels> pixels) {
        using access = detail::image_atlas_access;
        auto source = std::make_shared <glyph_atlas_source>();
        source->id = atlas.id();
        source->pixels = std::move(pixels);
        for (std::size_t p = 0; p < access::page_count(atlas); p++) {
            const image& page = access::page(atlas, p);
            source->formats.push_back(page.format());
            if (is_indexed(page.format())) {
                // Exact: image::duplicate() is a conversion, which refuses a palette of only white.
                auto copy = detail::exact_copy(page);
                if (!copy) {
                    THROW_RUNTIME(copy.error());
                }
                source->kept.emplace_back(std::move(*copy));
            } else {
                source->kept.emplace_back();
            }
        }
        return [source = std::shared_ptr <const glyph_atlas_source>(std::move(source))] {
            std::vector <image> pages;
            pages.reserve(source->formats.size());
            for (std::size_t p = 0; p < source->formats.size(); p++) {
                const image& from = source->kept[p] ? *source->kept[p] : source->pixels->pages[p];
                auto page = from.format() == source->formats[p] ? detail::exact_copy(from)
                                                                : from.convert(source->formats[p]);
                if (!page) {
                    THROW_RUNTIME(page.error());
                }
                pages.push_back(std::move(*page));
            }
            std::vector <access::placement> places;
            places.reserve(source->pixels->places.size());
            for (const auto& place : source->pixels->places) {
                places.push_back({place.page, place.picture});
            }
            return access::make(source->id, places, std::move(pages));
        };
    }

    namespace {
        // Rewrite code point -> glyph id as code point -> glyph index. A range splits where
        // consecutive ids stop being consecutive pictures.
        glyph_mapping to_glyph_indices(const glyph_mapping& mapping, const std::vector <glyph_properties>& glyphs) {
            std::vector <std::pair <std::uint32_t, std::size_t>> by_id; // (id, index), sorted by id
            by_id.reserve(glyphs.size());
            for (std::size_t i = 0; i < glyphs.size(); i++) {
                by_id.emplace_back(glyphs[i].glyph, i);
            }
            std::sort(by_id.begin(), by_id.end());

            using access = detail::glyph_mapping_access;
            glyph_mapping out;
            for (std::size_t i = 0, n = access::range_count(mapping); i < n; i++) {
                const auto r = access::range(mapping, i);
                const auto id_of = [&r](char32_t cp) { return r.first_glyph + (cp - r.begin); };
                char32_t cp = r.begin;
                while (cp < r.end) {
                    const std::uint32_t id = id_of(cp);
                    auto it = std::lower_bound(by_id.begin(), by_id.end(), id,
                                               [](const auto& e, std::uint32_t v) { return e.first < v; });
                    ENFORCE(it != by_id.end() && it->first == id, "Code point", static_cast <std::uint32_t>(cp),
                            "maps to glyph", id, "; the font has no such glyph");
                    const char32_t run_begin = cp;
                    const std::size_t first_index = it->second;
                    for (++cp, ++it; cp < r.end && it != by_id.end() && it->first == id_of(cp) &&
                                     it->second == first_index + (cp - run_begin); ++cp, ++it) {
                    }
                    out.bind(run_begin, cp, static_cast <std::uint32_t>(first_index));
                }
            }
            return out;
        }
    }

    loaded_font::loaded_font(atlas_id atlas_, font_properties font_props_,
                             std::vector <glyph_properties>&& glyph_props_, const glyph_mapping& mapping,
                             std::shared_ptr <glyph_pixels> pixels_, std::shared_ptr <const scalable_face> face_)
        : atlas(atlas_),
          font_props(font_props_),
          glyph_props(std::move(glyph_props_)),
          lookup(to_glyph_indices(mapping, glyph_props)),
          pixels(std::move(pixels_)),
          face(std::move(face_)) {
        advances.reserve(glyph_props.size());
        for (std::size_t i = 0; i < glyph_props.size(); i++) {
            advances.push_back(detail::fixed26_6::from_float(glyph_props[i].advance));
            if (!default_index && glyph_props[i].glyph == font_props.default_glyph) {
                default_index = i;
            }
        }
    }

    std::optional <std::size_t> loaded_font::own_glyph(char32_t code_point) const {
        return lookup.find(code_point);
    }

    std::optional <std::size_t> loaded_font::find_glyph(char32_t code_point) const {
        if (const auto g = own_glyph(code_point)) {
            return g;
        }
        return default_index;
    }

    font_id fonts_manager::add(loaded_font&& f) {
        const auto fid = detail::make_handle <font_id>();
        m_fonts.emplace(fid, std::move(f));
        return fid;
    }

    const loaded_font& fonts_manager::get(font_id fid) const {
        auto itr = m_fonts.find(fid);
        ENFORCE(itr != m_fonts.end(), "Font", fid, "not found");
        return itr->second;
    }

    loaded_font& fonts_manager::get(font_id fid) {
        auto itr = m_fonts.find(fid);
        ENFORCE(itr != m_fonts.end(), "Font", fid, "not found");
        return itr->second;
    }

    void fonts_manager::erase(font_id fid) {
        auto itr = m_fonts.find(fid);
        if (itr != m_fonts.end()) {
            unregister_atlas(itr->second.atlas);
            for (const auto& s : itr->second.sizes) {
                if (s.atlas) {
                    unregister_atlas(*s.atlas);
                }
            }
            m_fonts.erase(itr);
        }
    }

    sized_glyphs& fonts_manager::sized(font_id fid, int pixel_size) {
        loaded_font& f = get(fid);
        ENFORCE(f.face != nullptr && f.face->antialiased(), "Font", fid, "is not an antialiased scalable font");
        ENFORCE(pixel_size > 0, "A font is drawn at a positive size, not", pixel_size);
        auto it = std::find_if(f.sizes.begin(), f.sizes.end(),
                               [pixel_size](const sized_glyphs& s) { return s.pixel_size == pixel_size; });
        if (it == f.sizes.end()) {
            auto converted = convert_scalable_font(*f.face, static_cast <float>(pixel_size));
            // The face gives every size the same glyphs, in the same order: glyph i is the font's glyph i.
            const auto& glyphs = detail::glyph_atlas_access::glyphs(converted.glyphs);
            ENFORCE(glyphs.size() == f.glyph_props.size()
                    && std::equal(glyphs.begin(), glyphs.end(), f.glyph_props.begin(),
                                  [](const glyph_properties& a, const glyph_properties& b) {
                                      return a.glyph == b.glyph;
                                  }),
                    "Font", fid, "has other glyphs at", pixel_size, "pixels");
            sized_glyphs s;
            s.pixel_size = pixel_size;
            s.font_props = converted.glyphs.get_font_properties();
            // The two extracts move out different members of the glyph atlas.
            const image_atlas pictures = detail::glyph_atlas_access::extract_atlas(std::move(converted.glyphs));
            s.pixels = std::make_shared <glyph_pixels>(copy_glyph_pixels(pictures));
            s.make_atlas = glyph_atlas_producer(pictures, s.pixels);
            s.glyph_props = detail::glyph_atlas_access::extract_glyphs(std::move(converted.glyphs));
            f.sizes.push_back(std::move(s));
            it = std::prev(f.sizes.end());
        }
        it->drawn_in = m_frame;
        return *it;
    }

    atlas_id fonts_manager::upload(font_id fid, sized_glyphs& glyphs) {
        if (!glyphs.atlas) {
            const auto& options = get(fid).face->options();
            glyphs.atlas = register_atlas(glyphs.make_atlas(), options.format, options.filter, glyphs.make_atlas);
        }
        return *glyphs.atlas;
    }

    void fonts_manager::begin_frame() {
        ++m_frame;
        for (auto& [fid, f] : m_fonts) {
            const auto stale = [this](const sized_glyphs& s) { return m_frame - s.drawn_in > sizes_kept_for; };
            for (const auto& s : f.sizes) {
                if (s.atlas && stale(s)) {
                    unregister_atlas(*s.atlas);
                }
            }
            std::erase_if(f.sizes, stale);
        }
    }
}
