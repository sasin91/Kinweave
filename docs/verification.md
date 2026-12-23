# Verification

## Unreal network test

Run `tools/reedwake build` then `python3 tools/verify-unreal.py`. The test uses an ephemeral world, an editor server and two headless game processes on loopback. Logs go to `game/Saved/ReedTest/`.

On Linux with Unreal 5.9.0, both clients observed the same holder and Moss inspecting. Restarting Rust restored revision 1 without releasing the ball. Disconnecting the holder released it. The returning player kicked and both clients observed the ball move and Moss chase. Restarting Unreal restored revision 2. Both clients then saw Pip nudge and chase a throw. The final save held two memories per creature at revision 4.

A separate Vulkan run captured [the connected client view](reedwake.png). The test invokes the same Blueprint-callable actions as the input bindings. Manual control feel, simultaneous grabs under latency, WAN play and a packaged dedicated server remain unverified.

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

The nine Rust unit tests also cover concurrent retries, a full 32-command queue, draining after the caller disconnects, a subscriber 17 events behind, exclusive access, invalid saves and failed commits. Two starter HTTP tests passed against an isolated PostgreSQL 18.7 cluster. Formatting, Clippy with warnings denied, frontend type checking, lint and asset build passed.

## Local sample · 2026-12-23

Linux x86-64, Ryzen 7 9800X3D, Btrfs, Rust 1.100.1 debug build, Node 26.15.1. In a fresh process, two sockets each sent one observation every 100 ms while an HTTP probe requested `/up` at the same rate. Both sockets saw all 100 events. Each command waited for durable acknowledgement before its player's next command.

| Round trip | Samples | Median | p95 | Max |
| --- | ---: | ---: | ---: | ---: |
| Observation to acknowledgement | 100 | 5.93 ms | 11.22 ms | 11.40 ms |
| HTTP health probe | 50 | 0.40 ms | 0.54 ms | 0.78 ms |

Over 5.00 seconds, server CPU averaged 0.8% of one core. Peak resident memory was 48.02 MiB. CPU uses Linux `/proc` user and system ticks, and memory uses the process high-water mark. The region reported 50 scheduling pulses, zero skipped and 1.924 ms maximum lateness through `/api/metrics`.

These figures describe one local run. Storage latency and host load can change them. The pulse measures scheduling in Rust. The measurements exclude Unreal and say little about sustained capacity.
