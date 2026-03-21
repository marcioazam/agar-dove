# ADR-005: Entity System Unification

- **Status**: Proposed
- **Date**: 2026-03-21
- **Context**: Architecture overhaul — three parallel entity systems need consolidation

## Problem

The codebase has **three independent entity representations** that evolved separately:

### 1. Interface Layer — `IEntity` (`include/agar_server/interfaces.hpp`)

```cpp
class IEntity {
    virtual EntityId get_id() const = 0;      // Generational EntityId
    virtual Vec2 get_position() const = 0;
    virtual void set_position(const Vec2&) = 0;
    virtual float get_radius() const = 0;
    virtual EntityType get_type() const = 0;
    virtual bool is_valid() const = 0;
    virtual Result<void> update(float delta_time) = 0;
};
```

- Uses `EntityId` (generational: id + generation counter)
- Has `update()` method returning `Result<void>`
- Has `set_position()` and `is_valid()`
- Used by `IWorldManager` interface

### 2. Core Implementation — `Entity` (`src/core/entities/entity.hpp`)

```cpp
class Entity {
    virtual uint32_t getId() const = 0;        // Plain uint32_t
    virtual Vec2 getPosition() const = 0;
    virtual float getRadius() const = 0;
    virtual EntityType getType() const = 0;
};
class Player : public Entity { /* mass, velocity, input */ };
class Pellet : public Entity { /* fixed radius/mass */ };
```

- Uses plain `uint32_t` for IDs (not generational)
- **No** `update()`, `set_position()`, or `is_valid()` on base class
- `Player` has `setPosition()`, `setVelocity()`, `addMass()`
- Uses `camelCase` method names
- Used by `WorldManager`, `EntityManager`, `SpatialManager`

### 3. Server Main Inline — `SimpleGameState` (`server/main.cpp`)

```cpp
struct PlayerState { uint32_t id; float x, y, targetX, targetY, radius, mass; bool active; };
struct PelletState { uint32_t id; float x, y, radius; bool active; };
class SimpleGameState { /* owns unordered_maps of PlayerState/PelletState */ };
```

- Plain structs with raw floats (no Vec2)
- Has `active` flag (soft delete)
- Inline game logic (~300 lines in server/main.cpp)
- **This is what actually runs** — the modular Entity/WorldManager code is NOT linked

## Divergences Summary

| Feature | IEntity | Entity | SimpleGameState |
|---------|---------|--------|-----------------|
| ID type | `EntityId` (generational) | `uint32_t` | `uint32_t` |
| Position type | `Vec2` | `Vec2` | `float x, y` |
| Naming | `snake_case` | `camelCase` | `camelCase` |
| `update()` | `Result<void> update(dt)` | (none on base) | via `tick()` |
| `set_position` | virtual method | on Player only | direct field |
| Validation | `is_valid()` | `isValid()` on Vec2 | `active` flag |
| Used by | IWorldManager | WorldManager | server/main.cpp |
| **In CMake build?** | Header only | **Excluded** | **Active** |

## Decision

### Phase 1: Align Entity ↔ IEntity (Low Risk)

Add missing methods to `Entity` base class to satisfy `IEntity` contract:

```cpp
class Entity {
    // Existing
    virtual uint32_t getId() const = 0;
    virtual Vec2 getPosition() const = 0;
    virtual float getRadius() const = 0;
    virtual EntityType getType() const = 0;
    
    // Add to align with IEntity
    virtual void setPosition(const Vec2& pos) = 0;  // Currently only on Player/Pellet
    virtual bool isValid() const { return true; }    // Default impl
    virtual Result<void> update(float /*dt*/) { return ok(); }  // Default no-op
};
```

Keep `uint32_t` IDs — generational `EntityId` can be a future enhancement.

### Phase 2: Replace SimpleGameState (High Risk)

1. Re-enable core modules in CMakeLists.txt
2. Wire `WorldManager` into server/main.cpp via DI container
3. Map `SimpleGameState` operations to `WorldManager` API
4. Remove inline `PlayerState`/`PelletState` structs

### Phase 3: Naming Standardization

Adopt `snake_case` for all public API methods (matching IEntity/IWorldManager).
Add `[[deprecated]]` aliases for old `camelCase` methods during transition.

## Consequences

- **Positive**: Single entity model used everywhere, testable via DI, spatial queries work
- **Negative**: Phase 2 is high-risk (server behavior must be preserved exactly)
- **Mitigation**: Property-based tests already cover spatial grid, collision, world boundaries — run before/after
