#pragma once

#include "../screen/display.hh"

#include <neutrino/geometry_types.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace demoscene {

/// Where a quad_filler fills, and how it reads its rows' ends.
struct quad_fill_rule {
    int left = 0;                   ///< the ends are held to left .. right
    int right = screen_width - 1;
    int top = 0;                    ///< the rows filled are held to top .. bottom
    int bottom = screen_height - 1;
    bool corners_on_screen = false; ///< a corner off the screen throws, where the routine writes past it
    bool from_left_of_end = false;  ///< a row is filled from one pixel left of its smaller end
    bool skip_zero_end = false;     ///< a row whose smaller end is 0 is not filled
    bool keep_ends = true;          ///< the row ends stay from call to call, as on the routine's stack
};

/**
 * @brief Marius Ellen's quadrilateral fill, which Bas van Gaalen's programs carry in three
 *        forms: on a screen of 320x200 palette indices, each edge sets one end of each row it
 *        crosses, an edge going down the second and one going up or across the first, at
 *        (xb - xa)·(y - ya) / (yb - ya) + xa held to the rule's ends; each row the corners span,
 *        held to the rule's rows, is filled from its smaller end to its larger.
 *
 * A face with its corners all on one row sets only the first end of that row. Where the ends
 * stay from call to call, the row is filled to the second end the call before left on it; where
 * they do not, that end is 0.
 */
class quad_filler {
public:
    /// A filler by @p rule.
    /// @throws std::invalid_argument for ends or rows not on a 320x200 screen, or a rule that
    ///         fills from left of an end of 0, which would start before the row.
    explicit quad_filler(const quad_fill_rule& rule);

    /// The fill 3DCUBE, 3DL4A, 3DHEXASH and the THREEDEE unit carry: rows and ends clipped to
    /// the screen.
    [[nodiscard]] static quad_filler clipped() noexcept { return quad_filler{{}}; }

    /// The fill 3DCUBESH and 3DHOLESH carry: nothing clipped, so their solids stay on the screen,
    /// each row filled from one pixel left of its smaller end and not at all where that is 0.
    [[nodiscard]] static quad_filler unclipped() noexcept {
        return quad_filler{{.corners_on_screen = true, .from_left_of_end = true, .skip_zero_end = true}};
    }

    /// u_vga's polygon: rows clipped to 1 .. 199 and ends to 1 .. 319, so column 0 can be drawn
    /// and row 0 cannot, each row filled from one pixel left of its smaller end; a row with an
    /// end no edge sets is not filled, where the unit fills to what its stack held. 3D_FCUBE's
    /// and 3D_13H's frames are the same either way.
    [[nodiscard]] static quad_filler inset_by_one() noexcept {
        return quad_filler{{.left = 1, .top = 1, .from_left_of_end = true, .skip_zero_end = true,
                            .keep_ends = false}};
    }

    /**
     * Fills the quadrilateral (xs[0], ys[0]) .. (xs[3], ys[3]) in colour @p c on @p screen.
     * @throws std::invalid_argument for a screen of fewer than 320x200 pixels.
     * @throws std::out_of_range for a corner off the screen where the rule wants them on it.
     */
    void fill(std::span <std::uint8_t> screen, const std::array <int, 4>& xs, const std::array <int, 4>& ys,
              std::uint8_t c);

    /// fill() of a mesh's face: its corners @p xs[k] and @p ys[k] for the four indices k of
    /// @p face, each moved by @p offset.
    void fill_face(std::span <std::uint8_t> screen, std::span <const int> xs, std::span <const int> ys,
                   const std::array <std::size_t, 4>& face, std::uint8_t c, neutrino::point offset = {});

private:
    quad_fill_rule m_rule;
    std::array <std::array <int, 2>, screen_height> m_ends{};
};

} // namespace demoscene
