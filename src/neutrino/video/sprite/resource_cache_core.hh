//
// Created by igor on 12/07/2026.
//

#pragma once

//
// Internal engine for the content-keyed, refcounted tile `resource_cache`. Generic over
// the owned bundle type; knows nothing about tilesets -- the front-end computes the
// content key and supplies a build callable.
//
// An entry lives while any handle holds it (refcount > 0); at refcount 0 it moves to a
// bounded LRU cold pool (still registered/resident, re-acquire instant) until the pool
// overflows and the least-recently-used cold bundle is evicted (its Bundle destructor
// unregisters its resources). Tokens distinguish an entry from a later rebuild under a
// recycled key, so a stale handle can't decrement the wrong entry.
//
// The tile front-end hands out a plain value handle with manual acquire/release.
//

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

#include <neutrino/world/content_key.hh>

#include "utils/lru.hh"

namespace neutrino {
    template <class Bundle>
    class resource_cache_core {
        public:
            /// @brief Non-owning value handle into cache-owned storage.
            struct handle {
                content_key   key{};
                const Bundle* bundle{nullptr};
                std::uint64_t token{0};

                [[nodiscard]] bool valid() const noexcept { return bundle != nullptr; }
            };

            explicit resource_cache_core(std::size_t cold_budget)
                : m_cold(cold_budget) {
            }

            /**
             * @brief Acquire the entry for @p key, building it on a miss via @p build.
             *
             * A hit bumps the refcount (resurrecting from the cold pool if idle); a miss
             * calls @p build() -> Bundle and inserts it at refcount 1. @p build runs only
             * on a miss, before insertion, so a throwing build leaves the cache untouched.
             */
            template <class Build>
            handle acquire(const content_key& key, Build&& build) {
                if (const auto it = m_entries.find(key); it != m_entries.end()) {
                    if (it->second.refcount == 0) {
                        m_cold.erase(key); // resurrect from the cold pool
                    }
                    ++it->second.refcount;
                    return handle{key, &it->second.bundle, it->second.token};
                }

                Bundle bundle = std::forward <Build>(build)();
                const std::uint64_t token = m_next_token++;
                const auto [it, inserted] =
                    m_entries.emplace(key, entry{std::move(bundle), 1, token});
                return handle{key, &it->second.bundle, token};
            }

            /// @brief Drop the refcount; at zero the bundle goes cold (which may evict the
            ///        LRU cold bundle). Invalid, already-idle, or stale handles are ignored.
            void release(const handle& h) {
                if (!h.valid()) {
                    return;
                }
                const auto it = m_entries.find(h.key);
                if (it == m_entries.end() || it->second.refcount == 0 || it->second.token != h.token) {
                    return;
                }
                if (--it->second.refcount == 0) {
                    if (const auto evicted = m_cold.touch(h.key)) {
                        m_entries.erase(*evicted);
                    }
                }
            }

            [[nodiscard]] std::size_t resident_count() const noexcept { return m_entries.size(); }
            [[nodiscard]] std::size_t cold_count() const noexcept { return m_cold.size(); }

        private:
            struct entry {
                Bundle        bundle;
                int           refcount;
                std::uint64_t token; ///< Distinguishes this entry from a later rebuild under the same key.
            };

            std::unordered_map <content_key, entry> m_entries;
            utils::lru_index <content_key>          m_cold;
            std::uint64_t                           m_next_token = 1; ///< Monotonic; stamps each fresh build.
    };
}
