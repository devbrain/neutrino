//
// See backdrop.hh.
//

#include <ke/assets/backdrop.hh>

#include <failsafe/enforce.hh>

#include <neutrino/neutrino.hh>
#include <ke/assets/sprites.hh>             // ke_sheet, frame_rect, ke_paddle_frame (active form)

namespace rs {
    // Every frame looked up here is a fixed KE_BORD / KE_FILL / KE_RACK block the playfield is
    // built around -- a missing one means the wrong sheet was loaded, not that the backdrop has
    // no border. frame_rect aborts naming the block; the old value_or(rect{}) silently produced a
    // zero-size margin, i.e. a playfield whose walls sat in the wrong place.
    playfield_geometry compute_playfield_geometry(const ke_sheet& board,
                                                  const ke_sheet& fill,
                                                  const ke_sheet& paddle) {
        // The score row sits at the top; the pillars and bar start just below it.
        const int score_h = frame_rect(fill, ke_fill_score_left).h;
        const neutrino::rect l = frame_rect(board, ke_bord_left);
        const neutrino::rect r = frame_rect(board, ke_bord_right);
        const neutrino::rect bar = frame_rect(fill, ke_fill_bar);

        playfield_geometry geo{};
        geo.left_margin = l.w;
        geo.right_margin = ke_screen_w - r.w;
        geo.top_margin = score_h + bar.h;
        geo.bottom_margin = ke_screen_h;

        // Centre + bottom-align the paddle to its ACTIVE (default) form. game_mechanics builds
        // the collider from this exact frame and launches the ball off it, so using the
        // bounding cell of all forms would start the paddle off-centre and above the paddle row.
        const neutrino::rect form = frame_rect(paddle,
            rs::ke_paddle_frame(rs::ke_paddle_state::simple, rs::ke_paddle_default_size));
        geo.paddle_start = {(ke_screen_w - form.w) / 2, ke_paddle_bottom_y - form.h};
        return geo;
    }

    void draw_backdrop(const ke_sheet& board, const ke_sheet& fill, std::size_t fill_block) {
        // Teal base (Mode-X colour fill, tab.md §6 / ke_dump render_level) over the whole
        // target; every tile then draws over it, in this order, with its top-left pivot at the
        // given pixel.
        neutrino::draw_rect_fill(neutrino::rect{0, 0, ke_screen_w, ke_screen_h}, neutrino::color{6, 34, 42, 255});
        const auto put = [](const ke_sheet& sheet, std::size_t i, int x, int y) {
            neutrino::draw_sprite(neutrino::point{x, y}, sheet.frames, i);
        };

        // Score dummies, centred across the top row.
        const neutrino::rect d0 = frame_rect(fill, ke_fill_score_left);
        const neutrino::rect d1 = frame_rect(fill, ke_fill_score_mid);
        const neutrino::rect d2 = frame_rect(fill, ke_fill_score_right);
        const int gap = (ke_screen_w - (d0.w + d1.w + d2.w)) / 2;
        put(fill, ke_fill_score_left, 0, 0);
        put(fill, ke_fill_score_mid, d0.w + gap, 0);
        put(fill, ke_fill_score_right, d0.w + gap + d1.w + gap, 0);
        const int h = d0.h;

        // Tiled KE_FILL block from y=16 across the screen, under the walls. The frame size is
        // the loop STEP, so a degenerate 0x0 frame would spin forever -- assert it rather than
        // relying on the old `if (w > 0 && h > 0)` guard, which quietly skipped the whole fill
        // (a black playfield) when the block was missing.
        const neutrino::rect fr = frame_rect(fill, fill_block);
        ENFORCE(fr.w > 0 && fr.h > 0, "ke: KE_FILL block ", fill_block, " has degenerate size");
        for (int y = 16; y < ke_screen_h; y += fr.h) {
            for (int x = 0; x < ke_screen_w; x += fr.w) {
                put(fill, fill_block, x, y);
            }
        }

        // KE_BORD wall pillars at y=h, over the fill.
        const neutrino::rect rb = frame_rect(board, ke_bord_right);
        put(board, ke_bord_left, 0, h);
        put(board, ke_bord_right, ke_screen_w - rb.w, h);

        // KE_FILL horizontal bar under the score row.
        put(fill, ke_fill_bar, 16, h);
    }
}
