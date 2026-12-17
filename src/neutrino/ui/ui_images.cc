//
// Created by igor on 10/12/2026.
//

#include <algorithm>
#include <limits>

#include <failsafe/enforce.hh>

#include <neutrino/detail/hash.hh>
#include <neutrino/ui/engine_types.hh>
#include <neutrino/video/atlas/atlas.hh>

#include "services/application_scoped.hh"
#include "ui/ui_images.hh"

namespace neutrino::detail {
    ui_images::ui_images() = default;
    ui_images::~ui_images() = default;

    std::size_t ui_images::address_hash::operator()(const atlas_address& a) const noexcept {
        std::size_t seed = std::hash <atlas_id>{}(a.atlas);
        hash_combine(seed, a.picture_idx);
        return seed;
    }

    bool ui_images::address_equal::operator()(const atlas_address& a, const atlas_address& b) const noexcept {
        return a.atlas == b.atlas && a.picture_idx == b.picture_idx;
    }

    int ui_images::add(const image& what) {
        ENFORCE(m_next_id < std::numeric_limits <int>::max(), "the UI has run out of image ids");
        const int id = m_next_id++;
        m_images.emplace(id, what);
        return id;
    }

    int ui_images::id_of(const atlas_address& picture) {
        if (const auto found = m_pictures.find(picture); found != m_pictures.end()) {
            return found->second;
        }
        const int id = add(picture);
        m_pictures.emplace(picture, id);
        return id;
    }

    int ui_images::id_of(const layer_id& layer) {
        const auto found = std::ranges::find(m_layers, layer, &std::pair <layer_id, int>::first);
        if (found != m_layers.end()) {
            return found->second;
        }
        const int id = add(layer);
        m_layers.emplace_back(layer, id);
        return id;
    }

    const ui_images::image* ui_images::find(int id) const noexcept {
        const auto found = m_images.find(id);
        return found == m_images.end() ? nullptr : &found->second;
    }

    void ui_images::forget_layers(const std::function <bool(const layer_id&)>& of_scene) {
        std::erase_if(m_layers, [&](const std::pair <layer_id, int>& entry) {
            if (!of_scene(entry.first)) {
                return false;
            }
            m_images.erase(entry.second);
            return true;
        });
    }

    ui_images& require_ui_images() {
        return application_scoped <ui_images>::instance();
    }

    namespace {
        /// An image's side: nk_image keeps sizes and regions as nk_ushort.
        [[nodiscard]] nk_ushort side(int v, const char* what) {
            ENFORCE(v >= 0 && v <= std::numeric_limits <nk_ushort>::max(), "a UI image's", what,
                    "does not fit Nuklear's 16 bits:", v);
            return static_cast <nk_ushort>(v);
        }
    }

    struct nk_image ui_image(int id, dim size, const rect& region) {
        struct nk_image img = nk_image_id(id);
        img.w = side(size.width, "width");
        img.h = side(size.height, "height");
        img.region[0] = side(region.x, "region");
        img.region[1] = side(region.y, "region");
        img.region[2] = side(region.w, "region");
        img.region[3] = side(region.h, "region");
        return img;
    }
}

namespace neutrino {
    struct nk_image to_nk_image(const atlas_address& picture) {
        const dim size = get_picture_properties(picture).rect.dimensions(); // throws for a picture not registered
        return detail::ui_image(detail::require_ui_images().id_of(picture), size, rect{0, 0, size.width, size.height});
    }

    struct nk_image picture_part(const atlas_address& picture, const rect& part) {
        const dim size = get_picture_properties(picture).rect.dimensions();
        ENFORCE(part.w > 0 && part.h > 0 && part.x >= 0 && part.y >= 0 && part.x + part.w <= size.width &&
                part.y + part.h <= size.height,
                "picture_part: the part", part.x, part.y, part.w, part.h, "is not inside the picture of",
                size.width, "x", size.height);
        return detail::ui_image(detail::require_ui_images().id_of(picture), size, part);
    }

    nk_nine_slice nine_slice(const atlas_address& picture, insets borders) {
        const struct nk_image whole = to_nk_image(picture);
        ENFORCE(borders.left >= 0 && borders.top >= 0 && borders.right >= 0 && borders.bottom >= 0 &&
                borders.left + borders.right <= whole.w && borders.top + borders.bottom <= whole.h,
                "nine_slice: the borders", borders.left, borders.top, borders.right, borders.bottom,
                "do not fit the picture of", whole.w, "x", whole.h);
        return nkx::nine_slice_image(whole, static_cast <nk_ushort>(borders.left), static_cast <nk_ushort>(borders.top),
                                     static_cast <nk_ushort>(borders.right), static_cast <nk_ushort>(borders.bottom));
    }
}
