//
// Created by igor on 10/12/2026.
//

#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <sdlpp/events/events.hh>

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/ui/ui.hh>
#include <neutrino/ui/ui_id.hh>
#include <neutrino/video/painter/layer_id.hh>

namespace neutrino::detail {
    class layer_stack;
    class ui_state;

    /**
     * @brief The UIs one scene declared (render_model.md R59), in declaration order, and what
     *        the scene manager does with them each frame.
     *
     * A UI declared later is above the ones before it: its layer is declared later. Events
     * and the input snapshot go to the topmost first. Made by the scene's first declare_ui(),
     * which may run on any thread; everything else runs on the main thread.
     */
    class scene_uis {
        public:
            /// @brief The UIs of the scene whose layers are @p layers, which outlive them.
            explicit scene_uis(layer_stack& layers);
            ~scene_uis();
            scene_uis(const scene_uis&) = delete;
            scene_uis& operator=(const scene_uis&) = delete;

            /// @brief A new UI on @p layer, a layer of this scene declared for it.
            [[nodiscard]] ui_id declare(layer_id layer, const ui_config& config);

            /// @brief The UI @p id names. ENFORCE: one of these UIs.
            [[nodiscard]] ui_context& get(ui_id id);

            /// @brief The scene's layers.
            [[nodiscard]] layer_stack& layers() const noexcept { return m_layers; }

            // ---- input ---------------------------------------------------------------------

            /**
             * @brief Offers @p e to the UIs shown in the last frame, the topmost first, until
             *        one takes it; true if one did. A motion that one takes is away from the
             *        ones under it.
             * @param held The mouse buttons SDL holds down after @p e (SDL_BUTTON_MASK).
             */
            [[nodiscard]] bool offer(const sdlpp::event& e, std::uint32_t held);

            /// @brief The mouse is over something above every UI here.
            void mouse_away();

            /// @brief Clears from @p in what the UIs took, the topmost first.
            void mask(input_snapshot& in) const;

            /// @brief The topmost UI shown whose text field has the keyboard; null if none.
            [[nodiscard]] const ui_state* typing() const noexcept;

            // ---- the frame -----------------------------------------------------------------

            /// @brief Builds every UI's views (ui_state::build()), as the current UIs.
            void build();

            /// @brief Ends every UI's frame and draws it on its layer (ui_state::finish()). In
            ///        the scene's frame, after its render().
            void finish();

            /// @brief Every UI lets go (ui_state::let_go()): the scene gets no events.
            void let_go();

            /// @brief Every UI skips the frame (ui_state::skip_frame()): the scene is not drawn.
            void skip_frame();

            /**
             * @brief Makes @p uis the current UIs while it lives: those whose frame is being
             *        built, which to_nk_image(layer_id) reads the scene's layers from. Opened by
             *        build(), and by the scene manager around a scene's render(). Scopes do not
             *        nest. Not movable.
             */
            class current_scope {
                public:
                    explicit current_scope(scene_uis& uis);
                    ~current_scope();
                    current_scope(const current_scope&) = delete;
                    current_scope& operator=(const current_scope&) = delete;
            };

            /// @brief The current UIs (current_scope); null outside a scope.
            [[nodiscard]] static scene_uis* current() noexcept;

            /// @brief Whether build() is running the views.
            [[nodiscard]] bool building() const noexcept { return m_building; }

            /// @brief to_nk_image(layer_id) gave an id to one of the scene's layers: the
            ///        destructor forgets them (ui_images::forget_layers). Main thread only.
            void note_layer_image() noexcept { m_layer_images = true; }

        private:
            [[nodiscard]] static std::uint32_t next_serial() noexcept;
            [[nodiscard]] static ui_state& state_of(ui_context& ui) noexcept;
            [[nodiscard]] static const ui_state& state_of(const ui_context& ui) noexcept;

            layer_stack& m_layers;
            std::uint32_t m_serial;
            std::vector <std::unique_ptr <ui_context>> m_uis;   ///< declaration order: bottom first
            bool m_building{false};                              ///< build() is running the views
            bool m_layer_images{false};                          ///< note_layer_image() was called
    };
}
