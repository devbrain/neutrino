//
// Created by igor on 10/12/2026.
//

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>

#include <failsafe/enforce.hh>

#include <nuklearpp/backend/sdlpp_toolkit.hh>

#include <neutrino/video/device.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/texture/texture.hh>

#include "services/service_access.hh"
#include "ui/scene_uis.hh"
#include "ui/ui_draw.hh"
#include "ui/ui_fonts.hh"
#include "ui/ui_images.hh"
#include "ui/ui_state.hh"
#include "video/painter/layer_stack.hh"
#include "video/painter/painter_context.hh"
#include "video/texture/texture_allocator.hh"
#include "video/texture/texture_spec.hh"

namespace neutrino::detail {
    namespace {
        /// Where the mouse is for a UI it is not over: far outside every window.
        constexpr float away = -1.0e6f;

        /// The mouse buttons the input snapshot reads, by sdlpp's numbers (1..5).
        constexpr std::array <sdlpp::mouse_button, 5> snapshot_buttons = {
            sdlpp::mouse_button::left, sdlpp::mouse_button::middle, sdlpp::mouse_button::right,
            sdlpp::mouse_button::x1, sdlpp::mouse_button::x2
        };
    }

    ui_state::ui_state(scene_uis& owner, layer_id layer, const ui_config& config)
        : m_owner(owner),
          m_layer(layer),
          m_config(config),
          m_frame(*this) {
        ENFORCE(std::isfinite(config.scale) && config.scale > 0.0f,
                "a UI's scale must be finite and positive:", config.scale);
        // The font comes at the first build, on the main thread: a scene may be made on any.
        ENFORCE(nk_init_default(&m_ctx, nullptr), "the UI's Nuklear context could not be made");
        nkx::sdlpp::use_sdl_clipboard(&m_ctx);
        if (config.colors) {
            nkx::set_style_colors(nkx::context_ref(&m_ctx), *config.colors);
        }
        m_toolkit = std::make_unique <nkx::ui::context>(nkx::context_ref(&m_ctx));
        m_toolkit->set_theme_overrides(config.theme);
        begin_input();
        mouse_away();                        // until SDL says where the mouse is: not at (0, 0)
    }

    ui_state::~ui_state() {
        m_views.clear();     // a view open() made goes before the toolkit it may hold state in
        m_toolkit.reset();
        nk_free(&m_ctx);
    }

    layer_stack& ui_state::layers() const {
        return m_owner.layers();
    }

    ui_frame& ui_state::frame() {
        ENFORCE(m_frame_open, "a UI's frame is reached outside its build and the scene's render()");
        return m_frame;
    }

    // ---- views ------------------------------------------------------------------------------

    void ui_state::show(ui_view& view) {
        const auto found = std::ranges::find(m_views, &view, &shown_view::view);
        if (found != m_views.end()) {
            found->closed = false;           // shown again before its close took effect
            return;
        }
        m_views.push_back({&view, nullptr, false});
    }

    void ui_state::adopt(std::unique_ptr <ui_view> view) {
        ENFORCE(view != nullptr, "a UI cannot open a null view");
        ui_view* raw = view.get();
        m_views.push_back({raw, std::move(view), false});
    }

    void ui_state::close(ui_view& view) {
        const auto found = std::ranges::find(m_views, &view, &shown_view::view);
        if (found == m_views.end()) {
            return;
        }
        found->closed = true;
        if (!m_frame_open) {
            drop_closed();
        }
    }

    bool ui_state::shows(const ui_view& view) const noexcept {
        const auto found = std::ranges::find(m_views, &view, &shown_view::view);
        return found != m_views.end() && !found->closed;
    }

    void ui_state::drop_closed() {
        std::erase_if(m_views, [](const shown_view& v) { return v.closed; });
    }

    void ui_state::build_child(ui_view& child) {
        ENFORCE(m_frame_open, "a view is built outside its UI's frame");
        child.build(m_frame);
    }

    // ---- the frame --------------------------------------------------------------------------

    void ui_state::begin_input() {
        nk_input_begin(&m_ctx);
        m_input_open = true;
        m_released.reset();
        m_buttons_released = {};
        m_wheel_taken = false;
    }

    void ui_state::build() {
        ENFORCE(!m_frame_open, "a UI's frame is built twice without being drawn");
        if (m_input_open) {
            nk_input_end(&m_ctx);
            m_input_open = false;
        }
        const auto now = std::chrono::steady_clock::now();
        if (m_last_build) {
            m_ctx.delta_time_seconds = std::chrono::duration <float>(now - *m_last_build).count();
        }
        m_last_build = now;
        if (m_ctx.style.font == nullptr) {
            ui_fonts& fonts = require_ui_fonts();
            nk_style_set_font(&m_ctx, &fonts.get(m_config.font.value_or(ui_font{fonts.default_font()})));
        }

        // Menus, popups and maximized windows stay inside the UI's layer.
        const dim units = layers().units(m_layer);
        m_toolkit->set_viewport(nkx::rect{0.0f, 0.0f, static_cast <float>(units.width) / m_config.scale,
                                          static_cast <float>(units.height) / m_config.scale});
        m_toolkit->begin_frame();
        m_frame_open = true;
        for (auto& target : m_targets) {
            target.used = false;
        }
        // The views shown now; a view shown while building is built from the next frame on.
        const std::size_t count = m_views.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (!m_views[i].closed) {
                m_views[i].view->build(m_frame);
            }
        }
        require_ui_fonts().rethrow_failure();
    }

    void ui_state::skip_frame() {
        let_go();
        m_shown = false;
        if (m_input_open) {
            nk_input_end(&m_ctx);
        }
        begin_input();
    }

    void ui_state::let_go() {
        if (m_input_open) {
            for (int b = 0; b < NK_BUTTON_MAX; ++b) {
                if (m_ctx.input.mouse.buttons[b].down) {
                    nk_input_button(&m_ctx, static_cast <nk_buttons>(b), static_cast <int>(away), static_cast <int>(away),
                                    nk_false);
                }
            }
            m_nk_keys.release_all(&m_ctx);
            nkx::sdlpp::input_motion(&m_ctx, nk_vec2(away, away));
        }
        m_buttons = {};
        m_keys.reset();
        m_mouse_over = false;
    }

    void ui_state::finish() {
        if (!m_frame_open) {
            return;
        }
        m_frame_open = false;
        m_toolkit->end_frame();
        require_ui_fonts().rethrow_failure();

        // The claims of the next frame's events come from this frame.
        m_typing = nkx::wants_keyboard(nkx::context_ref(&m_ctx));
        m_keyboard = m_typing || nkx::ui::any_modal_open(*m_toolkit) || nkx::ui::any_menu_open(*m_toolkit);
        m_text_area.reset();
        m_field_flags.reset();
        if (m_typing) {
            if (const auto focus = m_toolkit->text_focus()) {
                m_field_flags = focus->flags;
                if (focus->caret) {
                    m_text_area = window_rect(*focus->caret);
                }
            }
        }

        WITH_LAYER(m_layer) {
            draw_frame(m_ctx, *this);
        }
        nk_clear(&m_ctx);
        // draw_in's targets this frame did not use go back to the pool.
        std::erase_if(m_targets, [](const cell_target& t) { return !t.used; });
        drop_closed();
        m_shown = true;
        begin_input();
        // Windows opened or closed under a mouse that did not move: over the UI or not is what
        // this frame left (nk_clear dropped the windows it did not build), not what the last
        // motion found.
        m_mouse_over = has_mouse();
    }

    std::optional <rect> ui_state::window_rect(const nkx::rect& r) const {
        const std::array <fpoint, 4> corners = {
            fpoint{r.x, r.y}, fpoint{r.x + r.w, r.y}, fpoint{r.x, r.y + r.h}, fpoint{r.x + r.w, r.y + r.h}
        };
        float left = 0, top = 0, right = 0, bottom = 0;
        bool first = true;
        for (const fpoint& c : corners) {
            const auto render = layers().render_point(m_layer, fpoint{c.x * m_config.scale, c.y * m_config.scale});
            if (!render) {
                return std::nullopt;         // the layer is hidden
            }
            const fpoint w = to_window_coords(*render);
            left = first ? w.x : std::min(left, w.x);
            top = first ? w.y : std::min(top, w.y);
            right = first ? w.x : std::max(right, w.x);
            bottom = first ? w.y : std::max(bottom, w.y);
            first = false;
        }
        const int x = static_cast <int>(std::floor(left));
        const int y = static_cast <int>(std::floor(top));
        return rect{x, y, static_cast <int>(std::ceil(right)) - x, static_cast <int>(std::ceil(bottom)) - y};
    }

    // ---- draw_in ----------------------------------------------------------------------------

    void ui_state::draw_in(const nkx::custom_widget_result& widget, const std::function <void(const rect&)>& fn) {
        ENFORCE(m_frame_open, "draw_in is called outside its UI's frame");
        ENFORCE(widget.context == &m_ctx, "draw_in is given a widget of another UI");
        ENFORCE(m_ctx.current != nullptr, "draw_in is called outside a window");
        if (!widget.visible || widget.bounds.w <= 0.0f || widget.bounds.h <= 0.0f) {
            return;
        }
        const dim size{static_cast <int>(std::lround(widget.bounds.w * m_config.scale)),
                       static_cast <int>(std::lround(widget.bounds.h * m_config.scale))};
        if (size.width <= 0 || size.height <= 0) {
            return;
        }
        // A target of this size not used yet this frame, else a new one.
        auto found = std::ranges::find_if(m_targets, [&](const cell_target& t) { return !t.used && t.size == size; });
        if (found == m_targets.end()) {
            m_targets.push_back({require_texture_allocator().acquire(texture_spec{size, colors::transparent}), size,
                                 false});
            found = std::prev(m_targets.end());
        }
        found->used = true;
        const int id = -static_cast <int>(std::distance(m_targets.begin(), found)) - 1;
        if (found->target) {
            texture& t = found->target.get();
            // The scene's painter state, without its clip: a clip is in the scene's target's
            // coordinates, not the cell's.
            painter_state state = get_painter_state();
            state.clip.reset();
            // The scene's layers are out of reach while fn draws into the cell.
            detail::painter_context& painter = detail::painter_context::instance();
            const bool was_closed = std::exchange(painter.layers_closed, true);
            struct reopen {
                detail::painter_context& painter;
                bool was;
                ~reopen() { painter.layers_closed = was; }
            } const reopen_layers{painter, was_closed};
            WITH_STATE(state) {
                WITH_TARGET(t, colors::transparent) {
                    fn(rect{0, 0, size.width, size.height});
                }
            }
        }
        // Shown at the widget's place, in its window's order and under its scissor.
        const struct nk_image img = ui_image(id, size, rect{0, 0, size.width, size.height});
        nk_draw_image(nk_window_get_canvas(&m_ctx),
                      nk_rect(widget.bounds.x, widget.bounds.y, widget.bounds.w, widget.bounds.h), &img,
                      nk_rgb(255, 255, 255));
    }

    const texture* ui_state::drawn_in(int image_id) const noexcept {
        if (image_id >= 0) {
            return nullptr;
        }
        const auto index = static_cast <std::size_t>(-(image_id + 1));
        if (index >= m_targets.size() || !m_targets[index].target) {
            return nullptr;
        }
        return &m_targets[index].target.get();
    }

    // ---- input ------------------------------------------------------------------------------

    struct nk_vec2 ui_state::ui_point(float window_x, float window_y) const {
        const fpoint render = to_render_coords(fpoint{window_x, window_y});
        const auto in_layer = layers().layer_point(m_layer, render);
        if (!in_layer) {
            return nk_vec2(away, away);      // the layer is hidden: nothing of the UI is there
        }
        return nk_vec2(in_layer->x / m_config.scale, in_layer->y / m_config.scale);
    }

    bool ui_state::has_mouse() const {
        const nkx::context_ref ctx(const_cast <nk_context*>(&m_ctx));
        return nkx::wants_mouse(ctx) || nkx::any_popup_open(ctx) || nkx::ui::any_modal_open(*m_toolkit) ||
               nkx::ui::any_menu_open(*m_toolkit);
    }

    void ui_state::feed(const sdlpp::event& e) {
        // Every event reaches both, as lib_nuklearpp's SDL host gives them: the toolkit consumes
        // nothing, and Nuklear's text fields need the same keys.
        (void) nkx::sdlpp::toolkit_event(*m_toolkit, e);
        (void) nkx::sdlpp::input_event(&m_ctx, m_nk_keys, e, [this](float x, float y) { return ui_point(x, y); });
    }

    void ui_state::mouse_away() {
        // A UI holding a press keeps the mouse: its drag goes on wherever the mouse is.
        if (m_input_open && std::ranges::find(m_buttons, owner::ui) == m_buttons.end()) {
            nkx::sdlpp::input_motion(&m_ctx, nk_vec2(away, away));
            m_mouse_over = false;
        }
    }

    bool ui_state::mouse_taken() const {
        // A drag goes on where it started: the UI's own, or what is under the UI. A press the UI
        // never saw (made before it was shown, or taken by a UI above it) is not the UI's either.
        bool holds = false;
        bool foreign = false;
        for (std::size_t i = 1; i < m_buttons.size(); ++i) {
            const bool down = (m_held & (1u << (i - 1))) != 0;
            holds = holds || m_buttons[i] == owner::ui;
            foreign = foreign || m_buttons[i] == owner::below || (down && m_buttons[i] != owner::ui);
        }
        return holds || (m_mouse_over && !foreign);
    }

    bool ui_state::offer(const sdlpp::event& e, std::uint32_t held) {
        if (!m_input_open || !m_shown) {
            return false;
        }
        m_held = held;
        if (e.as <sdlpp::mouse_motion_event>() != nullptr) {
            feed(e);
            m_mouse_over = has_mouse();
            return mouse_taken();
        }
        if (const auto* b = e.as <sdlpp::mouse_button_event>()) {
            const std::size_t index = b->button;
            if (index == 0 || index >= m_buttons.size()) {
                return false;                // a button neither Nuklear nor the input snapshot reads
            }
            // The press lands where SDL says the mouse is: the mouse is moved there first.
            nkx::sdlpp::input_motion(&m_ctx, ui_point(b->x, b->y));
            m_mouse_over = has_mouse();
            bool taken = false;
            if (b->down) {
                taken = m_mouse_over;
                m_buttons[index] = taken ? owner::ui : owner::below;
            } else {
                taken = m_buttons[index] == owner::ui; // a release goes where its press went
                m_buttons_released[index] = m_buttons_released[index] || taken;
                m_buttons[index] = owner::none;
            }
            feed(e);
            return taken;
        }
        if (const auto* w = e.as <sdlpp::mouse_wheel_event>()) {
            // The wheel turns where SDL says the mouse is: windows may have changed under a
            // still mouse, and a UI shown under it has seen no motion.
            nkx::sdlpp::input_motion(&m_ctx, ui_point(w->mouse_x, w->mouse_y));
            m_mouse_over = has_mouse();
            const bool taken = mouse_taken();
            if (taken) {
                feed(e);                     // Nuklear scrolls the window under its mouse
            }
            m_wheel_taken = m_wheel_taken || taken;
            return taken;
        }
        if (const auto* k = e.as <sdlpp::keyboard_event>()) {
            return offer_key(e, *k);
        }
        if (e.as <sdlpp::text_input_event>() != nullptr) {
            if (!m_typing) {
                return false;                // the text is for whoever started text input
            }
            feed(e);
            return true;
        }
        if (e.as <sdlpp::text_editing_event>() != nullptr ||
            e.as <sdlpp::text_editing_candidates_event>() != nullptr) {
            return m_typing;                 // an IME's composition, for the field typed in
        }
        return false;
    }

    bool ui_state::offer_key(const sdlpp::event& e, const sdlpp::keyboard_event& k) {
        const auto scan = static_cast <std::size_t>(k.scan);
        const bool tracked = scan < m_keys.size();
        bool taken = false;
        if (k.down) {
            if (tracked && m_keys.test(scan)) {
                taken = true;                    // a repeat of the UI's press
            } else if (!k.repeat) {
                // Escape closes a menu, a popup or a modal: the UI's whenever one is open.
                const bool closes = k.key == sdlpp::keycodes::escape &&
                                    (m_toolkit->wants_escape() || nkx::any_popup_open(nkx::context_ref(&m_ctx)));
                taken = m_keyboard || closes;
                if (taken && tracked) {
                    m_keys.set(scan);
                }
            }
        } else if (tracked && m_keys.test(scan)) {
            taken = true;                        // a release goes where its press went
            m_keys.reset(scan);
            m_released.set(scan);
        }
        feed(e);
        return taken;
    }

    namespace {
        /// Keys a text field edits with, whatever Ctrl does to them.
        [[nodiscard]] bool editing_key(key k) noexcept {
            switch (k) {
                case key::backspace:
                case key::delete_key:
                case key::return_key:
                case key::kp_enter:
                case key::tab:
                case key::escape:
                case key::left:
                case key::right:
                case key::up:
                case key::down:
                case key::home:
                case key::end:
                case key::pageup:
                case key::pagedown:
                case key::insert:                // inserting or replacing
                    return true;
                default:
                    // The keypad types digits and signs, or moves with Num Lock off.
                    return sdlpp::is_keypad_key(k);
            }
        }

        [[nodiscard]] bool any_of(modifier held, modifier group) noexcept {
            return (held & group) != modifier::none;
        }
    }

    void ui_state::mask_field_keys(input_snapshot& in) const {
        if (!m_typing) {
            return;
        }
        const modifier held = in.modifiers();
        if (any_of(held, modifier::alt) || any_of(held, modifier::gui)) {
            return;                              // with Alt or GUI the keys are the application's
        }
        const bool ctrl = any_of(held, modifier::ctrl);
        const auto flags = m_field_flags.value_or(nkx::flags <nkx::edit_flags>{nkx::edit_flags::clipboard});
        const bool clipboard = flags.has(nkx::edit_flags::clipboard);
        for (std::size_t scan = 0; scan < input_snapshot::max_scancodes; ++scan) {
            const auto k = static_cast <key>(scan);
            if (!in.pressed(k)) {
                continue;
            }
            bool used = editing_key(k);
            if (!used) {
                // By the keycode the key's events carry, as the field reads it (a layout
                // without Latin letters gives QWERTY's, SDL's default keycode options).
                const keycode code = sdlpp::scancode_to_keycode(k, sdlpp::keymod::none, true);
                if (!ctrl) {
                    used = sdlpp::is_character_key(code);
                } else {
                    // The field's Ctrl+letter commands, as lib_nuklearpp's input maps them; copy, cut
                    // and paste only when the field has the clipboard.
                    const auto c = static_cast <std::uint32_t>(code);
                    const auto command = c >= 'a' && c <= 'z'
                                             ? nkx::text_shortcut(static_cast <char32_t>(c - 'a' + 'A'))
                                             : std::nullopt;
                    const bool clipboard_command = command == nkx::input_key::copy ||
                                                   command == nkx::input_key::cut ||
                                                   command == nkx::input_key::paste;
                    used = command.has_value() && (clipboard || !clipboard_command);
                }
            }
            if (used) {
                in.set_key(k, {});
            }
        }
    }

    void ui_state::mask(input_snapshot& in) const {
        bool below_holds = false;
        for (const auto b : snapshot_buttons) {
            const auto index = static_cast <std::size_t>(b);
            // A press the UI let through, or one it never saw, held across it.
            below_holds = below_holds || m_buttons[index] == owner::below ||
                          (in.held(b) && m_buttons[index] != owner::ui);
            if (m_buttons[index] == owner::ui || m_buttons_released[index]) {
                in.set_mouse(b, {});
            }
        }
        // Over the UI, the pointer and the wheel are the UI's, unless a press that is not the
        // UI's is dragged across it.
        if (m_mouse_over && !below_holds) {
            pointer_state pointer = in.pointer();
            pointer.on_screen = false;
            in.set_pointer(pointer);
            in.set_wheel(0);
        } else if (m_wheel_taken) {
            in.set_wheel(0);
        }
        const auto taken = m_keys | m_released;
        for (std::size_t scan = 0; scan < taken.size(); ++scan) {
            if (taken.test(scan)) {
                in.set_key(static_cast <key>(scan), {});
            }
        }
    }
}
