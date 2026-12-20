//
// Created by igor on 20/12/2026.
//

#include <cmath>
#include <utility>

#include <euler/random/random.hh>
#include <failsafe/enforce.hh>
#include <neutrino/random.hh>

namespace neutrino {
    struct random_generator::impl {
        euler::random_generator generator;
    };

    namespace {
        // euler checks nothing in Release (EULER_CHECK), so the rules are checked here.
        int between_ints(euler::random_generator& g, int min, int max) {
            ENFORCE(min <= max, "random between(): min must not exceed max; got", min, "and", max);
            return g.uniform(min, max);
        }

        float between_floats(euler::random_generator& g, float min, float max) {
            ENFORCE(std::isfinite(min) && std::isfinite(max) && min <= max && std::isfinite(max - min),
                    "random between(): needs finite min <= max with a finite difference; got", min, "and", max);
            if (min == max) {
                return min;
            }
            // In double: (max - min) * u is exact there (24 by 24 significand bits), so the one
            // rounding is the sum's, whether or not the compiler fuses the multiply and the
            // add (it does on ARM). The same seed gives the same floats everywhere.
            const double offset = static_cast <double>(max - min) * static_cast <double>(g.uniform <float>());
            const auto value = static_cast <float>(static_cast <double>(min) + offset);
            // The rounding can reach max for u just below 1: the range is [min, max).
            return value < max ? value : std::nextafter(max, min);
        }

        bool chance_of(euler::random_generator& g, float p) {
            ENFORCE(p >= 0.0f && p <= 1.0f, "random chance(): the probability must be in [0, 1]; got", p);
            // A double draw: 32 bits of resolution rather than a float's 24.
            return g.uniform <double>() < static_cast <double>(p);
        }

        float normal_of(euler::random_generator& g, float mean, float stddev) {
            // euler's normal<float>() stays within about 5.8 stddev of the mean (a float draw
            // is at least 2^-24), so |mean| + 8 stddev finite keeps every value finite.
            ENFORCE(std::isfinite(stddev) && stddev >= 0.0f && std::isfinite(std::fabs(mean) + 8.0f * stddev),
                    "random normal(): needs a finite stddev >= 0 and |mean| + 8 stddev finite; got", mean, "and", stddev);
            return g.normal(mean, stddev);
        }

        euler::random_generator& thread_generator() {
            thread_local euler::random_generator generator;
            return generator;
        }
    }

    random_generator::random_generator()
        : m_pimpl(std::make_unique <impl>()) {
    }

    random_generator::random_generator(std::uint64_t seed)
        : m_pimpl(std::make_unique <impl>(impl{euler::random_generator(seed)})) {
    }

    random_generator::random_generator(const random_generator& other)
        : m_pimpl(std::make_unique <impl>(*other.m_pimpl)) {
    }

    random_generator& random_generator::operator =(const random_generator& other) {
        if (this != &other) {
            m_pimpl = std::make_unique <impl>(*other.m_pimpl);
        }
        return *this;
    }

    random_generator::random_generator(random_generator&& other) noexcept = default;
    random_generator& random_generator::operator =(random_generator&& other) noexcept = default;
    random_generator::~random_generator() = default;

    void random_generator::seed(std::uint64_t seed) {
        m_pimpl->generator.seed(seed);
    }

    int random_generator::between(int min, int max) {
        return between_ints(m_pimpl->generator, min, max);
    }

    float random_generator::between(float min, float max) {
        return between_floats(m_pimpl->generator, min, max);
    }

    float random_generator::unit() {
        return m_pimpl->generator.uniform <float>();
    }

    bool random_generator::chance(float p) {
        return chance_of(m_pimpl->generator, p);
    }

    float random_generator::normal(float mean, float stddev) {
        return normal_of(m_pimpl->generator, mean, stddev);
    }

    namespace random {
        int between(int min, int max) {
            return between_ints(thread_generator(), min, max);
        }

        float between(float min, float max) {
            return between_floats(thread_generator(), min, max);
        }

        float unit() {
            return thread_generator().uniform <float>();
        }

        bool chance(float p) {
            return chance_of(thread_generator(), p);
        }

        float normal(float mean, float stddev) {
            return normal_of(thread_generator(), mean, stddev);
        }

        void seed(std::uint64_t seed) {
            thread_generator().seed(seed);
        }
    }
}
