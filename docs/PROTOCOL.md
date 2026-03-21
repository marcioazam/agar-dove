# Agar-dove Wire Protocol

> Binary TCP protocol for client-server communication.

## Overview

All communication uses a binary protocol over TCP. Each message starts with a 3-byte header followed by a variable-length payload. Multi-byte values use **network byte order** (big-endian).

## Header Format

```text
Offset  Size  Field
------  ----  -----
0       1     MessageType (uint8_t)
1       2     Length (uint16_t, network order) — total message size including header
```

## Message Types

| Value | Name | Direction | Description |
|-------|------|-----------|-------------|
| 1 | JoinRequest | Client → Server | Request to join the game |
| 2 | JoinAccept | Server → Client | Confirmation with assigned player ID |
| 3 | Input | Client → Server | Player movement direction |
| 4 | SnapshotDelta | Server → Client | Game state update (delta compressed) |

## Message Definitions

### JoinRequest (type = 1)

Sent by client when connecting.

```text
Offset  Size  Field
------  ----  -----
0       3     Header (type=1, length=35)
3       32    playerName (null-terminated UTF-8, max 31 chars + NUL)
```

**Total size**: 35 bytes (fixed).

### JoinAccept (type = 2)

Sent by server after successful join.

```text
Offset  Size  Field
------  ----  -----
0       3     Header (type=2, length=11)
3       4     playerId (uint32_t, network order)
7       2     worldWidth (uint16_t, network order)
9       2     worldHeight (uint16_t, network order)
```

**Total size**: 11 bytes (fixed).

### Input (type = 3)

Sent by client each time input changes.

```text
Offset  Size  Field
------  ----  -----
0       3     Header (type=3, length=15)
3       4     sequence (uint32_t, network order)
7       4     deltaX (float, network order) — normalized [-1.0, 1.0]
11      4     deltaY (float, network order) — normalized [-1.0, 1.0]
```

**Total size**: 15 bytes (fixed).

**Validation**: `sqrt(deltaX² + deltaY²) <= 1.01` (small epsilon for float precision).

### SnapshotDelta (type = 4)

Sent by server every game tick (20 Hz) to each connected player.

```text
Fixed part (30 bytes):
Offset  Size  Field
------  ----  -----
0       3     Header (type=4, length=variable)
3       4     serverTick (uint32_t, network order)
7       17    playerState (EntityData — the receiving player's own state)
24      2     addedCount (uint16_t, network order)
26      2     removedCount (uint16_t, network order)
28      2     updatedCount (uint16_t, network order)

Variable part:
30      addedCount * 17     EntityData[] — entities entering player's AOI
...     removedCount * 4    uint32_t[]   — IDs of entities leaving AOI
...     updatedCount * 17   EntityData[] — entities with changed state
```

**EntityData** (17 bytes):

```text
Offset  Size  Field
------  ----  -----
0       4     id (uint32_t, network order)
4       1     type (uint8_t: 1=PLAYER, 2=PELLET)
5       4     x (float, network order)
9       4     y (float, network order)
13      4     radius (float, network order)
```

## Entity Types

| Value | Name | Description |
|-------|------|-------------|
| 1 | PLAYER | Client-controlled circular character |
| 2 | PELLET | Consumable stationary object |
| 3 | OBSTACLE | Static world obstacle (reserved) |

These values are defined in `shared/types.hpp` as `EntityType::PLAYER`, `EntityType::PELLET`, `EntityType::OBSTACLE`.

## Protocol Flow

```text
Client                          Server
  |                               |
  |--- JoinRequest (name) ------->|
  |                               |  Create player, assign ID
  |<-- JoinAccept (id, world) ----|
  |                               |
  |--- Input (seq, dx, dy) ------>|  (on mouse move)
  |                               |
  |<-- SnapshotDelta (tick) ------|  (every 50ms / 20 Hz)
  |<-- SnapshotDelta (tick) ------|
  |--- Input (seq, dx, dy) ------>|
  |<-- SnapshotDelta (tick) ------|
  |                               |
  |        [TCP disconnect]       |  Player removed from game
```

The first `SnapshotDelta` after join includes ALL entities (pellets + other players) as `added`. Subsequent deltas only include changes.

## Byte Order

All multi-byte integers and floats are transmitted in **network byte order** (big-endian). Conversion functions are in both `shared/protocol.hpp` and `src/network/protocol/protocol.hpp`:

- `hostToNetwork16()` / `networkToHost16()`
- `hostToNetwork32()` / `networkToHost32()`
- `hostToNetworkFloat()` / `networkToHostFloat()`

## Limits

| Constant | Value | Description |
|----------|-------|-------------|
| `PROTOCOL_VERSION` | 1 | Current protocol version |
| `MIN_MESSAGE_SIZE` | 3 | Header-only message |
| `MAX_MESSAGE_SIZE` | 65536 | Maximum total message size |
| `MAX_PLAYER_NAME_LENGTH` | 31 | Max chars (+ NUL = 32 bytes) |
| `MAX_ENTITIES_PER_MESSAGE` | 1000 | Max entities in one SnapshotDelta |

## Source Files

| File | Scope |
|------|-------|
| `shared/types.hpp` | Canonical `EntityType` definition |
| `shared/protocol.hpp` | Client-side protocol structs + serialization |
| `src/network/protocol/protocol.hpp` | Server-side protocol + validation utilities |
| `src/network/protocol/protocol_handler.cpp` | Server message handling |
