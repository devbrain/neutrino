#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace demoscene {

/**
 * @brief Sorts [@p first, @p last) by @p less with Hoare's quicksort, its pivot the middle
 *        element, as Bas van Gaalen's u_3d and Gardhage's RETRO sort their faces.
 *
 * Equal elements come out where that quicksort leaves them, which is not where std::sort does,
 * and the programs draw equal depths in that order.
 */
template <std::random_access_iterator I, class Less>
void hoare_sort(I first, I last, Less less) {
    using difference = std::iter_difference_t <I>;
    const auto sort = [&](auto& self, difference l, difference r) -> void {
        difference i = l;
        difference j = r;
        const auto pivot = *(first + (l + r) / 2);
        do {
            while (less(*(first + i), pivot)) {
                ++i;
            }
            while (less(pivot, *(first + j))) {
                --j;
            }
            if (i <= j) {
                std::iter_swap(first + i, first + j);
                ++i;
                --j;
            }
        } while (i <= j);
        if (l < j) {
            self(self, l, j);
        }
        if (i < r) {
            self(self, i, r);
        }
    };
    if (last - first > 1) {
        sort(sort, 0, last - first - 1);
    }
}

/// A face and its depth, the mean of its corners' z.
struct face_depth {
    int depth = 0;
    std::size_t face = 0;
};

/// The @p faces' mean depths, each the sum of its corners' @p z divided by their count,
/// truncated, sorted ascending as u_3d's quicksort sorts them, equal depths where it leaves
/// them.
/// @throws std::out_of_range for a corner past @p z.
template <std::ranges::random_access_range Faces>
[[nodiscard]] std::vector <face_depth> sort_faces(const Faces& faces, std::span <const int> z) {
    using face = std::ranges::range_value_t <Faces>;
    constexpr int corners = static_cast <int>(std::tuple_size_v <face>);
    std::vector <face_depth> order;
    order.reserve(std::ranges::size(faces));
    for (std::size_t n = 0; n < std::ranges::size(faces); ++n) {
        int sum = 0;
        for (const std::size_t corner : faces[n]) {
            if (corner >= z.size()) {
                throw std::out_of_range("sort_faces: a face's corner past the points");
            }
            sum += z[corner];
        }
        order.push_back({sum / corners, n});
    }
    hoare_sort(order.begin(), order.end(), [](const face_depth& a, const face_depth& b) { return a.depth < b.depth; });
    return order;
}

} // namespace demoscene
