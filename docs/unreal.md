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
| Separate windows (`local`, `host`, `join`, `offline`) | `WASD` move, mouse look, wheel zoom, `LeftShift` sprint / Gust Surge, `Space` jump / Wingbeat, `E` interact (retrieve / forage / weave / mat / mount), `H` call wyrm, `X` dismount, left-click throw, right-click kick / Gust Surge, `Tab` Wyrm Card, `Esc` Game Menu | Same controls in Player 2's window (`WASD`, mouse look, `LeftShift`, `Space`, `E`, `H`, `X`, left-click, right-click, `Tab`, `Esc`) |
| Single-window split-screen (`local --split`) | `WASD` move, mouse look, wheel zoom, `LeftShift` sprint / Gust Surge, `Space` jump / Wingbeat, `E` interact (retrieve / forage / weave / mat / mount), `H` call wyrm, `X` dismount, left-click throw, right-click kick / Gust Surge, `Tab` Wyrm Card, `Esc` Game Menu | `I`/`J`/`K`/`L` move, Arrow keys look, `RCtrl` sprint / Gust Surge, `RightShift` jump / Wingbeat, `U` interact, `N` call wyrm, `M` dismount, `O` throw, `P` kick, `Backspace` Wyrm Card |
| One gamepad (`local --gamepad-p2`) | Keyboard + mouse (Gamepad 0 skipped for P1) | Gamepad 0: left stick move, `L3` sprint toggle, right stick look, `Y`/Triangle jump, `A`/Cross interact, `DPad Up` call wyrm, `DPad Down` dismount, `RB`/`RT` throw, `B`/Circle/`LB` kick |
| Two gamepads (default) | Gamepad 0: left stick move, `L3` sprint toggle, right stick look, `Y`/Triangle jump, `A`/Cross interact, `DPad Up` call wyrm, `DPad Down` dismount, `RB`/`RT` throw, `B`/Circle/`LB` kick | Gamepad 1: same twin-stick and button bindings |

Press Interact (`E` / `U` / `A`/Cross) within 210 cm of the loose ball to offer it near the ground, then lift after 0.4 seconds. A creature must be within 280 cm at pickup to inspect or nudge. Press Interact near a flat woven rush mat (within 230 cm) to carry it tucked at your side, and press again to lay it down ahead of you—or near available drifting river-reed forage (within 200 cm on foot, or 260 cm / `|ΔZ| <= 280 cm` while mounted) to gather it without dismounting. Hold `LeftShift` (`RCtrl` for split-screen P2, or press `L3` on gamepad) to sprint on foot across grass, mats, clay or the river ford; jumping supports `0.14 s` coyote time and `0.12 s` jump buffering. Walk straight north through the open clearing bank (`Side 18`) up the Launch Ramp to the Launch Cliff plateau (`Z = 900`), press `E` (or `U` for Player 2 in `local --split`) near `AReedWyrm` (**Sora** with Aero Barrel Roll or **Brine** with Snap Aileron Roll) to mount, `X` (`M` in `local --split`, `DPad Down` on gamepad) to dismount, `Space` (`RightShift`) for **Wingbeat**, and `LeftShift` / right-click (`RCtrl`) for **Gust Surge** across the fjord's ridge-lift band and three ascending thermals. Idle flight glides gently downward and flares to a perched landing on touchdown. Press `Tab` (`Backspace` for Player 2 in `local --split`) to open the **Character & Wyrm Pane** (stats, trait, abilities, active quirk and `Current Sense` badge), click inside either window to lock the cursor for full 360° mouse look, press `Esc` to close the pane or toggle the centered **Game Menu** (Resume, Character & Wyrm, Options, Controls, Return to Clearing, Exit Game), and press `F1` to toggle the top-left shortcut card and top-right `REEDWAKE` activity tracker. A lost ball returns to the centre. No physical gamepad has been tested on hardware yet.

The launchers bind locally. Set `REEDWAKE_PORT` for Unreal (default 7777) and `KINWEAVE_PORT` for Rust (8787). `tools/reedwake offline` runs one local player without saving. The underlying flags are `-KinweaveDualWindow` (default for `local`), `-KinweaveSplitScreen` (`--split`), `-KinweaveSplitHorizontal` (`--horizontal`) and `-KinweaveGamepadP2` (`--gamepad-p2`). Run [the automated checks](verification.md) with `python3 tools/verify-unreal.py` (covers `persistence`, `split`, `dual`, `latency`, `pip_tap`, `clearing_m3`, `current_m4`, `windriding`, `wyrm_call`, `locomotion_m6`, `basket_m7`, `locomotion_feel`, `camera_zoom` and `jam`).

### The wyrm horn and Homewind

Stand on foot with empty hands. **H** calls Sora for the first seat and Brine for the second. Use **N** for split-screen P2 or **D-pad Up** on a controller. The call needs open ground, a clear flight path and a free wyrm. A successful call takes 2.4 seconds to play and can be repeated after ten seconds.

Unreal reserves the wyrm and flies it to the original call site. Stay within 1.6 m on foot with your hands free to mount on landing. Step away to let the wyrm land by itself. Either player can still approach an idle wyrm and mount normally. A call never takes another rider’s mount or changes Rust progress.

*Homewind* is a 55-second flute and clarinet piece. The first play starts after 18 seconds of ambience. Subsequent plays leave three to five minutes for the wind alone. The music dips under the horn. Use `kinweave.MusicVolume 0` in the console to silence music and `kinweave.MusicVolume 1` to restore it. The horn and wind remain audible. Sound generated both recordings. The music edit lifts the quieter reply and trims the opening. The mono horn has a short lead-in for the hand motion. Keep both SoundWaves non-looping.

### Playing by the fire

A frame drum and a reed flute rest beside the campfire at (80, 800). Interact picks one up and puts it down. Hands must be free, and a held instrument blocks the ball, mats, mounting and the horn.

| Input | Drum | Flute |
| --- | --- | --- |
| Throw (`LMB` / `O` / `RB`, `RT`) | Low hit | Hold for a note |
| Kick (`RMB` / `P` / `B`, `LB`) | Rim hit | Hold for the same note an octave up |

Looking up raises the flute through five notes of A minor pentatonic, so two players always fit together. You hear your own note at once. The server checks the holder, pitch and rate (12 notes a second), then relays it to everyone else. *Homewind* fades while people play and returns about six seconds after the last note.

[ReedJam](../game/Source/Kinweave/ReedJam.cpp) holds one shared **morale**, from 0 to 1. It fills in 45 seconds while music plays near the fire with someone on foot nearby, and fades over three minutes. Extra players and extra notes add nothing. It lasts for the session and never reaches Rust. Full morale restores flight vigor 15% faster. Companions settle near their player from 0.5, and Pip sometimes bows beside the ball from 0.7. Pip drums along, and Moss whistles the last phrase back after 1.5 seconds of quiet.

`python3 tools/make-instruments.py` regenerates the drum, flute and whistle recordings. The import command is in [import-instruments.py](../tools/import-instruments.py).

## Graphics and sound options

`Esc` then **Options** opens three tabs:

- **Graphics:** a Low to Epic preset, window mode and size, render scale, frame limit, V-Sync and brightness, plus separate levels for shadows, lighting, reflections, fog, textures, effects, post processing and anti-aliasing. Changing one of the levels turns the preset into "Custom". Low turns off Lumen lighting, Lumen reflections and volumetric fog.
- **Sound:** on or off, master, music, wind and ambience, instruments (including Moss's whistle), effects and horn, and whether sound continues in the background.
- **Gameplay:** mouse sensitivity, invert look and the HUD. These last for the session.

[`UReedSettings`](../game/Source/Kinweave/ReedSettings.h) extends Unreal's `UGameUserSettings`. Graphics and sound save to `GameUserSettings.ini` on each machine, so both local windows share them. The server and Rust never see them, much as WoW keeps `Config.wtf` on the client. `kinweave.MusicVolume` and `kinweave.WindVolume` multiply the menu levels. Split-screen always starts at 1600×800 in a window.

Closing player 2's window removes that player and drops anything they hold. Player 1 plays on. Relaunch to bring player 2 back. Closing player 1's window ends the game.

### Walking and the camera

With free hands the body turns towards travel. Holding the ball, a mat or an instrument faces it towards the camera, as does a throw or kick for half a second. Throws, kicks and mats always aim along the camera. The wheel zooms from 180 to 800 cm on foot and 420 to 1100 cm mounted, each remembered for the session. In `--split` it belongs to player 1.

[UReedLocomotion](../game/Source/Kinweave/ReedLocomotion.cpp) sends sprint, facing and coyote time with each predicted move, so the server and client simulate the same thing. CMaNGOS trusts more of the client's reported movement and checks it afterwards. Here the server repeats each move, because a throw depends on exactly where the player stood. The legs are posed from the ground covered, which keeps planted feet still. They assume flat ground, so expect some mismatch on the Launch Ramp.

### Wind ambience

Run `tools/reedwake offline` and walk north from the blue pennant up to the cliff. The reeds give way to a cold whistle. Flying above the trees brings it in too. Use `kinweave.WindVolume 0.5` in the Unreal console for half volume, `0` for silence and `1` for the default.

[ReedClearing](../game/Source/Kinweave/ReedClearing.cpp) blends two stereo loops by altitude and distance north. Both local windows share one mix averaged across their pawns. A network client hears its own surroundings. Dedicated servers play no ambience.

The original Sound wind recordings were filtered, levelled and crossfaded over three seconds at each seam. The edited 48 kHz WAVs in [ArtSource/Audio](../game/ArtSource/Audio) correspond to the [SoundWaves](../game/Content/Audio). For replacements, reimport in Unreal with Looping enabled and Virtualization Mode set to Play When Silent. Run the [audio check](verification.md#wind-audio) after edits.

### If both worlds are black behind the HUD

Rebuild and relaunch after changing lighting or distance field settings. Reedwake uses manual exposure with physical camera exposure disabled for its low-intensity sun. Software Lumen needs `r.GenerateMeshDistanceFields=True`. The secondary LDR render target uses display gamma 2.2. Run the [Vulkan check](verification.md#dual-window-rendering) to inspect both views.

## Where to iterate

- [Game mode](../game/Source/Kinweave/ReedGameMode.cpp) assigns seats and spawns the [clearing](../game/Source/Kinweave/ReedClearing.cpp), two creatures, rush mats, wyrm mount(s) and one ball over the empty Entry map. Geometry appears at runtime. Start Play to see it.
- [Clearing](../game/Source/Kinweave/ReedClearing.cpp) builds and animates the Trelleborg Viking ring-fortress clearing: turf-and-timber `RingRampartSegment` perimeter, 4 cardinal `TrelleborgGate`s / East River gateposts with warm ember iron braziers (`CarvedRune` embers/core + soft mist aura), axial & inner ring plank roads with a cobbled `CliffStone` central plaza, 4 Pallet-Town-scale curved `VikingHouse` cottages + far-shore boathouse (with Yrsa's net-drying frame & reed baskets), a riverbank landing pier & beached clinker `VikingBoat` skiff, a gently bobbing Viking longship in the northern fjord (`M_ReedWater`), riverbank with mooring posts, shallow river (flowing PBR water shader + wrapping mist current streaks), ford, NE/SE bank connectors, 4 carved glowing `RuneStone` monoliths framing the inner cross-plaza corners, 6-tier `NordicPine` spruce trees, faceted `SculptedRock` mossy granite crags & fjord sea-stacks, 3D `GrassTuft` clusters, Launch Ramp, Launch Cliff plateau (`Z = 900`) with fluttering cloth pennants, rising/spinning translucent mist-ring thermals (`M_ReedMist`), and swaying ridge-lift wind ribbons. Server-authoritative `UBoxComponent` collision backs the runestones (`RuneStoneCol0..3`), cottages/boathouse (`HouseCol0..4`), North Gate (`NorthGateCol0..1`), East River gateposts (`EastGatePostCol0..1`), and beached river skiff (`RiverBoatCol`). It also configures real UE 5.9 volumetric clouds (`UVolumetricCloudComponent`), golden-hour sun light shafts (god rays), 4 shadow cascades with contact shadows, volumetric height fog, real-time SkyLight, and an unbound Lumen post-process volume, and exposes `AReedClearing::WindAt(Location)`.
- [Art bake commandlet](../game/Source/Kinweave/ReedArtBakeCommandlet.cpp) converts `game/ArtSource/Textures/*.png` (8 Nano Banana hand-painted textures plus 10 textures synthesized locally while image-generation quota is exhausted: `T_WyrmScales`, `T_NorseTunic`, `T_PipFoxFur`, `T_MossOtterFur`, `T_WyrmWing`, `512×512` `T_SmoothSkin`, `T_VrykulSteel`, `T_VrykulBronze`, `T_VrykulLeather`, and `T_WolfFur`) into 36 `.uasset` textures (albedo + seamless wrap-around Sobel tangent-space `_N` normal maps) and builds 3 master shaders under `game/Content/Materials/`: `M_ReedSurface` (opaque PBR with `VertexColor` AO shading, `Emissive` scalar parameter defaulting to `0.0`, and skeletal mesh usage enabled), `M_ReedWater` (dual-panned flowing PBR water with caustics & Fresnel tint), and `M_ReedMist` (translucent unlit glowing wind/mist). Run with `/opt/unreal-engine/Engine/Binaries/Linux/UnrealEditor-Cmd game/Kinweave.uproject -run=ReedArtBake -unattended -nosplash -NoP4 -stdout -FullStdOutLogOutput`.
- [Procedural shapes](../game/Source/Kinweave/ReedShapes.cpp) wraps both `UStaticMeshComponent` and `UProceduralMeshComponent` geometry (`CurvedHorn`, `TaperedLoft`, `DrapedCloak`, `WingMembrane`, `NordicPine`, `SculptedRock`, `RuneStone`, `GrassTuft`, `RingRampartSegment`, `TrelleborgGate`, `VikingHouse`, `VikingBoat`, `VrykulHead`, `VrykulPauldron`, `VrykulBeltAndTassets`) behind `EReedMaterialPreset` (including `SmoothSkin`, `ArmorMetal`, `VrykulSteel`, `VrykulBronze`, `VrykulLeather`, `WolfFur`, `CarvedRune`, and softened `0.42` fur normals), using the UE5 `ProceduralMeshComponent` front-face winding invariant (`Cross(C - A, B - A)` outward, matching `KismetProceduralMeshLibrary::GenerateBoxMesh`), WoW-style baked vertex-color gradients and physically thin double-sided geometry.
- [Wyrm](../game/Source/Kinweave/ReedWyrm.cpp) implements the articulated 2-segment Windriding mount (`AReedWyrm`) with named profiles (**Sora** Aero Barrel Roll & **Brine** Snap Aileron Roll), stats, traits, momentum dive/climb/bank flight, natural gravity sink/auto-landing, `Wingbeat`, `Gust Surge`, `Tailwind` regen, `WindAt` lift response and safe mid-air dismount ([design](dragonriding.md)).
- [Guest window](../game/Source/Kinweave/ReedGuestWindow.cpp) hosts Player 2's secondary 1280x720 `SWindow` under `-KinweaveDualWindow`, blitting from a `USceneCaptureComponent2D` into an `RTF_RGBA8_SRGB` render target so both players render independently while sharing one server process.
- [HUD overlay](../game/Source/Kinweave/ReedControlsOverlay.cpp) draws the minimalist frosted-glass WoW-inspired HUD (`SBackgroundBlur` + `FSlateRoundedBoxBrush`): top-left shortcut card, top-right `REEDWAKE` activity tracker (`F1` toggle), `Tab`-toggled Character & Wyrm Pane (`Backspace` for split-screen P2), mounted-only bottom flight bar with 3 vigor orbs and a Tailwind airspeed gauge, and the centered `Esc` Game Menu (Main, Options and Controls sub-pages).
- [Rush mat](../game/Source/Kinweave/ReedMat.cpp) handles pickup, placement, drop-on-release and footprint queries (`ContainsPoint`), overriding wet clay inside `AReedClearing::SurfaceAt`.
- [First Basket](../game/Source/Kinweave/ReedBasket.cpp) exposes `GetStage` and `IsInReach` to Blueprints. The blue pennant stands at (360, 690, 0). Interact within 200 cm on foot after gathering. The server checks reach and publishes [committed stages](architecture.md#shared-camp-story) to both players. Offline mode uses the same interaction for one visit. Aiming within 12° of a woven basket from 2–10.5 m with a roughly level view gives the normal throw a higher arc. Chaos handles flight and rim collisions. Unreal interpolates the downward crossing at 65 cm and checks that the ball fits inside the opening. Pickup, kicks and companion taps cancel the attempt. Every goal scatters seeds for 1.5 s. The cosmetic multicast can be missed without affecting progress.
- [River forage](../game/Source/Kinweave/ReedForage.cpp) replicates drifting river-reed bundles, their `sense_current` highlight beacon and 8-second respawn after gathering within 200 cm on foot (or 260 cm 2D, `|ΔZ| <= 280 cm` while mounted).
- [Player](../game/Source/Kinweave/ReedPlayer.cpp) renders Vrykul skeletal characters built on UE 5.9 mannequin rigs under `game/Content/Characters/Mannequins/` (`SKM_Manny_Simple` horned bearded warrior for Slot 1, `SKM_Quinn_Simple` hooded/braided shieldmaiden for Slot 2), driven by C++ [`UReedVrykulAnimInstance`](../game/Source/Kinweave/ReedVrykulAnimInstance.cpp) (the `MM_Idle` clip plus legs, chest and arm swing from the procedural gait, hands placed on a held instrument, and component-space deltas for riding, ball/mat carry and the horn) with bone-anchored sculpted `VrykulHead`, `VrykulPauldron`, `VrykulBeltAndTassets`, wolf-fur mantles, cloaks, shield/quiver, vambraces and fur-cuffed boots. It exposes Retrieve, ThrowBall and Kick to Blueprints; the server checks cooldown, possession, reach and line of sight. [Ball](../game/Source/Kinweave/ReedBall.cpp) handles attachment, impulses, physics replication and release on disconnect.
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
