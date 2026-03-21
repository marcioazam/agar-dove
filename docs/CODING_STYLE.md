# Agar-dove Coding Style Guide

> Conventions for all C++ code in the agar-dove project.

## Language Standard

- **C++20** required. Use features like `std::clamp`, structured bindings, `starts_with`, `constexpr`, `noexcept` where appropriate.
- Compile with `-Wall -Wextra -Wpedantic` (GCC/Clang) or `/W4` (MSVC).

## Naming Conventions

| Element | Style | Example |
|---------|-------|---------|
| Namespace | `snake_case` | `agar`, `agar::protocol` |
| Class / Struct | `PascalCase` | `GameClient`, `Vec2`, `EntityData` |
| Interface | `IPascalCase` | `IWorldManager`, `IEntity` |
| Function (public) | `PascalCase` (client) or `snake_case` (interfaces) | `Initialize()`, `add_entity()` |
| Function (private) | `camelCase` | `handleAccept()`, `setupHandlers()` |
| Variable (local) | `camelCase` | `deltaTime`, `playerName` |
| Member variable | `m_camelCase` (client) or `camelCase_` (server) | `m_renderer`, `config_` |
| Constant | `UPPER_SNAKE` | `MAX_MESSAGE_SIZE`, `PELLET_RADIUS` |
| Enum value | `UPPER_SNAKE` | `EntityType::PLAYER`, `EntityType::PELLET` |
| Template param | `PascalCase` | `typename T`, `typename Interface` |
| File name | `snake_case` with hyphens for legacy | `game_client.cpp`, `game-state.cpp` |

**Note**: The codebase has mixed conventions due to incremental refactoring. New code should follow this guide. Existing code should be updated when touched.

## File Organization

### Header files (`.hpp`)

```cpp
/**
 * @file filename.hpp
 * @brief One-line description.
 *
 * Detailed description if needed.
 */

#pragma once

// 1. Standard library includes
#include <string>
#include <vector>

// 2. External library includes
#include <boost/asio.hpp>

// 3. Project includes (shared → include → src)
#include "shared/types.hpp"
#include "agar_server/result.hpp"

namespace agar {

// Declarations...

} // namespace agar
```

### Source files (`.cpp`)

```cpp
/**
 * @file filename.cpp
 * @brief One-line description.
 */

#include "filename.hpp"  // Own header first

// Other includes grouped and ordered as above

namespace agar {

// Implementation...

} // namespace agar
```

### Size Limits

- **File**: aim 200–400 lines, max 500.
- **Function**: aim 10–50 lines, max 75.
- **Parameters**: max 4 (use struct for more).
- **Nesting**: max 3 levels.

## Include Paths

Use the canonical include for each type:

| Type | Include |
|------|---------|
| `Vec2`, `EntityType`, `BoundingBox`, `ClientId` | `"shared/types.hpp"` |
| Protocol structs (`JoinRequest`, `SnapshotDelta`) | `"shared/protocol.hpp"` |
| Client math (`lerp`, `Camera`, `WorldTransform`) | `"shared/math.hpp"` |
| Server interfaces (`IWorldManager`, `IEntity`) | `"agar_server/interfaces.hpp"` |
| `Result<T,E>` | `"agar_server/result.hpp"` |
| `ServerConfig` | `"config/server_config.hpp"` |

Legacy shims (`agar_server/vec2.hpp`, `agar_server/data_types.hpp`) re-export from `shared/types.hpp` and will be removed in a future cleanup.

## Error Handling

- Use `Result<T, E>` for operations that can fail with expected errors.
- Use exceptions only for truly exceptional/unrecoverable situations.
- Guard clauses with early returns — happy path last.
- No silent fallbacks: code should either succeed or fail with a clear error.

```cpp
Result<Player*, std::string> addPlayer(uint32_t id, const std::string& name) {
    if (name.empty()) {
        return Result<Player*, std::string>::failure("Player name cannot be empty");
    }
    if (id == 0) {
        return Result<Player*, std::string>::failure("Invalid player ID");
    }
    // Happy path
    auto* player = createPlayer(id, name);
    return Result<Player*, std::string>::success(player);
}
```

## Memory Management

- **Ownership**: `std::unique_ptr` for exclusive ownership, `std::shared_ptr` for shared ownership.
- **Non-owning**: Raw pointers or references for observation only.
- **RAII**: All resources managed via constructors/destructors.
- **No manual `new`/`delete`**: Use `std::make_unique` / `std::make_shared`.

## Thread Safety

- Protect shared state with `std::mutex` + `std::lock_guard`.
- Use `std::atomic` for simple flags and counters.
- Mark `const` methods that take locks as `mutable` on the mutex.
- Document thread-safety guarantees in class documentation.

## Documentation

- Every public header file: `@file` + `@brief`.
- Every public class: `@brief` explaining purpose.
- Every public method: `@brief` + `@param` + `@return`.
- Use `@note` for important caveats, `@deprecated` for legacy code.
- No documentation on obvious getters/setters unless behavior is non-trivial.
