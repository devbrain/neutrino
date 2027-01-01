#include "pascal_constants.hh"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

std::vector <std::uint8_t> pascal_bytes(std::span <const std::uint8_t> source, std::string_view name) {
    const std::string_view text(reinterpret_cast <const char*>(source.data()), source.size());
    const auto identifier = [](char c) { return std::isalnum(static_cast <unsigned char>(c)) != 0 || c == '_'; };
    const auto fail = [name](const char* what) {
        return std::runtime_error("pascal_bytes: " + std::string(name) + ": " + what);
    };
    // the name, a word on its own, then a colon
    std::size_t at = 0;
    for (;; ++at) {
        at = text.find(name, at);
        if (at == std::string_view::npos) {
            throw fail("no such constant");
        }
        const std::size_t end = at + name.size();
        const std::size_t colon = text.find_first_not_of(" \t\r\n", end);
        if ((at == 0 || !identifier(text[at - 1])) && colon != std::string_view::npos && text[colon] == ':') {
            at = colon;
            break;
        }
    }
    at = text.find('=', at);
    at = at == std::string_view::npos ? at : text.find('(', at);
    if (at == std::string_view::npos) {
        throw fail("no list of values");
    }
    std::vector <std::uint8_t> values;
    bool value_next = true;
    for (++at; at < text.size(); ++at) {
        const char c = text[at];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (c == '{') {
            at = text.find('}', at);
            if (at == std::string_view::npos) {
                break;
            }
            continue;
        }
        if (c == ')' && !value_next) {
            return values;
        }
        if (c == ',' && !value_next) {
            value_next = true;
            continue;
        }
        const bool hex = c == '$';
        const std::size_t first = hex ? at + 1 : at;
        std::size_t last = first;
        unsigned value = 0;
        for (; last < text.size() && std::isxdigit(static_cast <unsigned char>(text[last])) != 0; ++last) {
            const auto digit = static_cast <unsigned char>(text[last]);
            if (!hex && std::isdigit(digit) == 0) {
                break;
            }
            value = value * (hex ? 16u : 10u) +
                    static_cast <unsigned>(std::isdigit(digit) != 0 ? digit - '0' : std::tolower(digit) - 'a' + 10);
            if (value > 255) {
                throw fail("a value past 255");
            }
        }
        if (!value_next || last == first) {
            throw fail("something other than bytes and commas in the list");
        }
        values.push_back(static_cast <std::uint8_t>(value));
        value_next = false;
        at = last - 1;
    }
    throw fail("the list does not end");
}

} // namespace demoscene
