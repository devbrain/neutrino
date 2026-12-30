#include "effects.hh"

#include <algorithm>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace demoscene {

namespace {
    /// The effects registered so far, in the order the program's static initialisation met
    /// them: no order between files. A function's static, so it is there for the first.
    [[nodiscard]] std::vector <const effect_info*>& registered() {
        static std::vector <const effect_info*> list;
        return list;
    }

    /// The registered effects, sorted by number. @throws std::logic_error for two with one number.
    [[nodiscard]] std::vector <const effect_info*> sorted_by_number() {
        std::vector <const effect_info*> sorted = registered();
        std::ranges::sort(sorted, {}, &effect_info::number);
        const auto same = std::ranges::adjacent_find(sorted, {}, &effect_info::number);
        if (same != sorted.end()) {
            throw std::logic_error("effects \"" + std::string((*same)->name) + "\" and \""
                                   + std::string((*std::next(same))->name) + "\" are both number "
                                   + std::to_string((*same)->number));
        }
        return sorted;
    }
} // namespace

registration::registration(const effect_info& e)
    : m_effect(e) {
    registered().push_back(&m_effect);
}

std::span <const effect_info* const> all() {
    static const std::vector <const effect_info*> effects = sorted_by_number();
    return effects;
}

} // namespace demoscene
