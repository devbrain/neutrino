#include "effect_base.hh"

#include <algorithm>
#include <source_location>
#include <string_view>

namespace demoscene {

namespace {

[[nodiscard]] constexpr bool is_separator(char c) noexcept {
    return c == '/' || c == '\\';
}

// The part of @p file after the demoscene's directory, for a file in it; else @p file whole. A
// separator matches either.
[[nodiscard]] std::string_view from_demoscene_directory(std::string_view file) noexcept {
    constexpr std::string_view directory = DEMOSCENE_SOURCE_DIR;
    const auto same = [](char a, char b) { return a == b || (is_separator(a) && is_separator(b)); };
    if (file.size() <= directory.size() + 1 || !std::equal(directory.begin(), directory.end(), file.begin(), same)
        || !is_separator(file[directory.size()])) {
        return file;
    }
    return file.substr(directory.size() + 1);
}

} // namespace

effect_base::effect_base(std::source_location made_in) noexcept
    : m_source_file(from_demoscene_directory(made_in.file_name())) {}

} // namespace demoscene
