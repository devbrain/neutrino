//
// Created by igor on 10/12/2026.
//

#include <algorithm>
#include <ostream>

#include <failsafe/enforce.hh>

#include <neutrino/ui/ui.hh>

#include "ui/scene_uis.hh"
#include "ui/ui_images.hh"
#include "ui/ui_state.hh"
#include "video/painter/layer_stack.hh"

namespace neutrino {
    // ---- ui_view --------------------------------------------------------------------------

    ui_view::~ui_view() = default;

    // ---- ui_frame -------------------------------------------------------------------------

    ui_frame::operator nkx::ui::context&() const noexcept {
        return m_owner->toolkit();
    }

    ui_frame::operator nkx::context_ref() const noexcept {
        return nkx::context_ref(m_owner->native());
    }

    nkx::ui::context& ui_frame::toolkit() const noexcept {
        return m_owner->toolkit();
    }

    ui_context& ui_frame::ui() const noexcept {
        return m_owner->handle();
    }

    float ui_frame::scale() const noexcept {
        return m_owner->scale();
    }

    void ui_frame::build(ui_view& child) {
        m_owner->build_child(child);
    }

    void ui_frame::draw_in(const nkx::custom_widget_result& widget, const std::function <void(const rect& cell)>& fn) {
        m_owner->draw_in(widget, fn);
    }

    // ---- ui_context -----------------------------------------------------------------------

    ui_context::ui_context(std::unique_ptr <detail::ui_state> state)
        : m_state(std::move(state)) {
        m_state->m_handle = this;
    }

    ui_context::~ui_context() = default;

    void ui_context::show(ui_view& view) {
        m_state->show(view);
    }

    void ui_context::adopt(std::unique_ptr <ui_view> view) {
        m_state->adopt(std::move(view));
    }

    void ui_context::close(ui_view& view) {
        m_state->close(view);
    }

    bool ui_context::shows(const ui_view& view) const noexcept {
        return m_state->shows(view);
    }

    layer_id ui_context::layer() const noexcept {
        return m_state->layer();
    }

    float ui_context::scale() const noexcept {
        return m_state->scale();
    }

    nkx::ui::context& ui_context::toolkit() noexcept {
        return m_state->toolkit();
    }

    ui_frame& ui_context::frame() {
        return m_state->frame();
    }

    bool ui_context::typing() const noexcept {
        return m_state->typing();
    }

    // ---- ui_id ----------------------------------------------------------------------------

    std::ostream& operator<<(std::ostream& os, const ui_id& v) {
        os << '(';
        if (v.m_scene == ui_id::INVALID) {
            os << "INVALID";
        } else {
            os << v.m_scene;
        }
        os << ':';
        if (v.m_index == ui_id::INVALID) {
            os << "INVALID";
        } else {
            os << v.m_index;
        }
        return os << ')';
    }

    // ---- a layer as an image --------------------------------------------------------------

    struct nk_image to_nk_image(const layer_id& layer) {
        detail::scene_uis* uis = detail::scene_uis::current();
        ENFORCE(uis != nullptr, "to_nk_image(layer_id) outside the build of a UI (a view's build, WITH_UI)");
        const detail::layer_stack& layers = uis->layers();
        ENFORCE(std::ranges::find(layers.layers(), layer) != layers.layers().end(),
                "to_nk_image: layer", layer, "is not one of the scene's");
        const dim size = layers.units(layer);
        const int id = detail::require_ui_images().id_of(layer);
        uis->note_layer_image();
        return detail::ui_image(id, size, rect{0, 0, size.width, size.height});
    }
}
