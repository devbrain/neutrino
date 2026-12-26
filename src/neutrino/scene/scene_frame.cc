//
// Created by igor on 20/11/2026.
//

#include <failsafe/enforce.hh>

#include <neutrino/video/device.hh>
#include <neutrino/video/painter/painter_state.hh>

#include "scene_frame.hh"
#include "scene_context_access.hh"
#include "running_transition.hh"
#include "video/painter/scene_canvas.hh"
#include "video/painter/composite_draw.hh"
#include "video/painter/layer_stack.hh"
#include "video/painter/painter_context.hh"
#include "video/texture/target_geometry.hh"

namespace neutrino::detail {
    render_shortcuts& shortcuts() noexcept {
        static render_shortcuts s;
        return s;
    }

    bool is_default_compositor(const compositor& c) noexcept {
        const auto* f = c.target <void (*)(composition&)>();
        return f && *f == &default_compositor;
    }

    scene_frame::scene_frame(base_scene* scene, std::span <const texture* const> below, frame_target onto,
                             const running_transition* over)
        : m_layers(scene_context_access::layer_stack_of(scene)),
          m_scene_canvas(scene_context_access::scene_canvas_of(scene)),
          m_compositor(scene_context_access::compositor_of(scene)),
          m_below(below),
          m_over(over),
          m_bound_before(painter_context::instance().bound) {
        ENFORCE(!rendering(), "a scene is already being rendered");
        // The scene's painter state for render() and its compositor, before anything is
        // bound: the scene canvas or the base layer takes its clip.
        if (scene != nullptr) {
            m_painter.emplace(*scene_context_access::painter_state_stack_of(scene));
        }
        // The target bound now is the one the scene manager draws into: the scene canvas and the
        // layers mirror it.
        const target_geometry geometry = bound_target_geometry();
        if (onto == frame_target::bound_target) {
            ENFORCE(!m_layers, "a scene with layers is drawn onto its scene canvas");
            if (m_scene_canvas) {
                // Not used this frame: an every-frame scene canvas gives its texture back, and shows
                // nothing (has_content() is false), so it is neither copied nor below().
                m_scene_canvas->release_every_frame();
                m_scene_canvas->begin_frame(geometry);
                m_scene_canvas = nullptr;
            }
        } else if (m_scene_canvas) {
            m_scene_canvas->begin_frame(geometry);
        }
        if (m_layers) {
            m_layers->begin_frame(geometry);   // resize, reset the flags, push the base layer
        } else if (m_scene_canvas) {
            m_scene_canvas_binding = m_scene_canvas->bind(); // render() draws onto the scene canvas
            if (!m_scene_canvas_binding && onto != frame_target::scene_canvas_or_bound_target) {
                // Its drawing would land under the scenes below it, copied into the target
                // later, or be overwritten by them: it does nothing instead.
                m_discard.emplace();
            }
        }
        // With neither, render() draws into the target bound now.
        // Only now: if anything above throws, the destructor does not run, and nothing is set.
        painter_context::instance().frame = this;
    }

    void scene_frame::finish() {
        // First: if end_frame() fails, it has already ended every push.
        m_finished = true;
        if (m_layers) {
            m_layers->end_frame();             // fails if a layer is left pushed
            combine();
        } else if (m_scene_canvas) {
            // Nothing tells the scene canvas a draw landed on it, so a render() that returned
            // counts as having drawn.
            m_scene_canvas->note_drawn();
        }
        draw_over();
        if (m_scene_canvas) {
            m_scene_canvas->end_frame();
        }
        m_scene_canvas_binding.reset();        // the target from before the frame again
        m_discard.reset();
        if (m_painter) {
            m_painter->finish("the frame");    // a push left is undone, then fails
        }
    }

    void scene_frame::combine() {
        // Pushing and declaring fail until it ends, however the compositor ends.
        struct combining {
            layer_stack& layers;
            explicit combining(layer_stack& l) : layers(l) { layers.begin_combine(); }
            ~combining() { layers.end_combine(); }
            combining(const combining&) = delete;
            combining& operator=(const combining&) = delete;
        } const guard{*m_layers};

        // The base layer's texture as the scene canvas: drawing it onto a cleared scene canvas would
        // copy it exactly, so the declared layers go straight onto it instead.
        texture* base = m_layers->base_texture();
        const bool share = shortcuts().base_layer_as_scene_canvas && !m_over && base && m_scene_canvas
                           && m_scene_canvas->redraw() == redraw_mode::every_frame && m_compositor
                           && is_default_compositor(*m_compositor)
                           && is_identity_style(m_layers->style(m_layers->base_layer()));
        if (share) {
            if (auto binding = m_layers->bind_base()) {
                m_layers->draw_declared();     // the default compositor, the base layer aside
                m_scene_canvas->share(*base);
            }
        } else if (m_scene_canvas && m_compositor && *m_compositor) {
            // Cleared unless redrawn on demand. Without a texture the compositor is skipped:
            // it would draw into the target below, before the scene canvases under this one.
            if (auto binding = m_scene_canvas->bind()) {
                // The default painter state, not what render() left. It ends before the
                // binding, while the scene canvas is still bound.
                const auto state = scoped_state(painter_state{});
                painter_state_stack& painter = painter_state_stack::instance();
                const std::size_t inside = painter.depth();
                if (is_default_compositor(*m_compositor)) {
                    m_layers->draw_all();      // what it does, with the presentation off once
                } else {
                    composition c(*m_layers, m_below);
                    (*m_compositor)(c);
                }
                painter.end_call(inside, "the compositor");
                m_scene_canvas->note_drawn();
            }
        }
        // After the compositor: needs_redraw() keeps one answer for the whole frame.
        m_layers->mark_drawn();
    }

    void scene_frame::draw_over() {
        if (!m_over || m_discard) {
            return;                            // none, or the scene canvas could not be made
        }
        // Onto the scene canvas: still bound from render() in a scene without layers; bound again
        // after the compositor in one with layers, which continues on what it drew. A scene canvas
        // that cannot be made discards the transition, as it does the scene's drawing. With
        // neither, into the target bound before the frame, where the scene drew.
        const bool into_target = draws_into_target();
        std::optional <renderer_target_scope> binding;
        if (!into_target && !m_scene_canvas_binding) {
            binding = m_scene_canvas ? m_scene_canvas->bind() : std::nullopt;
            if (!binding) {
                return;
            }
        }
        {
            // The default painter state, not what render() left, as for a compositor.
            const auto state = scoped_state(painter_state{});
            painter_state_stack& painter = painter_state_stack::instance();
            const std::size_t inside = painter.depth();
            m_over->draw();
            painter.end_call(inside, "the transition");
        }
        if (!into_target) {
            m_scene_canvas->note_drawn();
        }
    }

    scene_frame::~scene_frame() {
        if (!m_finished && m_layers) {
            m_layers->abort_frame();           // render() threw: end every push
        }
        m_scene_canvas_binding.reset();        // never throws
        m_discard.reset();
        if (painter_context* c = painter_context::maybe()) {
            c->frame = nullptr;
        }
        // Then m_painter ends: the pushes render() left if it threw are undone, and the
        // painter state current before the frame is back. Never throws.
    }

    const texture* scene_frame::own_target() const {
        if (m_layers) {
            return m_layers->current_target();
        }
        if (m_scene_canvas_binding) {
            return m_scene_canvas->get();
        }
        return m_bound_before;                 // drawing straight into it, or discarding
    }

    void scene_frame::clear_current(const std::optional <color>& c) {
        ENFORCE(rendering(), "clear() outside a scene's render()");
        painter_context& context = painter_context::instance();
        const scene_frame& f = *context.frame;
        const texture* own = f.own_target();
        if (target_discards()) {
            return;                            // a layer or a scene canvas that could not be made
        }
        if (context.bound != own) {
            // A texture of the game's, bound in render() (texture::bind(), WITH_TARGET,
            // compose()): to transparent, as compose() clears one
            clear_bound_target(c.value_or(colors::transparent));
        } else if (c) {
            clear_bound_target(*c);            // the frame's own target, whatever its clear colour
        } else if (f.m_layers) {
            f.m_layers->clear_current();
        } else if (f.m_scene_canvas_binding) {
            f.m_scene_canvas->clear();
        } else {
            // Drawing straight into the target: the scene's picture is the target,
            // cleared as the window is, to black.
            clear_bound_target(colors::black);
        }
    }

    bool scene_frame::draws_into_target() const {
        if (m_layers) {
            return false;                      // into its layers; a failed base layer discards
        }
        return !m_scene_canvas_binding && !m_discard;
    }

    bool scene_frame::rendering() noexcept {
        const painter_context* c = painter_context::maybe();
        return c != nullptr && c->frame != nullptr;
    }

    layer_stack* scene_frame::get_current_layers_stack() noexcept {
        const painter_context* c = painter_context::maybe();
        return c != nullptr && c->frame != nullptr ? c->frame->m_layers : nullptr;
    }
}
