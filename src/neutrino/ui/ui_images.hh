//
// Created by igor on 10/12/2026.
//

#pragma once

#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <nuklearpp/nuklear.hh>

#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/layer_id.hh>

namespace neutrino::detail {
    /**
     * @brief The UI's images (render_model.md R59): a small id for each atlas picture and each
     *        layer used as an image, given the first time and the same every time after. A
     *        picture's id is kept until the application ends (application_scoped); a layer's
     *        until its scene's UIs go (forget_layers). Ids are never given twice.
     *
     * An `nk_image` carries the id: a 16-byte address does not fit an `nk_handle`. The ids are
     * positive: an id below 0 names a target a UI's draw_in made, which the UI resolves itself.
     * Main thread only.
     */
    class ui_images {
        public:
            /// What an id names.
            using image = std::variant <atlas_address, layer_id>;

            ui_images();
            ~ui_images();
            ui_images(const ui_images&) = delete;
            ui_images& operator=(const ui_images&) = delete;

            /// @brief The id of @p picture, given now the first time.
            [[nodiscard]] int id_of(const atlas_address& picture);
            /// @brief The id of @p layer, given now the first time.
            [[nodiscard]] int id_of(const layer_id& layer);
            /// @brief What @p id names; null for an id not given here, or forgotten.
            [[nodiscard]] const image* find(int id) const noexcept;
            /// @brief Forgets the ids of the layers @p of_scene names: the layers of a scene
            ///        whose UIs go. Their ids name nothing after.
            void forget_layers(const std::function <bool(const layer_id&)>& of_scene);

        private:
            struct address_hash {
                [[nodiscard]] std::size_t operator()(const atlas_address& a) const noexcept;
            };
            struct address_equal {
                [[nodiscard]] bool operator()(const atlas_address& a, const atlas_address& b) const noexcept;
            };

            [[nodiscard]] int add(const image& what);

            std::unordered_map <int, image> m_images; ///< by id
            int m_next_id{1};
            std::unordered_map <atlas_address, int, address_hash, address_equal> m_pictures;
            std::vector <std::pair <layer_id, int>> m_layers; ///< the shown scenes' layers: a few
    };

    /// @brief The application's UI images. ENFORCE: the application is running.
    [[nodiscard]] ui_images& require_ui_images();

    /// @brief The image @p id names, of @p size, showing @p region of it (all of it for the
    ///        whole image). ENFORCE: every value fits Nuklear's 16 bits.
    [[nodiscard]] struct nk_image ui_image(int id, dim size, const rect& region);
}
