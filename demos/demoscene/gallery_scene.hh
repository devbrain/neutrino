#pragma once

#include <cstddef>
#include <memory>

#include <neutrino/neutrino.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/text/font.hh>
#include "effects/effect_base.hh"

namespace demoscene {

/**
 * @brief Master coordinator scene for the Neutrino Demoscene Gallery.
 *
 * Responsibilities:
 * - Shows the registered effects (effects.hh) one at a time: an effect is made when it is
 *   opened and destroyed when it is left.
 * - Dispatches input and fixed updates to the effect shown.
 * - Renders the educational retro HUD (formula, 1994 DOS notes, interactive controls) using embedded BIOS font.
 */
class gallery_scene final : public neutrino::base_scene {
public:
    gallery_scene();
    ~gallery_scene() override = default;

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render() override;

    void switch_effect(size_t index);
    void next_effect();
    void prev_effect();

private:
    void render_hud(const neutrino::rect& viewport);

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8); // the HUD's
    std::unique_ptr<effect_base> m_effect; // the one shown
    size_t m_active_index = 0;
    bool m_show_hud = true;
};

} // namespace demoscene
