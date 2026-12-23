# Reedwake on Linux

The [C++ project](../game/Kinweave.uproject) runs on the installed Linux editor at `/opt/unreal-engine`. Pacman reports `unreal-engine-bin 5.9.0-1` with zero missing package files. The [connected client view](reedwake.png) shows the placeholder assets.

## Build and play

Run `tools/reedwake build` from the repository root. This builds the Rust service and `KinweaveEditor Linux Development` with Unreal's bundled .NET SDK and Clang 20.1.8. The launcher accepts `UE_ROOT` pointing to the directory containing `Engine/`.

1. Run `tools/reedwake world` in one terminal.
2. Run `tools/reedwake host` in a second. This starts an editor game window acting as a listen server with player one and Pip.
3. Once loaded, run `tools/reedwake join` in a third. Player two joins with Moss. The two slots follow connection order. On a shared desktop only the focused window receives controls.

Use WASD and mouse look. Press E within 210 cm of the loose ball to offer it near the ground, then lift after 0.4 seconds. Left-click throws the held ball. Right-click kicks a loose ball. A creature must be within 280 cm at pickup to inspect or nudge. A lost ball returns to the centre.

The launchers bind locally. Set `REEDWAKE_PORT` for Unreal (default 7777) and `KINWEAVE_PORT` for Rust (8787). `tools/reedwake offline` runs one local player without saving. Run [the automated two-client test](verification.md) with `python3 tools/verify-unreal.py`.

## Where to iterate

- [Game mode](../game/Source/Kinweave/ReedGameMode.cpp) assigns seats and spawns the [clearing](../game/Source/Kinweave/ReedClearing.cpp), two creatures and one ball over the empty Entry map. Geometry appears at runtime. Start Play to see it.
- [Player](../game/Source/Kinweave/ReedPlayer.cpp) exposes Retrieve, ThrowBall and Kick to Blueprints. The server checks cooldown, possession, reach and line of sight. [Ball](../game/Source/Kinweave/ReedBall.cpp) handles attachment, impulses, physics replication and release on disconnect.
- [Creature](../game/Source/Kinweave/ReedCreature.cpp) replicates movement, target and reaction. Read Reaction in Blueprints and tune ChaseSpeed in defaults. The nudge is animated. Only the acting player's partner reacts in this slice.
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
