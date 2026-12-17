#pragma once

#include <memory>
#include <vector>

#include <neutrino/neutrino.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/text/font.hh>
#include "effects/effect_base.hh"

namespace demoscene {

/**
 * @brief Master coordinator scene for the Neutrino Demoscene Gallery.
 *
 * Responsibilities:
 * - Hosts and switches between all demoscene effects (Wormhole, Voxel, Rotate3D, Bobs, Plasma, Stars, Lens).
 * - Dispatches input and fixed updates to the active effect.
 * - Renders the educational retro HUD (formula, 1994 DOS notes, interactive controls) using embedded BIOS font.
 */
class gallery_scene final : public neutrino::base_scene {
public:
    gallery_scene();
    ~gallery_scene() override = default;

    void on_enter() override;
    void on_exit() override;

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render() override;

    void switch_effect(size_t index);
    void next_effect();
    void prev_effect();

private:
    void render_hud(const neutrino::rect& viewport);

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8); // the HUD's
    std::vector<std::unique_ptr<effect_base>> m_effects;
    size_t m_active_index = 0;
    bool m_show_hud = true;

    // Live telemetry
    float m_fps = 60.0f;
    float m_fps_timer = 0.0f;
    int m_frame_count = 0;
};

} // namespace demoscene
