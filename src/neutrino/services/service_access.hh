//
// Created by igor on 12/07/2026.
//

#pragma once

//
// Internal accessors for the application-scoped services. `require_X()` returns a
// reference and hard-fails if the service is absent (a programming/ordering error --
// the application must be ready). `maybe_X()` returns a possibly-null pointer for
// shutdown-safe paths, where "service gone" means "nothing to do". These collapse the
// `service_locator::instance().get_X()` + null-check idiom that recurred across the
// sprite, audio, and input code into one call.
//

#include <failsafe/enforce.hh>

#include "services/service_locator.hh"

namespace neutrino {
    class sound_system; // fully declared where used; service_locator forward-declares it
    class application;
    namespace detail {
        class texture_allocator;
    }

    [[nodiscard]] inline sprites_manager& require_sprites_manager() {
        auto* m = service_locator::instance().get_sprites_manager();
        ENFORCE(m != nullptr, "sprites_manager is not available; is the application ready?");
        return *m;
    }

    [[nodiscard]] inline sprites_manager* maybe_sprites_manager() noexcept {
        return service_locator::instance().get_sprites_manager();
    }

    [[nodiscard]] inline texture_registry& require_texture_registry() {
        auto* r = service_locator::instance().get_texture_registry();
        ENFORCE(r != nullptr, "texture_registry is not available; is the application ready?");
        return *r;
    }

    [[nodiscard]] inline texture_registry* maybe_texture_registry() noexcept {
        return service_locator::instance().get_texture_registry();
    }

    [[nodiscard]] inline sound_system& require_sound_system() {
        auto* s = service_locator::instance().get_sound_system();
        ENFORCE(s != nullptr, "sound_system is not available; is the application ready?");
        return *s;
    }

    [[nodiscard]] inline sound_system* maybe_sound_system() noexcept {
        return service_locator::instance().get_sound_system();
    }

    [[nodiscard]] inline application* maybe_application() noexcept {
        return service_locator::instance().get_application();
    }

    [[nodiscard]] inline gamepads* maybe_gamepads() noexcept {
        return service_locator::instance().get_gamepads();
    }

    [[nodiscard]] inline sprite_cache& require_sprite_cache() {
        auto* c = service_locator::instance().get_sprite_cache();
        ENFORCE(c != nullptr, "sprite_cache is not available; is the application ready?");
        return *c;
    }

    [[nodiscard]] inline sprite_cache* maybe_sprite_cache() noexcept {
        return service_locator::instance().get_sprite_cache();
    }

    [[nodiscard]] inline fonts_manager& require_fonts_manager() {
        auto* c = service_locator::instance().get_fonts_manager();
        ENFORCE(c != nullptr, "fonts_manager is not available; is the application ready?");
        return *c;
    }

    [[nodiscard]] inline fonts_manager* maybe_fonts_manager() noexcept {
        return service_locator::instance().get_fonts_manager();
    }

    [[nodiscard]] inline sprite_registry& require_sprite_registry() {
        auto* c = service_locator::instance().get_sprite_registry();
        ENFORCE(c != nullptr, "sprite_registry is not available; is the application ready?");
        return *c;
    }

    [[nodiscard]] inline sprite_registry* maybe_sprite_registry() noexcept {
        return service_locator::instance().get_sprite_registry();
    }

    // The texture allocator is application_scoped (R38): made in on_ready(), destroyed when
    // on_quit() closes the application scope. Defined in video/texture_allocator.cc, where
    // the type is complete.

    /// The application's texture allocator. ENFORCE: the application is running.
    [[nodiscard]] detail::texture_allocator& require_texture_allocator();
    /// The application's texture allocator, or null before on_ready() and once the
    /// application has quit: what anything that may run during or after quit uses.
    [[nodiscard]] detail::texture_allocator* maybe_texture_allocator() noexcept;

    /// @brief Shutdown-safe unregister: erase @p id from @p manager when the id is live and
    ///        the manager still exists ("already torn down" means nothing to do).
    template<class Id, class Manager>
    void erase_if_live(Id id, Manager* manager) {
        if (id.valid() && manager != nullptr) {
            manager->erase(id);
        }
    }
}
