//
// Created by igor on 08/11/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/atlas_id.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/text/glyph_atlas.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/glyph_mapping.hh>

#include "video/text/fixed26_6.hh"

namespace neutrino {
    class scalable_face;

    /// The identity mapping: each glyph's id is taken as its code point.
    /// @throws std::runtime_error when a glyph id is past U+10FFFF.
    [[nodiscard]] glyph_mapping glyph_ids_as_code_points(const std::vector <glyph_properties>& glyphs);

    /// The glyph pictures in system memory, as RGBA8888 copies of the uploaded atlas pages:
    /// what render_text blits. Glyph i is places[i] on pages[places[i].page].
    struct glyph_pixels {
        struct place {
            unsigned page = 0;
            rect picture{};
        };

        std::vector <image> pages;
        std::vector <place> places;
    };

    /// RGBA8888 copies of @p atlas's pages and its placements. A page with a colour key gets its
    /// key as alpha 0, as the texture made from it does.
    [[nodiscard]] glyph_pixels copy_glyph_pixels(const image_atlas& atlas);

    /// What a glyph atlas is made again from: the RGBA8888 copies of its pages in @p pixels, each
    /// converted back to @p atlas's page format (an indexed page is kept as it is), with @p atlas's id.
    [[nodiscard]] atlas_producer glyph_atlas_producer(const image_atlas& atlas,
                                                      std::shared_ptr <const glyph_pixels> pixels);

    /**
     * @brief A scalable font's face drawn at another whole pixel size: what an antialiased font's
     *        text is drawn with when text_params::scale or the target's presentation scales it.
     */
    struct sized_glyphs {
        int pixel_size = 0;
        font_properties font_props;
        /// Glyph i is the font's glyph i, drawn at this size.
        std::vector <glyph_properties> glyph_props;
        /// The pictures in system memory: render_text blits them, and the atlas is made from them.
        std::shared_ptr <glyph_pixels> pixels;
        /// Makes the atlas from @ref pixels: at the first draw_text, and again after a device reset.
        atlas_producer make_atlas;
        /// Registered by the first draw_text that needs it.
        std::optional <atlas_id> atlas;
        /// The frame (fonts_manager::begin_frame()'s count) the size was last drawn in.
        std::uint64_t drawn_in = 0;
    };

    struct loaded_font {
        /**
         * @param mapping Code point -> glyph id; kept as code point -> glyph index.
         * @param pixels_ The glyph pictures in system memory, shared with the producer that makes
         *                the font's atlas again after a device reset; null for a font that is only
         *                laid out (layout tests), which render_text refuses.
         * @param face_ The scalable face the font was drawn from; null for other fonts.
         * @throws std::runtime_error when @p mapping names a glyph id the font does not have.
         */
        loaded_font(atlas_id atlas_, font_properties font_props_, std::vector <glyph_properties>&& glyph_props_,
                    const glyph_mapping& mapping, std::shared_ptr <glyph_pixels> pixels_ = {},
                    std::shared_ptr <const scalable_face> face_ = {});

        /// The font's own glyph for @p code_point; the default glyph does not count.
        [[nodiscard]] std::optional <std::size_t> own_glyph(char32_t code_point) const;

        /// The glyph drawn for @p code_point: its own, else the default glyph; nullopt when
        /// the font has neither.
        [[nodiscard]] std::optional <std::size_t> find_glyph(char32_t code_point) const;

        atlas_id atlas;
        font_properties font_props;
        std::vector <glyph_properties> glyph_props;
        /// Code point -> glyph index (glyph i = picture i).
        glyph_mapping lookup;
        /// glyph_props[i].advance in 26.6, what layout adds up.
        std::vector <detail::fixed26_6> advances;
        /// Index of the glyph whose id is font_props.default_glyph, when the font has it.
        std::optional <std::size_t> default_index;
        /// The glyph pictures in system memory (render_text).
        std::shared_ptr <glyph_pixels> pixels;
        /// The scalable face, shared by every size drawn from it (font::at_size);
        /// null for bitmap fonts and fonts built from a glyph atlas.
        std::shared_ptr <const scalable_face> face;
        /// The size @ref face was drawn at; 0 for other fonts.
        float pixel_size = 0.0f;
        /// @ref face drawn at the sizes scaled text needs, made by fonts_manager::sized().
        std::vector <sized_glyphs> sizes;
    };

    class fonts_manager {
        public:
            font_id add(loaded_font&& f);
            [[nodiscard]] const loaded_font& get(font_id fid) const;
            /// Mutable: render_text sets its colour on the font's CPU pages before blitting them.
            [[nodiscard]] loaded_font& get(font_id fid);
            /// Erase @p fid and unregister its atlases; an unknown id is ignored.
            void erase(font_id fid);

            /**
             * @brief The glyphs @p fid is drawn with at @p pixel_size: its face drawn at that size,
             *        made now the first time; counted as drawn this frame.
             * @throws std::runtime_error (ENFORCE) for an unknown font, a font that is not an
             *         antialiased scalable one, a size that is not positive, and when the face
             *         cannot be drawn at that size.
             */
            [[nodiscard]] sized_glyphs& sized(font_id fid, int pixel_size);

            /// @brief The atlas of @p glyphs, one of @p fid's sizes: registered now the first time,
            ///        with the font's texture format and filter.
            [[nodiscard]] atlas_id upload(font_id fid, sized_glyphs& glyphs);

            /// @brief How many frames a size stays without being drawn.
            static constexpr std::uint64_t sizes_kept_for = 120;

            /// @brief Starts a frame: drops the sizes not drawn in the last @ref sizes_kept_for
            ///        frames, unregistering their atlases. The application calls it once a frame,
            ///        before drawing.
            void begin_frame();
        private:
            std::unordered_map<font_id, loaded_font> m_fonts;
            std::uint64_t m_frame = 0;
    };
}
