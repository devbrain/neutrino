//
// Created by igor on 20/11/2026.
//

#include <neutrino/video/painter/layer_ops.hh>

#include <exception>
#include <optional>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>

#include "scene/scene_frame.hh"
#include "video/painter/layer_stack.hh"
#include "video/painter/painter_context.hh"
#include "video/painter/painter_state_stack.hh"

namespace neutrino {
    namespace {
        // ENFORCE: not inside a function given to ui_frame::draw_in(), which draws into a cell.
        void require_layers_open(const char* what) {
            const detail::painter_context* c = detail::painter_context::maybe();
            ENFORCE(c == nullptr || !c->layers_closed, what,
                    "inside draw_in(): a cell is drawn with painter calls only");
        }

        // ENFORCE: no canvas is bound (canvas::bind(), WITH_TARGET): a layer is a GPU target.
        void require_no_canvas(const char* what) {
            ENFORCE(detail::bound_canvas() == nullptr, what,
                    "inside WITH_TARGET(canvas): a layer is drawn on the GPU, a canvas on the CPU");
        }

        // The layers of the scene being rendered. ENFORCE: there is one, and it has layers.
        [[nodiscard]] detail::layer_stack& current_layers(const char* what) {
            require_layers_open(what);
            ENFORCE(detail::scene_frame::rendering(), what, "outside a scene's render()");
            auto* layers = detail::scene_frame::get_current_layers_stack();
            ENFORCE(layers != nullptr, what, "in a scene that declared no layers");
            return *layers;
        }
    }

    void push_layer(layer_id lid) {
        require_no_canvas("push_layer");
        current_layers("push_layer").push(lid);
    }

    void pop_layer() {
        require_no_canvas("pop_layer");
        current_layers("pop_layer").pop();
    }

    layer_scope scoped_layer(layer_id lid) {
        return layer_scope{lid};
    }

    layer_scope::layer_scope(layer_id lid) {
        push_layer(lid);
        m_valid = true;                        // only once pushed: a failed push owns nothing
    }

    layer_scope::layer_scope(layer_scope&& other) noexcept
        : m_valid(std::exchange(other.m_valid, false)) {
    }

    layer_scope::~layer_scope() {
        if (!m_valid) {
            return;
        }
        m_valid = false;
        try {
            pop_layer();
        } catch (const std::exception& e) {
            LOG_ERROR("cannot end a scoped_layer push:", e.what());
        } catch (...) {
            LOG_ERROR("cannot end a scoped_layer push");
        }
    }

    namespace {
        // clear() and clear(c): a canvas bound, the canvas; in a scene's render(), what its frame
        // draws on now; outside it, where draws land too — a scene current, as in its update or
        // events — the target bound now, to @p c or to transparent.
        void clear_drawn_on(const std::optional <color>& c) {
            require_layers_open("clear");
            if (const detail::canvas_binding* canvas = detail::bound_canvas()) {
                (void) detail::painter_state_stack::instance(); // ENFORCE: a scene is current
                detail::clear_bound_canvas(*canvas, c);
                return;
            }
            if (detail::scene_frame::rendering()) {
                detail::scene_frame::clear_current(c);
                return;
            }
            (void) detail::painter_state_stack::instance(); // ENFORCE: a scene is current
            if (!detail::target_discards()) {
                detail::clear_bound_target(c.value_or(colors::transparent));
            }
        }
    }

    void clear() {
        clear_drawn_on(std::nullopt);
    }

    void clear(const color& c) {
        clear_drawn_on(c);
    }

    bool needs_redraw(layer_id lid) {
        return current_layers("needs_redraw").needs_redraw(lid);
    }
}
