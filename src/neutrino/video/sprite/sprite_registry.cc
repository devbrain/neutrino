//
// Created by igor on 18/12/2026.
//

#include "video/sprite/sprite_registry.hh"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include <failsafe/enforce.hh>

#include "detail/generic_handle_factory.hh"

namespace neutrino {
    registered_sprite::registered_sprite(std::vector <sprite_frame> frames_, sprite_loop loop_)
        : frames(std::move(frames_)),
          loop(loop_) {
        ends.reserve(frames.size());
        sim_duration end{0.0f};
        for (const auto& f : frames) {
            end += f.duration;
            ends.push_back(end);
        }
    }

    sim_duration registered_sprite::duration() const noexcept {
        return ends.back();
    }

    const sprite_frame& registered_sprite::frame(std::size_t i) const {
        ENFORCE(i < frames.size(), "Frame", i, "is out of range; the sprite has", frames.size(), "frames");
        return frames[i];
    }

    std::size_t registered_sprite::frame_at(sim_duration elapsed) const {
        const sim_duration total = duration();
        if (elapsed >= total) {
            if (loop == sprite_loop::once) {
                return frames.size() - 1;
            }
            // In [0, total): exact, so never past the last frame.
            elapsed = sim_duration{std::fmod(elapsed.count(), total.count())};
        }
        // The first frame that ends after it: at a frame's end, the next one.
        const auto found = std::upper_bound(ends.begin(), ends.end(), elapsed);
        return std::min(static_cast <std::size_t>(std::distance(ends.begin(), found)), frames.size() - 1);
    }

    sprite_id sprite_registry::add(registered_sprite&& s) {
        const auto id = detail::make_handle <sprite_id>();
        m_sprites.emplace(id, std::move(s));
        return id;
    }

    const registered_sprite& sprite_registry::get(sprite_id id) const {
        const auto itr = m_sprites.find(id);
        ENFORCE(itr != m_sprites.end(), "Sprite", id, "not found: it went, or no sprite gave the id");
        return itr->second;
    }

    void sprite_registry::erase(sprite_id id) {
        m_sprites.erase(id);
    }
}
