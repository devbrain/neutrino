//
// Created by igor on 10/12/2026.
//

#pragma once

/**
 * @file ui.hh
 * @brief The UI: lib_nuklearpp's core and toolkit on a layer of a scene, its input routed and its
 *        frame drawn by the engine.
 *
 * A scene declares a UI in its constructor, as it declares layers: `declare_ui(config)` gives
 * the UI a layer of its own, at its place in declaration order, and an id; `ui(id)` reaches it.
 * The game's UI is classes deriving ui_view, whose `build` describes their windows from the
 * game's state once per frame, after the scene's fixed_update and before its render(), so a
 * view's clicks change the game outside drawing. render() may add windows inline with WITH_UI.
 *
 * @code
 * class panel : public neutrino::ui_view {
 *     public:
 *         explicit panel(neutrino::atlas_address coin) : m_coin(coin) {}
 *         void build(neutrino::ui_frame& ui) override {
 *             nkx_window(ui, "Panel", nkx::rect{0, 0, 120, 240}, nkx::window_flags::border) {
 *                 nkx_row(ui, 24, 1) {
 *                     if (nkx::button(ui, m_coin, "Buy")) ++bought;
 *                 }
 *             }
 *         }
 *         int bought = 0;
 *         neutrino::atlas_address m_coin;
 * };
 *
 * class map_scene : public neutrino::base_scene {
 *     public:
 *         map_scene() {
 *             m_map = declare_layer();
 *             m_ui = declare_ui({.scale = 2});
 *             ui(m_ui).show(m_panel);
 *         }
 *         void render() override {
 *             WITH_LAYER(m_map) { draw_map(); }
 *             WITH_UI(m_ui, ui) {
 *                 nkx_window(ui, "Info", nkx::rect{140, 10, 100, 40}, nkx::window_flags::border) { ... }
 *             }
 *         }
 *     private:
 *         neutrino::layer_id m_map;
 *         neutrino::ui_id m_ui;
 *         panel m_panel{neutrino::load_picture("coin.png")};
 * };
 * @endcode
 *
 * **Input.** Before a scene's handle_event, its UIs, the topmost first, are offered each event.
 * A UI takes a press while the mouse is over one of its windows, or anywhere while one of its
 * popups, menus or modal dialogs is open; it takes motion and the wheel there too unless a press
 * that is not the UI's is held, and wherever the mouse goes while it holds a press. It takes the
 * keyboard while a text field, a modal or a menu has it; a release goes where its press went.
 * The scene gets an event only if no UI took it, and its fixed_update gets the input snapshot
 * with what its UIs took cleared: their buttons and keys, the wheel they took, and the pointer
 * (not on the screen) while it is over them and no press that is not theirs is held.
 * A scene with `passes_input` passes on only what its UIs left. Global actions do not fire on
 * the keys a text field with the keyboard uses.
 *
 * **Units.** The UI is laid out in units of `ui_config::scale` render pixels, on its layer: the
 * mouse is mapped through the layer's style and divided by the scale.
 */

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <nuklearpp/nuklearpp.hh>
#include <nuklearpp/ui/ui.hh>

#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/ui/engine_types.hh>
#include <neutrino/ui/ui_id.hh>
#include <neutrino/video/painter/layer_id.hh>

namespace neutrino {
    class ui_frame;
    class ui_context;

    namespace detail {
        class ui_state;
        class scene_uis;
    }

    /// @brief How a UI looks and how large its units are: what declare_ui() takes.
    struct ui_config {
        /// Render pixels per UI unit: positions, line widths and text are multiplied by it, mouse
        /// positions divided by it. Whole values keep bitmap fonts and one-pixel lines crisp.
        float scale{1.0f};
        /// The default font, of every text that names none; unset: the VGA BIOS font (8 × 16).
        std::optional <ui_font> font{};
        /// The colours Nuklear's style is built from; unset: Nuklear's own.
        std::optional <nkx::color_table> colors{};
        /// The toolkit's look over the style (menus, dialogs, frames); a view may override it for
        /// its part with nkx_ui_theme_override.
        nkx::ui::theme theme{};
    };

    /**
     * @brief A part of a game's UI: windows described from the game's state once per frame.
     *
     * A view is shown by `ui(id).show(view)`, which the scene keeps, or made by
     * `ui(id).open<T>(...)`, which the UI keeps; `ui(id).close(view)` stops it after the frame.
     * A view may build child views (ui_frame::build).
     */
    class NEUTRINO_EXPORT ui_view {
        public:
            virtual ~ui_view();

            /**
             * @brief Describes the view's windows, once per frame, after the scene's
             *        fixed_update and before its render().
             *
             * @p ui converts to the toolkit's context (`nkx::ui::context&`) and to the core's
             * (`nkx::context_ref`), so lib_nuklearpp's calls take it as it is. Only lib_nuklearpp
             * calls and the game's state belong here; engine drawing goes through
             * ui_frame::draw_in().
             */
            virtual void build(ui_frame& ui) = 0;

        protected:
            ui_view() = default;
            ui_view(const ui_view&) = default;
            ui_view& operator=(const ui_view&) = default;
    };

    /**
     * @brief A UI's frame while it is built: what ui_view::build gets, and what WITH_UI names.
     *
     * Converts to the toolkit's context and to the core's, and carries the engine's calls.
     * Valid while the frame is open: from the build of the views to the end of the scene's
     * render().
     */
    class NEUTRINO_EXPORT ui_frame {
        friend class detail::ui_state;
        public:
            ui_frame(const ui_frame&) = delete;
            ui_frame& operator=(const ui_frame&) = delete;

            /// @brief The toolkit's context, for `nkx::ui::` calls.
            operator nkx::ui::context&() const noexcept; // NOLINT(google-explicit-constructor)
            /// @brief The core's context, for `nkx::` calls.
            operator nkx::context_ref() const noexcept; // NOLINT(google-explicit-constructor)

            /// @brief The toolkit's context.
            [[nodiscard]] nkx::ui::context& toolkit() const noexcept;
            /// @brief The UI whose frame this is: to show, open or close views.
            [[nodiscard]] ui_context& ui() const noexcept;
            /// @brief Render pixels per UI unit (ui_config::scale).
            [[nodiscard]] float scale() const noexcept;

            /// @brief Builds @p child now, in this frame: a view's part kept as a view of its own.
            void build(ui_view& child);

            /**
             * @brief Draws with the painter into @p widget's cell, at once: calls @p fn with the
             *        cell, in render pixels from its top-left, while the painter draws into a
             *        render target of the cell's size (the UI scale applied).
             *
             * The frame shows the target as an image at the widget's place in its window's
             * order, the window's scissor applied; the UI keeps the target and reuses it while
             * the size stays. @p fn draws with the scene's painter state without its clip. Only
             * painter calls belong in @p fn: push_layer, pop_layer, needs_redraw and clear()
             * fail ENFORCE, in a view's build and in render() alike.
             * A blend other than `blend` combines with the cell's transparent background, not
             * with the UI under the widget. Content that changes rarely (a minimap) can instead
             * live on an on-demand layer shown as an image (to_nk_image(layer_id)). A widget
             * scrolled out of view draws nothing and does not call @p fn.
             *
             * @code
             * const auto map = nkx::custom_widget(ui);
             * ui.draw_in(map, [&](const neutrino::rect& cell) { draw_minimap(cell); });
             * @endcode
             */
            void draw_in(const nkx::custom_widget_result& widget, const std::function <void(const rect& cell)>& fn);

        private:
            explicit ui_frame(detail::ui_state& owner) noexcept
                : m_owner(&owner) {
            }

            detail::ui_state* m_owner;
    };

    /**
     * @brief One UI of a scene: its views, its layer, its toolkit; what `ui(id)` reaches.
     *
     * Lives as long as its scene.
     */
    class NEUTRINO_EXPORT ui_context {
        friend class detail::ui_state;
        friend class detail::scene_uis;
        public:
            ~ui_context();
            ui_context(const ui_context&) = delete;
            ui_context& operator=(const ui_context&) = delete;

            /// @brief Shows @p view from the next build on, after the views shown before; the
            ///        scene keeps it alive while it is shown. Showing a shown view does nothing.
            void show(ui_view& view);

            /**
             * @brief Makes a view of type @p T from @p args, which the UI keeps, and shows it;
             *        returns it to wire (`dialog.on_ok = ...`). close() destroys it.
             */
            template<std::derived_from <ui_view> T, typename... Args>
            T& open(Args&&... args) {
                auto made = std::make_unique <T>(std::forward <Args>(args)...);
                T& view = *made;
                adopt(std::move(made));
                return view;
            }

            /// @brief Stops building @p view after the frame being built, or at once between
            ///        frames; a view open() made is then destroyed. A view not shown is ignored.
            void close(ui_view& view);

            /// @brief True while @p view is shown (and not closed).
            [[nodiscard]] bool shows(const ui_view& view) const noexcept;

            /// @brief The UI's layer: its style moves, scales or fades the whole UI, the mouse
            ///        mapped through it.
            [[nodiscard]] layer_id layer() const noexcept;

            /// @brief Render pixels per UI unit (ui_config::scale).
            [[nodiscard]] float scale() const noexcept;

            /// @brief The toolkit's context: its painters, its theme overrides, its keys.
            [[nodiscard]] nkx::ui::context& toolkit() noexcept;

            /// @brief The frame being built: during the views' build and the scene's render().
            ///        ENFORCE: a frame is open.
            [[nodiscard]] ui_frame& frame();

            /// @brief True while a text field of this UI has the keyboard (as of its last frame).
            [[nodiscard]] bool typing() const noexcept;

        private:
            explicit ui_context(std::unique_ptr <detail::ui_state> state);

            void adopt(std::unique_ptr <ui_view> view);

            std::unique_ptr <detail::ui_state> m_state;
    };
}

/**
 * @brief Runs the block that follows with @p name, a `neutrino::ui_frame&`, naming the open
 *        frame of the scene's UI @p id: windows added inline, in render(), to the frame its
 *        views were built into.
 *
 * @code
 * void render() override {
 *     WITH_UI(m_ui, ui) {
 *         nkx_window(ui, "Debug", nkx::rect{0, 0, 120, 60}, nkx::window_flags::title) {
 *             nkx_row(ui, 18, 1) {
 *                 nkx::label(ui, "FPS");
 *             }
 *         }
 *     }
 * }
 * @endcode
 *
 * For a scene's own member functions (it calls `this->ui(id)`). A statement that runs the
 * block after it, as WITH_LAYER is: an else after the block belongs to the caller's own if.
 * ENFORCE: as ui_context::frame().
 */
#define WITH_UI(id, name) \
    if (::neutrino::ui_frame& name = this->ui(id).frame(); false) { \
    } else
