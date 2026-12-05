//
// Created by igor on 05/12/2026.
//

#pragma once

/**
 * @file unique_name.hh
 * @brief NEUTRINO_UNIQUE_NAME(prefix): an identifier that no other use of the macro in the
 *        translation unit shares, for the variables a macro declares (the WITH_ scopes), so
 *        nested uses, also on one line, neither clash nor shadow each other.
 */

#define NEUTRINO_DETAIL_CONCAT_(a, b) a##b
#define NEUTRINO_DETAIL_CONCAT(a, b) NEUTRINO_DETAIL_CONCAT_(a, b)
#define NEUTRINO_UNIQUE_NAME(prefix) NEUTRINO_DETAIL_CONCAT(prefix, __COUNTER__)
