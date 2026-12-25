//
// Created by igor on 24/10/2026.
//

#pragma once

/**
 * @file physics.hh
 * @brief Public physics surface: geometry shapes/queries and the collision world.
 *
 * Only the two client entry points are listed. The broadphase building blocks (grid, AABB tree)
 * and collide/world_internal.hh are implementation details that world.hh pulls in itself; the
 * sorted array is a stand-alone container the world does not use. None of them are supported
 * entry points for game code.
 */

#include <neutrino/physics/geometry/shapes.hh>  // gathers all geometry headers (overlap, sweep, clip, ...)
#include <neutrino/physics/collide/world.hh>    // collision world + world_types.hh + units.hh
