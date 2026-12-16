//
// The tutorials' launcher: a card for each tutorial, drawn with the UI (render_model.md R59).
//
// The cards are one window over the whole screen, the cards themselves in a group that
// scrolls between the heading and the keys. Each card is a custom widget drawn on its canvas
// and registered with the toolkit's keyboard (nkx::ui::focusable), so Tab and the arrows move
// the focus between the cards and Enter opens the focused one; a click opens the card it
// hits. A card that takes the focus is scrolled into view. A tutorial opens as a scene pushed over the cards: it hides and pauses them,
// and pops itself on Escape, which brings them back.
//

#include "launcher.hh"

#include <neutrino/scene/scene_stack.hh>
#include <neutrino/ui/ui.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/text/font.hh>

#include <algorithm>
#include <array>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
    using neutrino::color;

    constexpr int logical_width = 640;
    constexpr int logical_height = 360;
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    constexpr int columns = 4;
    constexpr nkx::point window_padding{16, 12};
    constexpr nkx::point window_spacing{8, 8};
    constexpr float heading_height = 20;
    constexpr float keys_height = 8;
    /// What the heading and the keys leave of the screen: the cards' group, which scrolls.
    constexpr float cards_height = static_cast <float>(logical_height) - 2 * window_padding.y - heading_height
                                   - keys_height - 2 * window_spacing.y;
    constexpr float card_height = 90;
    constexpr float card_padding = 6;

    constexpr color background{20, 26, 38, 255};
    constexpr color card_face{31, 39, 55, 255};
    constexpr color card_hovered{40, 50, 70, 255};
    constexpr color card_focused{45, 58, 85, 255};
    constexpr color card_edge{58, 70, 92, 255};
    constexpr color accent{255, 196, 64, 255};
    constexpr color title_text{236, 236, 236, 255};
    constexpr color summary_text{150, 160, 178, 255};

    /// The tutorials, in the order of their cards: a row of four after another.
    constexpr std::array <const tutorials::tutorial*, 14> cards{
        &tutorials::drawing_01_primitives_and_ui,
        &tutorials::drawing_04_render_textures,
        &tutorials::drawing_05_colors,
        &tutorials::drawing_06_layers,
        &tutorials::drawing_07_blend_modes,
        &tutorials::drawing_08_shake_and_transitions,
        &tutorials::drawing_09_scrolling_layers,
        &tutorials::drawing_10_reflection_and_haze,
        &tutorials::drawing_11_pause_overlay,
        &tutorials::drawing_12_night_lake,
        &tutorials::drawing_13_lines_curves_and_fills,
        &tutorials::drawing_14_ui_panel,
        &tutorials::drawing_15_meshes_and_effects,
        &tutorials::drawing_16_layer_effects_and_transitions,
    };

    /// A BIOS font, registered while this lives.
    class bios_text {
        public:
            explicit bios_text(neutrino::bios_font which)
                : m_font(neutrino::register_font(which, neutrino::atlas_texture_format::automatic,
                                                 neutrino::texture_filter::nearest)) {
            }

            ~bios_text() {
                neutrino::unregister_font(m_font);
            }

            bios_text(const bios_text&) = delete;
            bios_text& operator =(const bios_text&) = delete;

            [[nodiscard]] neutrino::font_id id() const noexcept {
                return m_font;
            }

        private:
            neutrino::font_id m_font;
    };

    /// The colours Nuklear's style is built from: Nuklear's dark ones, on the launcher's
    /// background.
    [[nodiscard]] nkx::color_table launcher_colors() {
        nkx::color_table t = nkx::theme_colors(nkx::theme_preset::standard);
        t[nkx::style_color::window] = background;
        t[nkx::style_color::text] = title_text;
        return t;
    }

    /// The cards: a window over the whole screen, a header, the cards in rows in a group that
    /// scrolls, the keys.
    class cards_view final : public neutrino::ui_view {
        public:
            cards_view(neutrino::font_id heading, neutrino::font_id text)
                : m_heading(heading),
                  m_text(text) {
            }

            /// The tutorial a card opened this frame, once; none if no card did.
            [[nodiscard]] const tutorials::tutorial* take_opened() noexcept {
                return std::exchange(m_opened, nullptr);
            }

            void build(neutrino::ui_frame& ui) override {
                const nkx::context_ref ctx = ui;
                auto& style = nkx::style(ctx);
                const nkx::style_override padding(style.window.padding, window_padding);
                const nkx::style_override spacing(style.window.spacing, window_spacing);
                nkx_window(ctx, "tutorials", nkx::rect{0, 0, logical_width, logical_height},
                           nkx::window_flags::no_scrollbar) {
                    nkx_row(ctx, heading_height, 1) {
                        heading(ctx);
                    }
                    std::optional <focused_card> focused;
                    nkx::rect shown{};
                    // The scroll the cards are laid out with; the group applies the wheel's at its end.
                    const nkx::point scroll = nkx::group_scroll(ctx, cards_group);
                    nkx_row(ctx, cards_height, 1) {
                        // The cards scroll up and down only: no room is kept for a scrollbar across.
                        const nkx::style_override no_bar_across(style.window.scrollbar_size.y, 0.0f);
                        nkx_group(ctx, cards_group) {
                            shown = nkx::content_region(ctx);
                            for (int row = 0; row * columns < static_cast <int>(cards.size()); ++row) {
                                nkx_row(ctx, card_height, columns) {
                                    for (int column = 0; column < columns; ++column) {
                                        const int index = row * columns + column;
                                        if (index >= static_cast <int>(cards.size())) {
                                            nkx::spacing(ctx);
                                            continue;
                                        }
                                        if (card(ui, index, focused)) {
                                            m_opened = cards[static_cast <std::size_t>(index)];
                                        }
                                    }
                                }
                            }
                        }
                    }
                    nkx_row(ctx, keys_height, 1) {
                        keys(ctx);
                    }
                    scroll_into_view(ctx, focused, shown, scroll);
                    if (move_focus(ui, focused ? std::optional <int>(focused->index) : std::nullopt)) {
                        m_scrolled_to = -1;   // asked for again: shown again, if the wheel took it away
                    }
                }
            }

        private:
            /// The group the cards scroll in.
            static constexpr std::string_view cards_group = "cards";

            /// The card that has the focus, and where it is on the screen.
            struct focused_card {
                int index;
                nkx::rect bounds;
            };

            void heading(nkx::context_ref ctx) const {
                const nkx::custom_widget_result w = nkx::custom_widget(ctx);
                if (!w.visible) {
                    return;
                }
                const nkx::canvas c = w.canvas();
                c.text({.font = m_heading, .align = nkx::align::left | nkx::align::middle},
                       nkx::rect{0, 0, w.bounds.w, w.bounds.h}, title_text, "NEUTRINO TUTORIALS");
                c.text({.font = m_text, .align = nkx::align::right | nkx::align::middle},
                       nkx::rect{0, 0, w.bounds.w, w.bounds.h}, accent, "DRAWING");
            }

            void keys(nkx::context_ref ctx) const {
                const nkx::custom_widget_result w = nkx::custom_widget(ctx);
                if (!w.visible) {
                    return;
                }
                w.canvas().text({.font = m_text}, nkx::rect{0, 0, w.bounds.w, w.bounds.h}, summary_text,
                                "ARROWS OR TAB: CHOOSE   ENTER OR CLICK: OPEN   ESC: QUIT");
            }

            /// One card; true when it is opened: clicked, or Enter while it has the focus.
            /// @p focused is set to it while it has the focus.
            bool card(neutrino::ui_frame& ui, int index, std::optional <focused_card>& focused) {
                const tutorials::tutorial& t = *cards[static_cast <std::size_t>(index)];
                const nkx::context_ref ctx = ui;
                const nkx::custom_widget_result w = nkx::custom_widget(ctx);
                const nkx::ui::focus_result focus = nkx::ui::focusable(ui, nkx::id{index}, w.bounds);
                if (focus.focused) {
                    focused = focused_card{index, w.bounds};
                }
                if (w.visible) {
                    const nkx::canvas c = w.canvas();
                    const float width = w.bounds.w;
                    const float inner = width - 2 * card_padding;
                    c.fill_rect(nkx::rect{0, 0, width, w.bounds.h},
                                focus.focused ? card_focused : w.hovered ? card_hovered : card_face);
                    c.stroke_rect(nkx::rect{0, 0, width, w.bounds.h}, focus.focused ? accent : card_edge,
                                  {.thickness = focus.focused ? 2.0f : 1.0f});
                    float y = card_padding;
                    c.text({.font = m_text}, nkx::rect{card_padding, y, inner, 8}, accent,
                           "PART " + std::to_string(t.part));
                    y += 12;
                    for (const std::string_view line : nkx::wrap_text(m_text, t.title, inner)) {
                        c.text({.font = m_text}, nkx::rect{card_padding, y, inner, 8}, title_text, line);
                        y += 10;
                    }
                    y += 6;
                    for (const std::string_view line : nkx::wrap_text(m_text, t.summary, inner)) {
                        c.text({.font = m_text}, nkx::rect{card_padding, y, inner, 8}, summary_text, line);
                        y += 10;
                    }
                }
                return w.clicked || (focus.focused && nkx::ui::take_key(ui, "Enter"));
            }

            /// A card that took the focus since the last frame, or that a key asked for again, is
            /// scrolled into view: the cards move just far enough for it to show whole within
            /// @p shown, the group's area, a row's spacing from its edge. @p scroll is what the
            /// cards were laid out with. The scroll is the group's, so the mouse wheel and the
            /// scrollbar move it freely meanwhile; it takes effect when the group is next built.
            void scroll_into_view(nkx::context_ref ctx, const std::optional <focused_card>& focused,
                                  const nkx::rect& shown, nkx::point scroll) {
                if (!focused || focused->index == m_scrolled_to) {
                    return;
                }
                m_scrolled_to = focused->index;
                const nkx::rect& card = focused->bounds;
                float y = scroll.y;
                if (card.y < shown.y) {
                    y -= shown.y - card.y + window_spacing.y;
                } else if (card.y + card.h > shown.y + shown.h) {
                    y += card.y + card.h - (shown.y + shown.h) + window_spacing.y;
                } else {
                    return;
                }
                // Nuklear keeps the scroll within the cards at their end.
                nkx::set_group_scroll(ctx, cards_group, nkx::point{scroll.x, std::max(y, 0.0f)});
            }

            /// The arrows, Home and End move the focus between the cards, from the focused one;
            /// with none focused (the first frame), the first card takes it. Down from the row
            /// above a shorter last row goes to its last card. True when one of the keys was
            /// pressed, whether or not the focus moved.
            bool move_focus(neutrino::ui_frame& ui, std::optional <int> focused) const {
                const int last = static_cast <int>(cards.size()) - 1;
                if (!focused) {
                    nkx::ui::set_focus(ui, nkx::id{0});
                    return false;
                }
                int next = *focused;
                if (nkx::ui::take_key(ui, "Left")) {
                    next -= 1;
                } else if (nkx::ui::take_key(ui, "Right")) {
                    next += 1;
                } else if (nkx::ui::take_key(ui, "Up")) {
                    next -= columns;
                } else if (nkx::ui::take_key(ui, "Down")) {
                    next = std::min(next + columns, last);
                } else if (nkx::ui::take_key(ui, "Home")) {
                    next = 0;
                } else if (nkx::ui::take_key(ui, "End")) {
                    next = last;
                } else {
                    return false;
                }
                if (next != *focused && next >= 0 && next <= last) {
                    nkx::ui::set_focus(ui, nkx::id{next});
                }
                return true;
            }

            neutrino::font_id m_heading;
            neutrino::font_id m_text;
            const tutorials::tutorial* m_opened{nullptr};
            /// The card scroll_into_view() last showed; none before the first.
            int m_scrolled_to{-1};
    };

    /// The cards. A tutorial opens over them, pushed, and pops itself on Escape.
    class cards_scene final : public neutrino::base_scene {
        public:
            /// @p open: the tutorial to open at once, over the cards; none: the cards.
            explicit cards_scene(const tutorials::tutorial* open)
                : m_ui(declare_ui({.font = neutrino::ui_font{m_text.id()}, .colors = launcher_colors()})),
                  m_view(m_heading.id(), m_text.id()),
                  m_open(open) {
                ui(m_ui).show(m_view);
            }

            void on_enter() override {
                if (m_open != nullptr) {
                    neutrino::push_scene(m_open->make_scene());
                    m_open = nullptr;
                }
            }

            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (const tutorials::tutorial* t = m_view.take_opened()) {
                    neutrino::push_scene(t->make_scene());
                }
            }

            void render() override {
            }

        private:
            bios_text m_heading{neutrino::bios_font::vga_8x16};
            bios_text m_text{neutrino::bios_font::cga_8x8};
            neutrino::ui_id m_ui;
            cards_view m_view;
            const tutorials::tutorial* m_open;
    };

    /// The tutorial `neutrino_tutorials <part>` asks for. None for no arguments; none, with a
    /// note on the error output, for arguments that name no part.
    [[nodiscard]] const tutorials::tutorial* asked_for(const std::vector <std::string>& arguments) {
        if (arguments.empty()) {
            return nullptr;
        }
        if (arguments.size() == 1) {
            for (const tutorials::tutorial* t : cards) {
                if (arguments.front() == std::to_string(t->part)) {
                    return t;
                }
            }
        }
        std::cerr << "usage: neutrino_tutorials [part]; the parts are";
        for (const tutorials::tutorial* t : cards) {
            std::cerr << ' ' << t->part;
        }
        std::cerr << '\n';
        return nullptr;
    }

    [[nodiscard]] neutrino::application_config make_config() {
        neutrino::application_config cfg;
        cfg.title = "Neutrino Tutorials";
        cfg.width = window_width;
        cfg.height = window_height;
        cfg.flags = neutrino::window_flags::resizable;
        cfg.logical_size = neutrino::dim{logical_width, logical_height};
        cfg.scale = neutrino::scale_mode::integer_scale;
        return cfg;
    }
}

namespace tutorials {
    std::span <const tutorial* const> all() {
        return cards;
    }

    launcher::launcher()
        : neutrino::application(make_config()) {
    }

    std::unique_ptr <neutrino::base_scene> launcher::create_initial_scene() {
        return std::make_unique <cards_scene>(asked_for(arguments()));
    }
}
