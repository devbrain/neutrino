//
// See texture.hh.
//

#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/device.hh>

#include "video/image/exact_copy.hh"
#include "video/texture/texture_record.hh"

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <failsafe/logger.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace neutrino {
    namespace {
        [[nodiscard]] sdlpp::scale_mode to_sdl(texture_filter filter) noexcept {
            switch (filter) {
                case texture_filter::linear: return sdlpp::scale_mode::linear;
                case texture_filter::pixelart: return sdlpp::scale_mode::pixelart;
                case texture_filter::nearest: break;
            }
            return sdlpp::scale_mode::nearest;
        }

        [[nodiscard]] sdlpp::texture_access to_sdl(texture_access access) noexcept {
            switch (access) {
                case texture_access::streaming: return sdlpp::texture_access::streaming;
                case texture_access::target: return sdlpp::texture_access::target;
                case texture_access::fixed: break;
            }
            return sdlpp::texture_access::static_access;
        }

        [[nodiscard]] texture_access from_sdl(sdlpp::texture_access access) noexcept {
            switch (access) {
                case sdlpp::texture_access::streaming: return texture_access::streaming;
                case sdlpp::texture_access::target: return texture_access::target;
                case sdlpp::texture_access::static_access: break;
            }
            return texture_access::fixed;
        }

        // Engine defaults for every texture: nearest-filtered (pixel art stays crisp). No blend:
        // every draw sets the painter's on its source.
        void apply_defaults(sdlpp::texture& tex) {
            (void) tex.set_scale_mode(sdlpp::scale_mode::nearest);
        }

        // The live textures, in the order they were made. Never destroyed: a texture may outlive
        // every static (a static texture in a game), and its record still unlinks itself.
        struct live_textures {
            detail::texture_record* head{nullptr};
            detail::texture_record* tail{nullptr};
            std::uint64_t made{0};   // serials
            std::size_t unlinked{0}; // grows whenever a record leaves: snapshots check liveness then
        };

        live_textures& live() noexcept {
            static auto* list = new live_textures;
            return *list;
        }

        texture_loss_policy g_policy{texture_loss_policy::producers};

        // A record taken in a snapshot, with its serial: the address alone may be reused.
        struct snapshot_entry {
            detail::texture_record* record;
            std::uint64_t serial;
        };

        // The textures a reset step works on: the unmanaged ones the test accepts, in the order
        // they were made. Producers and restorers are game code: they may make or drop textures
        // while the step walks it. One made since is not in it (it was made on the new device);
        // one dropped since is skipped (live()).
        class snapshot {
            public:
                template <typename Pred>
                explicit snapshot(Pred&& accept)
                    : m_unlinked(live_list().unlinked) {
                    for (auto* r = live_list().head; r != nullptr; r = r->next) {
                        if (!r->managed && r->owner != nullptr && accept(*r)) {
                            m_entries.push_back({r, r->serial});
                        }
                    }
                }

                [[nodiscard]] const std::vector <snapshot_entry>& entries() const noexcept {
                    return m_entries;
                }

                // Whether @p e's texture still lives.
                [[nodiscard]] bool live(const snapshot_entry& e) const noexcept {
                    if (live_list().unlinked == m_unlinked) {
                        return true; // nothing left since the snapshot
                    }
                    for (const auto* it = live_list().head; it != nullptr; it = it->next) {
                        if (it == e.record && it->serial == e.serial) {
                            return true;
                        }
                    }
                    return false;
                }

            private:
                static live_textures& live_list() noexcept {
                    return neutrino::live();
                }

                std::size_t m_unlinked;
                std::vector <snapshot_entry> m_entries;
        };

        [[nodiscard]] std::string what_of(const std::exception_ptr& error) {
            try {
                std::rethrow_exception(error);
            } catch (const std::exception& e) {
                return e.what();
            } catch (...) {
                return "an unknown exception";
            }
        }

        [[nodiscard]] std::string describe(const detail::texture_record& r) {
            return detail::describe_texture(r.owner->size(), r.owner->access(), r.made_at);
        }

        // Runs the restorers of the textures @p which picks from @p taken, in order, each through
        // @p run. A target texture without one is lost; a restorer that throws loses its texture.
        void run_restorers(const snapshot& taken, const std::vector <snapshot_entry>& which,
                           detail::texture_internal::restorer_runner run, std::vector <std::string>& lost) {
            for (const auto& e : which) {
                if (!taken.live(e) || e.record->owner == nullptr) {
                    continue;
                }
                auto* r = e.record;
                if (!r->restorer) {
                    if (r->owner->access() == texture_access::target) {
                        lost.push_back(describe(*r) + " has no restorer (texture::on_lost)");
                    }
                    continue;
                }
                // A copy runs: the restorer may drop its own texture, and its record with it.
                const auto restorer = r->restorer;
                const std::string name = describe(*r);
                std::exception_ptr error;
                try {
                    run([&] { restorer(*r->owner); });
                } catch (...) {
                    error = std::current_exception();
                }
                if (error) {
                    lost.push_back(name + ": its restorer threw: " + what_of(error));
                }
            }
        }
    }

    // ---- texture_record --------------------------------------------------------------------------

    namespace detail {
        texture_record::texture_record(pixel_format format_, std::source_location where) noexcept
            : format(format_), made_at(where) {
            auto& list = live();
            serial = ++list.made;
            prev = list.tail;
            if (list.tail != nullptr) {
                list.tail->next = this;
            } else {
                list.head = this;
            }
            list.tail = this;
        }

        texture_record::~texture_record() {
            auto& list = live();
            (prev != nullptr ? prev->next : list.head) = next;
            (next != nullptr ? next->prev : list.tail) = prev;
            list.unlinked++;
        }

        void set_texture_loss_policy(texture_loss_policy policy) noexcept {
            g_policy = policy;
        }

        texture_loss_policy get_texture_loss_policy() noexcept {
            return g_policy;
        }

        std::string describe_texture(dim size, texture_access access, const std::source_location& made_at) {
            const char* kind = access == texture_access::target    ? "target"
                               : access == texture_access::streaming ? "streaming"
                                                                     : "fixed";
            return "a " + std::to_string(size.width) + "x" + std::to_string(size.height) + " " + kind
                   + " texture made at " + made_at.file_name() + ":" + std::to_string(made_at.line());
        }

        sdlpp::expected <sdlpp::texture, std::string> texture_internal::upload(const sdlpp::renderer& renderer,
                                                                              const image& img) {
            auto tex = sdlpp::texture::create(renderer, img);
            if (tex) {
                (void) tex->set_color_mod(color{255, 255, 255, 255});
                (void) tex->set_alpha_mod(255);
            }
            return tex;
        }

        void texture_internal::set_managed(texture& t) noexcept {
            if (t.m_record) {
                t.m_record->managed = true;
            }
        }

        void texture_internal::replace(texture& t, sdlpp::texture raw) {
            const auto size = raw.get_size();
            ENFORCE(size.has_value() && size->width == t.m_size.width && size->height == t.m_size.height,
                    "texture_internal::replace: the new texture's size differs");
            const auto access = raw.get_access();
            ENFORCE(access.has_value() && from_sdl(*access) == t.m_access,
                    "texture_internal::replace: the new texture's access differs");
            if (t.m_record) {
                (void) raw.set_scale_mode(to_sdl(t.m_record->filter));
            }
            t.m_texture = std::move(raw);
        }

        void texture_internal::restore_targets(restorer_runner run, std::vector <std::string>& lost) {
            const snapshot targets([](const texture_record& r) {
                return r.owner->access() == texture_access::target;
            });
            run_restorers(targets, targets.entries(), run, lost);
        }

        void texture_internal::recreate(restorer_runner run, std::vector <std::string>& lost) {
            auto& renderer = get_renderer();
            const snapshot all([](const texture_record&) { return true; });

            // Every texture made again first, the fixed ones filled: a restorer may draw any
            // of them.
            std::vector <snapshot_entry> refill;
            for (const auto& e : all.entries()) {
                if (!all.live(e) || e.record->owner == nullptr) {
                    continue;
                }
                if (e.record->owner->m_access == texture_access::fixed) {
                    // The producer is game code: it may move or drop this texture, its record
                    // and producer with it. A copy runs, and the texture is looked up after it.
                    std::optional <image> produced;
                    if (const auto producer = e.record->producer) {
                        const std::string name = describe(*e.record);
                        std::exception_ptr error;
                        try {
                            produced = producer();
                        } catch (...) {
                            error = std::current_exception();
                        }
                        if (error) {
                            lost.push_back(name + ": its producer threw: " + what_of(error));
                            continue;
                        }
                        if (!all.live(e) || e.record->owner == nullptr) {
                            continue; // dropped by its own producer: nothing to restore
                        }
                    }
                    auto* r = e.record;
                    texture& t = *r->owner;
                    const image* source = produced ? &*produced : r->cpu_copy ? &*r->cpu_copy : nullptr;
                    if (source == nullptr) {
                        lost.push_back(describe(*r) + (r->adopted
                                                           ? " was adopted (texture::adopt): it has no image "
                                                             "to be made again from"
                                                           : " has no producer (texture::from_image)"));
                        continue;
                    }
                    const dim got{static_cast <int>(source->width()), static_cast <int>(source->height())};
                    if (got.width != t.m_size.width || got.height != t.m_size.height) {
                        lost.push_back(describe(*r) + ": its producer gave a " + std::to_string(got.width) + "x"
                                       + std::to_string(got.height) + " image");
                        continue;
                    }
                    auto tex = upload(renderer, *source);
                    if (!tex) {
                        lost.push_back(describe(*r) + " could not be made again: " + tex.error());
                        continue;
                    }
                    (void) tex->set_scale_mode(to_sdl(r->filter));
                    t.m_texture = std::move(*tex);
                } else {
                    auto* r = e.record;
                    texture& t = *r->owner;
                    auto tex = r->palette != nullptr
                                   ? sdlpp::texture::create(renderer, r->format, to_sdl(t.m_access), t.m_size.width,
                                                            t.m_size.height, *r->palette)
                                   : sdlpp::texture::create(renderer, r->format, to_sdl(t.m_access), t.m_size.width,
                                                            t.m_size.height);
                    if (!tex) {
                        lost.push_back(describe(*r) + " could not be made again: " + tex.error());
                        continue;
                    }
                    (void) tex->set_scale_mode(to_sdl(r->filter));
                    t.m_texture = std::move(*tex);
                    refill.push_back(e);
                }
            }
            run_restorers(all, refill, run, lost);
        }
    }

    // ---- pixel_lock -----------------------------------------------------------------------------

    pixel_lock::pixel_lock(pixel_lock&& other) noexcept
        : m_texture(std::exchange(other.m_texture, nullptr)), m_pixels(other.m_pixels),
          m_pitch(other.m_pitch), m_width(other.m_width), m_height(other.m_height) {
    }

    pixel_lock::~pixel_lock() {
        if (m_texture) {
            m_texture->unlock();
        }
    }

    std::span <std::uint32_t> pixel_lock::row(int y) const noexcept {
        auto* first = reinterpret_cast <std::uint32_t*>(m_pixels + static_cast <std::ptrdiff_t>(y) * m_pitch);
        return {first, static_cast <std::size_t>(m_width)};
    }

    // ---- texture --------------------------------------------------------------------------------

    texture::texture(sdlpp::texture tex, dim size, texture_access access,
                     std::unique_ptr <detail::texture_record> record) noexcept
        : m_texture(std::move(tex)), m_size(size), m_access(access),
          m_alpha(access == texture_access::target ? neutrino::alpha_mode::premultiplied
                                                   : neutrino::alpha_mode::straight),
          m_record(std::move(record)) {
        if (m_record) {
            m_record->owner = this;
        }
    }

    texture::texture(texture&& other) noexcept
        : m_texture(std::move(other.m_texture)), m_size(other.m_size), m_access(other.m_access),
          m_alpha(other.m_alpha), m_record(std::move(other.m_record)) {
        if (m_record) {
            m_record->owner = this;
        }
    }

    texture& texture::operator=(texture&& other) noexcept {
        if (this != &other) {
            m_texture = std::move(other.m_texture);
            m_size = other.m_size;
            m_access = other.m_access;
            m_alpha = other.m_alpha;
            m_record = std::move(other.m_record);
            if (m_record) {
                m_record->owner = this;
            }
        }
        return *this;
    }

    texture::~texture() = default;

    std::optional <texture> texture::from_image(const image& img, std::function <image()> producer,
                                                std::source_location where) {
        std::optional <image> cpu_copy;
        if (!producer && detail::get_texture_loss_policy() == texture_loss_policy::cpu_images) {
            // Exact: image::duplicate() is a conversion, which refuses a palette of only white.
            auto copy = detail::exact_copy(img);
            if (!copy) {
                LOG_ERROR("texture::from_image: no CPU copy for texture_loss_policy::cpu_images:", copy.error());
                return std::nullopt;
            }
            cpu_copy = std::move(*copy);
        }
        auto tex = detail::texture_internal::upload(get_renderer(), img);
        if (!tex) {
            return std::nullopt;
        }
        apply_defaults(*tex);
        const auto format = tex->get_format();
        auto record = std::make_unique <detail::texture_record>(format ? *format : img.format(), where);
        record->producer = std::move(producer);
        record->cpu_copy = std::move(cpu_copy);
        return texture(std::move(*tex), dim{static_cast <int>(img.width()), static_cast <int>(img.height())},
                       texture_access::fixed, std::move(record));
    }

    std::optional <texture> texture::create(dim size, texture_access access, pixel_format format,
                                            std::source_location where) {
        if (size.width <= 0 || size.height <= 0) {
            return std::nullopt;
        }
        ENFORCE(access != texture_access::streaming || sdlpp::bytes_per_pixel(format) == 4,
            "streaming textures must use a 32-bit pixel format");
        auto tex = sdlpp::texture::create(get_renderer(), format, to_sdl(access), size.width, size.height);
        if (!tex) {
            return std::nullopt;
        }
        apply_defaults(*tex);
        return texture(std::move(*tex), size, access, std::make_unique <detail::texture_record>(format, where));
    }

    namespace detail {
        std::optional <texture> texture_internal::create_indexed(dim size, sdlpp::palette& shared,
                                                                 std::source_location where) {
            if (size.width <= 0 || size.height <= 0) {
                return std::nullopt;
            }
            auto tex = sdlpp::texture::create(get_renderer(), sdlpp::pixel_format_enum::INDEX8,
                                              sdlpp::texture_access::streaming, size.width, size.height, shared);
            if (!tex) {
                return std::nullopt;
            }
            apply_defaults(*tex);
            auto record = std::make_unique <texture_record>(pixel_format::INDEX8, where);
            record->palette = &shared;
            return texture(std::move(*tex), size, texture_access::streaming, std::move(record));
        }
    }

    texture texture::adopt(sdlpp::texture raw, std::source_location where) {
        // SDL can bind and draw a texture only with the renderer that created it; neutrino uses
        // the application's for both, so a texture from another one would fail at first use.
        const auto owner = raw.get_renderer();
        ENFORCE(owner.has_value() && *owner == get_renderer().get(),
                "adopting a texture created on another renderer");
        const auto size = raw.get_size();
        ENFORCE(size.has_value(), "adopting a texture whose size cannot be queried");
        const auto access = raw.get_access();
        ENFORCE(access.has_value(), "adopting a texture whose access cannot be queried");
        const auto format = raw.get_format();
        ENFORCE(format.has_value(), "adopting a texture whose format cannot be queried");
        auto record = std::make_unique <detail::texture_record>(*format, where);
        record->adopted = true;
        // An adopted texture keeps its filter (above): remember it, so it is made again with it.
        if (const auto mode = raw.get_scale_mode()) {
            record->filter = *mode == sdlpp::scale_mode::linear     ? texture_filter::linear
                             : *mode == sdlpp::scale_mode::pixelart ? texture_filter::pixelart
                                                                    : texture_filter::nearest;
        }
        return {std::move(raw), dim{size->width, size->height}, from_sdl(*access), std::move(record)};
    }

    void texture::set_filter(texture_filter filter) {
        (void) m_texture.set_scale_mode(to_sdl(filter));
        if (m_record) {
            m_record->filter = filter;
        }
    }

    void texture::on_lost(std::function <void(texture&)> restore) {
        ENFORCE(m_access != texture_access::fixed,
                "on_lost: a fixed texture is made again from the producer given to from_image()");
        ENFORCE(m_record != nullptr, "on_lost: the texture was moved from");
        m_record->restorer = std::move(restore);
    }

    void texture::update(std::span <const std::uint32_t> pixels) {
        ENFORCE(m_access == texture_access::streaming, "update() needs a streaming texture");
        ENFORCE(pixels.size() == static_cast <std::size_t>(m_size.width) * static_cast <std::size_t>(m_size.height),
            "update() needs exactly width * height pixels");
        const auto result = m_texture.update(pixels.data(), m_size.width * static_cast <int>(sizeof(std::uint32_t)));
        ENFORCE(result.has_value(), "texture update failed");
    }

    pixel_lock texture::lock() {
        ENFORCE(m_access == texture_access::streaming, "lock() needs a streaming texture");
        auto locked = m_texture.lock();
        ENFORCE(locked.has_value(), "texture lock failed");
        return {&m_texture, locked->first, locked->second, m_size.width, m_size.height};
    }
}
