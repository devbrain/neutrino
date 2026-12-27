#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>

#include <array>
#include <vector>

namespace demoscene {

/**
 * @brief 2D Sine Mesh Texture Distortion & Rubber-Sheet Deform.
 *
 * Origin: distort.cpp & distortlogo.cpp by Johan Gardhage (Demoresearch).
 *
 * Demonstrates:
 * - Real-time 2D non-linear displacement coordinate mapping: (x', y') = (x + dx(x, y, t), y + dy(x, y, t)).
 * - 4 distortion engines:
 *   1. Liquid Rubber Sheet (authentic compound harmonic field from distort.cpp).
 *   2. Underwater Flag Ripple (drifting horizontal and vertical sine waves).
 *   3. Swirling Polar Vortex (rotational twist around moving focal center).
 *   4. CRT Barrel & TV Sync Wobble (scanline jitter and magnetic tube distortion).
 * - Rich procedural demoscene background scenes.
 */
class mesh_distort_effect final : public effect_base {
public:
    mesh_distort_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

    enum class DistortMode {
        LiquidRubber = 0,
        UnderwaterFlag,
        PolarVortex,
        CrtWobble,
        Count
    };

private:
    void reset();
    void init_palette();
    void render_source_scene(int scene_id, uint8_t* dst);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    // Internal 320x200 pristine source scene buffer
    std::array<uint8_t, screen_pixel_count> m_source_buffer{};

    // Scene 0's title lines, the BIOS font at 3x, as pixel masks
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::bitmask m_title;
    neutrino::bitmask m_subtitle;

    DistortMode m_distort_mode = DistortMode::LiquidRubber;
    int m_scene_id = 0; // 0=Copper Logo, 1=Checker Horizon, 2=Cyber Grid

    float m_amplitude = 18.0f;
    float m_frequency = 1.0f;
    float m_time = 0.0f;
};

} // namespace demoscene
