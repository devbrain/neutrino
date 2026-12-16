//
// The tutorials the launcher shows: each one's card, and the scene the card opens.
//

#pragma once

#include <neutrino/scene/base_scene.hh>

#include <memory>
#include <string_view>

namespace tutorials {
    /// @brief A tutorial as the launcher shows it: its card, and the scene the card opens.
    ///
    /// A tutorial's directory defines one at the end of its tutorial.cc; the launcher lists them
    /// (launcher.cc). The scene is pushed over the cards and pops itself on Escape, which goes
    /// back to them.
    struct tutorial {
        int part;                  ///< Its part in its series: "Part 6" on the card, and `neutrino_tutorials 6`.
        std::string_view title;    ///< Its title, as its page's, without "Part N:".
        std::string_view summary;  ///< One line under the title.
        std::unique_ptr <neutrino::base_scene> (*make_scene)(); ///< Makes its scene.
    };

    // The drawing series, each defined in its tutorial.cc.
    extern const tutorial drawing_01_primitives_and_ui;
    extern const tutorial drawing_04_render_textures;
    extern const tutorial drawing_05_colors;
    extern const tutorial drawing_06_layers;
    extern const tutorial drawing_07_blend_modes;
    extern const tutorial drawing_08_shake_and_transitions;
    extern const tutorial drawing_09_scrolling_layers;
    extern const tutorial drawing_10_reflection_and_haze;
    extern const tutorial drawing_11_pause_overlay;
    extern const tutorial drawing_12_night_lake;
    extern const tutorial drawing_13_lines_curves_and_fills;
    extern const tutorial drawing_14_ui_panel;
    extern const tutorial drawing_15_meshes_and_effects;
    extern const tutorial drawing_16_layer_effects_and_transitions;
}
