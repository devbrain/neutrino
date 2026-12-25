#include <neutrino/fs/name_pattern.hh>

#include <charconv>
#include <system_error>
#include <type_traits>
#include <utility>

#include <failsafe/exception.hh>

#include "utils/encoding.hh"

namespace neutrino {
    namespace {
        /// What a part matched, and where the rest of the name starts.
        struct part_match {
            std::size_t next;
            std::string text;
        };

        bool is_digit(char c) {
            return c >= '0' && c <= '9';
        }

        char ascii_lower(char c) {
            return c >= 'A' && c <= 'Z' ? static_cast <char>(c - 'A' + 'a') : c;
        }

        bool is_ascii(char c) {
            return static_cast <unsigned char>(c) < 0x80;
        }

        /// The character of a one-character part, lower-cased if it is a letter. It must be ASCII:
        /// a part matches one byte of the name, and no other character is one byte in UTF-8.
        char ascii_char(const char* method, char c) {
            if (!is_ascii(c)) {
                THROW_INVALID_ARG("name_pattern::builder::", method, "takes an ASCII character; got the byte",
                                  static_cast <int>(static_cast <unsigned char>(c)));
            }
            return ascii_lower(c);
        }

        /// The characters of a character-set part, lower-cased. ASCII only, as ascii_char().
        std::string ascii_set(const char* method, const std::string& allowed) {
            std::string lower;
            lower.reserve(allowed.size());
            for (const char c : allowed) {
                if (!is_ascii(c)) {
                    THROW_INVALID_ARG("name_pattern::builder::", method, "takes ASCII characters only; got",
                                      "\"" + allowed + "\"");
                }
                lower += ascii_lower(c);
            }
            return lower;
        }

        /// The base and the extension, after the last '.'. A name with no '.', a '.' first or a '.'
        /// last has no extension, and its base is the whole name.
        std::pair <std::string_view, std::optional <std::string_view>> split_extension(std::string_view name) {
            const std::size_t dot = name.find_last_of('.');
            if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
                return {name, std::nullopt};
            }
            return {name.substr(0, dot), name.substr(dot + 1)};
        }

        /// @p count digits at @p pos of @p s, or nothing.
        std::optional <std::string_view> digits_at(std::string_view s, std::size_t pos, std::size_t count) {
            if (pos + count > s.size()) {
                return std::nullopt;
            }
            const std::string_view digits = s.substr(pos, count);
            for (const char c : digits) {
                if (!is_digit(c)) {
                    return std::nullopt;
                }
            }
            return digits;
        }

        /// Each kind of part, matched at pos of s; the name and the parts are folded already.
        struct matcher {
            std::string_view s;
            std::size_t pos;

            std::optional <part_match> literal(std::string_view text) const {
                if (s.substr(pos, text.size()) != text) {
                    return std::nullopt;
                }
                return part_match{pos + text.size(), std::string(text)};
            }

            std::optional <part_match> digits(int count) const {
                if (count < 0) {
                    return std::nullopt;
                }
                const auto found = digits_at(s, pos, static_cast <std::size_t>(count));
                if (!found) {
                    return std::nullopt;
                }
                return part_match{pos + found->size(), std::string(*found)};
            }

            std::optional <part_match> one_char(bool accepted) const {
                if (!accepted) {
                    return std::nullopt;
                }
                return part_match{pos + 1, std::string(1, s[pos])};
            }

            std::optional <part_match> one_of(const std::vector <std::string>& options) const {
                std::size_t best = 0;
                for (const auto& option : options) {
                    if (option.size() > best && s.substr(pos, option.size()) == option) {
                        best = option.size();
                    }
                }
                if (best == 0) {
                    return std::nullopt;
                }
                return part_match{pos + best, std::string(s.substr(pos, best))};
            }

            std::optional <part_match> int_range(int min_value, int max_value, int num_digits) const {
                if (num_digits <= 0) {
                    return std::nullopt;
                }
                const auto found = digits_at(s, pos, static_cast <std::size_t>(num_digits));
                if (!found) {
                    return std::nullopt;
                }
                int value = 0;
                const auto [end, error] = std::from_chars(found->data(), found->data() + found->size(), value);
                if (error != std::errc{} || value < min_value || value > max_value) {
                    return std::nullopt;
                }
                return part_match{pos + found->size(), std::string(*found)};
            }
        };
    }

    name_pattern::builder name_pattern::make() {
        return {};
    }

    std::optional <name_match> name_pattern::accept(std::string_view name) const {
        std::string folded = utils::utf8_casefold(name);
        const auto [base, extension] = split_extension(folded);

        const auto match_part = [](const part& p, std::string_view s, std::size_t pos) {
            const matcher m{s, pos};
            return std::visit([&m, &s, pos](const auto& kind) -> std::optional <part_match> {
                using kind_type = std::decay_t <decltype(kind)>;
                if constexpr (std::is_same_v <kind_type, literal_part>) {
                    return m.literal(kind.text);
                } else if constexpr (std::is_same_v <kind_type, digits_part>) {
                    return m.digits(kind.count);
                } else if constexpr (std::is_same_v <kind_type, char_part>) {
                    return m.one_char(pos < s.size() && s[pos] == kind.c);
                } else if constexpr (std::is_same_v <kind_type, one_of_part>) {
                    return m.one_of(kind.options);
                } else if constexpr (std::is_same_v <kind_type, char_set_part>) {
                    return m.one_char(pos < s.size() && kind.allowed.find(s[pos]) != std::string::npos);
                } else {
                    return m.int_range(kind.min_value, kind.max_value, kind.num_digits);
                }
            }, p);
        };

        name_match out;
        if (m_extension) {
            if (!extension) {
                return std::nullopt;
            }
            auto found = match_part(*m_extension, *extension, 0);
            if (!found || found->next != extension->size()) {
                return std::nullopt;
            }
            out.extension = std::move(found->text);
        } else if (extension) {
            out.extension = std::string(*extension);
        }

        std::size_t pos = 0;
        if (m_prefix) {
            auto found = match_part(*m_prefix, base, pos);
            if (!found) {
                return std::nullopt;
            }
            out.prefix = std::move(found->text);
            pos = found->next;
        }

        if (m_wildcard_stem) {
            if (m_suffix) {
                // Greedy: the suffix is tried from the right end leftwards; the first that ends
                // the base wins
                bool found_suffix = false;
                for (std::size_t start = base.size() + 1; start-- > pos;) {
                    auto found = match_part(*m_suffix, base, start);
                    if (found && found->next == base.size()) {
                        out.stem = std::string(base.substr(pos, start - pos));
                        out.suffix = std::move(found->text);
                        pos = base.size();
                        found_suffix = true;
                        break;
                    }
                }
                if (!found_suffix) {
                    return std::nullopt;
                }
            } else {
                out.stem = std::string(base.substr(pos));
                pos = base.size();
            }
        } else {
            if (base.substr(pos, m_stem.size()) != m_stem) {
                return std::nullopt;
            }
            out.stem = m_stem;
            pos += m_stem.size();
            if (m_suffix) {
                auto found = match_part(*m_suffix, base, pos);
                if (!found) {
                    return std::nullopt;
                }
                out.suffix = std::move(found->text);
                pos = found->next;
            }
        }

        if (pos != base.size()) {
            return std::nullopt;
        }
        out.name = std::move(folded);
        return out;
    }

    // ---- builder ----

    namespace {
        std::vector <std::string> folded(std::vector <std::string> options) {
            for (auto& option : options) {
                option = utils::utf8_casefold(option);
            }
            return options;
        }
    }

    name_pattern::builder& name_pattern::builder::prefix(const std::string& s) {
        m_pattern.m_prefix = literal_part{utils::utf8_casefold(s)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::prefix_digits(int num_digits) {
        m_pattern.m_prefix = digits_part{num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::prefix_char(char c) {
        m_pattern.m_prefix = char_part{ascii_char("prefix_char", c)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::prefix_one_of(std::vector <std::string> options) {
        m_pattern.m_prefix = one_of_part{folded(std::move(options))};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::prefix_char_set(const std::string& allowed) {
        m_pattern.m_prefix = char_set_part{ascii_set("prefix_char_set", allowed)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::prefix_int_range(int min_value, int max_value, int num_digits) {
        m_pattern.m_prefix = int_range_part{min_value, max_value, num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::clear_prefix() {
        m_pattern.m_prefix.reset();
        return *this;
    }

    name_pattern::builder& name_pattern::builder::stem(std::string s) {
        m_pattern.m_stem = utils::utf8_casefold(s);
        m_pattern.m_wildcard_stem = false;
        return *this;
    }

    name_pattern::builder& name_pattern::builder::wildcard_stem() {
        m_pattern.m_stem.clear();
        m_pattern.m_wildcard_stem = true;
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix(const std::string& s) {
        m_pattern.m_suffix = literal_part{utils::utf8_casefold(s)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix_digits(int num_digits) {
        m_pattern.m_suffix = digits_part{num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix_char(char c) {
        m_pattern.m_suffix = char_part{ascii_char("suffix_char", c)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix_one_of(std::vector <std::string> options) {
        m_pattern.m_suffix = one_of_part{folded(std::move(options))};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix_char_set(const std::string& allowed) {
        m_pattern.m_suffix = char_set_part{ascii_set("suffix_char_set", allowed)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::suffix_int_range(int min_value, int max_value, int num_digits) {
        m_pattern.m_suffix = int_range_part{min_value, max_value, num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::clear_suffix() {
        m_pattern.m_suffix.reset();
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension(const std::string& s) {
        m_pattern.m_extension = literal_part{utils::utf8_casefold(s)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension_digits(int num_digits) {
        m_pattern.m_extension = digits_part{num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension_char(char c) {
        m_pattern.m_extension = char_part{ascii_char("extension_char", c)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension_one_of(std::vector <std::string> options) {
        m_pattern.m_extension = one_of_part{folded(std::move(options))};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension_char_set(const std::string& allowed) {
        m_pattern.m_extension = char_set_part{ascii_set("extension_char_set", allowed)};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::extension_int_range(int min_value, int max_value, int num_digits) {
        m_pattern.m_extension = int_range_part{min_value, max_value, num_digits};
        return *this;
    }

    name_pattern::builder& name_pattern::builder::clear_extension() {
        m_pattern.m_extension.reset();
        return *this;
    }

    name_pattern name_pattern::builder::build() const& {
        return m_pattern;
    }

    name_pattern name_pattern::builder::build() && {
        return std::move(m_pattern);
    }
}
