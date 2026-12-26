//
// Created by igor on 07/12/2026.
//

#pragma once

// What the engine keeps about each live texture to make it again after a render reset, and
// the reset steps that use it.

#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/texture/texture_loss_policy.hh>
#include <sdlpp/video/palette.hh>

#include <cstdint>
#include <functional>
#include <optional>
#include <source_location>
#include <string>
#include <vector>

namespace neutrino::detail {
    /**
     * @brief One live texture: how it was made and how to fill it again. Created with the
     *        texture and owned by it; while it lives it is on the engine's list of live
     *        textures, in the order they were made.
     */
    struct texture_record {
        texture_record(pixel_format format, std::source_location where) noexcept;
        ~texture_record();

        texture_record(const texture_record&) = delete;
        texture_record& operator=(const texture_record&) = delete;

        /// The texture that owns this record; moved textures update it.
        texture* owner{nullptr};
        /// The format SDL made it with, to make it again.
        pixel_format format;
        texture_filter filter{texture_filter::nearest};
        /// Where the factory was called, for the message of a lost texture.
        std::source_location made_at;
        /// A fixed texture's image producer (from_image()).
        std::function <image()> producer;
        /// A target or streaming texture's restorer (on_lost()).
        std::function <void(texture&)> restorer;
        /// A fixed texture's image, kept under texture_loss_policy::cpu_images when it has no
        /// producer.
        std::optional <image> cpu_copy;
        /// Restored by its manager, not here: the texture allocator's pooled targets, the
        /// texture registry's atlas pages.
        bool managed{false};
        /// Made by texture::adopt(): a fixed one has no image to be made again from.
        bool adopted{false};
        /// The palette an INDEX8 texture shares (create_indexed()), to make it again sharing it:
        /// owned by the texture's maker, which keeps it alive as long as the texture.
        sdlpp::palette* palette{nullptr}; // sdlpp-ok: internal

        /// Its place in the order textures were made: unique, so a record made at the address
        /// of one destroyed during a reset is not taken for it.
        std::uint64_t serial{0};
        texture_record* prev{nullptr};
        texture_record* next{nullptr};
    };

    /// The private side of texture, for the engine.
    struct texture_internal {
        /// A GPU texture of @p img, at rest: untinted and opaque, as tint_scope leaves every
        /// texture. SDL gives a texture made from a surface that surface's colour and alpha
        /// modulation, which a CPU blit may have left set (render_text tints a font's pages);
        /// every texture the engine makes from an image is made here.
        [[nodiscard]] static sdlpp::expected <sdlpp::texture, std::string> upload( // sdlpp-ok
            const sdlpp::renderer& renderer, const image& img); // sdlpp-ok

        /// A streaming INDEX8 texture of @p size that shares @p shared, its palette: a change to
        /// the palette recolours it with no upload. Nearest-filtered, straight. After a device
        /// reset it is made again sharing @p shared, which must outlive the texture; its
        /// restorer then refills it. Written through native(): lock() and update() are 32-bit.
        /// @return nullopt where the renderer cannot make one.
        [[nodiscard]] static std::optional <texture> create_indexed(
            dim size, sdlpp::palette& shared, std::source_location where); // sdlpp-ok

        /// Its restoring belongs to a manager (the allocator, the texture registry), so the
        /// reset steps below skip it.
        static void set_managed(texture& t) noexcept;

        /// Its GPU texture replaced by @p raw, made again after a device reset from the same
        /// pixels (an atlas page); its filter is applied to it. ENFORCE: @p raw has the
        /// texture's size and access.
        static void replace(texture& t, sdlpp::texture raw); // sdlpp-ok

        /// Runs one restorer, @p restore, which calls it with its texture. The application's
        /// gives it a painter state of its own: textures sit below the
        /// painter, so the reset steps below take it from above. What it throws loses the
        /// texture.
        using restorer_runner = void (*)(const std::function <void()>& restore);

        /// After SDL_EVENT_RENDER_TARGETS_RESET: every unmanaged target texture refilled by its
        /// restorer, each run by @p run. Appends to @p lost each one that could not be.
        static void restore_targets(restorer_runner run, std::vector <std::string>& lost);

        /// After SDL_EVENT_RENDER_DEVICE_RESET: every unmanaged texture made again in place, then
        /// refilled -- fixed ones from their producer or CPU copy, then target and streaming ones
        /// by their restorers, each run by @p run, in the order the textures were made. Appends
        /// to @p lost each one that could not be.
        static void recreate(restorer_runner run, std::vector <std::string>& lost);
    };

    /// The application's texture_loss_policy: set at startup, back to the default at shutdown.
    void set_texture_loss_policy(texture_loss_policy policy) noexcept;
    [[nodiscard]] texture_loss_policy get_texture_loss_policy() noexcept;

    /// "a 320x200 target texture made at file:line": how a lost texture is named.
    [[nodiscard]] std::string describe_texture(dim size, texture_access access, const std::source_location& made_at);
}
