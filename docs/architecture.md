# One clearing

The Laravel Rust application in `web/` has a dedicated local entry point, `clearing`. The ordinary Laravel CLI remains available. The [framework investigation](framework.md) covers the pinned version. The [Unreal project](unreal.md) in `game/` runs a server and up to two clients. Launchers and tests live in `tools/`.

## Decisions

**ADR 1 · Split authority by timescale.** The Unreal server owns movement, possession, collisions, live reactions and player input validation. Clients send intent to Unreal. Rust owns the single Kinweave world, Reedwake region, fixed partner identities, traits, learned responses, bonds and command receipts. Unreal caches those profiles and reports observed play. Rust checks the pairing, action, personality and learning prerequisites. It cannot verify that a collision occurred. The local harness stands in for a trusted server. No accounts or browser access. Keep the port private until there is server authentication.

**ADR 2 · One writer.** One Tokio task owns both creatures and the shared basket stage. HTTP handlers share a Laravel container service with a bounded command sender, latest committed snapshot and event channel. Process play on arrival. Use a 100 ms monotonic pulse to measure scheduling drift, skip missed pulses and never award time-based progress. There is no physics loop in Rust. See [verification](verification.md).

**ADR 3 · One small durable snapshot.** Keep state and the last receipt per player together in versioned JSON. Lock the data directory for a single writer. On a blocking worker, sync a temporary file, replace the snapshot by rename and sync its parent. Publish and acknowledge only after success. This keeps restart recovery independent of other starter services. It trades write throughput for a simple commit boundary. Reconsider storage if the world outgrows this fixed roster.

## From `World::Update(diff)` to Reedwake

| Familiar responsibility | Kinweave equivalent | Why it differs |
| --- | --- | --- |
| [CMaNGOS world timers and session updates](https://github.com/cmangos/mangos-classic/blob/master/src/game/World/World.cpp#L1454-L1466) | [Region::run](../web/src/world/mod.rs) selects between commands, a clock and shutdown. | A memory is ready when the observation arrives. Waiting for the next 100 ms pulse would add up to 100 ms for no gameplay benefit. |
| [TrinityCore 3.3.5 session receive queue](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/Server/WorldSession.cpp#L259-L287) | A [socket handler](../web/src/http/handlers/clearing.rs) parses one message and awaits its result from a bounded inbox. | The socket represents a trusted game server. Players can leave while their creatures' memories persist. |
| [Map updates](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/World/World.cpp#L2276-L2280) and [MapUpdater workers](https://github.com/TrinityCore/TrinityCore/blob/3.3.5/src/server/game/Maps/MapUpdater.cpp#L66-L82) | Unreal ticks the loaded map. A single Rust owner serializes durable decisions for its two inhabitants. | With one region there is no map scheduling barrier to coordinate. Disk latency delays the next receipt, while physics and HTTP probes can continue. |

For a kick, Unreal resolves the impulse and decides whether Moss joins. Only a resulting observation enters the Rust queue. Rust checks Moss's inspection memory and records a first chase. Neither the ball trajectory nor a per-frame creature update crosses the socket.

Keep fixed steps for systems where order and elapsed time matter continuously. For a future process like fruit ripening across restarts, store a due timestamp and evaluate it on access. Add per-region workers only when independent regions actually contend. A slow commit currently delays both partners. If that becomes measurable, investigate batching commits before adding thread pools.

## Protocol

Connect a trusted local process to `ws://127.0.0.1:8787/api/clearing`. Use UTF-8 JSON, one command per message. The debug clients omit Origin. The Unreal Linux socket sends `Origin: http://127.0.0.1` and `X-Kinweave-Server: reedwake`. This marker distinguishes the native client from a browser and provides no authentication. The server allows 64 upgraded sessions, 2 KiB messages, 32 queued observations, 16 recent events and three seconds per socket write. These limits apply to the local game protocol. This host has no general HTTP connection limit. The initial snapshot includes `world`, `region`, global `revision`, per-player `next` and `state.creatures`. Request another with `{"type":"sync"}`.

```json
{"type":"observe","sequence":1,"play":{"player":"p1","creature":"pip","action":"throw","response":"chase"}}
```

- Keep one observation in flight per socket and per player. Errors carry no request ID. Use the [response matrix](game-design.md). Valid responses include `ignore`, `chase`, `nudge`, `inspect`, and `sense_current` (Milestone 4; max bond 3 per creature). An `ack` includes player, sequence, commit revision and duplicate flag. An `event` carries revision, play and an event with bond and bond_changed. Treat acknowledgements and events independently.
- Retry the same sequence and body after an uncertain result. An identical latest retry gets its original acknowledgement with duplicate set. Reuse with changed content, older sequences and gaps are rejected. Validation errors consume no sequence.
- Replace state on every snapshot. Apply events in revision order. If a revision is missing, sync. A slow reader that overruns the event ring gets a fresh snapshot. There is no event history to replay.
- An `error` carries a code. Retry `busy` with backoff. On other errors inspect the current snapshot before deciding what to do. Disconnects leave committed memories intact.

### Shared camp story

Think of the basket as a persistent change to a TrinityCore map object. The Unreal server checks the acting pawn, local reach and available forage or basket. Rust owns one stage for the region, shared across both seats. An observation uses the same per-seat sequence as creature play. Example with two fresh seats, one message at a time after the preceding commit.

```json
{"type":"observe","sequence":1,"play":{"player":"p1","action":"gather"}}
{"type":"observe","sequence":1,"play":{"player":"p2","action":"weave"}}
{"type":"observe","sequence":2,"play":{"player":"p1","action":"score"}}
```

Snapshots include `state.basket`. Only `empty → gathered → woven → scored` is legal. Either seat may do any step. The example omits creature play. In-game the scorer’s retrieve and throw also use sequence numbers. A basket event carries `event.basket` with the new stage. Adding creature fields fails validation. An out-of-order action returns `invalid_basket_stage` without consuming a sequence. Clients see the result through Unreal replication after a committed event or snapshot. Forage respawn, the outgoing ball and cosmetic seed bursts stay in Unreal.

The bridge permits one pending basket action across the two seats. Unreal validates the descending throw and holds at most one scorer until earlier observations settle. Only the first goal needs a save. Additional goals can scatter seeds without another story write. Before the first gather, a disconnected bridge leaves the bundle available. If connectivity fails after pickup, the bundle still respawns after eight seconds. Wait for resync and retry if the stage has not changed. Explicit offline mode is session-only. The first write upgrades an older v1 file in place, treating a missing basket as empty. A woven basket resumes at 2/3. Rebuild both ends together and back up the save before downgrading.

## Recovery

A shutdown signal closes admission and drains accepted commands. A failed owner or persistence error stops the service. After a crash the last renamed snapshot wins, even if its acknowledgement was lost. Ignore leftover staging files. Invalid state stops startup. Preserve the data directory for inspection and restore a known good snapshot before retrying. There is no automatic backup.
