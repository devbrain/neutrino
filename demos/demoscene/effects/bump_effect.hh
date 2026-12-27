#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>

namespace demoscene {

/**
 * @brief Real-Time 2D Phong Bump Mapping and Embossed Surface Lighting.
 *
 * Origin: Classic 1990s demoscene effect (retro-demoeffects / oldskewlish).
 *
 * Demonstrates:
 * - Surface gradient normal vectors: ∇H = (∂H/∂x, ∂H/∂y).
 * - Precomputed 256x256 Phong specular/diffuse spherical lightmap lookup.
 * - Dynamic moving light source with specular sheen.
 * - Multiple procedural bump heightmaps (Demoscene Emblem, Cyber Circuit, Greek Maze).
 */
class bump_effect final : public effect_base {
public:
    bump_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_lightmap();
    void generate_heightmap(int map_idx);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<uint8_t> m_heightmap;
    std::vector<uint8_t> m_lightmap;

    float m_light_x = 160.0f;
    float m_light_y = 100.0f;
    float m_time = 0.0f;
    bool m_manual_control = false;

    int m_map_idx = 0;      // 0 = Demoscene Emblem, 1 = Cyber Circuit, 2 = Greek Maze
    int m_color_theme = 0;  // 0 = Polished Copper & Gold, 1 = Synthwave Violet, 2 = Silver Steel
};

} // namespace demoscene
