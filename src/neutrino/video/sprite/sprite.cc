//
// Created by igor on 18/12/2026.
//

#include <neutrino/video/sprite/sprite.hh>

#include <cmath>
#include <limits>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>

#include <neutrino/video/atlas/atlas.hh>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/sprite/sprite_registry.hh"

namespace neutrino {
    namespace {
        void check_duration(sim_duration duration, std::size_t frame) {
            ENFORCE(std::isfinite(duration.count()) && duration.count() > 0.0f,
                    "Frame", frame, "of the sprite lasts", duration.count(), "s; a frame lasts a finite, positive time");
        }

        void check_image(const atlas_address& image, std::size_t frame) {
            ENFORCE(require_texture_registry().contains(image.atlas, image.picture_idx),
                    "Frame", frame, "of the sprite is not a picture of an uploaded atlas: picture",
                    image.picture_idx, "of atlas", image.atlas);
        }

        void check_loop(sprite_loop loop) {
            ENFORCE(loop == sprite_loop::loop || loop == sprite_loop::once, "unknown sprite_loop",
                    static_cast <int>(loop));
        }

        // @p count consecutive pictures from @p first, each shown for @p each; the first is frame
        // @p first_frame of the sprite.
        std::vector <sprite_frame> run_of(atlas_address first, std::size_t count, sim_duration each,
                                          std::size_t first_frame) {
            ENFORCE(count > 0, "A run of frames needs at least one picture");
            const auto& textures = require_texture_registry();
            ENFORCE(textures.contains(first.atlas), "Frame", first_frame,
                    "of the sprite is not a picture of an uploaded atlas: atlas", first.atlas, "is not uploaded");
            const std::size_t pictures = textures.picture_count(first.atlas);
            ENFORCE(first.picture_idx < pictures && count <= pictures - first.picture_idx,
                    "A run of", count, "pictures from picture", first.picture_idx, "of atlas", first.atlas,
                    "runs past its last; the atlas has", pictures, "pictures");
            check_duration(each, first_frame);
            std::vector <sprite_frame> frames;
            frames.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                frames.push_back({atlas_address{first.atlas, first.picture_idx + i}, each});
            }
            return frames;
        }

        // Each frame ends after the one before it, at a finite time: a duration too short to add
        // to the time before it would count for nothing, and a sum past what a duration holds
        // would read as a still's.
        registered_sprite checked(registered_sprite&& s) {
            sim_duration before{0.0f};
            for (std::size_t i = 0; i < s.ends.size(); ++i) {
                ENFORCE(std::isfinite(s.ends[i].count()) && s.ends[i] > before,
                        "Frame", i, "of the sprite ends at", s.ends[i].count(), "s and the frames before it at",
                        before.count(), "s: its duration is lost in their sum, or the sum is past what a duration holds");
                before = s.ends[i];
            }
            return std::move(s);
        }
    }

    sprite sprite::create(std::span <const sprite_frame> frames, sprite_loop loop) {
        auto& registry = require_sprite_registry();
        check_loop(loop);
        ENFORCE(!frames.empty(), "A sprite needs at least one frame");
        for (std::size_t i = 0; i < frames.size(); ++i) {
            check_duration(frames[i].duration, i);
            check_image(frames[i].image, i);
        }
        return sprite(registry.add(checked(registered_sprite(std::vector <sprite_frame>(frames.begin(), frames.end()),
                                                             loop))));
    }

    sprite sprite::create(atlas_address first, std::size_t count, sim_duration each, sprite_loop loop) {
        auto& registry = require_sprite_registry();
        check_loop(loop);
        return sprite(registry.add(checked(registered_sprite(run_of(first, count, each, 0), loop))));
    }

    sprite sprite::create(atlas_address image) {
        auto& registry = require_sprite_registry();
        check_image(image, 0);
        constexpr sim_duration forever{std::numeric_limits <float>::infinity()};
        return sprite(registry.add(registered_sprite({sprite_frame{image, forever}}, sprite_loop::loop)));
    }

    sprite::sprite(sprite_id id) noexcept
        : m_id(id) {
    }

    sprite::sprite(sprite&& other) noexcept
        : m_id(std::exchange(other.m_id, sprite_id{})) {
    }

    sprite& sprite::operator=(sprite&& other) noexcept {
        if (this != &other) {
            erase_if_live(m_id, maybe_sprite_registry());
            m_id = std::exchange(other.m_id, sprite_id{});
        }
        return *this;
    }

    sprite::~sprite() {
        // Nothing once the sprites are gone (the application torn down), or for a sprite moved from
        erase_if_live(m_id, maybe_sprite_registry());
    }

    sprite::operator sprite_id() const & noexcept {
        return m_id;
    }

    sprite_builder& sprite_builder::frame(atlas_address image, sim_duration duration) {
        check_duration(duration, m_frames.size());
        check_image(image, m_frames.size());
        m_frames.push_back({image, duration});
        return *this;
    }

    sprite_builder& sprite_builder::frames(atlas_address first, std::size_t count, sim_duration each) {
        auto run = run_of(first, count, each, m_frames.size());
        m_frames.insert(m_frames.end(), run.begin(), run.end());
        return *this;
    }

    sprite_builder& sprite_builder::loop(sprite_loop how) noexcept {
        m_loop = how;
        return *this;
    }

    sprite sprite_builder::build() && {
        ENFORCE(!m_frames.empty(), "A sprite needs at least one frame; none was added");
        return sprite::create(m_frames, m_loop);
    }

    sprite_properties get_sprite_properties(sprite_id sprite) {
        const registered_sprite& s = require_sprite_registry().get(sprite);
        return {s.frames.size(), s.loop, s.duration()};
    }

    sprite_frame_properties get_sprite_frame_properties(sprite_id sprite, std::size_t frame) {
        const sprite_frame& f = require_sprite_registry().get(sprite).frame(frame);
        const picture_properties picture = get_picture_properties(f.image);
        return {f.image, f.duration, picture.rect, picture.pivot};
    }

    std::size_t sprite_frame_at(sprite_id sprite, sim_duration elapsed) {
        const registered_sprite& s = require_sprite_registry().get(sprite);
        ENFORCE(std::isfinite(elapsed.count()) && elapsed.count() >= 0.0f,
                "A sprite's elapsed time is finite and not negative; got", elapsed.count(), "s");
        return s.frame_at(elapsed);
    }
}
