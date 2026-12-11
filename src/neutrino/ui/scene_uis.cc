//
// Created by igor on 10/12/2026.
//

#include <algorithm>
#include <atomic>
#include <limits>

#include <failsafe/enforce.hh>

#include "services/application_scoped.hh"
#include "ui/scene_uis.hh"
#include "ui/ui_images.hh"
#include "ui/ui_state.hh"
#include "video/painter/layer_stack.hh"

namespace neutrino::detail {
    namespace {
        /// The UIs being built or drawn now (main thread only).
        scene_uis* s_current = nullptr;
    }

    std::uint32_t scene_uis::next_serial() noexcept {
        // Scenes may be made on any thread: a loading thread, say.
        static std::atomic <std::uint32_t> s_counter{0};
        for (;;) {
            const std::uint32_t serial = s_counter.fetch_add(1, std::memory_order_relaxed);
            if (serial != std::numeric_limits <std::uint32_t>::max()) {
                return serial;
            }
        }
    }

    scene_uis::scene_uis(layer_stack& layers)
        : m_layers(layers),
          m_serial(next_serial()) {
    }

    scene_uis::~scene_uis() {
        // Only a scene whose layers were images touches the application's table: on the main
        // thread, where they were given. A scene made and dropped elsewhere never was.
        if (!m_layer_images) {
            return;
        }
        if (ui_images* images = application_scoped <ui_images>::maybe()) {
            images->forget_layers([this](const layer_id& lid) {
                return std::ranges::find(m_layers.layers(), lid) != m_layers.layers().end();
            });
        }
    }

    ui_state& scene_uis::state_of(ui_context& ui) noexcept {
        return *ui.m_state;
    }

    const ui_state& scene_uis::state_of(const ui_context& ui) noexcept {
        return *ui.m_state;
    }

    ui_id scene_uis::declare(layer_id layer, const ui_config& config) {
        ENFORCE(!m_building, "declare_ui() while the scene's UIs are built: declare UIs in the scene's constructor");
        ENFORCE(m_uis.size() < std::numeric_limits <std::uint32_t>::max() - 1, "a scene has too many UIs");
        auto state = std::make_unique <ui_state>(*this, layer, config);
        m_uis.push_back(std::unique_ptr <ui_context>(new ui_context(std::move(state))));
        return ui_id{m_serial, static_cast <std::uint32_t>(m_uis.size() - 1)};
    }

    ui_context& scene_uis::get(ui_id id) {
        ENFORCE(static_cast <bool>(id), "a UI id that names no UI:", id);
        ENFORCE(id.m_scene == m_serial && id.m_index < m_uis.size(), "UI", id, "is not one of this scene's");
        return *m_uis[id.m_index];
    }

    // ---- input ----------------------------------------------------------------------------

    bool scene_uis::offer(const sdlpp::event& e, std::uint32_t held) {
        const bool motion = e.as <sdlpp::mouse_motion_event>() != nullptr;
        bool taken = false;
        for (auto it = m_uis.rbegin(); it != m_uis.rend(); ++it) {
            ui_state& ui = state_of(**it);
            if (taken) {
                if (motion) {
                    ui.mouse_away();         // under the UI that has the mouse
                }
                continue;
            }
            taken = ui.offer(e, held);
        }
        return taken;
    }

    void scene_uis::mouse_away() {
        for (auto& ui : m_uis) {
            state_of(*ui).mouse_away();
        }
    }

    void scene_uis::mask(input_snapshot& in) const {
        for (auto it = m_uis.rbegin(); it != m_uis.rend(); ++it) {
            state_of(**it).mask(in);
        }
    }

    const ui_state* scene_uis::typing() const noexcept {
        for (auto it = m_uis.rbegin(); it != m_uis.rend(); ++it) {
            const ui_state& ui = state_of(**it);
            if (ui.shown() && ui.typing()) {
                return &ui;
            }
        }
        return nullptr;
    }

    // ---- the frame ------------------------------------------------------------------------

    void scene_uis::build() {
        const current_scope current(*this);
        // The views run inside the loop: one that declared a UI would grow m_uis under it.
        struct building {
            bool& flag;
            explicit building(bool& f) noexcept : flag(f) { flag = true; }
            ~building() { flag = false; }
            building(const building&) = delete;
            building& operator=(const building&) = delete;
        } const guard(m_building);
        for (auto& ui : m_uis) {
            state_of(*ui).build();
        }
    }

    void scene_uis::finish() {
        for (auto& ui : m_uis) {
            state_of(*ui).finish();
        }
    }

    void scene_uis::let_go() {
        for (auto& ui : m_uis) {
            state_of(*ui).let_go();
        }
    }

    void scene_uis::skip_frame() {
        for (auto& ui : m_uis) {
            state_of(*ui).skip_frame();
        }
    }

    // ---- the current UIs ------------------------------------------------------------------

    scene_uis::current_scope::current_scope(scene_uis& uis) {
        ENFORCE(s_current == nullptr, "the UIs of two scenes are built at once");
        s_current = &uis;
    }

    scene_uis::current_scope::~current_scope() {
        s_current = nullptr;
    }

    scene_uis* scene_uis::current() noexcept {
        return s_current;
    }
}
