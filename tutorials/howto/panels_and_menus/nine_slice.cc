//
// How-to > Panels and menus, recipe 22: Frame boxes of any size with one small picture.
//
// A frame picture of 24 x 24, painted once into a target texture, is cut into nine parts: the
// corners are drawn at their size, the edges stretched along, the middle stretched both ways (a
// 9-slice). On the left the picture itself, six times its size, with the lines it is cut along;
// on the right the same frame on boxes of many sizes, twice its size but for the last.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>
#include <neutrino/video/texture.hh>

#include <tutorials.hh>

#include "panels.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>

namespace {
    using namespace panels;

    // The frame's picture, 24 x 24: a rim with a rivet in each corner round a dark middle.
    void paint_frame_picture() {
        neutrino::draw_rect_fill(neutrino::rect{0, 0, 24, 24}, neutrino::color{24, 28, 52});
        neutrino::draw_rect(neutrino::rect{0, 0, 24, 24}, neutrino::color{10, 10, 16});
        neutrino::draw_rect(neutrino::rect{1, 1, 22, 22}, neutrino::color{240, 190, 80});
        neutrino::draw_rect(neutrino::rect{2, 2, 20, 20}, neutrino::color{170, 110, 40});
        neutrino::draw_rect(neutrino::rect{3, 3, 18, 18}, neutrino::color{10, 10, 16});
        for (const neutrino::point c : {neutrino::point{4, 4}, neutrino::point{18, 4}, neutrino::point{4, 18},
                                        neutrino::point{18, 18}}) {
            neutrino::draw_rect_fill(neutrino::rect{c.x, c.y, 2, 2}, neutrino::color{240, 190, 80});
        }
    }

    // `t` drawn onto `dst` in nine parts: the corners at their size (times `scale`), the
    // edges stretched along, the middle both ways. `border` is how far in the corners reach.
    void draw_nine_slice(const neutrino::texture& t, neutrino::insets border, neutrino::rect dst, int scale = 1) {
        const neutrino::dim s = t.size();
        const std::array <int, 4> sx{0, border.left, s.width - border.right, s.width};
        const std::array <int, 4> sy{0, border.top, s.height - border.bottom, s.height};
        const std::array <int, 4> dx{dst.x, dst.x + border.left * scale, dst.x + dst.w - border.right * scale,
                                     dst.x + dst.w};
        const std::array <int, 4> dy{dst.y, dst.y + border.top * scale, dst.y + dst.h - border.bottom * scale,
                                     dst.y + dst.h};
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t col = 0; col < 3; ++col) {
                const neutrino::rect src{sx[col], sy[row], sx[col + 1] - sx[col], sy[row + 1] - sy[row]};
                const neutrino::rect to{dx[col], dy[row], dx[col + 1] - dx[col], dy[row + 1] - dy[row]};
                if (src.w > 0 && src.h > 0 && to.w > 0 && to.h > 0) {
                    neutrino::draw_texture(t, to, {.src = src});
                }
            }
        }
    }

    class nine_slice_scene final : public neutrino::base_scene {
        public:
            void on_enter() override {
                m_frame = neutrino::texture::create(neutrino::dim{24, 24}, neutrino::texture_access::target);
                if (m_frame) {
                    m_frame->compose([] { paint_frame_picture(); });
                    m_frame->on_lost([](neutrino::texture& t) { t.compose([] { paint_frame_picture(); }); });
                }
            }

            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{60, 90, 130});
                if (!m_frame) {
                    return;
                }
                const neutrino::insets border{8, 8, 8, 8};

                // The picture itself, six times its size, with the lines it is cut along.
                const neutrino::rect big{24, 40, 144, 144};
                neutrino::draw_texture(*m_frame, big);
                for (const int at : {48, 96}) {
                    neutrino::draw_line_dashed(neutrino::point{big.x + at, big.y - 6},
                                               neutrino::point{big.x + at, big.y + big.h + 5}, 4, 3,
                                               neutrino::colors::white);
                    neutrino::draw_line_dashed(neutrino::point{big.x - 6, big.y + at},
                                               neutrino::point{big.x + big.w + 5, big.y + at}, 4, 3,
                                               neutrino::colors::white);
                }
                neutrino::draw_text(neutrino::point{big.x + big.w / 2, big.y + big.h + 12}, "24 x 24", m_font,
                                    {.align = neutrino::text_align::center});

                // A HUD box sized to its text.
                const std::string_view hud = "LEVEL 7   GEMS x12";
                const neutrino::dim size = neutrino::measure(hud, m_font);
                const neutrino::rect box{212, 24, size.width + 40, size.height + 28};
                draw_nine_slice(*m_frame, border, box, 2);
                neutrino::draw_text(neutrino::point{box.x + 20, box.y + 14}, hud, m_font,
                                    {.color = neutrino::color{250, 214, 120}});

                // A wide box with wrapped text, a tall one, two flat ones.
                const neutrino::rect text_box{212, 96, 404, 104};
                draw_nine_slice(*m_frame, border, text_box, 2);
                neutrino::draw_text(neutrino::rect{text_box.x + 20, text_box.y + 18, text_box.w - 40, text_box.h - 36},
                                    "One small picture, any size: the corners keep their size, the edges stretch "
                                    "along, the middle stretches both ways.", m_font);
                draw_nine_slice(*m_frame, border, neutrino::rect{212, 216, 56, 120}, 2);
                draw_nine_slice(*m_frame, border, neutrino::rect{284, 216, 332, 40}, 2);
                draw_nine_slice(*m_frame, border, neutrino::rect{284, 272, 332, 64}, 1);
            }

        private:
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            std::optional <neutrino::texture> m_frame;
    };

    const tutorials::registration card{{
        .part = 22,
        .title = "Frame any box with one picture",
        .summary = "One 24 x 24 frame on boxes of every size",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <nine_slice_scene>();
        }}};
}
