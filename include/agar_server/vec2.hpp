/**
 * @file vec2.hpp
 * @brief Re-export of Vec2 and geometry utilities from shared/types.hpp
 *
 * This header exists for backward compatibility. The canonical definitions
 * of Vec2, BoundingBox, and collision utilities now live in shared/types.hpp
 * (Single Source of Truth). All new code should include shared/types.hpp
 * directly; this shim will be removed in a future cleanup.
 *
 * @deprecated Include "shared/types.hpp" or <agar/core/types.hpp> instead.
 */

#pragma once

#include "../../shared/types.hpp"