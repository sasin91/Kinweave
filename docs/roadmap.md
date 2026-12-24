# Development plan

Kinweave builds outward from one testable cooperative loop: keep the Unreal server authoritative over real-time physics and movement, and keep Laravel Rust authoritative over durable creature memories and bonds.

## Completed milestones

| Milestone | Commit | What landed |
| --- | --- | --- |
| **Milestone 1 — Local pair & latency check** | `54192c0` | Single-process local split-screen (`-KinweaveSplitScreen`), Player 2 shared-keyboard and gamepad bindings, lagged contest/disconnect verification (`latency`, `split`) and updated Linux docs. |
| **Milestone 2 — Pip plays it back** | `30c9111` | Transient crouch-and-tap return on slow loose balls for Pip without creating memories or extra chase loops, cancellation on partner pickup and the `pip_tap` verification suite. |
| **Milestone 3 — Dual windows, riverbank & rush mats** | `639de50` | Default two-window local multiplayer (`-KinweaveDualWindow`), wet clay bank, movable woven rush mats overriding clay in `AReedClearing::SurfaceAt`, shallow river drift and the `dual` and `clearing_m3` suites. |
| **Milestone 4 — Controls overlay & river current sense** | `faa72e5` | Toggleable `F1` shortcut overlay, jump, unified separate-window keybinds, ford crossing, drifting river forage (`AReedForage`), periodic surge warning and durable `sense_current` memory (`current_m4`). |

## Milestone 5 — Windriding vertical slice (completed)

Milestone 4 explored **water** (`sense_current`). Milestone 5 tests **wind** with a clean-room momentum-flight vertical slice before committing to rigged art assets ([Windriding design](dragonriding.md)).

- **Separate flight companion (`AReedWyrm`).** Pip and Moss stay ground companions in the clearing.
- **Expanded northern cliff & fjord loop.** Open the northern bank (`Side 18`) into a walkable Launch Ramp, Launch Cliff Plateau (`Z = 900`), extended northern fjord basin, ridge-lift band and three ascending thermals queried through `AReedClearing::WindAt`.
- **Camera-steered Windriding mechanics.** Momentum dive/climb/bank, `Wingbeat` (`Space`), `Gust Surge` (`LeftShift` / right-click), `Tailwind` high-speed regen and safe mid-air dismount—kept unified across separate windows (`local`, `host`, `join`, `offline`), with zero flight physics traffic over the Rust WebSocket.
- **Headless verification.** Added the `windriding` suite in `tools/verify-unreal.py` covering mount, launch, tailwind, thermal lift, gust surge, safe dismount, zero skipped saves and zero spurious Rust revisions.

## Milestone 5.5 — Articulated flight rig, wyrm profiles & frosted-glass HUD (completed)

Refines Windriding feel and clarity before the full art pass:

- **Articulated rider & 2-segment wyrm flight rig.** Dynamic rider lean (seated cleanly on top of the saddle) and articulated 2-segment wyrm wings/tail responding to climbs, dives, banks and dashes.
- **Wyrm profiles, stats, traits & dash quirks.** Introduces **Sora** (**Aero Barrel Roll**) and **Brine** (**Snap Aileron Roll**) with distinct `Speed`, `Lift`, `Agility` and `Vigor` stats (`1–10`), flight traits and active surge quirks.
- **Unified Interact, dedicated Dismount & flight feel.** Consolidates interact onto `E` (`U` in `local --split`, `A`/Cross on gamepad) so riding stays free to gather forage mid-flight, adds dedicated `X` Dismount (`M` in `local --split`, `DPad Down` on gamepad), locks the cursor in windowed mode (`Esc` releases), and adds natural gravity sink with smooth auto-landing on touchdown.
- **Frosted-glass WoW-inspired HUD (`SReedControlsOverlay`).** Replaces the plain text card with four hit-test-invisible frosted-glass regions: top-left shortcut card, top-right `REEDWAKE` 5-item activity tracker (`F1` toggles both), `Tab`-toggled Character & Wyrm Pane (`Backspace` for split-screen P2) and a mounted-only bottom flight bar with 3 glass vigor orbs and a Tailwind airspeed gauge.
- **Verification.** Suite `windriding` in `tools/verify-unreal.py` **passed** (`wyrm-mounted`, `wyrm-launched`, `wyrm-tailwind`, `wyrm-thermal-lift`, `wyrm-gust-surge`, `wyrm-dash-quirk=aero-barrel-roll`, `wyrm-auto-landed`, `wyrm-dismounted`).

## Milestone 6 — Locomotion feel & living clearing visuals (completed)

Refines day-to-day movement feel, UI ergonomics and atmospheric clarity ahead of rigged meshes and PBR shaders:

1. **WoW-style `Esc` Game Menu.** Centered frosted-glass menu (Main, Options and Controls sub-pages) with mouse sensitivity, invert Y, HUD toggle, fullscreen toggle, `Return to Clearing` and exit, closing the Character & Wyrm Pane first when open.
2. **Ground locomotion feel.** Surface-aware Sprint (`LeftShift` held on foot, `RCtrl` for split-screen P2, `L3` toggle on gamepad), `0.14 s` coyote time, `0.12 s` jump buffering, landing dip recovery, smooth `0.22 s` mount arc and dynamic FOV (`90°–104°`).
3. **Living clearing visuals & shadow polish.** Shadowless thermal mist rings, ridge-lift ribbons, cloud puffs and water sheets (eliminates dark dashed rings on the meadow), rising/spinning thermals, swaying wind ribbons, fluttering Launch Cliff pennants, wrapping shallow-river current streaks and tuned Norse sun/skylight/fog atmosphere.
4. **Headless verification.** Adds the `locomotion_m6` suite in `tools/verify-unreal.py` covering ground sprint speed, jump/landing and `ReturnToClearing()`.

### Next art pass (planned)

- Replace procedural placeholder shapes on characters, wyrms and the clearing with rigged meshes, PBR materials and dedicated water/sky/wind shaders.
- Validate secondary `SWindow` Vulkan rendering, two-player flight feel and physical gamepads on hardware.

## Milestone 7 — The First Basket (implemented, awaiting playtest)

The first [camp story](game-design.md#the-first-basket) connects river gathering to an invitation to play. A visitor can weave a strand left by someone else, even across a restart. The three-step timeline ends with a throw through the woven rim. Each goal scatters golden seeds. The [basket_m7 suite](verification.md) checks the handoff, connection loss, recovery and return visit.

**Next design decision.** Watch a pair and a solo visitor with the [playtest guide](playtest.md). Do they notice the blue pennant, understand whose reed it is and try another shot after the last box is checked? If they walk away confused, improve the creature or basket cue before adding another quest.

## Next story · [The Third Share](first-hunt.md) (draft)

1. **The Borrowed Hammer.** Follow the seeds to Sora or Brine. Give back the wyrm’s hammer and ride the wind it chooses. Test whether the invitation at the cliff feels different from an ordinary ride.
2. **Two Knocks on the Water.** Lead a silverfin from the saddle, throw ahead of its wake and fly the wyrm through the catch. Bring it to camp. Test a solo pass, a miss and a catch set up by another rider.

Start with one visible wake and a practice throw. Keep steering in the rider’s hands. As in a TrinityCore map update, Unreal resolves the moving target, splash and catch together. Rust would only need the lasting invitation and homecoming. Settle rider identity across reconnects before persisting a friendship.

## Longer-term directions

- **`read_wind` durable memory.** Mirror `sense_current` in Rust so a learned wind partner highlights subtler updrafts, spots high ridge forage and warns before downdraft shear without locking players into roles.
- **Shared sky play.** Two-rider wingtip drafting, ridge pennants and shared thermal routes.
- **Seasonal ecology.** Let calm morning thermals, autumn crosswinds and seasonal river levels reshape routes across the clearing and fjord.

**Engineering boundary.** Treat the clearing and fjord like a TrinityCore map update. Unreal resolves contact, wind queries (`WindAt`) and flight kinematics immediately. Rust accepts validated durable memories as they arrive—a second simulation tick or streaming flight coordinates over the WebSocket would add delay without helping feel. Use the [same receipt stream](architecture.md#shared-camp-story) for shared camp discoveries. Before testing long-term attachment, address skipped observations during outages and the fact that seats follow connection order.

Defer genetics, combat systems, additional regions, accounts, economy and public hosting until a specific play question needs them.
