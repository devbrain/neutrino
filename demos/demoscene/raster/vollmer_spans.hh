#pragma once

#include "../geometry/vollmer_object.hh"

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/// What a face's pixels read, as GRAPH.ASM reads its segments: each 64 KB.
struct vollmer_maps {
    std::span <const std::uint8_t> environment;     ///< EnvTex, at the environment's y and x high bytes
    std::span <const std::uint8_t> texture;         ///< TexMap, at the texture's y and x high bytes
    std::span <const std::uint8_t> shades;          ///< PalConv: a texel's value · 256 + the environment's
};

/**
 * @brief GRAPH.ASM's PrepXData, EnvLine and ShadedXLines, by Daniel Vollmer: a face of an object
 *        filled a row at a time, environment- and texture-mapped, over a depth buffer.
 *
 * Each edge, walked from its top end down a row at a time, sets the start or the end of each of
 * its rows' spans where it lies left or right of what the face's edges set so far; with the span
 * go the depth, the texture's place and the environment's at the edge. An edge walked up the
 * face's corners (its first end lower on the screen) sets either end, one walked down the left
 * end only. The texture's corners are fixed by the edge's number: (0, 32767) to (32767, 32767),
 * then to (32767, 0), then to (0, 0) and back to (0, 32767), a triangle's third edge from
 * (32767, 0) back to (0, 32767). An edge's steps are each value's difference over its rows
 * counted from end to end, rounded toward 0, x in 16.16, the others in 16 bits, wrapping; the
 * rows above the screen are stepped over, those below it left out.
 *
 * Each span, from its start to its end, steps likewise over its pixels: a pixel nearer than the
 * depth buffer holds, its depth's high byte less, signed, takes the shade of the texel and the
 * environment under it plus the colour added, and its depth goes to the buffer. A span starting
 * at column 319 or more or ending at 0 or less is left out; one past an edge is clipped, stepped
 * from its start.
 */
class vollmer_spans {
public:
    /// PrepXData: every row's span unset, the face's rows none.
    void begin_face() noexcept;
    /// EnvLine: the face's edge @p number, 1 to 4, of its @p corners, from @p from to @p to; none
    /// for another number.
    /// @throws std::domain_error where the 386's division traps, which takes an edge 65535 rows
    ///         long or more.
    void edge(const vollmer_point& from, const vollmer_point& to, int number, int corners);
    /// ShadedXLines: the face's rows from its highest corner's to its lowest's, held to the
    /// screen, on @p page and @p depth, 320 a row, through @p maps, @p color_add added to each
    /// colour.
    /// @throws std::invalid_argument for a page or depth buffer under 64000 or a map under
    ///         65536.
    /// @throws std::domain_error where the 386's division traps, which takes a span 65535
    ///         pixels wide or more.
    void fill(std::span <std::uint8_t> page, std::span <std::int8_t> depth, const vollmer_maps& maps,
              std::uint8_t color_add) const;

    /// RotateDraw's faces: each face of @p object whose turned normal's z is under 13107 (a fifth
    /// of 1), its edges in order, then filled.
    /// @throws as edge() and fill().
    void draw(const vollmer_object& object, std::span <std::uint8_t> page, std::span <std::int8_t> depth,
              const vollmer_maps& maps, std::uint8_t color_add);

private:
    // A row's span: X_Data, Z_Data, TextureTable and EnvironmentTable's entries
    struct row {
        std::int16_t start = 319;
        std::int16_t end = 0;
        std::uint16_t start_depth = 0;
        std::uint16_t end_depth = 0;
        std::uint16_t start_texture_x = 0;
        std::uint16_t start_texture_y = 0;
        std::uint16_t end_texture_x = 0;
        std::uint16_t end_texture_y = 0;
        std::uint16_t start_environment_x = 0;
        std::uint16_t start_environment_y = 0;
        std::uint16_t end_environment_x = 0;
        std::uint16_t end_environment_y = 0;
    };

    std::array <row, 200> m_rows{};
    std::int16_t m_min_y = 199;
    std::int16_t m_max_y = 0;
};

} // namespace demoscene
