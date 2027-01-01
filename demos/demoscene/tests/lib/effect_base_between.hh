#pragma once

// A base between a program and effect_base, in a header of its own: it passes on where it was
// made, as the gallery's bases do, so a program made on it names its own file, not this one.

#include <gallery/effect_base.hh>

#include <source_location>

namespace demoscene::test {

class effect_base_between : public demoscene::effect_base {
protected:
    explicit effect_base_between(std::source_location made_in = std::source_location::current()) noexcept
        : effect_base(made_in) {}
};

} // namespace demoscene::test
