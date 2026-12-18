//
// Created by igor on 12/07/2026.
//

#pragma once

/**
 * @file sprite_cache.hh
 * @brief Content-keyed, refcounted cache of built @ref sprite_set assets.
 *
 * `acquire(sprite_def)` builds on a miss and shares on a hit, keyed by @ref key_for
 * content, with a bounded LRU cold pool. The handle it returns -- @ref sprite_set_handle --
 * is a **RAII refcounting lease** (copy retains, destruction releases): whoever holds one
 * keeps its set resident.
 *
 * The cache must outlive every handle it issues.
 */

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include <neutrino/neutrino_export.h>
#include <neutrino/world/content_key.hh>
#include <neutrino/video/sprite/sprite_def.hh>
#include <neutrino/video/sprite/sprite_set.hh>

namespace neutrino {
    class sprite_cache;
    struct sprite_cache_impl;

    /**
     * @brief RAII lease on a cache-owned @ref sprite_set, addressed by name.
     *
     * Copy retains (the set stays resident), destruction releases. Empty leases
     * (default-constructed / moved-from) reference nothing. Name lookups forward to the
     * leased set.
     */
    class NEUTRINO_EXPORT sprite_set_handle {
        public:
            sprite_set_handle() = default;
            sprite_set_handle(const sprite_set_handle& other);
            sprite_set_handle& operator=(const sprite_set_handle& other);
            sprite_set_handle(sprite_set_handle&& other) noexcept;
            sprite_set_handle& operator=(sprite_set_handle&& other) noexcept;
            ~sprite_set_handle();

            [[nodiscard]] bool valid() const noexcept;

            /// @brief The registered visual bound to @p name in the set, or nullopt.
            [[nodiscard]] std::optional <sprite_visual_ref> visual(std::string_view name) const {
                return m_set ? m_set->visual(name) : std::nullopt;
            }

            /// @brief Number of visuals in the leased set.
            [[nodiscard]] std::size_t visual_count() const {
                return m_set ? m_set->visual_count() : 0;
            }

            /// @brief The visual at zero-based frame @p index, or nullopt.
            [[nodiscard]] std::optional <sprite_visual_ref> visual(std::size_t index) const {
                return m_set ? m_set->visual(index) : std::nullopt;
            }

            /// @brief Atlas rect (frame size + position) of the visual @p name, or nullopt.
            [[nodiscard]] std::optional <rect> frame_rect(std::string_view name) const {
                return m_set ? m_set->frame_rect(name) : std::nullopt;
            }

            /// @brief Atlas rect of the visual at frame @p index, or nullopt.
            [[nodiscard]] std::optional <rect> frame_rect(std::size_t index) const {
                return m_set ? m_set->frame_rect(index) : std::nullopt;
            }

            /// @brief Pivot/origin of the visual @p name, or nullopt.
            [[nodiscard]] std::optional <point> origin(std::string_view name) const {
                return m_set ? m_set->origin(name) : std::nullopt;
            }

            /// @brief Pivot/origin of the visual at frame @p index, or nullopt.
            [[nodiscard]] std::optional <point> origin(std::size_t index) const {
                return m_set ? m_set->origin(index) : std::nullopt;
            }

            /// @brief Bounding size (max width x max height) over frames [@p first, end).
            [[nodiscard]] dim bounding_size(std::size_t first = 0) const {
                return m_set ? m_set->bounding_size(first) : dim{0, 0};
            }

            /// @brief Bounding size over the frame range [@p first, @p first + @p count).
            [[nodiscard]] dim bounding_size(std::size_t first, std::size_t count) const {
                return m_set ? m_set->bounding_size(first, count) : dim{0, 0};
            }

            // ---- required lookups (see sprite_set) --------------------------------------
            // For a configuration invariant, where a missing entry means the asset is wrong
            // rather than absent. Each aborts naming the missing key -- as does an EMPTY
            // lease, which would otherwise answer every optional lookup with nullopt and
            // silently degrade to zero geometry. Defined out-of-line to keep the abort
            // machinery out of this header.

            /// @brief Resolved geometry of the visual @p name (packed + untrimmed + pivots), or nullopt.
            [[nodiscard]] std::optional <sprite_metrics> metrics(std::string_view name) const {
                return m_set ? m_set->metrics(name) : std::nullopt;
            }

            /// @brief Resolved geometry of the visual at frame @p index, or nullopt.
            [[nodiscard]] std::optional <sprite_metrics> metrics(std::size_t index) const {
                return m_set ? m_set->metrics(index) : std::nullopt;
            }

            /// @brief Resolved geometry of the visual @p name. @throws if absent or the lease is empty.
            [[nodiscard]] sprite_metrics require_metrics(std::string_view name) const;

            /// @brief Resolved geometry of the visual at frame @p index. @throws if out of range
            /// or the lease is empty.
            [[nodiscard]] sprite_metrics require_metrics(std::size_t index) const;

            /// @brief The registered visual bound to @p name. @throws if absent or the lease is empty.
            [[nodiscard]] sprite_visual_ref require_visual(std::string_view name) const;

            /// @brief The visual at zero-based frame @p index. @throws if out of range or the lease is empty.
            [[nodiscard]] sprite_visual_ref require_visual(std::size_t index) const;

            /// @brief Atlas rect of the visual @p name. @throws if absent or the lease is empty.
            [[nodiscard]] rect require_frame_rect(std::string_view name) const;

            /// @brief Atlas rect of the visual at frame @p index. @throws if out of range or the lease is empty.
            [[nodiscard]] rect require_frame_rect(std::size_t index) const;

            /// @brief Pivot/origin of the visual @p name. @throws if absent or the lease is empty.
            [[nodiscard]] point require_origin(std::string_view name) const;

            /// @brief Pivot/origin of the visual at frame @p index. @throws if out of range or the lease is empty.
            [[nodiscard]] point require_origin(std::size_t index) const;

            /// @brief The registered animation bound to clip @p name. @throws if absent or the lease is empty.
            [[nodiscard]] sprite_animation_id require_clip(std::string_view name) const;

            /// @brief The registered animation bound to clip @p name, or nullopt.
            [[nodiscard]] std::optional <sprite_animation_id> clip(std::string_view name) const {
                return m_set ? m_set->clip(name) : std::nullopt;
            }

        private:
            friend class sprite_cache;
            sprite_set_handle(std::weak_ptr <sprite_cache_impl> cache, content_key key, std::uint64_t token,
                              const sprite_set* set) noexcept
                : m_cache(std::move(cache)), m_key(key), m_token(token), m_set(set) {
            }

            std::weak_ptr <sprite_cache_impl> m_cache;
            content_key                       m_key{};
            std::uint64_t                     m_token{0};
            const sprite_set*                 m_set{nullptr};
    };

    /**
     * @brief Content-keyed, refcounted store of built @ref sprite_set assets.
     *
     * @ref acquire builds a set on a miss and shares it on a hit, keyed by @ref key_for
     * content; idle sets linger in a bounded LRU cold pool before eviction. Each hit hands
     * back a @ref sprite_set_handle lease, and the cache must outlive every handle it issues.
     */
    class NEUTRINO_EXPORT sprite_cache {
        public:
            /// @brief Default number of idle sets the cold pool retains.
            static constexpr std::size_t default_cold_budget = 8;

            explicit sprite_cache(std::size_t cold_budget = default_cold_budget);
            ~sprite_cache();

            sprite_cache(const sprite_cache&)            = delete;
            sprite_cache& operator=(const sprite_cache&) = delete;

            /**
              * @brief Acquire the set for @p def, building it on a miss.
              *
              * A hit resurrects/shares the entry; a miss calls @ref build_sprite_set. The
              * returned lease owns one reference.
              *
              * @pre An application must be initialized.
              * @throws (via @ref build_sprite_set) when a miss cannot build.
              */
            [[nodiscard]] sprite_set_handle acquire(const sprite_def& def);

            /// @brief Number of resident sets (leased plus cold).
            [[nodiscard]] std::size_t resident_count() const noexcept;

            /// @brief Number of idle sets currently held in the cold pool.
            [[nodiscard]] std::size_t cold_count() const noexcept;

        private:
            friend class sprite_set_handle;
            void retain(const sprite_set_handle& handle);
            void release(const sprite_set_handle& handle);

            using impl = sprite_cache_impl;
            std::shared_ptr <impl> m_impl;
    };

    /**
     * @brief The active application's shared sprite cache.
     *
     * Shared across scenes and actors for content-keyed deduplication and cold-pool reuse.
     * Owned by the application and torn down during application shutdown.
     *
     * @pre An application must be initialized.
     */
    [[nodiscard]] NEUTRINO_EXPORT sprite_cache& get_sprite_cache();

    /**
     * @brief Convenience helper: acquire a sprite set from the application's shared sprite cache.
     *
     * Equivalent to `get_sprite_cache().acquire(def)`.
     *
     * @pre An application must be initialized.
     */
    [[nodiscard]] inline sprite_set_handle acquire_sprite(const sprite_def& def) {
        return get_sprite_cache().acquire(def);
    }
}
