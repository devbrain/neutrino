//
// Created by igor on 04/07/2026.
//

#include <neutrino/video/atlas/atlas.hh>

#include <utility>

#include <failsafe/enforce.hh>

#include "services/service_access.hh"
#include "video/sprite/sprites_manager.hh"
#include "video/atlas/atlas_registration.hh"
#include "video/atlas/texture_registry.hh"

namespace neutrino {
    namespace {
        // Release @p id with no questions asked: what an atlas going does. Nothing once the
        // registry is gone (the application torn down), or for an atlas moved from.
        void release(atlas_id id) noexcept {
            if (!id.valid()) {
                return;
            }
            if (auto* registry = maybe_texture_registry()) {
                registry->erase(id);
            }
        }
    }

    atlas_id register_atlas(image_atlas&& pictures, atlas_texture_format format, texture_filter filter,
                            atlas_producer producer, std::source_location where) {
        return require_texture_registry().add(
            service_locator::instance().get_renderer(), std::move(pictures), format, filter, std::move(producer), where);
    }

    void unregister_atlas(atlas_id atlas) {
        if (!atlas.valid() || maybe_texture_registry() == nullptr) {
            return;
        }
        if (auto* sprites = maybe_sprites_manager()) {
            ENFORCE(!sprites->uses(atlas), "Cannot unregister texture atlas while a sprite sheet still uses it");
        }
        release(atlas);
    }

    atlas atlas::create(image_atlas&& pictures, atlas_texture_format format, texture_filter filter,
                        atlas_producer producer, std::source_location where) {
        return atlas(register_atlas(std::move(pictures), format, filter, std::move(producer), where));
    }

    atlas::atlas(atlas_id id) noexcept
        : m_id(id) {
    }

    atlas::atlas(atlas&& other) noexcept
        : m_id(std::exchange(other.m_id, atlas_id{})) {
    }

    atlas& atlas::operator=(atlas&& other) noexcept {
        if (this != &other) {
            release(m_id);
            m_id = std::exchange(other.m_id, atlas_id{});
        }
        return *this;
    }

    atlas::~atlas() {
        release(m_id);
    }

    atlas_address atlas::address(std::size_t picture_idx) const & {
        const std::size_t count = require_texture_registry().picture_count(m_id);
        ENFORCE(picture_idx < count, "Picture", picture_idx, "is out of range; the atlas has", count, "pictures");
        return atlas_address{m_id, picture_idx};
    }

    atlas::operator atlas_id() const & noexcept {
        return m_id;
    }

    picture_properties get_picture_properties(const atlas_address& picture) {
        const picture_place found = require_texture_registry().place(picture.atlas, picture.picture_idx);
        return {rect{0, 0, found.place.w, found.place.h}, found.pivot_point()};
    }
}
