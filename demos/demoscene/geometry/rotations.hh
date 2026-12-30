#pragma once

#include <euler/matrix/matrix.hh>
#include <euler/matrix/matrix_view.hh>

namespace demoscene {

/**
 * @brief The turn of the 4x4 @p transform alone: its upper-left 3x3 part, without the
 *        translation. euler's rotation_matrix3_x, _y and _z and their products are 4x4, and
 *        the ports turn 3D points with 3x3 matrices.
 */
[[nodiscard]] inline euler::matrix <float, 3, 3> without_translation(const euler::matrix <float, 4, 4>& transform) {
    return euler::matrix <float, 3, 3>(transform.submatrix(0, 0, 3, 3));
}

} // namespace demoscene
