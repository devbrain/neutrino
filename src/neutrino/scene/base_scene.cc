//
// Created by igor on 04/03/2026.
//

#include <neutrino/scene/base_scene.hh>

#include <utility>

#include <failsafe/enforce.hh>

#include "video/painter/camera_projection.hh"
#include "video/painter/layer_stack.hh"
#include "video/painter/scene_canvas.hh"
#include "video/painter/painter_state_stack.hh"
#if NEUTRINO_WITH_UI
#include <neutrino/ui/ui.hh>
#include "ui/scene_uis.hh"
#endif

namespace neutrino {
    base_scene::base_scene()
        : m_scene_canvas(std::make_unique <detail::scene_canvas>()),
          m_painter_state_stack(std::make_unique <detail::painter_state_stack>()) {
    }

    base_scene::~base_scene() = default;

    void base_scene::on_resize([[maybe_unused]] dim size) {
    }

    void base_scene::handle_event([[maybe_unused]] const sdlpp::event& ev) {
    }

    scene_flags base_scene::flags() const {
        return scene_flags::hides_below | scene_flags::pauses_below;
    }

    void base_scene::set_compositor(compositor c) {
        ENFORCE(static_cast <bool>(c), "set_compositor with an empty compositor; "
                                       "set_compositor(default_compositor) puts the default back");
        ENFORCE(!m_layer_stack || !m_layer_stack->combining(),
                "set_compositor inside the scene's own compositor");
        m_compositor = std::move(c);
    }

    const compositor& base_scene::get_compositor() const noexcept {
        return m_compositor;
    }

    layer_style& base_scene::style_of(layer_id lid) {
        ENFORCE(m_layer_stack != nullptr, "style_of in a scene that declared no layers");
        ENFORCE(lid != m_layer_stack->base_layer(),
                "the base layer is drawn as it is: declare a layer for drawing that must move or fade");
        return m_layer_stack->style(lid);
    }

    std::optional <world_pos> base_scene::world_under(layer_id lid, render_pos p, const camera& cam) const {
        ENFORCE(m_layer_stack != nullptr, "world_under in a scene that declared no layers");
        detail::check_camera(cam);
        const auto q = m_layer_stack->layer_point(lid, fpoint{p.x, p.y});
        if (!q) {
            return std::nullopt;                          // a scale of 0 hides the layer
        }
        // In the part of the layer drawn: its source, in the layer's units, or all of it.
        const dim units = m_layer_stack->units(lid);
        const rect drawn = m_layer_stack->style(lid).source.value_or(rect{0, 0, units.width, units.height});
        const bool on = q->x >= static_cast <float>(drawn.x) && q->x < static_cast <float>(drawn.x + drawn.w)
                        && q->y >= static_cast <float>(drawn.y) && q->y < static_cast <float>(drawn.y + drawn.h);
        if (!on) {
            return std::nullopt;                          // NaN lands here too
        }
        return detail::world_at(render_pos{q->x, q->y}, cam, units, "world_under:");
    }

    layer_id base_scene::declare_layer(const layer_settings& settings) {
        if (!m_layer_stack) {
            // No geometry yet: the first begin_frame() gives it the target's.
            m_layer_stack = std::make_unique <detail::layer_stack>(detail::target_geometry{});
        }
        return m_layer_stack->declare(settings);
    }

#if NEUTRINO_WITH_UI
    ui_id base_scene::declare_ui(const ui_config& config) {
        ENFORCE(!m_uis || !m_uis->building(),
                "declare_ui() while the scene's UIs are built: declare UIs in the scene's constructor");
        const layer_id layer = declare_layer();   // the UI's own, above what came before
        if (!m_uis) {
            m_uis.reset(new detail::scene_uis(*m_layer_stack));
        }
        return m_uis->declare(layer, config);
    }

    ui_id base_scene::declare_ui() {
        return declare_ui(ui_config{});
    }

    ui_context& base_scene::ui(ui_id id) {
        ENFORCE(m_uis != nullptr, "ui() in a scene that declared no UI");
        return m_uis->get(id);
    }
#endif

    namespace detail {
        void scene_uis_deleter::operator()(scene_uis* uis) const noexcept {
#if NEUTRINO_WITH_UI
            delete uis;
#else
            // Without the UI subsystem nothing makes one: the pointer is always null.
            (void) uis;
#endif
        }
    }
}

