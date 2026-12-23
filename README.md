# Kinweave

A cooperative fantasy RPG experiment. The first question is whether two people and two creatures will keep playing with a woven ball.

**Reedwake** is the working name for Kinweave’s first playable region, a riverside clearing where Pip and Moss live. You can play locally on Linux with Unreal Engine 5.9.0. The Unreal server handles the ball and live reactions. Laravel Rust remembers what each creature has learned.

![Two connected players with Pip, Moss and a ball in the placeholder clearing](docs/reedwake.png)

## Play in Unreal

Run `tools/reedwake build` from the repository root. Set `UE_ROOT` if Unreal lives outside `/opt/unreal-engine`. Try `tools/reedwake offline` for one window without persistence.

For two players, run each command in its own terminal on the same machine, in order.

| Command | What it starts |
| --- | --- |
| `tools/reedwake world` | Laravel Rust and the saved profiles |
| `tools/reedwake host` | First game window, server and Pip |
| `tools/reedwake join` | Second game window and Moss, once the clearing has loaded |

Move with **WASD** and look with the mouse. Stand near the ball, press **E** and wait for it to rise. **Left-click** to throw. **Right-click** to kick a loose ball. Try retrieving near Moss before throwing. See [Linux setup and limitations](docs/unreal.md).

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
node tools/play.mjs
```

Pip chases immediately. Moss ignores the first kick, inspects the ball at pickup, then joins the chase. Try another kick. Bond stays the same. Add a response like `ignore` as a third argument to override the example reaction.

Stop with Ctrl+C. Restart and run `node tools/play.mjs` to inspect the saved profiles. Set `KINWEAVE_DATA` to an empty directory for a separate world. The default is `web/storage/kinweave/` when launched as above. Set `KINWEAVE_PORT` in both terminals to change port 8787. The loopback socket trusts local processes. Keep it private.

## Verify

```sh
(cd web && cargo fmt --check && cargo clippy --locked --all-targets -- -D warnings)
(cd web && cargo test --locked --lib && cargo build --locked --bin clearing)
node tools/verify.mjs --load
```

The [test harness](docs/verification.md) uses disposable directories and ephemeral ports. Omit `--load` to skip measurement. The starter's separate HTTP feature tests also run with `cd web && cargo test --locked` given a PostgreSQL test `DATABASE_URL` whose role may create databases. The original CLI is still `cargo run --locked --bin web -- list`.

## Read next

[Vision](docs/game-vision.md) · [Play rules](docs/game-design.md) · [Architecture and wire protocol](docs/architecture.md) · [Framework findings](docs/framework.md) · [Roadmap](docs/roadmap.md)
