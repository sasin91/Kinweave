# Verification

## Unreal network test

Run `tools/reedwake build` then `python3 tools/verify-unreal.py` (or pass specific suite names: `persistence`, `split`, `dual`, `latency`, `pip_tap`, `clearing_m3`, `current_m4`, `windriding`, `wyrm_call`, `locomotion_m6`, `basket_m7`). Each suite uses its own ephemeral Rust world, disposable ports and headless Unreal processes on loopback. Logs go to `game/Saved/ReedTest/`.

- **`persistence`:** Passed on Linux with Unreal 5.9.0. Both clients observed the same holder and Moss inspecting. Restarting Rust restored revision 1 without releasing the ball. Disconnecting the holder released it. The returning player kicked and both clients observed the ball move and Moss chase. Restarting Unreal restored revision 2. Both clients then saw Pip nudge and chase a throw. The final save held two memories per creature at revision 4, with zero `"Skipped unsaved observation"` log lines on both servers and no `ReedTest p2 crouch` or `ReedTest p2 tap` lines (Moss unchanged).
- **`split` (Milestone 1 — passed):** Runs one headless process with `-KinweaveSplitScreen` and `-ReedTest=split`. Verified both local players joined (`Joined p1`, `Joined p2`), agreed on the initial contest winner (`1`), completed a bidirectional pass (`ReedTest p1 pass-complete`, `ReedTest p2 pass-complete`), logged guest removal while holding (`ReedTest split-guest-removed`), recovered the dropped ball with `p1` (`ReedTest p1 recovered-after-drop`), had zero skipped saves and committed revision 6.
- **`dual` (Milestone 3 — passed):** Runs one headless process with `-KinweaveDualWindow` and `-ReedTest=split`. Verified both local players joined (`Joined p1`, `Joined p2`), agreed on the initial contest winner (`1`), completed a bidirectional pass, logged guest removal while holding, recovered the dropped ball with `p1`, had zero skipped saves and committed revision 6.
- **`latency` (Milestone 1 — passed):** Runs two networked clients and a server with `-ExecCmds=t.MaxFPS 60, NetEmulation.PktLag 120, NetEmulation.PktLagVariance 30`, confirming `PktLag set to 120` in every Unreal log. Phase A (`-ReedTest=contest`) verified both clients agreed on the initial contest winner (`1`), completed a bidirectional pass and committed revision 4. Phase B started a fresh lagged server at revision 4, grabbed the ball as `p2`, disconnected the holder, confirmed the drop replicated as a second `ReedTest holder=0` on the watcher, rejoined to kick, confirmed both saw `ReedTest ball moved`, had zero skipped saves across both servers and committed revision 6.
- **`pip_tap` (Milestone 2 — passed):** Phase A (`-ReedTest=pip-tap`) verified a single client kicking to Pip observed `chase`, `crouch`, `tap`, `pip-tap-returned` and `pip-tap-settled` with exactly one tap and one chase, no `p2` crouch/tap, zero skipped saves and the save staying at revision 1 with bonds `[1, 0]`. Phase B (two-player `-ReedTest=pip-cancel`, `p1` kicking toward `p2`) verified `p2` intercepted during `ReedTest p1 crouch` (`ReedTest holder=2`, `ReedTest pip-cancel-verified`), `p1` observed `chase`, `holder=2` and `idle`, neither client logged `ReedTest p1 tap`, and the server logged zero skipped saves.
- **`clearing_m3` (Milestone 3 — passed):** Runs one headless process with `-ReedTest=surfaces` against a fresh Rust world. Verified `ReedTest surface=clay`, `ReedTest mat-held`, `ReedTest mat-placed`, `ReedTest surface=mat`, `ReedTest mat-caught-ball` and `ReedTest shallows-drift`, with zero `"Skipped unsaved observation"` log lines.
- **`current_m4` (Milestone 4 — passed):** Runs two phases against a disposable Rust world. Phase A (`-ReedTest=current-sense`) verified `ReedTest jumped`, `ReedTest p1 sense_current`, `ReedTest current-sense-learned`, zero skipped saves and durable persistence of `"sense_current"` in Pip's `memories` at revision 2. Phase B restarted the server at revision 2 (`-ReedTest=current-use`) and verified `ReedTest p1 guide`, `ReedTest ford-crossing`, `ReedTest forage-gathered`, `ReedTest p1 warn`, `ReedTest surge-warn` and zero skipped saves.
- **`windriding` (Milestone 5 & 5.5 — passed):** Runs one server at revision `0` and one client (`-ReedTest=windriding`) against a fresh Rust world. Verified unified `E` mount and dedicated `X` (`Dismount()`) dismount, `ReedTest wyrm-mounted`, `ReedTest wyrm-launched`, `ReedTest wyrm-tailwind`, `ReedTest wyrm-thermal-lift`, `ReedTest wyrm-gust-surge`, `ReedTest wyrm-dash-quirk=aero-barrel-roll` (Sora's helical barrel roll), `ReedTest wyrm-auto-landed` (idle glide to perched) and `ReedTest wyrm-dismounted`, with zero `"Skipped unsaved observation"` lines and `reedwake-v1.json` untouched at revision `0` (flight physics stay in Unreal).
- **`locomotion_m6` (Milestone 6 — passed):** Runs one server at revision `0` and one client (`-ReedTest=locomotion`) against a fresh Rust world. Verified ground sprint (`ReedTest sprint-speed-ok` at `>= 600 cm/s`), jump/landing recovery (`ReedTest jump-land-ok`) and `ReturnToClearing()` teleport (`ReedTest returned-to-clearing`), with zero `"Skipped unsaved observation"` lines and `reedwake-v1.json` untouched at revision `0`.
- **WoW: Howling Fjord / Grizzly Hills Norse overhaul & screenshot bug-fix pass (headless regression passed):** All 10 suites (`persistence`, `split`, `dual`, `latency`, `pip_tap`, `clearing_m3`, `current_m4`, `windriding`, `locomotion_m6`, `basket_m7`) passed under `-nullrhi -NoShaderCompile` after:
  - fixing the UE5 `ProceduralMeshComponent` front-face winding invariant (`Cross(C - A, B - A)` outward, matching `KismetProceduralMeshLibrary::GenerateBoxMesh`) across `BuildLoftMesh`, `AddDoubleSidedQuadGrid`, `AppendTri` and `SculptedRock` (solid opaque dragon head, properly lit cloaks, wings, pines and cliffs);
  - synthesizing `512×512` `T_SmoothSkin.png`, adding `Emissive` scalar support to `M_ReedSurface`, re-baking 28 textures (14 albedo + 14 `_N`) and 3 shaders (`M_ReedSurface`, `M_ReedWater`, `M_ReedMist`) with zero material errors/warnings, adding `SmoothSkin`, `ArmorMetal` and `CarvedRune` presets, and softening `PipFur`/`MossFur` normal strength to `0.42`;
  - lowering player `HeadPivot` (`Z = 35`) with a solid `SmoothSkin` neck, fixing the upright back-mounted buckler shield (`FRotator(90, 0, 0)`), lowering pet `HeadPivot` (`(21, 0, 12)`), switching muzzles/paws/wyrm inner jaw & belly off `WovenCloth`, switching wyrm eyes off scrolling `WindMist` to steady `CarvedRune`, and switching metal armor/trim to `ArmorMetal`;
  - adding server-authoritative `RuneStoneCol0..3` `UBoxComponent` collision shared with the 4 `RuneStone` monoliths, replacing scrolling `WindMist` runestone strips with mossy plinths + inlaid Elder Futhark Norse strokes (`CarvedRune`), and refining Launch Ramp braziers with `CarvedRune` ember beds/cores.
  Live Vulkan visual inspection is still needed to verify normals, shading, emissive runes, volumetric clouds, brazier glow and silhouettes.
- **Trelleborg ring fortress & Vrykul skeletal player overhaul (passed):** All 11 default headless suites (`persistence`, `split`, `dual`, `latency`, `pip_tap`, `clearing_m3`, `current_m4`, `windriding`, `locomotion_m6`, `basket_m7`, `wyrm_call`) plus `dual_render` on Vulkan (`pip-view lit=138675/153600`, `moss-view lit=151219/153600`) passed after adding the Trelleborg ring rampart, 4 cardinal gates/gateposts, axial & ring plank roads with cobbled plaza, 4 Pallet-Town-scale curved cottages, far-shore boathouse, river skiff/pier, bobbing fjord longship, server-authoritative colliders (`HouseCol0..4`, `NorthGateCol0..1`, `EastGatePostCol0..1`, `RiverBoatCol`), 4 new Vrykul PBR textures (36 baked textures total + `M_ReedSurface` skeletal mesh usage), UE 5.9 mannequin rigs, `UReedVrykulAnimInstance`, and sculpted Vrykul Warrior/Shieldmaiden heads & armor. Live display inspection and interactive playtesting are still needed.
- **`basket_m7` (Milestone 7)** passed. Player 1 gathered a reed, Rust stopped and player 2 joined while weaving was paused. After reconnect both saw the woven basket at revision 2. A kick and a wide throw left it woven. Player 2 sank the next shot. Both clients saw seeds and the scored stage at revision 8. After restarting Rust and Unreal, player 1 scored again. Only the pickup and throw advanced the revision to 10 and bonds stayed at [2, 2]. The offline solo run completed all three steps without changing the save. A separate solo run also scored at a 30 FPS cap.

- **`wyrm_call`** checks that two clients see Brine approach and receive one accepted horn signal through repeated calls. It checks pickup, dismount, walking away from Sora and unchanged Rust progress. This headless test checks events. To capture both horn poses in the two Slate windows, run from the project root and look for `pip-view.png` and `moss-view.png` in `game/Saved/ReedTest/`. Close the game after both riders dismount.

```sh
"${UE_ROOT:-/opt/unreal-engine}/Engine/Binaries/Linux/UnrealEditor" "$PWD/game/Kinweave.uproject" /Engine/Maps/Entry -game -windowed -ResX=1280 -ResY=720 -KinweaveDualWindow -KinweaveOffline -ReedTest=call-ride -ReedCheckViews
```

### Wind audio

Run `python3 tools/verify-unreal.py wind_audio` on Linux with Vulkan. The offline flight uses the SDL3 disk driver to capture Unreal’s mixer output in a temporary directory. It checks for silent or clipped output and a shift from the brighter meadow to low wind and back. The default headless suites keep sound disabled.

For a listening check, stay in the meadow for at least 31 seconds, then on the ridge for at least 38 seconds. Listen for gaps or clicks on repeat. With two windows, leave one player in the meadow and take the other to the cliff. Both textures should be audible together.

### Dual-window rendering

After `tools/reedwake build`, run `python3 tools/verify-unreal.py dual_render` separately on a Vulkan host. This offline test renders both Slate windows with `-RenderOffscreen`. It checks that software Lumen has mesh distance fields enabled and more than a quarter of the central scene pixels in each window exceed 24/255 in at least one channel. Inspect `game/Saved/ReedTest/pip-view.png` and `moss-view.png` for lighting and material quality. Both views passed at 1280×720. The default headless suites skip GPU checks.

A dual-window Vulkan check with a disposable woven save showed both players at 2/3. With `-ReedTest=basket-toss`, the second player intercepted the first throw and scored. Both timelines reached 3/3.

A separate Vulkan run captured [the connected client view](reedwake.png). The test invokes the same Blueprint-callable actions as the input bindings. Live-display two-player control feel, physical gamepad hardware (no physical controller was connected on the test host), WAN play and a packaged dedicated server remain unverified.

### Movement, zoom and playing together

These run by default without a GPU:

- `locomotion_feel` checks facing, aim, planted soles, predicted sprint and the jump arc under 120 ms of lag, with a second client watching.
- `camera_zoom` checks the zoom limits, the separate riding distance and the wheel with the menu open.
- `jam` checks that both clients hear each drum and flute note once, note limits against a forged client, what a held instrument blocks, 10% packet loss, leaving with an instrument and split-screen.

`player_model` needs a Vulkan host. It checks that the drawn characters' feet stay planted in a straight walk.

`locomotion_feel` applies the same planted-sole limits on the watching screen, where updates arrive 120 ms late and vary by 30 ms. Unreal eases network corrections on the character `Mesh` only. Our gait and armour share a root with it, so `UReedLocomotion::SmoothClientPosition` eases `DrawnRoot` instead, and a partner's stride follows the ground covered on this screen.

### Options and closing windows

These suites need a Vulkan host. Run them by name:

- `options` saves a Low preset, 75% render scale, 25% music, more brightness and a 1024×576 window, then checks that two new processes load and apply them. It uses a disposable settings folder and draws the Graphics and Sound tabs in both windows to `game/Saved/ReedTest/options-*.png`.
- `window_close` closes the guest window and, separately, a networked client's window. Each player's body and seat must be gone afterwards.

On 2026-12-24 a one-off capture of the mixer output measured RMS 0.0080 at full master volume, 0.0040 at 50%, and silence at 0% or with sound off. The test does not click the controls or cover real fullscreen switching. Nobody has judged the balance by ear.

## Headless clearing

From the repository root on Linux with Node 24+ and the Rust toolchain, run

```sh
(cd web && cargo build --locked --bin clearing)
node tools/verify.mjs --load
```

Omit `--load` for the functional checks. The [harness](../tools/verify.mjs) starts the debug binary on ephemeral loopback ports and removes its temporary world under `web/target/` afterwards.

- Two sockets report play concurrently and receive the same ordered events. Pip can chase immediately. Moss first needs to inspect. Repeated chasing adds no bond.
- Invalid pairs, forged commands, stale sequences, gaps and conflicting retries fail. An identical retry retains its commit revision.
- A disconnected subscriber catches up with the opening snapshot. Explicit sync agrees. After `SIGKILL` the saved bonds and latest receipts survive.
- Blocking creation of the temporary save file stops the server without a success acknowledgement. Restart restores the previous snapshot.
- Browser origins get HTTP 403. The native Unreal loopback handshake succeeds. The 65th simultaneous WebSocket gets HTTP 503. With 64 open sessions, `SIGTERM` exits successfully.
- Simultaneous gathers commit once. The other player can weave after a crash. The harness reports a throw and score separately and retries each story step across restarts. A second score cannot advance the story or add bond.

The 18 Rust unit tests also cover old v1 basket defaults, solo completion, invalid receipts, `sense_current` learning and validation rules, concurrent retries, a full 32-command queue, draining after the caller disconnects, a subscriber 17 events behind, exclusive access, invalid saves and failed commits. Two starter HTTP tests passed against an isolated PostgreSQL 18.7 cluster. Formatting, Clippy with warnings denied, frontend type checking, lint and asset build passed.

## Local sample · 2026-12-24

Linux x86-64, Ryzen 7 9800X3D, Btrfs, Rust 1.100.1 debug build, Node 26.15.1. In a fresh process, two sockets each sent one observation every 100 ms while an HTTP probe requested `/up` at the same rate. Both sockets saw all 100 events. Each command waited for durable acknowledgement before its player's next command.

| Round trip | Samples | Median | p95 | Max |
| --- | ---: | ---: | ---: | ---: |
| Observation to acknowledgement | 100 | 10.84 ms | 12.00 ms | 17.39 ms |
| HTTP health probe | 50 | 0.60 ms | 0.76 ms | 0.79 ms |

Over 5.00 seconds, server CPU averaged 1.2% of one core. Peak resident memory was 48.19 MiB. CPU uses Linux `/proc` user and system ticks, and memory uses the process high-water mark. The region reported 50 scheduling pulses, zero skipped and 1.985 ms maximum lateness through `/api/metrics`.

These figures describe one local run. Storage latency and host load can change them. The pulse measures scheduling in Rust. Concurrent Unreal checks shared this host. The measurements exclude Unreal and say little about sustained capacity.
