//
// Created by igor on 27/12/2026.
//

#pragma once

// A canvas bound by canvas::bind() (WITH_TARGET), as the painter draws into it: the canvas lends
// the painter a renderer of its pixels. Internal.

#include <neutrino/geometry_types.hh>
#include <sdlpp/video/surface_renderer.hh>

namespace neutrino::detail {
    // Made by the canvas's pixels (detail::canvas_core), which outlive every binding of them: a
    // canvas_target_scope holds them while they are bound, though the canvas itself may go or be
    // assigned meanwhile.
    class canvas_binding {
        public:
            canvas_binding(sdlpp::surface_renderer& renderer, dim size, bool indexed, bool& changed) noexcept
                : m_renderer(&renderer), m_size(size), m_indexed(indexed), m_changed(&changed) {
            }

            // The renderer the painter's calls draw with, on the canvas's pixels. Its colour,
            // blend, line style and clip are scratch: every call sets them from the painter
            // state, and the canvas's own members draw with a renderer of their own.
            [[nodiscard]] sdlpp::surface_renderer& renderer() const noexcept { return *m_renderer; }
            // Render space inside the block: the canvas's pixels.
            [[nodiscard]] dim size() const noexcept { return m_size; }
            [[nodiscard]] bool indexed() const noexcept { return m_indexed; }
            // A painter call drew: the pixels go up at the canvas's next present().
            void drawn() const noexcept { *m_changed = true; }

        private:
            sdlpp::surface_renderer* m_renderer;
            dim m_size;
            bool m_indexed;
            bool* m_changed;
    };
}
