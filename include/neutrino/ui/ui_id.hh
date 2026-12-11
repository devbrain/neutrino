//
// Created by igor on 10/12/2026.
//

#pragma once

#include <cstdint>
#include <limits>
#include <iosfwd>

#include <neutrino/neutrino_export.h>

namespace neutrino {
    namespace detail {
        class scene_uis;
    }
    class NEUTRINO_EXPORT ui_id;
    /// @brief Writes @p v as `(serial:index)`, with `INVALID` for a part that names nothing.
    NEUTRINO_EXPORT std::ostream& operator << (std::ostream& os, const ui_id& v);

    /**
     * @brief Names one UI of one scene: what `declare_ui` returns (render_model.md R59).
     *
     * A small value, as layer_id is. It holds the serial of the scene's UIs that declared it and
     * the UI's index, its place in declaration order. Every call checks both, so a UI of another
     * scene is rejected. It owns nothing: the UI lives as long as its scene.
     *
     * A default-constructed id names no UI; using it fails ENFORCE.
     */
    class NEUTRINO_EXPORT ui_id {
        friend class detail::scene_uis;
        friend std::ostream& operator << (std::ostream& os, const ui_id& v);
        public:
            /// @brief An id that names no UI.
            ui_id() = default;

            /// @brief True when both name the same UI of the same scene.
            friend bool operator==(ui_id, ui_id) = default;

            /// @brief True if the id was made by declare_ui: it names a UI. It does not say that
            ///        the scene still exists.
            explicit operator bool() const noexcept {
                return m_scene != INVALID && m_index != INVALID;
            }

        private:
            ui_id(std::uint32_t scene, std::uint32_t idx)
                : m_scene(scene), m_index(idx) {
            }

            /// The value of either field when it names nothing; no scene's UIs take it as a serial.
            static constexpr auto INVALID = std::numeric_limits<std::uint32_t>::max();

            std::uint32_t m_scene{INVALID}; ///< The serial of the scene's UIs that declared it; INVALID: none.
            std::uint32_t m_index{INVALID}; ///< Its position in declaration order; INVALID: none.
    };
}
