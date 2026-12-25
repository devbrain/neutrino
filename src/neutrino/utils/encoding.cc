//
// Created by igor on 24/12/2026.
//

#include "encoding.hh"

#include <cstddef>
#include <cstdlib>
#include <memory>
#include <type_traits>

#include <utf8proc.h>

namespace neutrino::utils {
    namespace {
        static_assert(sizeof(wchar_t) == 2 || sizeof(wchar_t) == 4, "wchar_t is UTF-16 or UTF-32");

        constexpr std::string_view replacement_character = "\xEF\xBF\xBD"; // U+FFFD

        /// The three-byte form utf8proc_encode_char() gives a lone surrogate: ED A0..BF 80..BF.
        bool is_encoded_surrogate(const utf8proc_uint8_t* p, utf8proc_ssize_t remaining) {
            return remaining >= 3 && p[0] == 0xED && (p[1] & 0xE0) == 0xA0 && (p[2] & 0xC0) == 0x80;
        }

        utf8proc_int32_t decode_surrogate(const utf8proc_uint8_t* p) {
            return 0xD000 | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        }

        void append_wide(std::wstring& out, utf8proc_int32_t codepoint) {
            if constexpr (sizeof(wchar_t) == 2) {
                if (codepoint > 0xFFFF) {
                    codepoint -= 0x10000;
                    out.push_back(static_cast <wchar_t>(0xD800 + (codepoint >> 10)));
                    out.push_back(static_cast <wchar_t>(0xDC00 + (codepoint & 0x3FF)));
                    return;
                }
            }
            out.push_back(static_cast <wchar_t>(codepoint));
        }

        struct free_deleter {
            void operator()(void* p) const noexcept {
                std::free(p);
            }
        };

        /// A path's native string as UTF-8: the bytes themselves on POSIX.
        template<typename Char>
        std::string native_to_utf8(const std::basic_string <Char>& native) {
            if constexpr (std::is_same_v <Char, wchar_t>) {
                return wchar_to_utf8(native);
            } else {
                return std::string(native);
            }
        }
    }

    std::string wchar_to_utf8(std::wstring_view wstr) {
        std::string out;
        out.reserve(wstr.size());

        for (std::size_t i = 0; i < wstr.size(); ++i) {
            auto codepoint = static_cast <utf8proc_int32_t>(wstr[i]);
            if constexpr (sizeof(wchar_t) == 2) {
                // UTF-16: a high surrogate (D800-DBFF) and a low one (DC00-DFFF) after it are one
                // character.
                if (codepoint >= 0xD800 && codepoint <= 0xDBFF && i + 1 < wstr.size()) {
                    const auto low = static_cast <utf8proc_int32_t>(wstr[i + 1]);
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00);
                        ++i;
                    }
                }
            }

            // A lone surrogate is encoded in its three-byte form; a value that is no code point
            // (negative, or past U+10FFFF) utf8proc does not encode: it becomes U+FFFD.
            utf8proc_uint8_t buf[4];
            const utf8proc_ssize_t length = utf8proc_encode_char(codepoint, buf);
            if (length > 0) {
                out.append(reinterpret_cast <const char*>(buf), static_cast <std::size_t>(length));
            } else {
                out.append(replacement_character);
            }
        }

        return out;
    }

    std::wstring utf8_to_wchar(std::string_view utf8) {
        std::wstring out;
        out.reserve(utf8.size()); // enough: a UTF-8 sequence never gives more wide characters than bytes

        const auto* ptr = reinterpret_cast <const utf8proc_uint8_t*>(utf8.data());
        auto remaining = static_cast <utf8proc_ssize_t>(utf8.size());

        while (remaining > 0) {
            utf8proc_int32_t codepoint = -1;
            utf8proc_ssize_t length = utf8proc_iterate(ptr, remaining, &codepoint);

            if (length <= 0) {
                if (is_encoded_surrogate(ptr, remaining)) {
                    // A lone surrogate, as wchar_to_utf8() writes it.
                    codepoint = decode_surrogate(ptr);
                    length = 3;
                } else {
                    // Not UTF-8: U+FFFD, and go on from the next byte.
                    codepoint = 0xFFFD;
                    length = 1;
                }
            }

            append_wide(out, codepoint);
            ptr += length;
            remaining -= length;
        }

        return out;
    }

    std::string utf8_casefold(std::string_view s) {
        if (s.empty()) {
            return {};
        }

        utf8proc_uint8_t* mapped = nullptr;
        const utf8proc_ssize_t length = utf8proc_map(
            reinterpret_cast <const utf8proc_uint8_t*>(s.data()),
            static_cast <utf8proc_ssize_t>(s.size()),
            &mapped,
            UTF8PROC_CASEFOLD
        );
        const std::unique_ptr <utf8proc_uint8_t, free_deleter> owner(mapped);
        if (length >= 0 && mapped != nullptr) {
            return {reinterpret_cast <const char*>(mapped), static_cast <std::size_t>(length)};
        }

        // Not valid UTF-8, or utf8proc failed: byte by byte, ASCII letters only.
        std::string out(s);
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast <char>(c - 'A' + 'a');
            }
        }
        return out;
    }

    std::string utf8_to_lower(std::string_view s) {
        return utf8_casefold(s);
    }

    std::string filename_to_lower(const std::filesystem::path& p) {
        return utf8_casefold(path_to_utf8(p.filename()));
    }

    std::string path_to_utf8(const std::filesystem::path& path) {
        return native_to_utf8(path.native());
    }

    std::filesystem::path path_from_utf8(std::string_view utf8) {
        if constexpr (std::is_same_v <std::filesystem::path::value_type, wchar_t>) {
            return {utf8_to_wchar(utf8)};
        } else {
            return {std::string(utf8)};
        }
    }
}
