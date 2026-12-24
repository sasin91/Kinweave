# Windriding / Skyweaving

Design and implementation contract for Kinweave's Milestone 5 momentum-flight vertical slice.

## Locked-in owner decisions

1. **Separate flight companion (`AReedWyrm`).** Pip and Moss remain ground companions in the clearing; a separate wyrm joins for skyflight.
2. **Expanded northern cliff & fjord loop.** Open Reedwake's northern clearing bank (`Side 18`) into a walkable Launch Ramp, Launch Cliff Plateau and extended fjord valley rather than maintaining a disconnected test map.
3. **Camera-steered Windriding mechanics.** Unified steering across separate windows (`local`, `host`, `join`, `offline`) with momentum dive/climb/bank, `Wingbeat`, `Gust Surge` and `Tailwind`.
4. **Procedural vertical slice before visual polish.** Test flight with placeholder meshes. See [Milestone 6](roadmap.md#milestone-6--locomotion-feel--living-clearing-visuals-completed) for the movement and art passes.

## Why it fits Kinweave

Reedwake's flood story speaks of **water, wind, and root** finding a way home ([vision](game-vision.md#a-world-that-remembers-company)). Milestone 4 explored **water** (`sense_current`). **Windriding** is the counterpart for **wind** — turning the air above the clearing and fjord into readable terrain instead of flat fast travel.

| Pillar | What Windriding adds |
| --- | --- |
| Symbiosis | Ground partners (Pip and Moss) and sky partner (`AReedWyrm`) share one home clearing and fjord. |
| Curiosity | Ascending thermals, the north cliff ridge-lift band and fjord sea-stacks become places to discover visually. |
| Community | Riders can launch together from the woven pennant overlook and loop the valley side by side. |
| Living nature | Later seasonal passes can reshape updrafts, crosswinds and downdrafts without changing core controls. |

## Flight feel and controls

Windriding uses a clean-room momentum energy loop rather than hovering or holding forward to climb:

- **Dive builds airspeed.** Pitching down trades altitude for forward momentum.
- **Climb trades airspeed.** Pulling up converts speed smoothly into height.
- **Bank carves turns.** Steering leans the wings into a curved arc instead of snapping yaw on the spot.
- **Wingbeat** launches from ground/cliff or beats upward for height.
- **Gust Surge** spends vigor for a forward burst of speed.
- **Tailwind** rewards high-speed dives and soaring with faster vigor regeneration.

Separate windows (`local`, `host`, `join`, `offline`) keep identical camera-steered bindings:

| Action | Separate windows (`local`, `host`, `join`, `offline`) | `local --split` (Player 2) | Gamepad |
| --- | --- | --- | --- |
| Interact (retrieve / forage / mat / mount `AReedWyrm`) | `E` | `U` | `A` / Cross |
| [Call wyrm](unreal.md#the-wyrm-horn-and-homewind) on foot | `H` | `N` | `DPad Up` |
| Dismount `AReedWyrm` | `X` | `M` | `DPad Down` |
| Steer pitch / bank | Mouse look | Arrow keys | Right stick |
| Launch / `Wingbeat` climb | `Space` | `RightShift` | `Y` / Triangle |
| `Gust Surge` (spend vigor forward) | `LeftShift` or right-click | `RCtrl` | `RB` / `RT` / `B` / `LB` |
| Toggle Character & Wyrm Pane | `Tab` | `Backspace` | — |
| Game Menu (Options / Controls / Return / Exit) | `Esc` | `Esc` | — |
| Toggle controls card & activity tracker | `F1` | `F1` | — |

Keeping **Dismount** on its own key (`X` / `M` / `DPad Down`) leaves **Interact** (`E` / `U` / `A`) free while mounted so riders can swoop low over available `AReedForage` (260 cm 2D, `|ΔZ| <= 280 cm`) and gather reeds or berries without leaving the saddle. Idle airborne flight glides gently downward (`-95` to `-360 cm/s`) and flares cleanly to perched on touchdown (`FlightSpeed = 0`).

## Milestone 5.5 — Articulated flight rig, wyrm profiles & frosted-glass HUD

Milestone 5.5 builds on the procedural Windriding slice with clearer motion, distinct mount character and a quieter WoW-inspired HUD:

- **Articulated rider & 2-segment wyrm flight rig.** Riders lean dynamically into flight banks and surges while each `AReedWyrm` drives an articulated two-segment wing and tail rig for readable climbs, dives and banked arcs.
- **Wyrm profiles, stats, traits & dash quirks.** Each wyrm carries a named profile with four stats (`Speed`, `Lift`, `Agility`, `Vigor`, scored `1–10`), a flight trait and a signature `Gust Surge` dash quirk:
  - **Sora** — performs an **Aero Barrel Roll** quirk (helical roll, `R = 60 cm`, `0.65 s`) during `Gust Surge` (logged by the test harness as `wyrm-dash-quirk=aero-barrel-roll`).
  - **Brine** — performs a **Snap Aileron Roll** quirk during `Gust Surge` (`wyrm-dash-quirk=barrel-roll`).
- **Minimalist frosted-glass skeuomorphic HUD (`SReedControlsOverlay`).** Uses `SBackgroundBlur` (`BlurStrength = 6.0`), hairline specular rims, a `2 px` top glass sheen and persistent member `FSlateRoundedBoxBrush` instances across four hit-test-invisible regions:
  1. **Top-Left (`ControlsChrome`)** — compact shortcut legend (`Tab Wyrm Card · F1 Hide`, split-screen P2 keys only under `local --split`).
  2. **Top-Right (`TrackerChrome`)** — vanilla WoW-style `REEDWAKE` 5-item activity checklist (*Play with companion*, *Lay a rush mat on wet clay*, *Read the river current*, *Catch Tailwind on a wyrm*, *Ride a valley thermal*). Both top corners toggle together with `F1`.
  3. **Left / Center-Left (`CharacterPane`, `Tab` / `Backspace` toggle)** — `330 px` Character & Wyrm Pane showing the rider/companion header, learned `Current Sense` badge, wyrm name & trait pill, four glass stat meters (`Speed`, `Lift`, `Agility`, `Vigor`), flight ability keycaps and a quirk pill that lights up during active dashes.
  4. **Bottom-Center (`FlightBar`, mounted only)** — three luminous glass vigor orbs, a slim airspeed gauge (`520–2400 cm/s`) with a glowing `TAILWIND` badge and compact ability keycaps.

## World geometry and wind field (`AReedClearing::WindAt`)

Reedwake's central meadow `(0, 0)`, clay bank, shallow river, ford and NE/SE bank connectors stay intact. The `Ground` collision expands from `(2800, 2800, 25)` to `(8500, 8500, 25)`, and `Side 18` (`Yaw = 270°`, straight north along `-Y`) opens both collision and bank foliage onto a walkable path:

- **Northern Launch Ramp:** center `(0, -2450, 425)`, extent `(875, 280, 25)`, rotation `FRotator(31.f, -90.f, 0.f)` — rises smoothly from the north clearing gate (`Y ≈ -1700, Z ≈ 0`) up to the cliff crest (`Y ≈ -3200, Z ≈ 900`).
- **Launch Cliff Plateau:** center `(0, -3650, 450)`, extent `(700, 500, 450)` — flat walkable overlook at `Z = 900` flanked by two warm woven pennants at `(±280, -3180, 900)`.
- **Wider fjord scenery:** extended northern fjord water sheet, coastal sea-stacks/spires framing the circuit (`±4500–6500 cm`) and high soft cloud puffs (`Z = 2200–3000`).

`AReedClearing::WindAt(const FVector& Location)` returns:

```cpp
struct FReedWind
{
    FVector LiftVelocity = FVector::ZeroVector;
    bool bInThermal = false;
    bool bInRidgeLift = false;
};
```

| Zone | Bounds | `LiftVelocity.Z` | Flag |
| --- | --- | --- | --- |
| **Clearing Thermal** | Center `(-900, -1500)`, radius `480`, `Z ∈ [100, 2600]` | `520.0` | `bInThermal = true` |
| **River Thermal** | Center `(1650, -900)`, radius `480`, `Z ∈ [100, 2800]` | `560.0` | `bInThermal = true` |
| **Fjord Thermal** | Center `(900, -3400)`, radius `520`, `Z ∈ [100, 3000]` | `580.0` | `bInThermal = true` |
| **North Cliff Ridge-Lift Band** | `X ∈ [-1600, 1600]`, `Y ∈ [-3200, -2100]`, `Z ∈ [300, 1600]` | `320.0` | `bInRidgeLift = true` |

Visual signifiers use `NoCollision` procedural shapes: stacked open pale mist rings from `Z = 250` to `2400` at each thermal's exact center and radius, plus subtle pale horizontal wind ribbons along `Y = -2550`, `Z = 750..1200`.

## Multiplayer and authority boundary

Preserve the [existing split](architecture.md):

| Responsibility | Owner | Notes |
| --- | --- | --- |
| Replicated flight kinematics, vigor, `WindAt(Location)`, mount/dismount | Unreal server | Same pattern as `AReedClearing::SurfaceAt`. |
| Visual landmarks & local presentation | Each client (`BeginPlay`) | Procedural mist rings, ribbons, fjord water, sea-stacks and clouds guarded from dedicated servers. |
| Durable memories and bonds | Rust world | Zero flight physics or per-frame position updates cross the WebSocket (`reedwake-v1.json` stays at revision `0` during `windriding`). |

Dismounting mid-air or disconnecting safely releases the rider and settles `AReedWyrm` cleanly rather than trapping players or corrupting state.

## Verification

Suite 8 (`windriding`) in `tools/verify-unreal.py` launches a fresh Rust world, an Unreal server at revision `0` and one client (`-ReedTest=windriding`). It waits for `wyrm-mounted`, `wyrm-launched`, `wyrm-tailwind`, `wyrm-thermal-lift`, `wyrm-gust-surge`, `wyrm-dash-quirk=aero-barrel-roll`, `wyrm-auto-landed` and `wyrm-dismounted` (exercising the dedicated `Dismount()` action), asserts zero `"Skipped unsaved observation"` lines and asserts `reedwake-v1.json` does not exist or stays at revision `0`.

## Future sky memory (`read_wind`)

Following Milestone 4's `sense_current` pattern, a later pass can add one durable `read_wind` memory in Rust without locking anyone into a role:

| Activity | Without `read_wind` | With `read_wind` |
| --- | --- | --- |
| Traversal | Visible mist rings and wind ribbons hint at lift. | Partner leans into and highlights subtler updrafts and cliff lift bands. |
| Gathering | High cliff ledges are reachable by skill alone. | Partner spots windborne ridge forage (similar to `AReedForage`). |
| Evasion | Storm shear and downdrafts hit abruptly. | Partner warns with a wing-flare pose before shear arrives. |
