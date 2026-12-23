# Development plan

Kinweave builds outward from one testable cooperative loop: keep the Unreal server authoritative over real-time physics and movement, and keep Laravel Rust authoritative over durable creature memories and bonds.

## Completed milestones

| Milestone | Commit | What landed |
| --- | --- | --- |
| **Milestone 1 — Local pair & latency check** | `54192c0` | Single-process local split-screen (`-KinweaveSplitScreen`), Player 2 shared-keyboard and gamepad bindings, lagged contest/disconnect verification (`latency`, `split`) and updated Linux docs. |
| **Milestone 2 — Pip plays it back** | `30c9111` | Transient crouch-and-tap return on slow loose balls for Pip without creating memories or extra chase loops, cancellation on partner pickup and the `pip_tap` verification suite. |
| **Milestone 3 — Dual windows, riverbank & rush mats** | `639de50` | Default two-window local multiplayer (`-KinweaveDualWindow`), wet clay bank, movable woven rush mats overriding clay in `AReedClearing::SurfaceAt`, shallow river drift and the `dual` and `clearing_m3` suites. |
| **Milestone 4 — Controls overlay & river current sense** | `faa72e5` | Toggleable `F1` shortcut overlay, jump, unified separate-window keybinds, ford crossing, drifting river forage (`AReedForage`), periodic surge warning and durable `sense_current` memory (`current_m4`). |

## Milestone 5 — Windriding vertical slice (in progress)

Milestone 4 explored **water** (`sense_current`). Milestone 5 tests **wind** with a clean-room momentum-flight vertical slice before committing to rigged art assets ([Windriding design](dragonriding.md)).

Locked-in owner decisions:

- **Separate flight companion (`AReedWyrm`).** Pip and Moss stay ground companions in the clearing.
- **Expanded northern cliff & fjord loop.** Open the northern bank (`Side 18`) into a walkable Launch Ramp, Launch Cliff Plateau (`Z = 900`), extended northern fjord basin, ridge-lift band and three ascending thermals queried through `AReedClearing::WindAt`.
- **Camera-steered Windriding mechanics.** Momentum dive/climb/bank, `Wingbeat` (`Space`), `Gust Surge` (`LeftShift` / right-click), `Tailwind` high-speed regen and safe mid-air dismount—kept unified across separate windows (`local`, `host`, `join`, `offline`), with zero flight physics traffic over the Rust WebSocket.
- **Headless verification.** Add the `windriding` suite in `tools/verify-unreal.py` covering mount, launch, tailwind, thermal lift, gust surge, safe dismount, zero skipped saves and zero spurious Rust revisions.

## Milestone 6 — Locomotion & visual pass (planned)

Once the Windriding flight loop feels joyful in live playtests:

1. **Locomotion feel.** Tune ground sprint/dodge responsiveness, coyote time, landing recovery and mount/dismount transitions.
2. **First art & shader pass.** Replace procedural placeholder shapes on characters, wyrms and the clearing with rigged meshes, PBR materials and dedicated water/sky/wind shaders.
3. **Live-display & hardware verification.** Validate secondary `SWindow` Vulkan rendering, two-player flight feel and physical gamepads.

## Longer-term directions

- **`read_wind` durable memory.** Mirror `sense_current` in Rust so a learned wind partner highlights subtler updrafts, spots high ridge forage and warns before downdraft shear without locking players into roles.
- **Shared sky play.** Two-rider wingtip drafting, ridge pennants and shared thermal routes.
- **Seasonal ecology.** Let calm morning thermals, autumn crosswinds and seasonal river levels reshape routes across the clearing and fjord.

**Engineering boundary.** Treat the clearing and fjord like a TrinityCore map update. Unreal resolves contact, wind queries (`WindAt`) and flight kinematics immediately. Rust accepts validated durable memories as they arrive—a second simulation tick or streaming flight coordinates over the WebSocket would add delay without helping feel. Preserve the [current contract](architecture.md) for Milestone 5. Before testing long-term attachment, address skipped observations during outages and the fact that seats follow connection order.

Defer genetics, combat systems, additional regions, accounts, economy and public hosting until a specific play question needs them.
