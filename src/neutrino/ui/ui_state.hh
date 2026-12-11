//
// Created by igor on 10/12/2026.
//

#pragma once

#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <sdlpp/events/events.hh>

#include <nuklearpp/backend/sdlpp_input.hh>
#include <nuklearpp/nuklear.hh>

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/ui/ui.hh>

#include "video/texture/texture_handle.hh"

namespace neutrino {
    class texture;
}

namespace neutrino::detail {
    class layer_stack;
    class scene_uis;

    /**
     * @brief One UI of a scene (render_model.md R59): its Nuklear context and toolkit, its views,
     *        its share of the input and its frame, drawn on its layer.
     *
     * The engine runs a frame in four steps: offer() each event between frames; mask() the
     * scene's input snapshot; build() the views after the fixed steps; finish() after the
     * scene's render(), which draws the frame on the layer and opens the next frame's input.
     * Events reach Nuklear and the toolkit as lib_nuklearpp's SDL host gives them
     * (nkx::sdlpp::input_event, nkx::sdlpp::toolkit_event), the mouse mapped through the UI's
     * layer.
     */
    class ui_state {
        public:
            /// @brief A UI of @p owner's scene on layer @p layer, made with its scene, on any
            ///        thread: its font is taken at the first build(). ENFORCE: the scale is
            ///        finite and positive.
            ui_state(scene_uis& owner, layer_id layer, const ui_config& config);
            ~ui_state();
            ui_state(const ui_state&) = delete;
            ui_state& operator=(const ui_state&) = delete;

            // ---- input -----------------------------------------------------------------------

            /**
             * @brief Feeds @p e to Nuklear and the toolkit, and returns true if the UI takes it:
             *        a motion or the wheel while the UI has the mouse and no press that is not
             *        its own is held (one it let through, or one it never saw), or while it
             *        holds a press; a press over it; a key while it has the keyboard; text and
             *        an input method's composition while a text field has it; a release whose
             *        press it took. False, and nothing fed, while a frame is open or while the
             *        UI was not drawn in the last frame (shown()). @p held is the mouse buttons
             *        SDL holds down after @p e (SDL_BUTTON_MASK), followed over every event, as
             *        a UI sees only those offered to it.
             */
            [[nodiscard]] bool offer(const sdlpp::event& e, std::uint32_t held);

            /// @brief The mouse is over something above: this UI's windows are not hovered.
            ///        Nothing while the UI holds a press: its drag goes on wherever the mouse is.
            void mouse_away();

            /// @brief Lets go of what the UI holds: Nuklear's buttons and keys are released and
            ///        the mouse is away, and no press is the UI's any more. For a UI that stops
            ///        getting events: its scene is covered or hidden.
            void let_go();

            /// @brief True if the UI was drawn in the last frame: only then is it offered events.
            [[nodiscard]] bool shown() const noexcept { return m_shown; }

            /// @brief Clears from @p in what the UI took: its buttons and keys, and the wheel and
            ///        the pointer while the mouse is over it and no press that is not its own is
            ///        held; the wheel, too, when the UI took it.
            void mask(input_snapshot& in) const;

            /// @brief True while a text field has the keyboard, as of the last frame.
            [[nodiscard]] bool typing() const noexcept { return m_typing; }

            /**
             * @brief Clears from @p in the keys pressed now that the text field with the
             *        keyboard uses, for the global actions (R59); nothing while none has it.
             *
             * Its text keys (no Ctrl, Alt or GUI held; Shift may be), its editing keys
             * (Backspace, Delete, Enter, Tab, Esc, the arrows, Home, End, Page Up and Down,
             * Insert, the keypad; not with Alt or GUI) and its shortcuts, nkx::text_shortcut's
             * Ctrl+letters (A, Z, Y, R, B, E; C, X and V when it uses the clipboard). A key is
             * read as its key events carry it, as lib_nuklearpp's input reads it. A field the
             * toolkit does not report (a core nkx::edit) counts as using the clipboard.
             */
            void mask_field_keys(input_snapshot& in) const;

            // ---- the frame ---------------------------------------------------------------------

            /// @brief Closes the input, opens the toolkit's frame and builds the views.
            ///        ENFORCE: no frame is open.
            void build();

            /// @brief For a UI whose scene is not drawn this frame: lets go (let_go()), throws
            ///        away the input fed since the last frame, and is not shown().
            void skip_frame();

            /**
             * @brief Ends the frame: the toolkit raises its modals and draws its menus, the
             *        claims are taken for the next frame, the frame is drawn on the UI's layer
             *        with the painter, and the next frame's input opens. In the scene's frame,
             *        after its render(). Nothing if no frame is open.
             */
            void finish();

            /// @brief True between build() and finish().
            [[nodiscard]] bool frame_open() const noexcept { return m_frame_open; }

            /// @brief Where the caret of the toolkit text field with the keyboard is, in window
            ///        coordinates, for the input method's window; nothing while none has it or
            ///        the UI's layer is hidden. As of the last finish().
            [[nodiscard]] std::optional <rect> text_area() const noexcept { return m_text_area; }

            // ---- the public face ---------------------------------------------------------------

            [[nodiscard]] ui_context& handle() noexcept { return *m_handle; }
            [[nodiscard]] ui_frame& frame();
            [[nodiscard]] nkx::ui::context& toolkit() noexcept { return *m_toolkit; }
            [[nodiscard]] nk_context* native() noexcept { return &m_ctx; }
            [[nodiscard]] layer_id layer() const noexcept { return m_layer; }
            [[nodiscard]] float scale() const noexcept { return m_config.scale; }

            void show(ui_view& view);
            void adopt(std::unique_ptr <ui_view> view);
            void close(ui_view& view);
            [[nodiscard]] bool shows(const ui_view& view) const noexcept;
            void build_child(ui_view& child);
            void draw_in(const nkx::custom_widget_result& widget, const std::function <void(const rect&)>& fn);

            /// @brief The texture a draw_in image of this frame names (ids below 0); null for
            ///        any other id.
            [[nodiscard]] const texture* drawn_in(int image_id) const noexcept;

            /// @brief The layers of the UI's scene.
            [[nodiscard]] layer_stack& layers() const;

        private:
            friend class neutrino::ui_context;

            /// Where a button's current press went: to the UI, or past it (a UI below, the scene).
            enum class owner : std::uint8_t { none, ui, below };

            struct shown_view {
                ui_view* view{nullptr};
                std::unique_ptr <ui_view> owned;  ///< set for a view open() made
                bool closed{false};
            };

            struct cell_target {
                texture_handle target;
                dim size{0, 0};
                bool used{false};                 ///< drawn this frame
            };

            void begin_input();
            [[nodiscard]] bool has_mouse() const;
            /// The mouse is the UI's: it holds a press, or the mouse is over it and no press that
            /// is not its own is held.
            [[nodiscard]] bool mouse_taken() const;
            /// The UI's point under window point (x, y): through the window's mapping to render
            /// space, the layer's style and the UI scale.
            [[nodiscard]] struct nk_vec2 ui_point(float window_x, float window_y) const;
            [[nodiscard]] bool offer_key(const sdlpp::event& e, const sdlpp::keyboard_event& k);
            void feed(const sdlpp::event& e);
            /// The window rectangle covering @p r, a rectangle of the UI.
            [[nodiscard]] std::optional <rect> window_rect(const nkx::rect& r) const;
            void drop_closed();

            scene_uis& m_owner;
            layer_id m_layer;
            ui_config m_config;
            nk_context m_ctx{};
            std::unique_ptr <nkx::ui::context> m_toolkit;
            ui_frame m_frame;
            ui_context* m_handle{nullptr};          ///< the ui_context that owns this state

            std::vector <shown_view> m_views;
            bool m_frame_open{false};
            bool m_input_open{false};
            bool m_shown{false};                  ///< drawn in the last frame
            std::optional <std::chrono::steady_clock::time_point> m_last_build;

            // Input (R59): where each press went, the mouse, the claims of the last frame.
            nkx::sdlpp::key_state m_nk_keys;      ///< the keys given to Nuklear
            std::array <owner, 6> m_buttons{};    ///< by sdlpp mouse button (1..5)
            std::bitset <input_snapshot::max_scancodes> m_keys;         ///< pressed onto the UI, held
            std::bitset <input_snapshot::max_scancodes> m_released;     ///< taken by the UI, released this frame
            std::array <bool, 6> m_buttons_released{};                  ///< taken by the UI, released this frame
            bool m_mouse_over{false};             ///< the mouse is over the UI's windows, as Nuklear has them
            std::uint32_t m_held{0};              ///< the buttons SDL holds down (SDL_BUTTON_MASK), as of the last event offered
            bool m_wheel_taken{false};            ///< the UI took the wheel this frame
            bool m_keyboard{false};               ///< a text field, a modal or a menu has the keyboard
            bool m_typing{false};                 ///< a text field has it
            std::optional <rect> m_text_area;
            /// The flags of the toolkit text field with the keyboard; none for a core field.
            std::optional <nkx::flags <nkx::edit_flags>> m_field_flags;

            std::vector <cell_target> m_targets;  ///< draw_in's, image id -(i + 1)
    };
}
