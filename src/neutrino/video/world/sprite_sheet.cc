//
// Created by igor on 05/07/2026.
//

#include <utility>

#include <failsafe/enforce.hh>
#include <neutrino/video/world/sprite_sheet.hh>

#include "services/service_access.hh"
#include "video/world/sprites_manager.hh"

namespace neutrino {
    namespace {
        [[nodiscard]] std::uint64_t make_visual_owner() noexcept {
            static std::uint64_t next_owner = 0;
            const auto owner = next_owner;
            ++next_owner;
            return owner;
        }
    }

    std::uint64_t sprite_sheet::next_visual_owner() noexcept {
        return make_visual_owner();
    }

    sprite_sheet::sprite_sheet(atlas_id atlas)
        : m_atlas(atlas) {
    }

    atlas_id sprite_sheet::atlas() const noexcept {
        return m_atlas;
    }

    std::size_t sprite_sheet::visual_count() const noexcept {
        return m_visuals.size();
    }

    bool sprite_sheet::contains(sprite_visual_id id) const noexcept {
        return id.valid() && id.m_owner == m_visual_owner && id.m_value < m_visuals.size();
    }

    sprite_visual_id sprite_sheet::visual_id(std::size_t index) const {
        ENFORCE(index < m_visuals.size());
        return sprite_visual_id(static_cast <std::uint32_t>(index), m_visual_owner);
    }

    sprite_visual_id sprite_sheet::add_visual(sprite_visual visual) {
        const sprite_visual_id id(static_cast <std::uint32_t>(m_visuals.size()), m_visual_owner);
        m_visuals.push_back(std::move(visual));
        return id;
    }

    const sprite_visual& sprite_sheet::visual(sprite_visual_id id) const {
        ENFORCE(contains(id));
        return m_visuals[id.m_value];
    }

    sprite_sheet_id register_sprite_sheet(sprite_sheet sheet) {
        return require_sprites_manager().create(std::move(sheet));
    }

    void unregister_sprite_sheet(sprite_sheet_id sheet) {
        erase_if_live(sheet, maybe_sprites_manager());
    }

    sprite_visual_ref visual_ref(sprite_sheet_id sheet, std::size_t index) {
        const auto& registered = require_sprites_manager().get(sheet);
        return sprite_visual_ref{sheet, registered.visual_id(index)};
    }
}
