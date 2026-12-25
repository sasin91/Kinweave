# Kinweave

A cooperative fantasy RPG experiment. The first question is whether two people and two creatures will keep playing with a woven ball.

**Reedwake** is the working name for Kinweave’s first playable region, a riverside clearing where Pip and Moss live. You can play locally on Linux with Unreal Engine 5.9.0. The Unreal server handles the ball and live reactions. Laravel Rust remembers what each creature has learned and how the camp's first basket has changed.

![Two connected players with Pip, Moss and a ball in the placeholder clearing](docs/reedwake.png)

## Play in Unreal

Run `tools/reedwake build` from the repository root. Set `UE_ROOT` if Unreal lives outside `/opt/unreal-engine`. Try `tools/reedwake offline` for one window without persistence.

For two people on one machine, start `tools/reedwake world` in one terminal and `tools/reedwake local` in a second. It opens **two separate 1280x720 windows** (Pip and Moss) where both players act simultaneously regardless of which window is focused (add `--split` for single-window split-screen, `--horizontal` with `--split` for top/bottom split, `--gamepad-p2` to give Gamepad 0 to Player 2, or `--offline` to skip saving). For separate networked windows, run `host` then `join` in order; only the focused window takes input in that mode. See the [playtest guide](docs/playtest.md).

| Command | What it starts |
| --- | --- |
| `tools/reedwake world` | Laravel Rust and the saved profiles |
| `tools/reedwake local` | Two 1280x720 windows with Pip (`p1`) and Moss (`p2`) simultaneously (`--split` for one split-screen window) |
| `tools/reedwake host` | First networked window, server and Pip |
| `tools/reedwake join` | Second networked window and Moss, once the clearing has loaded |
| `tools/reedwake offline` | One local window without persistence |

**Call a wyrm.** Stand on open ground with empty hands and press **H** (split-screen P2 **N**, gamepad **D-pad Up**). Stay near the call site for pickup or step away to let the wyrm land beside you. Take off with Space. See [the horn and music controls](docs/unreal.md#the-wyrm-horn-and-homewind).

**Try [The First Basket](docs/game-design.md#the-first-basket).** Use Interact at a bundle of golden reeds in the eastern shallows. Either gatherer can then weave the strand on foot under the blue pennant in the meadow. Pick up the ball with **E**, face the basket from a few metres away and **left-click** to toss it through the rim. The three checkboxes under F1 show shared progress, even if the gatherer leaves. Offline play starts fresh each time.

**Separate windows (`local`, `host`, `join`, `offline`) all use the same controls:** Move with **WASD**, look with the mouse, zoom with the **mouse wheel**, hold **LeftShift** to **Sprint** on foot (or press for **Gust Surge** while Windriding), **Space** to jump (with coyote time & jump buffering, or **Wingbeat** while Windriding), **E** to interact (retrieve ball, gather reeds/forage even while mounted, pick up or lay down a rush mat, or mount a wyrm), **X** to dismount a wyrm (`AReedWyrm`), **left-click** to throw, **right-click** to kick a loose ball (or **Gust Surge** while Windriding), **Tab** to toggle the **Character & Wyrm Pane**, **Esc** to close the pane or open the frosted-glass **Game Menu** (Resume, Character & Wyrm, Options, Controls, Return to Clearing, Exit Game), and **F1** to toggle the top-left shortcut card and top-right activity tracker. Only single-window split-screen (`local --split`) assigns alternate keyboard bindings to Player 2 (**I/J/K/L** move, **arrow keys** look, **RightShift** jump / Wingbeat, **U** interact, **M** dismount, **O** throw, **P** kick, **RCtrl** Sprint / Gust Surge, **Backspace** Character & Wyrm Pane). Gamepads work alongside keyboard controls (**L3** toggles Sprint, **Y/Triangle** to jump, **A/Cross** to interact, **DPad Down** to dismount; `--gamepad-p2` assigns Gamepad 0 to Player 2 while Player 1 keeps keyboard and mouse). Try retrieving near Moss before throwing, carrying a rush mat out onto the eastern wet clay bank beside the shallow river, playing near the shallows so your partner learns to read the river current (Milestone 4), or walking north up the ramp to the **Launch Cliff** and soaring through the three ascending **thermals** over the fjord (Milestones 5 & 5.5 — meet **Sora** and **Brine**). See [Linux setup and limitations](docs/unreal.md).

**Make some noise by the fire.** West of the blue pennant, a frame drum and a reed flute lie beside a small campfire. Pick one up with **E**. On the drum, **left-click** hits the middle and **right-click** the rim. On the flute, hold either button to play and look up for higher notes. See [how it works](docs/unreal.md#playing-by-the-fire).

## Try the headless version

Use Linux, Rust 1.100.1 with Cargo, a C/C++ toolchain, CMake, pkg-config and Node 24.11+ or 26+. The Node tools use built-ins. The clearing runs without a database service, migrations, frontend build or an `.env` file.

From the repository root, start the Laravel Rust server.

```sh
(cd web && cargo run --locked --bin clearing)
```

In another terminal, try these plays in a fresh world.

```sh
node tools/play.mjs p1 throw
node tools/play.mjs p2 kick
node tools/play.mjs p2 retrieve
node tools/play.mjs p2 kick
node tools/play.mjs p1 gather
node tools/play.mjs p2 weave
node tools/play.mjs p1 score
node tools/play.mjs
```

Pip chases immediately. Moss ignores the first kick, inspects the ball at pickup, then joins the chase. Try another kick. Bond stays the same. Add a response like `ignore` as a third argument to override the example reaction.

The harness simulates a trusted server reporting a made shot with `score`. In the game, Unreal validates the actual throw.

Stop with Ctrl+C. Restart and run `node tools/play.mjs` to inspect the saved profiles. Set `KINWEAVE_DATA` to an empty directory for a separate world. The default is `web/storage/kinweave/` when launched as above. Set `KINWEAVE_PORT` in both terminals to change port 8787. The loopback socket trusts local processes. Keep it private.

## Verify

```sh
(cd web && cargo fmt --check && cargo clippy --locked --all-targets -- -D warnings)
(cd web && cargo test --locked --lib && cargo build --locked --bin clearing)
node tools/verify.mjs --load
tools/reedwake build
python3 tools/verify-unreal.py basket_m7
```

The [test harness](docs/verification.md) uses disposable directories and ephemeral ports. Omit `--load` to skip measurement. The starter's separate HTTP feature tests also run with `cd web && cargo test --locked` given a PostgreSQL test `DATABASE_URL` whose role may create databases. The original CLI is still `cargo run --locked --bin web -- list`.

## Read next

[Vision](docs/game-vision.md) · [Play rules](docs/game-design.md) · [Review and development plan](docs/roadmap.md) · [Architecture and wire protocol](docs/architecture.md) · [Framework findings](docs/framework.md)

## License

[MIT](LICENSE), with two exceptions:

- `game/Content/Characters/Mannequins` is Epic Games content under [Epic's own terms](https://www.unrealengine.com/eula). The MIT license does not cover it.
- `web/` started from the Laravel Rust starter and keeps [its MIT notice](web/LICENSE.md).
