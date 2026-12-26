//
// Created by igor on 23/11/2026.
//
#include "scene_context_access.hh"

#include <string>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

namespace neutrino::detail {
    namespace {
        // "hides_below | pauses_below", "none".
        [[nodiscard]] std::string describe(scene_flags flags) {
            std::string out;
            const auto add = [&](scene_flags bit, const char* name) {
                if (has(flags, bit)) {
                    out += out.empty() ? name : std::string(" | ") + name;
                }
            };
            add(scene_flags::hides_below, "hides_below");
            add(scene_flags::pauses_below, "pauses_below");
            add(scene_flags::passes_input, "passes_input");
            return out.empty() ? "none" : out;
        }
    }

    layer_stack* scene_context_access::layer_stack_of(base_scene* scene) noexcept {
        return scene ? scene->m_layer_stack.get() : nullptr;
    }

    scene_uis* scene_context_access::uis_of(base_scene* scene) noexcept {
        return scene ? scene->m_uis.get() : nullptr;
    }

    scene_canvas* scene_context_access::scene_canvas_of(base_scene* scene) noexcept {
        return scene ? scene->m_scene_canvas.get() : nullptr;
    }

    const compositor* scene_context_access::compositor_of(base_scene* scene) noexcept {
        return scene ? &scene->m_compositor : nullptr;
    }

    painter_state_stack* scene_context_access::painter_state_stack_of(base_scene* scene) noexcept {
        return scene ? scene->m_painter_state_stack.get() : nullptr;
    }

    void scene_context_access::fix_flags(base_scene& scene) {
        scene.m_flags_on_stack = scene.flags();
    }

    scene_flags scene_context_access::flags_of(const base_scene& scene) {
        ENFORCE(scene.m_flags_on_stack.has_value(), "scene flags read before the scene entered the stack");
        const scene_flags fixed = *scene.m_flags_on_stack;
        if (const scene_flags now = scene.flags(); now != fixed) {
            THROW_RUNTIME("a scene's flags() changed while it is on the stack, from", describe(fixed), "to",
                          describe(now), "(R55): they are read once, when it enters the stack");
        }
        return fixed;
    }

    bool scene_context_access::paused(const base_scene& scene) noexcept {
        return scene.m_paused;
    }

    void scene_context_access::set_paused(base_scene& scene, bool paused) noexcept {
        scene.m_paused = paused;
    }
}
