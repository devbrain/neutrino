//
// Created by igor on 05/07/2026.
//

#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <ostream>

#include <neutrino/detail/hash.hh>

namespace neutrino::detail {
    /**
     * @brief Passkey factory so internal registries can mint strong ids without
     *        public headers befriending internal manager classes, and read their value back
     *        where an id must become a plain key (the UI's widget ids).
     */
    struct id_access {
        template <typename Id>
        [[nodiscard]] static Id make(std::uint32_t value) noexcept {
            return Id(value);
        }

        template <typename Id>
        [[nodiscard]] static std::uint32_t value(const Id& id) noexcept {
            return id.m_value;
        }
    };
}

// The handles' own namespace: argument-dependent lookup on a handle searches only it, so a
// handle argument never brings neutrino::detail's functions into a call. Nothing but the
// handles, their tags and the conversions meant to be found through them lives here.
namespace neutrino::detail::handles {
    /**
     * @brief Phantom-typed opaque wrapper over a 32-bit id, the base of every strong handle.
     *
     * The @p Tag parameter distinguishes otherwise-identical id types so handles of different
     * kinds cannot be mixed. A default-constructed value is the null sentinel (@ref valid is
     * false); values are comparable, ordered, and hashable, but the raw integer stays hidden.
     * Ids are minted only through @ref id_access.
     */
    template <typename Tag>
    class id_strong_type {
        friend struct std::hash <id_strong_type<Tag>>;

        static constexpr auto INVALID = std::numeric_limits <std::uint32_t>::max();

        public:
            /**
             * @brief Construct an invalid handle.
             */
            id_strong_type() = default;
            id_strong_type(const id_strong_type&) = default;
            id_strong_type& operator =(const id_strong_type&) = default;
            id_strong_type(id_strong_type&&) = default;
            id_strong_type& operator =(id_strong_type&&) = default;

            /**
             * @brief Is this not the null sentinel?
             */
            [[nodiscard]] bool valid() const noexcept {
                return m_value != INVALID;
            }

            bool operator ==(const id_strong_type& other) const = default;

            bool operator !=(const id_strong_type& other) const {
                return !(*this == other);
            }

            std::strong_ordering operator <=>(const id_strong_type& other) const = default;

            friend std::ostream& operator <<(std::ostream& os, const id_strong_type& id) {
                if (!id.valid()) {
                    return os << "<invalid>";
                }
                return os << id.m_value;
            }

        protected:
            explicit id_strong_type(std::uint32_t value)
                : m_value(value) {
            }

            std::uint32_t m_value{INVALID};
    };
}

template<typename Tag>
struct std::hash <neutrino::detail::handles::id_strong_type<Tag>> {
    [[nodiscard]] std::size_t operator()(const neutrino::detail::handles::id_strong_type<Tag>& id) const noexcept {
        return neutrino::detail::hash_value(id.m_value);
    }
};

