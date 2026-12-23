# Reedwake on Linux

The [C++ project](../game/Kinweave.uproject) runs on the installed Linux editor at `/opt/unreal-engine`. Pacman reports `unreal-engine-bin 5.9.0-1` with zero missing package files. The [connected client view](reedwake.png) shows the placeholder assets.

## Build and play

Run `tools/reedwake build` from the repository root. This builds the Rust service and `KinweaveEditor Linux Development` with Unreal's bundled .NET SDK and Clang 20.1.8. The launcher accepts `UE_ROOT` pointing to the directory containing `Engine/`.

1. Run `tools/reedwake world` in one terminal.
2. For two people on one machine, run `tools/reedwake local` in a second terminal. By default this opens **two separate 1280x720 windows** (`-KinweaveDualWindow`) with Player 1 (`p1`, Pip) in the primary window and Player 2 (`p2`, Moss) in a secondary Slate `SWindow` powered by `USceneCaptureComponent2D` and an `RTF_RGBA8_SRGB` render target. Each window routes input to its own player using the exact same standard keybinds (switching focus flushes held keys on the secondary window so nobody gets stuck moving). Add `--split` to fall back to single-window vertical split-screen (`--horizontal` for top/bottom split), `--gamepad-p2` to give Gamepad 0 to Player 2 while Player 1 keeps keyboard and mouse, or `--offline` to skip persistence.
3. For separate networked windows instead, run `tools/reedwake host` (listen server with `p1`/Pip) and, once loaded, `tools/reedwake join` (`p2`/Moss). Slots follow connection order, and on a shared desktop only the focused window receives controls.

### Controls

| Input setup | Player 1 (`p1`, Pip) | Player 2 (`p2`, Moss) |
| --- | --- | --- |
| Separate windows (`local`, `host`, `join`, `offline`) | `WASD` move, mouse look, `Space` jump / Wingbeat, `E` retrieve / forage, left-click throw, right-click kick / Gust Surge, `LeftShift` Gust Surge, `G` mount / dismount wyrm, `F` rush mat | Same controls in Player 2's window (`WASD`, mouse look, `Space`, `E`, left-click, right-click, `LeftShift`, `G`, `F`) |
| Single-window split-screen (`local --split`) | `WASD` move, mouse look, `Space` jump / Wingbeat, `E` retrieve / forage, left-click throw, right-click kick / Gust Surge, `LeftShift` Gust Surge, `G` mount / dismount wyrm, `F` rush mat | `I`/`J`/`K`/`L` move, Arrow keys look, `RightShift` jump / Wingbeat, `U` retrieve / forage, `O` throw, `P` kick, `RCtrl` Gust Surge, `N` mount / dismount wyrm, `H` rush mat |
| One gamepad (`local --gamepad-p2`) | Keyboard + mouse (Gamepad 0 skipped for P1) | Gamepad 0: left stick move, right stick look, `Y`/Triangle jump, `A`/Cross retrieve, `RB`/`RT` throw, `B`/Circle/`LB` kick, `X`/Square rush mat / forage |
| Two gamepads (default) | Gamepad 0: left stick move, right stick look, `Y`/Triangle jump, `A`/Cross retrieve, `RB`/`RT` throw, `B`/Circle/`LB` kick, `X`/Square rush mat / forage | Gamepad 1: same twin-stick and button bindings |

Press Retrieve within 210 cm of the loose ball to offer it near the ground, then lift after 0.4 seconds. A creature must be within 280 cm at pickup to inspect or nudge. Press `F` / `H` / `X`/Square near a flat woven rush mat (within 230 cm) to carry it tucked at your side, and press again to lay it down ahead of you—or near available drifting river-reed forage (within 200 cm) to gather it. Walk straight north through the open clearing bank (`Side 18`) up the Launch Ramp to the Launch Cliff plateau (`Z = 900`), press `G` (or `N` for Player 2 in `local --split`) to mount/dismount `AReedWyrm`, `Space` (`RightShift`) for **Wingbeat**, and `LeftShift` / right-click (`RCtrl`) for **Gust Surge** across the fjord's ridge-lift band and three ascending thermals. Press `F1` to toggle the on-screen shortcut overlay. A lost ball returns to the centre. No physical gamepad has been tested on hardware yet.

The launchers bind locally. Set `REEDWAKE_PORT` for Unreal (default 7777) and `KINWEAVE_PORT` for Rust (8787). `tools/reedwake offline` runs one local player without saving. The underlying flags are `-KinweaveDualWindow` (default for `local`), `-KinweaveSplitScreen` (`--split`), `-KinweaveSplitHorizontal` (`--horizontal`) and `-KinweaveGamepadP2` (`--gamepad-p2`). Run [the automated checks](verification.md) with `python3 tools/verify-unreal.py` (covers `persistence`, `split`, `dual`, `latency`, `pip_tap`, `clearing_m3`, `current_m4` and `windriding`).

## Where to iterate

- [Game mode](../game/Source/Kinweave/ReedGameMode.cpp) assigns seats and spawns the [clearing](../game/Source/Kinweave/ReedClearing.cpp), two creatures, rush mats, wyrm mount(s) and one ball over the empty Entry map. Geometry appears at runtime. Start Play to see it.
- [Clearing](../game/Source/Kinweave/ReedClearing.cpp) builds the meadow, riverbank, shallow river, ford, NE/SE bank connectors, open northern gate (`Side 18`), walkable Launch Ramp, Launch Cliff plateau (`Z = 900`), northern fjord basin, mist-ring thermals, ridge-lift wind ribbons, sea-stacks and cloud puffs, and exposes `AReedClearing::WindAt(Location)`.
- [Wyrm](../game/Source/Kinweave/ReedWyrm.cpp) implements the procedural Windriding mount (`AReedWyrm`), momentum dive/climb/bank flight, `Wingbeat`, `Gust Surge`, `Tailwind` regen, `WindAt` lift response and safe mid-air dismount ([design](dragonriding.md)).
- [Guest window](../game/Source/Kinweave/ReedGuestWindow.cpp) hosts Player 2's secondary 1280x720 `SWindow` under `-KinweaveDualWindow`, blitting from a `USceneCaptureComponent2D` into an `RTF_RGBA8_SRGB` render target so both players render independently while sharing one server process.
- [Controls overlay](../game/Source/Kinweave/ReedControlsOverlay.cpp) draws the toggleable (`F1`) in-game shortcut guide.
- [Rush mat](../game/Source/Kinweave/ReedMat.cpp) handles pickup, placement, drop-on-release and footprint queries (`ContainsPoint`), overriding wet clay inside `AReedClearing::SurfaceAt`.
- [River forage](../game/Source/Kinweave/ReedForage.cpp) replicates drifting river-reed bundles, their `sense_current` highlight beacon and 8-second respawn after gathering within 200 cm.
- [Player](../game/Source/Kinweave/ReedPlayer.cpp) exposes Retrieve, ThrowBall and Kick to Blueprints. The server checks cooldown, possession, reach and line of sight. [Ball](../game/Source/Kinweave/ReedBall.cpp) handles attachment, impulses, physics replication and release on disconnect.
- [Creature](../game/Source/Kinweave/ReedCreature.cpp) replicates movement, target and reaction. Read Reaction in Blueprints and tune `ChaseSpeed` and Pip's slow-ball return defaults (`TapSlowSpeed`, `TapReach`, `CrouchDuration`). On slow loose balls during a chase, Pip briefly crouches and taps the ball back toward the thrower or kicker without creating a memory or further chase; Moss remains unchanged. The nudge is animated. Only the acting player's partner reacts in this slice.
- [Server bridge](../game/Source/Kinweave/ReedBridge.cpp) reads the [opening snapshot](architecture.md#protocol) and reports actual reactions. It keeps one pending observation per player, sends serially and retries the same payload up to three total sends. Five-second timeouts trigger reconnect after two seconds. Extra plays while a slot is busy or the link is down are logged and unsaved. Cached memories survive a disconnect. Only committed changes survive server exit.

## Build limits

`tools/reedwake game-build` compiles the separate Linux Development game target. On the read-only Arch installation, UnrealBuildTool requests a generated RHI folder under `/opt`. The script uses Bubblewrap (`bwrap`) to mount a project-local copy of that module's intermediate directory for the build process. The editor workflow needs no such mount.

The game binary still needs cooked content for distribution. Network tests use the editor's server mode. A separately packaged dedicated server remains future work. See Epic's [Linux quickstart](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-quickstart-for-unreal-engine) and [dedicated server guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine).

## Installation record

**Local package** · The downloaded Linux build identifies itself as Unreal Engine 5.9.0, changelist 61469031. The local recipe in `/mnt/storage/unreal-engine-bin` now pins the supplied ZIP. All nine source checks passed and `makepkg` produced `unreal-engine-bin-5.9.0-1-x86_64.pkg.tar.zst`.

| Source | SHA-256 |
| --- | --- |
| `Linux_Unreal_Engine_5.9.0.zip` | `22f4eea6af504f1282dcfa67d469fbb1ffbd0df8af4d1cf41fbe8325ca06fde4` |
| Original recipe saved as `PKGBUILD.before-61469031` | `e15f53227f595b4d0d7fe10e4a167146001177840e08c3ce0fddeea06f7bb6d2` |

The new hash was measured locally. No independent publisher checksum was available for comparison.
