//
// Created by igor on 04/07/2026.
//

#include "texture_registry.hh"

#include <exception>
#include <optional>
#include <sstream>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

#include "video/texture/texture_record.hh"

namespace neutrino {
    namespace {
        sdlpp::pixel_format_enum to_sdl_format(atlas_texture_format format, const sdlpp::surface& surface) {
            switch (format) {
                case atlas_texture_format::automatic:
                    return surface.format();
                case atlas_texture_format::rgb:
                    return sdlpp::pixel_format_enum::RGB24;
                case atlas_texture_format::rgba:
                    return sdlpp::pixel_format_enum::RGBA8888;
                case atlas_texture_format::indexed8:
                    return sdlpp::pixel_format_enum::INDEX8;
            }
            return surface.format();
        }
    }

    namespace {
        // One page as a GPU texture, in the requested format.
        sdlpp::texture upload_page(const sdlpp::renderer& renderer, const image& page, atlas_texture_format format) {
            sdlpp::expected <sdlpp::texture, std::string> tex;
            if (format == atlas_texture_format::automatic) {
                tex = detail::texture_internal::upload(renderer, page);
            } else {
                const auto requested_format = to_sdl_format(format, page);
                if (page.format() == requested_format) {
                    tex = detail::texture_internal::upload(renderer, page); // already as asked: no copy
                } else {
                    auto converted = page.convert(requested_format);
                    if (!converted) {
                        THROW_RUNTIME(converted.error());
                    }
                    tex = detail::texture_internal::upload(renderer, *converted);
                }
            }
            if (!tex) {
                THROW_RUNTIME(tex.error());
            }
            return std::move(*tex);
        }

        [[nodiscard]] std::string what_of(const std::exception_ptr& error) {
            try {
                std::rethrow_exception(error);
            } catch (const std::exception& e) {
                return e.what();
            } catch (...) {
                return "an unknown exception";
            }
        }
    }

    gpu_texture_atlas::gpu_texture_atlas(const sdlpp::renderer& renderer,
                                         image_atlas&& atlas,
                                         atlas_texture_format format,
                                         texture_filter filter,
                                         atlas_producer producer,
                                         std::source_location where)
        : m_atlas(atlas.id()),
          m_rects(std::move(atlas.m_rects)),
          m_filter(filter),
          m_format(format),
          m_producer(std::move(producer)),
          m_made_at(where) {
        m_pages.reserve(atlas.m_pages.size());

        for (auto& page : atlas.m_pages) {
            auto& made = m_pages.emplace_back(texture::adopt(upload_page(renderer, page, format), where));
            made.set_filter(filter);
            // Restored by restore() below, not as a texture of its own.
            detail::texture_internal::set_managed(made);
        }
        if (!m_producer && detail::get_texture_loss_policy() == texture_loss_policy::cpu_images) {
            m_cpu_pages = std::move(atlas.m_pages);
        }
    }

    std::string gpu_texture_atlas::describe() const {
        std::ostringstream os;
        os << "atlas " << m_atlas << " (" << m_pages.size() << (m_pages.size() == 1 ? " page" : " pages")
           << ") registered at " << m_made_at.file_name() << ":" << m_made_at.line();
        return os.str();
    }

    const atlas_producer& gpu_texture_atlas::producer() const noexcept {
        return m_producer;
    }

    bool gpu_texture_atlas::has_pages() const noexcept {
        return !m_pages.empty();
    }

    void gpu_texture_atlas::restore(const sdlpp::renderer& renderer, std::optional <image_atlas> produced,
                                    std::vector <std::string>& lost) {
        ENFORCE(produced.has_value() == static_cast <bool>(m_producer),
                "gpu_texture_atlas::restore: what the producer gave is given iff there is one");
        if (m_pages.empty()) {
            return; // only empty pictures: nothing on the GPU
        }
        const std::vector <image>* pages = nullptr;
        if (produced) {
            // Every address into the atlas must stay valid: the same pages, the same places.
            if (produced->m_pages.size() != m_pages.size()) {
                lost.push_back(describe() + ": its producer gave " + std::to_string(produced->m_pages.size())
                               + " pages");
                return;
            }
            for (std::size_t p = 0; p < m_pages.size(); p++) {
                const auto& page = produced->m_pages[p];
                const dim want = m_pages[p].size();
                if (static_cast <int>(page.width()) != want.width || static_cast <int>(page.height()) != want.height) {
                    lost.push_back(describe() + ": its producer gave page " + std::to_string(p) + " as "
                                   + std::to_string(page.width()) + "x" + std::to_string(page.height()) + ", not "
                                   + std::to_string(want.width) + "x" + std::to_string(want.height));
                    return;
                }
            }
            const auto& places = produced->m_rects;
            bool same = places.size() == m_rects.size();
            for (std::size_t i = 0; same && i < places.size(); i++) {
                same = places[i].page == m_rects[i].page && places[i].picture == m_rects[i].picture;
            }
            if (!same) {
                lost.push_back(describe() + ": its producer placed the pictures differently");
                return;
            }
            pages = &produced->m_pages;
        } else if (!m_cpu_pages.empty()) {
            pages = &m_cpu_pages;
        } else {
            lost.push_back(describe() + " has no producer (atlas::create)");
            return;
        }

        for (std::size_t p = 0; p < m_pages.size(); p++) {
            std::exception_ptr error;
            try {
                detail::texture_internal::replace(m_pages[p], upload_page(renderer, (*pages)[p], m_format));
            } catch (...) {
                error = std::current_exception();
            }
            if (error) {
                lost.push_back(describe() + ": page " + std::to_string(p) + " could not be uploaded: "
                               + what_of(error));
                return;
            }
        }
    }

    // ================================================================================================================
    gpu_texture_atlas::gpu_texture_atlas(gpu_texture_atlas&&) noexcept = default;
    gpu_texture_atlas& gpu_texture_atlas::operator=(gpu_texture_atlas&&) noexcept = default;

    std::size_t gpu_texture_atlas::picture_count() const noexcept {
        return m_rects.size();
    }

    picture_place gpu_texture_atlas::place(std::size_t i) const {
        ENFORCE(i < m_rects.size(), "Picture index", i, "is out of range. Number of pictures for atlas", m_atlas,
                "is", m_rects.size());
        return {m_rects[i].picture, m_rects[i].pivot};
    }

    std::pair <const texture&, rect> gpu_texture_atlas::get(std::size_t i) const {
        ENFORCE(i < m_rects.size(), "Picture index", i, "is out of range. Number of pictures for atlas", m_atlas,
                "is", m_rects.size());
        const auto& placement = m_rects[i];
        ENFORCE(placement.page < m_pages.size(), "GPU atlas is corrupted");
        return {m_pages[placement.page], placement.picture};
    }

    std::pair <texture&, rect> gpu_texture_atlas::get(std::size_t i) {
        ENFORCE(i < m_rects.size(), "Picture index", i, "is out of range. Number of pictures for atlas", m_atlas,
                "is", m_rects.size());
        const auto& placement = m_rects[i];
        ENFORCE(placement.page < m_pages.size(), "GPU atlas is corrupted");
        return {m_pages[placement.page], placement.picture};
    }

    atlas_id gpu_texture_atlas::id() const noexcept {
        return m_atlas;
    }

    atlas_id texture_registry::add(const sdlpp::renderer& renderer,
                                   image_atlas&& atlas, atlas_texture_format format,
                                   texture_filter filter, atlas_producer producer, std::source_location where) {
        ENFORCE(!m_atlas.contains(atlas.id()), "Atlas with id", atlas.id(), "is already registered");
        auto [itr, _] = m_atlas.emplace(atlas.id(), gpu_texture_atlas(renderer, std::move(atlas), format, filter,
                                                                      std::move(producer), where));
        return itr->second.id();
    }

    void texture_registry::restore(const sdlpp::renderer& renderer, std::vector <std::string>& lost) {
        // Producers are game code: one may register atlases, or unregister any, its own too. So
        // the atlases are taken first, a copy of each producer runs, and its atlas is looked up
        // again after it. One registered meanwhile was made on the new device: not taken.
        std::vector <atlas_id> taken;
        taken.reserve(m_atlas.size());
        for (const auto& [id, atlas] : m_atlas) {
            taken.push_back(id);
        }
        for (const atlas_id id : taken) {
            auto it = m_atlas.find(id);
            if (it == m_atlas.end() || !it->second.has_pages()) {
                continue; // unregistered by an earlier producer, or nothing on the GPU
            }
            std::optional <image_atlas> produced;
            if (const auto producer = it->second.producer()) {
                const std::string name = it->second.describe();
                std::exception_ptr error;
                try {
                    produced.emplace(producer());
                } catch (...) {
                    error = std::current_exception();
                }
                if (error) {
                    lost.push_back(name + ": its producer threw: " + what_of(error));
                    continue;
                }
                it = m_atlas.find(id); // ids are never reused: still found means the same atlas
                if (it == m_atlas.end()) {
                    continue; // unregistered by its own producer: nothing to restore
                }
            }
            it->second.restore(renderer, std::move(produced), lost);
        }
    }

    bool texture_registry::contains(atlas_id idx) const {
        auto itr = m_atlas.find(idx);
        return itr != m_atlas.end();
    }

    bool texture_registry::contains(atlas_id idx, std::size_t picture_idx) const {
        auto itr = m_atlas.find(idx);
        if (itr == m_atlas.end()) {
            return false;
        }
        return (picture_idx < itr->second.picture_count());
    }

    std::size_t texture_registry::picture_count(atlas_id idx) const {
        auto itr = m_atlas.find(idx);
        ENFORCE(itr != m_atlas.end(), "Atlas with id", idx, "does not exist");
        return itr->second.picture_count();
    }

    registered_picture texture_registry::picture(atlas_id idx, std::size_t picture_idx) const {
        auto itr = m_atlas.find(idx);
        ENFORCE(itr != m_atlas.end(), "Atlas with id", idx, "does not exist");
        const picture_place where = itr->second.place(picture_idx);
        if (where.place.w <= 0 || where.place.h <= 0) {
            return {nullptr, where}; // nothing to draw, and an atlas of only empty pictures has no pages
        }
        return {&itr->second.get(picture_idx).first, where};
    }

    picture_place texture_registry::place(atlas_id idx, std::size_t picture_idx) const {
        auto itr = m_atlas.find(idx);
        ENFORCE(itr != m_atlas.end(), "Atlas with id", idx, "does not exist");
        return itr->second.place(picture_idx);
    }

    std::pair <texture&, rect> texture_registry::get(atlas_id idx, std::size_t picture_idx) {
        auto itr = m_atlas.find(idx);
        ENFORCE(itr != m_atlas.end(), "Atlas with id", idx, "does not exist");
        return itr->second.get(picture_idx);
    }

    std::pair <const texture&, rect> texture_registry::get(atlas_id idx, std::size_t picture_idx) const {
        auto itr = m_atlas.find(idx);
        ENFORCE(itr != m_atlas.end(), "Atlas with id", idx, "does not exist");
        return itr->second.get(picture_idx);
    }

    void texture_registry::erase(atlas_id idx) {
        auto itr = m_atlas.find(idx);
        if (itr != m_atlas.end()) {
            m_atlas.erase(itr);
        }
    }
}
