#include "variants_effect.hh"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

variants_effect::variants_effect(std::vector <make_variant> variants)
    : m_variants(std::move(variants)) {
    if (m_variants.empty()) {
        throw std::invalid_argument("variants_effect: no variants");
    }
    if (std::ranges::find(m_variants, nullptr) != m_variants.end()) {
        throw std::invalid_argument("variants_effect: a variant has no maker");
    }
    m_effect = make(0);
}

std::unique_ptr <effect_base> variants_effect::make(std::size_t index) const {
    std::unique_ptr <effect_base> effect = m_variants[index]();
    if (!effect) {
        throw std::logic_error("variants_effect: a maker made no effect");
    }
    return effect;
}

void variants_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        const std::size_t next = (m_shown + 1) % m_variants.size();
        m_effect.reset();       // the variant left goes before the next is made
        m_effect = make(next);
        m_shown = next;
    }
    // Space is the card's: the variant sees every key but it.
    neutrino::input_snapshot keys = in;
    keys.set_key(neutrino::key::space, neutrino::button_state{});
    m_effect->update(dt, keys);
}

void variants_effect::render(const neutrino::rect& viewport) {
    m_effect->render(viewport);
}

std::string_view variants_effect::math_formula() const noexcept {
    return m_effect->math_formula();
}

std::string_view variants_effect::description() const noexcept {
    return m_effect->description();
}

std::string_view variants_effect::source_file() const noexcept {
    return m_effect->source_file();
}

} // namespace demoscene
