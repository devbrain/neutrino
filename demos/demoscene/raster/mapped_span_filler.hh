#pragma once

#include "../geometry/fixed_point_object.hh"
#include "../screen/display.hh"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

/// What a face's pixels read, as GRAPH.ASM reads its segments: each 64 KB.
struct span_maps {
    std::span <const std::uint8_t> environment;     ///< EnvTex, at the environment's y and x high bytes
    std::span <const std::uint8_t> texture;         ///< TexMap, at the texture's y and x high bytes
    std::span <const std::uint8_t> shades;          ///< PalConv: a texel's value · 256 + the environment's
};

/// The columns a span's pixels go on.
enum class span_columns : std::uint8_t {
    every,      ///< ShadedXLines: each of the span's
    even,       ///< 3D/TEX's ShadedXLines: every other, from the even column at or left of its start
    odd,        ///< 3D/TEX's ShadedXLines2: every other, from the odd column at or right of its start
};

/// How draw() fills an object's faces.
struct span_fill_params {
    std::uint8_t color_add = 0;                         ///< ColorAdd: added to each colour
    bool two_colors = false;                            ///< TEX3's Two Colours: in color_add's
                                                        ///< place, 128 added on the first, third,
                                                        ///< ... faces and nothing on the others
    span_columns columns = span_columns::every;         ///< the columns the spans' pixels go on
};

/**
 * @brief PalConv, the shade table the programs work out at their start in Turbo Pascal's software
 *        Reals: at a texel's value t · 256 + the environment's v, for t 0 to 9 and v 0 to 127.
 *
 * Round(28t · v/355) halved for v to 100 (0 where it rounds to 0 or less), and for v from 101
 * Round(28t · v/(355 − (v − 101)/0.26) + (v − 101)/1.6875 + (v − 101)/27 · (9 − t) · 4) halved, or
 * 63 where it rounds to 127 or more; the rest of the 65536 entries 0.
 */
[[nodiscard]] std::vector <std::uint8_t> span_shade_table();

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
 * from its start, its pixels counted unsigned. On every other column (3D/TEX's two routines) a
 * span takes half its width's columns and one, the width halved unsigned, and steps over them as
 * over pixels, from the even column at or left of its start or the odd one at or right of it,
 * so a span from an odd start on the even columns may set the column left of it, and one from an
 * even start an even width long on the odd columns the column right of its end; its columns off
 * the row are stepped over as a span's pixels are.
 */
class mapped_span_filler {
public:
    /// PrepXData: every row's span unset, the face's rows none.
    void begin_face() noexcept;
    /// EnvLine: the face's edge @p number, 1 to 4, of its @p corners, from @p from to @p to; none
    /// for another number.
    /// @throws std::domain_error where the 386's division traps, which takes an edge 65535 rows
    ///         long or more.
    void edge(const fixed_point_corner& from, const fixed_point_corner& to, int number, int corners);
    /// ShadedXLines: the face's rows from its highest corner's to its lowest's, held to the
    /// screen, on @p page and @p depth, 320 a row, through @p maps, @p color_add added to each
    /// colour, on @p columns.
    /// @throws std::invalid_argument for a page or depth buffer under 64000 or a map under
    ///         65536.
    /// @throws std::domain_error where the 386's division traps: on every column for a span
    ///         whose end is 65535 past its start, or 65534 past with a value changing by
    ///         −32768 over it; never on every other column.
    void fill(std::span <std::uint8_t> page, std::span <std::int8_t> depth, const span_maps& maps,
              std::uint8_t color_add, span_columns columns = span_columns::every) const;

    /// RotateDraw's faces: each face of @p object whose turned normal's z is under 13107 (a fifth
    /// of 1), its edges in order, then filled as @p params says.
    /// @throws as edge() and fill().
    void draw(const fixed_point_object& object, std::span <std::uint8_t> page, std::span <std::int8_t> depth,
              const span_maps& maps, const span_fill_params& params = {});

private:
    // A row's span: X_Data, Z_Data, TextureTable and EnvironmentTable's entries
    struct row {
        std::int16_t start = screen_width - 1;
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

    std::array <row, screen_height> m_rows{};
    std::int16_t m_min_y = screen_height - 1;
    std::int16_t m_max_y = 0;
};

} // namespace demoscene
