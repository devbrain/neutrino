#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <neutrino/neutrino_export.h>

namespace neutrino {
    /// A name a pattern accepted, in parts. Every string is folded.
    struct name_match {
        std::string name; ///< The whole name, folded: pass it to directory::file()
        std::string prefix;
        std::string stem;
        std::string suffix;
        std::string extension; ///< After the last '.', without it

        constexpr auto operator<=>(const name_match&) const = default;
    };

    /// A file-name pattern: [prefix] stem [suffix] [.extension], each part literal or a class of
    /// characters, matched without regard to case. Copyable.
    ///
    /// @code
    /// // aam1.pck ... aam8.pck
    /// const auto armies = name_pattern::make().prefix_char('a').stem("am").suffix_int_range(1, 8, 1)
    ///                         .extension("pck").build();
    /// // every .shi file
    /// const auto ships = name_pattern::make().wildcard_stem().extension("shi").build();
    /// @endcode
    class NEUTRINO_EXPORT name_pattern {
        public:
            class builder;
            [[nodiscard]] static builder make();

            /// The parts of @p name if the pattern accepts it.
            [[nodiscard]] std::optional <name_match> accept(std::string_view name) const;

        private:
            struct literal_part {
                std::string text;
            };

            struct digits_part {
                int count;
            };

            struct char_part {
                char c;
            };

            struct one_of_part {
                std::vector <std::string> options;
            };

            struct char_set_part {
                std::string allowed;
            };

            struct int_range_part {
                int min_value;
                int max_value;
                int num_digits;
            };

            using part =
                std::variant <literal_part, digits_part, char_part, one_of_part, char_set_part, int_range_part>;

            name_pattern() = default;

            std::optional <part> m_prefix;
            std::string m_stem;
            bool m_wildcard_stem = false;
            std::optional <part> m_suffix;
            std::optional <part> m_extension;
    };

    /// Builds a name_pattern part by part; each part set again replaces it. Literals are case folded
    /// here; a single character and the characters of a set are lower-cased. Those two match one
    /// byte of a name, so they must be ASCII: a non-ASCII one throws std::invalid_argument.
    class NEUTRINO_EXPORT name_pattern::builder {
        public:
            builder& prefix(const std::string& s); ///< A literal
            builder& prefix_digits(int num_digits); ///< Exactly that many digits
            builder& prefix_char(char c); ///< One character
            builder& prefix_one_of(std::vector <std::string> options); ///< The longest that fits
            builder& prefix_char_set(const std::string& allowed); ///< One of these characters
            builder& prefix_int_range(int min_value, int max_value, int num_digits); ///< Digits in range
            builder& clear_prefix();

            builder& stem(std::string s); ///< A literal stem
            builder& wildcard_stem(); ///< Any stem, possibly empty

            builder& suffix(const std::string& s);
            builder& suffix_digits(int num_digits);
            builder& suffix_char(char c);
            builder& suffix_one_of(std::vector <std::string> options);
            builder& suffix_char_set(const std::string& allowed);
            builder& suffix_int_range(int min_value, int max_value, int num_digits);
            builder& clear_suffix();

            builder& extension(const std::string& s);
            builder& extension_digits(int num_digits);
            builder& extension_char(char c);
            builder& extension_one_of(std::vector <std::string> options);
            builder& extension_char_set(const std::string& allowed);
            builder& extension_int_range(int min_value, int max_value, int num_digits);
            builder& clear_extension();

            [[nodiscard]] name_pattern build() const&;
            [[nodiscard]] name_pattern build() &&;

        private:
            friend class name_pattern;
            builder() = default;

            name_pattern m_pattern;
    };
}

/// As warlords' hash of name_template::result_t, with the name mixed in too.
template <>
struct std::hash <neutrino::name_match> {
    std::size_t operator()(const neutrino::name_match& value) const noexcept {
        std::size_t h = 0;
        const std::hash <std::string> hasher{};
        for (const std::string* s : {&value.name, &value.prefix, &value.stem, &value.suffix, &value.extension}) {
            h ^= hasher(*s) + static_cast <std::size_t>(0x9e3779b97f4a7c15ULL) + (h << 6) + (h >> 2);
        }
        return h;
    }
};
