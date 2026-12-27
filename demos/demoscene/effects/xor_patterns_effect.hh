#pragma once

#include "effect_base.hh"
#include "../screen.hh"

namespace demoscene {

/**
 * @brief Bitwise XOR Fractal Automata, Concentric Circles & Sierpinski Carpets.
 *
 * Origin: Classic 1980s-1990s demoscene staple (Johan Gardhage / xorcircles.cpp, Sean Palmer).
 *
 * Demonstrates:
 * - Bitwise coordinate superposition generating infinite self-similar Sierpinski fractal lattices:
 *   C(x, y) = (x ⊕ y) mod 256.
 * - Dynamic moving multi-center circular distance XOR: C(x, y) = r₁(x, y) ⊕ r₂(x, y).
 * - Animated 8-bit modular XOR automata mandala.
 * - Moving centers and time-shifted coordinates producing continuous hypnotic motion.
 */
class xor_patterns_effect final : public effect_base {
public:
    xor_patterns_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    int m_mode = 0;          // 0 = Orbital XOR Circles, 1 = Sierpinski Fractal Carpet, 2 = Bitwise Automata Mandala
    int m_theme = 0;         // 0 = Neon Amethyst, 1 = Amber Flame, 2 = Laser Cyan, 3 = Phosphor Green
    float m_scale = 1.0f;
    float m_pan_x = 0.0f;
    float m_pan_y = 0.0f;
    float m_time = 0.0f;
};

} // namespace demoscene
