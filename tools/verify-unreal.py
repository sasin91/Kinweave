"""Loopback verification suites using uncooked Unreal processes and disposable Rust worlds."""
from array import array
import json
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
editor = Path(os.environ.get("UE_ROOT", "/opt/unreal-engine")) / "Engine/Binaries/Linux/UnrealEditor"
project = root / "game/Kinweave.uproject"
logs = root / "game/Saved/ReedTest"
logs.mkdir(parents=True, exist_ok=True)
LAG_EXEC_CMDS = ("NetEmulation.PktLag 120", "NetEmulation.PktLagVariance 30")


class Session:
    """Tracks child processes for one suite and always stops them on exit."""

    def __init__(self, world):
        self.world = world
        self.children = []

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        for process in reversed(self.children):
            stop(process)
        self.children.clear()

    def launch(self, name, command, **options):
        log = logs / f"{name}.log"
        with log.open("wb") as out:
            process = subprocess.Popen(command, stdout=out, stderr=subprocess.STDOUT, **options)
        self.children.append(process)
        return process, log

    def backend(self, port=0, name=None):
        log_name = name or f"rust-{port}"
        child = self.launch(
            log_name,
            [root / "web/target/debug/clearing"],
            cwd=self.world,
            env={**os.environ, "KINWEAVE_PORT": str(port), "KINWEAVE_DATA": str(self.world)},
        )
        wait_for(child, "listening ")
        return child

    def unreal(self, name, *args, exec_cmds=(), render=False, audio_file=None):
        cmds = ["t.MaxFPS 60", *exec_cmds]
        env = os.environ.copy()
        if audio_file:
            env.update(SDL_AUDIO_DRIVER="disk", SDL_AUDIO_DISK_OUTPUT_FILE=str(audio_file))
        return self.launch(
            name,
            [
                editor,
                project,
                *args,
                *(["-RenderOffscreen", "-vulkan"] if render else ["-nullrhi", "-NoShaderCompile"]),
                *([] if audio_file else ["-nosound"]),
                "-unattended",
                "-nosplash",
                "-NoP4",
                "-stdout",
                "-FullStdOutLogOutput",
                "-NoLiveCoding",
                "-MULTIHOME=127.0.0.1",
                f"-ExecCmds={', '.join(cmds)}",
                f"-abslog={logs}/{name}-engine.log",
            ],
            env=env,
        )

    def server(self, revision, rust_port, name=None, exec_cmds=(), timeout=90):
        port = free_udp_port()
        log_name = name or f"server-{revision}"
        host = self.unreal(
            log_name,
            "/Engine/Maps/Entry",
            "-server",
            f"-port={port}",
            f"-KinweavePort={rust_port}",
            exec_cmds=exec_cmds,
        )
        wait_for(host, f"Reedwake ready at revision {revision}", timeout=timeout)
        return host, f"127.0.0.1:{port}"

    def client(self, address, name, action, exec_cmds=(), timeout=40):
        peer = self.unreal(name, address, "-game", f"-ReedTest={action}", exec_cmds=exec_cmds)
        wait_for(peer, "ReedTest holder=0", timeout=timeout)
        return peer


def free_udp_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def stop(process):
    if process.poll() is None:
        process.send_signal(signal.SIGINT)
        try:
            process.wait(12)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            print(f"Forced exit after shutdown timeout (PID {process.pid})", flush=True)


def last_step(log):
    """The newest test line, so a timeout says how far the client got."""
    lines = [line for line in log.read_text(errors="replace").splitlines() if "ReedTest " in line]
    return f"last test line: {lines[-1].split('ReedTest ', 1)[1]!r}" if lines else "no test lines"


def wait_for(child, message, timeout=40):
    process, log = child
    deadline = time.monotonic() + timeout
    while process.poll() is None and time.monotonic() < deadline:
        if message in log.read_text(errors="replace"):
            print(log.stem, message, flush=True)
            return
        time.sleep(0.15)
    raise RuntimeError(f"Missing {message!r} in {log}, exit code {process.poll()}, {last_step(log)}")


def wait_for_regex(child, pattern, timeout=40):
    compiled = re.compile(pattern)
    process, log = child
    deadline = time.monotonic() + timeout
    while process.poll() is None and time.monotonic() < deadline:
        match = compiled.search(log.read_text(errors="replace"))
        if match:
            print(log.stem, match.group(0), flush=True)
            return match
        time.sleep(0.15)
    raise RuntimeError(f"Missing pattern {pattern!r} in {log}, exit code {process.poll()}, {last_step(log)}")


def wait_for_count(child, message, expected, timeout=40):
    process, log = child
    deadline = time.monotonic() + timeout
    count = 0
    while process.poll() is None and time.monotonic() < deadline:
        count = log.read_text(errors="replace").count(message)
        if count >= expected:
            assert count == expected, f"Expected {expected} occurrences of {message!r} in {log}, got {count}"
            print(log.stem, f"{message} (x{count})", flush=True)
            return
        time.sleep(0.15)
    raise RuntimeError(
        f"Expected {expected} occurrences of {message!r} in {log}, saw {count}, exit code {process.poll()}"
    )


def assert_no_skipped_saves(log_path):
    text = log_path.read_text(errors="replace")
    assert "Skipped unsaved observation" not in text, f"Unexpected skipped save in {log_path}"


def assert_absent(log_path, messages):
    text = log_path.read_text(errors="replace")
    for message in messages:
        assert message not in text, f"Unexpected {message!r} in {log_path}"


def read_rust_port(rust_child):
    return rust_child[1].read_text().splitlines()[0].split(":")[-1]


def read_save(world):
    file = world / "reedwake-v1.json"
    if not file.exists():
        return None
    return json.loads(file.read_text())


def committed(world, revision, bonds, timeout=8):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        save = read_save(world)
        if (
            save is not None
            and save["revision"] == revision
            and [c["bond"] for c in save["state"]["creatures"]] == bonds
        ):
            print("Committed", revision, "bonds", bonds, flush=True)
            return
        time.sleep(0.1)
    raise RuntimeError(f"Expected revision {revision} with bonds {bonds} in {world / 'reedwake-v1.json'}")


def wait_for_revision(world, min_revision, timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        save = read_save(world)
        if save is not None and save["revision"] >= min_revision:
            print("Committed revision", save["revision"], f"(>= {min_revision})", flush=True)
            return save
        time.sleep(0.1)
    save = read_save(world)
    actual = None if save is None else save["revision"]
    raise RuntimeError(f"Expected revision >= {min_revision} in {world / 'reedwake-v1.json'}, got {actual}")


def wait_for_memory(world, creature_id, memory, timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        save = read_save(world)
        if save is not None:
            for creature in save["state"]["creatures"]:
                if creature["id"] == creature_id and memory in creature["memories"]:
                    print("Committed memory", creature_id, memory, "at revision", save["revision"], flush=True)
                    return save
        time.sleep(0.1)
    raise RuntimeError(f"Expected memory {memory!r} for {creature_id!r} in {world / 'reedwake-v1.json'}")


def test_persistence():
    """Suite 1: persistence across Rust restart, disconnect release and Unreal restart."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0)
            rust_port = read_rust_port(rust)
            host, address = session.server(0, rust_port)
            first = session.client(address, "first", "watch")
            second = session.client(address, "second", "hold")
            for peer in (first, second):
                wait_for(peer, "ReedTest holder=2")
                wait_for(peer, "ReedTest p2 inspect")
            committed(world, 1, [0, 1])

            stop(rust[0])
            rust = session.backend(rust_port)
            wait_for(host, "Reedwake ready at revision 1")
            # A Rust restart must leave the Unreal server's possession intact.
            assert first[1].read_text(errors="replace").count("ReedTest holder=0") == 1
            stop(second[0])
            wait_for(host, "UNetDriver::RemoveClientConnection")
            second = session.client(address, "rejoin", "kick")
            assert first[1].read_text(errors="replace").count("ReedTest holder=0") == 2
            for peer in (first, second):
                wait_for(peer, "ReedTest p2 chase")
                wait_for(peer, "ReedTest ball moved")
            committed(world, 2, [0, 2])
            assert_no_skipped_saves(host[1])
            for peer in (first, second, host):
                stop(peer[0])
            for peer in (first, second):
                assert_absent(peer[1], ("ReedTest p2 crouch", "ReedTest p2 tap"))

            host, address = session.server(2, rust_port)
            first = session.client(address, "thrower", "throw")
            second = session.client(address, "catcher", "watch")
            for peer in (first, second):
                wait_for(peer, "ReedTest holder=1")
                wait_for(peer, "ReedTest p1 nudge")
                wait_for(peer, "ReedTest p1 chase")
                wait_for(peer, "ReedTest ball moved")
            committed(world, 4, [2, 2])
            assert_no_skipped_saves(host[1])
            print("Reedwake network smoke test passed", flush=True)


def test_split_screen():
    """Suite 2: single-process local split-screen contest, bidirectional pass and guest removal."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="split-rust-0")
            rust_port = read_rust_port(rust)
            split = session.unreal(
                "split",
                "/Engine/Maps/Entry",
                "-game",
                "-KinweaveSplitScreen",
                f"-KinweavePort={rust_port}",
                "-ReedTest=split",
            )
            for message in (
                "Reedwake ready at revision 0",
                "Joined p1",
                "Joined p2",
                "ReedTest p1 pass-complete",
                "ReedTest p2 pass-complete",
                "ReedTest split-guest-removed",
                "ReedTest p1 recovered-after-drop",
            ):
                wait_for(split, message, timeout=90)

            text = split[1].read_text(errors="replace")
            p1_match = re.search(r"ReedTest p1 holder=([12])", text)
            p2_match = re.search(r"ReedTest p2 holder=([12])", text)
            assert p1_match and p2_match, f"Missing initial holder log lines in {split[1]}"
            w1, w2 = p1_match.group(1), p2_match.group(1)
            assert w1 == w2 and w1 in {"1", "2"}, (
                f"Split-screen players disagreed on initial contest winner: p1={w1}, p2={w2}"
            )
            print(f"Split-screen initial contest winner agreed: {w1}", flush=True)

            assert_no_skipped_saves(split[1])
            save = wait_for_revision(world, 3, timeout=10)
            assert save["revision"] >= 3
            print("Reedwake split-screen smoke test passed", flush=True)


def test_dual_window():
    """Suite 3: single-process dual-window contest, bidirectional pass and guest removal."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="dual-rust-0")
            rust_port = read_rust_port(rust)
            dual = session.unreal(
                "dual",
                "/Engine/Maps/Entry",
                "-game",
                "-KinweaveDualWindow",
                f"-KinweavePort={rust_port}",
                "-ReedTest=split",
            )
            for message in (
                "Reedwake ready at revision 0",
                "Joined p1",
                "Joined p2",
                "ReedTest p1 pass-complete",
                "ReedTest p2 pass-complete",
                "ReedTest split-guest-removed",
                "ReedTest p1 recovered-after-drop",
            ):
                wait_for(dual, message, timeout=90)

            text = dual[1].read_text(errors="replace")
            p1_match = re.search(r"ReedTest p1 holder=([12])", text)
            p2_match = re.search(r"ReedTest p2 holder=([12])", text)
            assert p1_match and p2_match, f"Missing initial holder log lines in {dual[1]}"
            w1, w2 = p1_match.group(1), p2_match.group(1)
            assert w1 == w2 and w1 in {"1", "2"}, (
                f"Dual-window players disagreed on initial contest winner: p1={w1}, p2={w2}"
            )
            print(f"Dual-window initial contest winner agreed: {w1}", flush=True)

            assert_no_skipped_saves(dual[1])
            save = wait_for_revision(world, 3, timeout=10)
            assert save["revision"] >= 3
            print("Reedwake dual-window smoke test passed", flush=True)


def test_latency_contest():
    """Suite 3: contested pickup, bidirectional pass and guest disconnect under packet lag."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="lag-rust-0")
            rust_port = read_rust_port(rust)

            # Phase A: contested pickup and bidirectional pass under lag.
            host_a, address = session.server(
                0,
                rust_port,
                name="lag-server-0",
                exec_cmds=LAG_EXEC_CMDS,
                timeout=90,
            )
            wait_for(host_a, "PktLag set to 120", timeout=30)

            lag_first = session.client(address, "lag-first", "contest", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            lag_second = session.client(address, "lag-second", "contest", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            wait_for(lag_first, "PktLag set to 120", timeout=30)
            wait_for(lag_second, "PktLag set to 120", timeout=30)

            wait_for_regex(lag_first, r"ReedTest p[12] pass-complete", timeout=60)
            wait_for_regex(lag_second, r"ReedTest p[12] pass-complete", timeout=60)

            first_match = re.search(r"ReedTest holder=([12])", lag_first[1].read_text(errors="replace"))
            second_match = re.search(r"ReedTest holder=([12])", lag_second[1].read_text(errors="replace"))
            assert first_match and second_match, (
                f"Missing initial non-zero holder log lines in {lag_first[1]} / {lag_second[1]}"
            )
            w1, w2 = first_match.group(1), second_match.group(1)
            assert w1 == w2 and w1 in {"1", "2"}, (
                f"Lagged clients disagreed on initial contest winner: lag-first={w1}, lag-second={w2}"
            )
            print(f"Lagged initial contest winner agreed: {w1}", flush=True)

            assert_no_skipped_saves(host_a[1])
            wait_for_revision(world, 1, timeout=10)
            for peer in (lag_first, lag_second, host_a):
                stop(peer[0])
            current_rev = read_save(world)["revision"]
            print(f"Phase A ended at committed revision {current_rev}", flush=True)

            # Phase B: guest disconnect while holding and recovery kick under lag.
            host_b, address = session.server(
                current_rev,
                rust_port,
                name=f"lag-server-{current_rev}",
                exec_cmds=LAG_EXEC_CMDS,
                timeout=90,
            )
            wait_for(host_b, "PktLag set to 120", timeout=30)

            lag_watch = session.client(address, "lag-watch", "watch", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            lag_hold = session.client(address, "lag-hold", "hold", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            wait_for(lag_watch, "PktLag set to 120", timeout=30)
            wait_for(lag_hold, "PktLag set to 120", timeout=30)

            for peer in (lag_watch, lag_hold):
                wait_for(peer, "ReedTest holder=2", timeout=60)
            stop(lag_hold[0])
            wait_for(host_b, "UNetDriver::RemoveClientConnection", timeout=60)
            wait_for_count(lag_watch, "ReedTest holder=0", 2, timeout=60)

            lag_rejoin = session.client(address, "lag-rejoin", "kick", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            wait_for(lag_rejoin, "PktLag set to 120", timeout=30)
            for peer in (lag_watch, lag_rejoin):
                wait_for(peer, "ReedTest ball moved", timeout=60)

            assert_no_skipped_saves(host_a[1])
            assert_no_skipped_saves(host_b[1])
            final_save = wait_for_revision(world, current_rev + 1, timeout=10)
            assert final_save["revision"] > current_rev
            print("Reedwake latency contest smoke test passed", flush=True)


def test_pip_tap():
    """Suite 4: Pip's transient crouch-and-tap return and cancellation on pickup."""
    # Phase A: Pip crouches and taps a slow loose ball once back toward p1, with no new memory.
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="pip-tap-rust-0")
            rust_port = read_rust_port(rust)
            host, address = session.server(0, rust_port, name="pip-tap-server-0")
            client = session.client(address, "pip-tap", "pip-tap")
            for message in (
                "ReedTest p1 chase",
                "ReedTest p1 crouch",
                "ReedTest p1 tap",
                "ReedTest pip-tap-returned",
                "ReedTest pip-tap-settled",
            ):
                wait_for(client, message, timeout=45)

            committed(world, 1, [1, 0])
            time.sleep(1.0)
            for peer in (client, host):
                stop(peer[0])

            save = read_save(world)
            assert save is not None and save["revision"] == 1, (
                f"Expected revision to remain 1 after pip-tap, got {None if save is None else save['revision']}"
            )
            assert [c["bond"] for c in save["state"]["creatures"]] == [1, 0], (
                f"Expected bonds [1, 0] after pip-tap, got {[c['bond'] for c in save['state']['creatures']]}"
            )

            text = client[1].read_text(errors="replace")
            tap_count = text.count("ReedTest p1 tap")
            chase_count = text.count("ReedTest p1 chase")
            assert tap_count == 1, f"Expected exactly 1 pip tap in {client[1]}, got {tap_count}"
            assert chase_count == 1, f"Expected exactly 1 pip chase in {client[1]}, got {chase_count}"
            assert_absent(client[1], ("ReedTest p2 crouch", "ReedTest p2 tap"))
            assert_no_skipped_saves(host[1])

    # Phase B: p2 collecting the ball while Pip crouches cancels the tap cleanly.
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="pip-cancel-rust-0")
            rust_port = read_rust_port(rust)
            host, address = session.server(0, rust_port, name="pip-cancel-server-0")
            cancel_p1 = session.client(address, "pip-cancel-p1", "pip-cancel")
            cancel_p2 = session.client(address, "pip-cancel-p2", "pip-cancel")
            for message in (
                "ReedTest p1 chase",
                "ReedTest holder=2",
                "ReedTest p1 idle",
            ):
                wait_for(cancel_p1, message, timeout=45)
            for message in (
                "ReedTest p1 crouch",
                "ReedTest holder=2",
                "ReedTest pip-cancel-verified",
            ):
                wait_for(cancel_p2, message, timeout=45)

            for peer in (cancel_p1, cancel_p2, host):
                stop(peer[0])

            for peer in (cancel_p1, cancel_p2):
                assert_absent(peer[1], ("ReedTest p1 tap",))
            assert_no_skipped_saves(host[1])
            print("Reedwake Pip tap smoke test passed", flush=True)


def test_clearing_m3():
    """Suite 6: riverbank clay surface, movable rush mat and shallow river drift."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="clearing-m3-rust-0")
            rust_port = read_rust_port(rust)
            clearing = session.unreal(
                "clearing_m3",
                "/Engine/Maps/Entry",
                "-game",
                f"-KinweavePort={rust_port}",
                "-ReedTest=surfaces",
            )
            for marker in (
                "ReedTest surface=clay",
                "ReedTest mat-held",
                "ReedTest mat-placed",
                "ReedTest surface=mat",
                "ReedTest mat-caught-ball",
                "ReedTest shallows-drift",
            ):
                wait_for(clearing, marker, timeout=60)

            assert_no_skipped_saves(clearing[1])
            print("Reedwake clearing M3 smoke test passed", flush=True)


def test_current_m4():
    """Suite 7: river current sense learning, persistence across restart, ford, forage and surge warn."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="current-m4-rust-0")
            rust_port = read_rust_port(rust)

            # Phase A: learn sense_current and persist it durably.
            host_a, address = session.server(0, rust_port, name="current-server-0")
            learn = session.client(address, "current-learn", "current-sense")
            for marker in (
                "ReedTest jumped",
                "ReedTest p1 sense_current",
                "ReedTest current-sense-learned",
            ):
                wait_for(learn, marker, timeout=60)
            assert_no_skipped_saves(host_a[1])
            save = wait_for_memory(world, "pip", "sense_current", timeout=10)
            saved_rev = save["revision"]
            for peer in (learn, host_a):
                stop(peer[0])

            # Phase B: after server restart, use the saved memory for guiding, ford, forage and surge warn.
            host_b, address = session.server(saved_rev, rust_port, name=f"current-server-{saved_rev}")
            use = session.client(address, "current-use", "current-use")
            for marker in (
                "ReedTest p1 guide",
                "ReedTest ford-crossing",
                "ReedTest forage-gathered",
                "ReedTest p1 warn",
                "ReedTest surge-warn",
            ):
                wait_for(use, marker, timeout=60)
            assert_no_skipped_saves(host_b[1])
            print("Reedwake current M4 smoke test passed", flush=True)


def test_windriding():
    """Suite 8: procedural wyrm flight loop with launch, tailwind, thermal lift, gust surge and dismount."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="windriding-rust-0")
            rust_port = read_rust_port(rust)
            host, address = session.server(0, rust_port, name="windriding-server-0")
            rider = session.client(address, "windrider", "windriding")
            for marker in (
                "ReedTest wyrm-mounted",
                "ReedTest wyrm-launched",
                "ReedTest wyrm-tailwind",
                "ReedTest wyrm-thermal-lift",
                "ReedTest wyrm-gust-surge",
                "ReedTest wyrm-dash-quirk=aero-barrel-roll",
                "ReedTest wyrm-auto-landed",
                "ReedTest wyrm-dismounted",
            ):
                wait_for(rider, marker, timeout=60)

            assert_no_skipped_saves(host[1])
            for peer in (rider, host):
                stop(peer[0])

            save = read_save(world)
            assert save is None or save["revision"] == 0, (
                f"Expected no durable Rust writes during windriding, got revision {None if save is None else save['revision']}"
            )
            print("Reedwake windriding smoke test passed", flush=True)


def test_locomotion_m6():
    """Suite 9: ground sprint speed, jump/landing cycle and ReturnToClearing teleport."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="locomotion-m6-rust-0")
            rust_port = read_rust_port(rust)
            host, address = session.server(0, rust_port, name="locomotion-server-0")
            runner = session.client(address, "locomotion-runner", "locomotion")
            for marker in (
                "ReedTest sprint-speed-ok",
                "ReedTest jump-land-ok",
                "ReedTest returned-to-clearing",
            ):
                wait_for(runner, marker, timeout=45)

            assert_no_skipped_saves(host[1])
            for peer in (runner, host):
                stop(peer[0])

            save = read_save(world)
            assert save is None or save["revision"] == 0, (
                f"Expected no durable Rust writes during locomotion_m6, got revision {None if save is None else save['revision']}"
            )
            print("Reedwake locomotion M6 smoke test passed", flush=True)


def test_basket_m7():
    """One gather, a handoff during an outage, a returning player and a new use for the ball."""
    gathered = "ReedTest basket=EReedBasketStage::Gathered"
    woven = "ReedTest basket=EReedBasketStage::Woven"
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(name="basket-rust")
            port = read_rust_port(rust)
            host, address = session.server(0, port, name="basket-server")
            first = session.client(address, "basket-first", "basket-gather")
            wait_for(first, gathered)
            committed(world, 1, [0, 0])
            assert read_save(world)["state"]["basket"] == "gathered"

            stop(rust[0])
            wait_for(host, "Reconnecting to")
            second = session.client(address, "basket-second", "basket-weave")
            wait_for(second, gathered)
            wait_for(second, "ReedTest basket-paused")
            assert_absent(second[1], (woven,))
            rust = session.backend(port, "basket-restart")
            wait_for(host, "Reedwake ready at revision 1")
            for peer in (first, second):
                wait_for(peer, woven)
            committed(world, 2, [0, 0])
            save = read_save(world)
            assert save["state"]["basket"] == "woven"
            assert [p["last"]["action"] for p in save["players"]] == ["gather", "weave"]
            assert_no_skipped_saves(host[1])
            for peer in (first, second, host):
                stop(peer[0])

            host, address = session.server(2, port, name="basket-return")
            kicker = session.client(address, "basket-kicker", "basket-kick")
            wait_for(kicker, woven)
            wait_for(kicker, "ReedTest kick-finished")
            committed(world, 3, [1, 0])
            assert read_save(world)["players"][0]["last"]["action"] == "kick"
            assert read_save(world)["state"]["basket"] == "woven"
            assert_absent(host[1], ("ReedBasket seeds",))
            assert_no_skipped_saves(host[1])
            for peer in (kicker, host):
                stop(peer[0])

            # Start each attempt with the physical ball back at spawn.
            host, address = session.server(3, port, name="basket-wide")
            miss = session.client(address, "basket-miss", "basket-miss")
            wait_for(miss, "ReedTest toss-finished")
            committed(world, 5, [2, 0])
            assert read_save(world)["state"]["basket"] == "woven"
            assert_absent(host[1], ("ReedBasket seeds",))
            assert_no_skipped_saves(host[1])
            for peer in (miss, host):
                stop(peer[0])

            scored = "ReedTest basket=EReedBasketStage::Scored"
            host, address = session.server(5, port, name="basket-shot")
            watcher = session.client(address, "basket-watcher", "basket-watch")
            wait_for(watcher, woven)
            shooter = session.client(address, "basket-shooter", "basket-toss")
            for peer in (host, watcher, shooter):
                wait_for(peer, "ReedBasket seeds")
            for peer in (watcher, shooter):
                wait_for(peer, scored)
            committed(world, 8, [2, 2])
            save = read_save(world)
            assert save["state"]["basket"] == "scored"
            assert save["players"][1]["last"]["action"] == "score"
            assert_no_skipped_saves(host[1])
            for peer in (shooter, watcher, host, rust):
                stop(peer[0])

            # A second goal still scatters seeds. Only retrieve and throw advance the revision.
            session.backend(port, "basket-reload")
            host, address = session.server(8, port, name="basket-replay")
            replay = session.client(address, "basket-repeat", "basket-toss")
            wait_for(replay, scored)
            wait_for(replay, "ReedBasket seeds")
            wait_for(replay, "ReedTest toss-finished")
            committed(world, 10, [2, 2])
            assert read_save(world)["state"]["basket"] == "scored"
            assert_no_skipped_saves(host[1])

            solo = session.unreal("basket-offline", "/Engine/Maps/Entry", "-game",
                                  "-KinweaveOffline", "-ReedTest=basket-solo")
            wait_for(solo, gathered)
            wait_for(solo, woven)
            wait_for(solo, scored)
            assert read_save(world)["revision"] == 10
            assert_absent(solo[1], ("Reedwake ready at", "Reconnecting to"))


def test_wyrm_call():
    """Two clients see one accepted call. A rider who walks away stays on foot."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(name="wyrm-call-rust")
            port = read_rust_port(rust)
            host, address = session.server(0, port, name="wyrm-call-server")
            watcher = session.client(address, "wyrm-watcher", "call-watch")
            rider = session.client(address, "wyrm-caller", "call-ride")
            for peer in (watcher, rider):
                wait_for(peer, "ReedTest incoming wyrm=2")
            wait_for(rider, "ReedTest horn-mounted p2 wyrm=2")
            wait_for(rider, "ReedTest horn-dismounted p2")

            # Count after dismount to catch both a rapid repeat and a call from the saddle.
            for peer in (watcher, rider):
                wait_for_count(peer, "ReedTest horn p2", 1)
            wait_for_count(host, "ReedTest pickup p2 wyrm=2", 1)
            assert_absent(host[1], ("ReedTest pickup p1",))
            assert_no_skipped_saves(host[1])
            for peer in (rider, watcher, host):
                stop(peer[0])

            host, address = session.server(0, port, name="wyrm-walk-server")
            walker = session.client(address, "wyrm-walker", "call-walk")
            wait_for(walker, "ReedTest horn p1")
            wait_for(walker, "ReedTest incoming wyrm=1")
            wait_for(walker, "ReedTest horn-left p1")
            assert_absent(host[1], ("ReedTest pickup p1",))
            assert_no_skipped_saves(host[1])

        save = read_save(world)
        assert save is None or save["revision"] == 0, "Calling a wyrm changed the Rust world"


def readings(text, label):
    """Every `ReedTest <label> [word] key=value ...` line as (word, {key: number})."""
    found = []
    for line in re.findall(rf"ReedTest {re.escape(label)}(?![\w-])((?: \S+)*)", text):
        words = line.split()
        name = words[0] if words and "=" not in words[0] else ""
        values = {}
        for word in words:
            key, equals, value = word.partition("=")
            if equals and re.fullmatch(r"-?\d+(\.\d+)?", value):
                values[key] = float(value)
        found.append((name, values))
    return found


class Checks:
    """Prints each measurement and reports every failed one together at the end."""

    def __init__(self):
        self.failed = []

    def that(self, passed, message):
        print("  ok  " if passed else "  FAIL", message, flush=True)
        if not passed:
            self.failed.append(message)

    def finish(self):
        assert not self.failed, "Failed checks:\n  " + "\n  ".join(self.failed)


def assert_revision_zero(world, during):
    save = read_save(world)
    assert save is None or save["revision"] == 0, (
        f"Expected no durable Rust writes during {during}, got revision {save['revision']}"
    )


def test_locomotion_feel():
    """Facing, aim, planted feet, predicted sprint and jump arc under 120 ms of lag, with a second client watching."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="feel-rust-0")
            host, address = session.server(
                0, read_rust_port(rust), name="feel-server-0", exec_cmds=LAG_EXEC_CMDS
            )
            runner = session.client(address, "feel-runner", "feel-run", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            watcher = session.client(address, "feel-watcher", "feel-watch", exec_cmds=LAG_EXEC_CMDS, timeout=60)
            for peer in (host, runner, watcher):
                wait_for(peer, "PktLag set to 120", timeout=30)
            wait_for(runner, "ReedTest feel-done", timeout=90)
            wait_for(watcher, "ReedTest feel-seen-soles", timeout=20)
            assert_no_skipped_saves(host[1])
            text = runner[1].read_text(errors="replace")
            seen = watcher[1].read_text(errors="replace")

    def only(source, label):
        found = readings(source, label)
        assert len(found) == 1, f"Expected one {label} reading, got {found}"
        return found[0][1]

    check = Checks()
    orbit = only(text, "feel-orbit")
    check.that(orbit["body-turned"] <= 1 and orbit["moved"] <= 2,
               f"standing under a full camera orbit turned the body {orbit['body-turned']} deg, moved {orbit['moved']} cm")

    runs = dict(readings(text, "feel-run"))
    carries = dict(readings(text, "feel-carry"))
    for name, offset in (("right", 90), ("back", 180), ("left", 90), ("ahead", 0)):
        run, carry = runs[name], carries[name]
        check.that(abs(run["camera-to-travel"] - offset) <= 10 and run["speed"] >= 400,
                   f"hands free {name}: travel {run['camera-to-travel']} deg from the camera at {run['speed']} cm/s")
        check.that(run["body-to-travel"] <= 15, f"hands free {name}: body {run['body-to-travel']} deg from travel")
        check.that(carry["held"] == 1 and abs(carry["camera-to-travel"] - offset) <= 10 and carry["speed"] >= 400,
                   f"carrying {name}: travel {carry['camera-to-travel']} deg from the camera at {carry['speed']} cm/s")
        check.that(carry["body-to-camera"] <= 15, f"carrying {name}: body {carry['body-to-camera']} deg from the camera")

    # The body has to be well away from the camera, or body aim and camera aim would look alike.
    for action in ("kick", "throw"):
        shot = only(text, f"feel-{action}")
        check.that(shot["body-to-camera"] >= 60, f"{action}: body {shot['body-to-camera']} deg from the camera at input")
        check.that(shot["ball-to-camera"] <= 10, f"{action}: ball left {shot['ball-to-camera']} deg from the camera")

    # A foot fixed to the body would slide at the walking speed of 460 cm/s. Allow a tenth of that,
    # and less than a third of the 32 cm boot over one stance, so no slide shows as a skate.
    soles = only(text, "feel-soles")
    check.that(soles["speed"] >= 440 and soles["stances"] >= 6 and soles["planted-time"] >= 0.6,
               f"steady walk at {soles['speed']} cm/s, {soles['stances']:.0f} stances, {soles['planted-time']} s planted")
    check.that(0 <= soles["planted-speed"] <= 46, f"planted sole slides at {soles['planted-speed']} cm/s")
    check.that(soles["worst-drift"] <= 10, f"worst stance drifts {soles['worst-drift']} cm")

    sprint = only(text, "feel-sprint")
    corrections = only(text, "feel-corrections")
    check.that(sprint["peak"] > 600, f"sprint reached {sprint['peak']} cm/s")
    check.that(corrections["during-sprint"] <= 1,
               f"{corrections['during-sprint']:.0f} corrections over {sprint['toggles']:.0f} sprint toggles")
    server = only(seen, "feel-seen")
    check.that(server["sprint-starts"] >= sprint["toggles"] // 2 - 1,
               f"server reported {server['sprint-starts']:.0f} sprint starts to the watcher")
    check.that(server["peak"] > 600, f"watcher saw a sprint of {server['peak']} cm/s")
    check.that(server["samples"] >= 60 and server["body-to-travel"] <= 15,
               f"watcher saw the body {server['body-to-travel']} deg from travel over {server['samples']:.0f} frames")

    for name, jump in readings(text, "feel-jump"):
        check.that(85 <= jump["apex"] <= 115, f"{name} jump apex {jump['apex']} cm")
        check.that(0.4 <= jump["air"] < 0.8, f"{name} jump lasted {jump['air']} s")
    assert len(readings(text, "feel-jump")) == 2
    # The same limits as on the runner's own screen, although updates reach the watcher unevenly.
    seen_soles = only(seen, "feel-seen-soles")
    check.that(seen_soles["stances"] >= 6, f"watcher saw {seen_soles['stances']:.0f} stances")
    check.that(0 <= seen_soles["planted-speed"] <= 46,
               f"watcher saw a planted sole slide at {seen_soles['planted-speed']} cm/s")
    check.that(seen_soles["worst-drift"] <= 10, f"watcher's worst stance drifts {seen_soles['worst-drift']} cm")
    check.finish()
    print("Reedwake locomotion feel smoke test passed", flush=True)


def test_camera_zoom():
    """Zoom limits, a separate distance for riding and the wheel with the menu open."""
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            rust = session.backend(0, name="zoom-rust-0")
            host, address = session.server(0, read_rust_port(rust), name="zoom-server-0")
            client = session.client(address, "zoom-client", "zoom")
            wait_for(client, "ReedTest zoom-done", timeout=90)
            assert_no_skipped_saves(host[1])
            seen = dict(readings(client[1].read_text(errors="replace"), "zoom"))

    check = Checks()
    foot, ride = 180 * 1.15**3, 1100 / 1.15**2
    for name, distance, riding in (
        ("foot-in", 180, 0), ("foot-out", 800, 0), ("foot-chosen", foot, 0),
        ("ride-first", 640, 1), ("ride-in", 420, 1), ("ride-out", 1100, 1), ("ride-chosen", ride, 1),
        ("foot-again", foot, 0), ("ride-again", ride, 1), ("foot-last", foot, 0),
    ):
        got = seen[name]
        target = got["mounted" if riding else "foot"]
        check.that(got["riding"] == riding and abs(target - distance) <= 1 and abs(got["arm"] - distance) <= 3,
                   f"{name}: target {target}, arm {got['arm']}, expected {distance:.1f}, riding {got['riding']:.0f}")
    for name in ("ride-first", "ride-in", "ride-out", "ride-chosen"):
        check.that(abs(seen[name]["foot"] - foot) <= 1, f"{name}: foot distance kept at {seen[name]['foot']}")
    check.that(abs(seen["foot-again"]["mounted"] - ride) <= 1, f"on foot: ride distance kept at {seen['foot-again']['mounted']}")
    # The arm only matters if it moves the camera.
    travel = seen["foot-out"]["camera"] - seen["foot-in"]["camera"]
    check.that(travel >= 500, f"camera moved {travel:.0f} cm between the foot limits")

    before, menu, after = (seen[f"wheel-{name}"] for name in ("before", "menu", "after"))
    check.that(before["menu"] == 0 and before["foot"] < foot * 0.95,
               f"one wheel notch moved the target from {foot:.1f} to {before['foot']}")
    check.that(menu["menu"] == 1 and menu["foot"] == before["foot"] and abs(menu["arm"] - before["arm"]) <= 1,
               f"with the menu open ({menu['menu']:.0f}) the wheel left it at {menu['foot']}")
    check.that(after["menu"] == 0 and after["foot"] < menu["foot"] * 0.95,
               f"with the menu closed again the wheel moved it to {after['foot']}")
    check.finish()
    print("Reedwake camera zoom smoke test passed", flush=True)


def heard_notes(text, slot, kind):
    return [int(d) for d in re.findall(rf"ReedTest note-heard p{slot} kind={kind} degree=(\d+)", text)]


def pressed_notes(text, slot):
    return [int(d) for d in re.findall(rf"ReedTest jam-press p{slot} degree=(\d+)", text)]


def test_jam():
    """Drum and flute between two clients, what they refuse, lost packets and split-screen."""
    check = Checks()
    drum_tune = [1 if beat % 3 == 2 else 0 for beat in range(28)]
    flute_tune = list(range(10))

    def start(session, prefix, action, exec_cmds=()):
        rust = session.backend(0, name=f"{prefix}-rust-0")
        host, address = session.server(0, read_rust_port(rust), name=f"{prefix}-server-0", exec_cmds=exec_cmds)
        first = session.client(address, f"{prefix}-first", action, exec_cmds=exec_cmds, timeout=60)
        second = session.client(address, f"{prefix}-second", action, exec_cmds=exec_cmds, timeout=60)
        for peer in (first, second):
            wait_for(peer, "ReedTest instrument-held p1 kind=drum", timeout=30)
            wait_for(peer, "ReedTest instrument-held p2 kind=flute", timeout=30)
        return host, first, second

    def check_camp(name, text, slot):
        before = dict(readings(text, f"jam-before p{slot}"))[""]
        check.that(before["vigor"] == 1 and before["morale"] == 0,
                   f"{name}: vigor scale {before['vigor']} before any music")
        assert text.index(f"jam-before p{slot}") < text.index("note-heard"), f"{name}: music before the baseline"
        playing, silence = text.split(f"ReedTest jam-silence p{slot}", 1)
        check.that("ReedTest pip-drum" in playing, f"{name}: Pip drums while the music plays")
        check.that("ReedTest moss-answer" not in playing, f"{name}: Moss waits for a pause")
        check.that("ReedTest moss-answer" in silence, f"{name}: Moss answers the silence")
        check.that("ReedTest morale=0.25" in text, f"{name}: morale crossed 0.25")

    # Phase A: the whole session, then everything an instrument should prevent.
    with tempfile.TemporaryDirectory() as directory:
        world = Path(directory)
        with Session(world) as session:
            host, first, second = start(session, "jam", "jam-play")
            wait_for(first, "ReedTest jam-forge-ready", timeout=50)
            before_forgery = len(heard_notes(second[1].read_text(errors="replace"), 1, "drum"))
            wait_for(first, "ReedTest jam-forge-done", timeout=10)
            time.sleep(0.5)
            forged = len(heard_notes(second[1].read_text(errors="replace"), 1, "drum")) - before_forgery
            wait_for(first, "ReedTest jam-save-check", timeout=60)
            assert_revision_zero(world, "the jam")
            assert_no_skipped_saves(host[1])
            print("Save still at revision 0", flush=True)
            wait_for(first, "ReedTest jam-allowed-ball", timeout=30)
            wait_for(second, "ReedTest jam-leave-hold", timeout=40)
            time.sleep(1.0)
            seen_before = len(first[1].read_text(errors="replace"))
            stop(second[0])
            wait_for(host, "UNetDriver::RemoveClientConnection")
            time.sleep(2.5)
            one, two = (peer[1].read_text(errors="replace") for peer in (first, second))
            assert_no_skipped_saves(host[1])
            # The same ball that was refused can be held now, and that does reach Rust.
            save = wait_for_revision(world, 1)
            assert save["revision"] == 1, f"One retrieve reached revision {save['revision']}"

    played = one.split("ReedTest jam-burst-begin", 1)[0]
    check.that(pressed_notes(one, 1) == drum_tune and heard_notes(played, 1, "drum") == drum_tune,
               f"p1 heard its own {len(drum_tune)} drum notes once each: {heard_notes(played, 1, 'drum')}")
    check.that(heard_notes(two, 1, "drum")[:len(drum_tune)] == drum_tune,
               f"p2 heard the same drum notes: {heard_notes(two, 1, 'drum')[:len(drum_tune)]}")
    before_long = two.split("ReedTest jam-long-note", 1)[0]
    check.that(pressed_notes(before_long, 2) == flute_tune and heard_notes(before_long, 2, "flute") == flute_tune,
               f"p2 heard its own flute notes once each: {heard_notes(before_long, 2, 'flute')}")
    check.that(heard_notes(one, 2, "flute")[:10] == flute_tune,
               f"p1 heard the same flute notes: {heard_notes(one, 2, 'flute')[:10]}")
    check_camp("p1", one, 1)
    check_camp("p2", two, 2)

    burst = len(heard_notes(one.split("jam-burst-begin", 1)[1].split("jam-burst-end", 1)[0], 1, "drum"))
    check.that(1 <= burst <= 5, f"20 presses in one frame sounded {burst} notes")
    roll = len(heard_notes(one.split("jam-roll-begin", 1)[1].split("jam-roll-end", 1)[0], 1, "drum"))
    # A held-down rate of 12 per second over 1.5 s, plus a short burst.
    check.that(12 <= roll <= 24, f"pressing every frame for 1.5 s sounded {roll} notes")
    own = len(heard_notes(one, 1, "drum"))
    # Unreal relays two unreliable multicasts per net update, so part of a one-frame burst may be missing.
    check.that(own - burst + 1 <= before_forgery <= own, f"p2 heard {before_forgery} of the {own} notes p1 was allowed")
    # The server allows 12 a second and a burst of 5.
    check.that(8 <= forged <= 20, f"about 120 forged server calls in a second relayed {forged} notes")
    check.that(9 not in heard_notes(one + two, 1, "drum"), "a forged drum degree of 9 was dropped")

    for name, text in (("p1", one), ("p2", two)):
        # The first ten spans are the tune. The next is the note held for two seconds.
        spans = [values for _, values in readings(text, f"jam-span {name}")]
        held = spans[10]["seconds"] if len(spans) > 10 else -1
        # Without a release message the partner would only fall silent a second later.
        check.that(1.7 <= held <= 2.4, f"{name}: a flute note held for 2 s sounded for {held} s")
        longest = max(span["seconds"] for span in spans[:10])
        check.that(longest <= 1.0, f"{name}: notes held for 0.6 s sounded for at most {longest} s")

    for name, text, slot in (("ball", one, 1), ("mat", one, 1), ("horn", one, 1), ("mount", two, 2)):
        refused = dict(readings(text, f"jam-refused-{name} p{slot}"))[""]
        allowed = dict(readings(text, f"jam-allowed-{name} p{slot}"))[""]
        check.that(refused["worked"] == 0 and refused["instrument"] == 1,
                   f"{name} refused with an instrument in hand: {refused}")
        check.that(allowed["worked"] == 1 and allowed["instrument"] == 0,
                   f"{name} allowed at the same spot with empty hands: {allowed}")
    check.that("ReedTest horn p1" not in one.split("jam-refused-horn", 1)[0], "no horn call was heard while holding the drum")
    returned = dict(readings(two, "jam-returned"))[""]
    check.that(returned["holding"] == 0 and returned["flute-held"] == 0 and returned["from-spawn"] <= 120,
               f"returning to the clearing leaves the flute: {returned}")
    check.that(returned["flute-from-drop"] <= 100, f"the flute stayed {returned['flute-from-drop']} cm from where p2 left")

    left = [values for _, values in readings(one[seen_before:], "jam-span p1")]
    check.that(len(left) == 1 and left[0]["held"] == 0 and left[0]["after-holder"] <= 0.5,
               f"the flute fell silent when its player left: {left}")

    # Phase B: a tenth of all packets lost. A lost release must not leave a note sounding.
    # Phase C, alongside it: one process with two local players. A shared world must not double a note.
    with tempfile.TemporaryDirectory() as directory, tempfile.TemporaryDirectory() as split_directory:
        world, split_world = Path(directory), Path(split_directory)
        with Session(split_world) as local, Session(world) as session:
            rust = local.backend(0, name="jam-split-rust-0")
            split = local.unreal(
                "jam-split", "/Engine/Maps/Entry", "-game", "-KinweaveSplitScreen",
                f"-KinweavePort={read_rust_port(rust)}", "-ReedTest=jam-split",
            )
            loss = ("NetEmulation.PktLoss 10",)
            host, first, second = start(session, "jam-loss", "jam-loss", exec_cmds=loss)
            for peer in (host, first, second):
                wait_for(peer, "PktLoss set to 10", timeout=10)
            for peer in (first, second):
                wait_for(peer, "ReedTest jam-quiet", timeout=65)
            for slot in (1, 2):
                wait_for(split, f"ReedTest jam-done p{slot}", timeout=60)
            for log in (host[1], split[1]):
                assert_no_skipped_saves(log)
            one, two = (peer[1].read_text(errors="replace") for peer in (first, second))
            text = split[1].read_text(errors="replace")
        assert_revision_zero(world, "the lossy jam")
        assert_revision_zero(split_world, "the split-screen jam")
    for name, log in (("p1", one), ("p2", two)):
        spans = [values["seconds"] for _, values in readings(log, f"jam-span {name}")]
        quiet = dict(readings(log, f"jam-quiet {name}"))[""]
        check.that(quiet["sounding"] == 0, f"{name}: silent after the last note under packet loss")
        # Held for 0.45 s. A partner who misses the release gives up a second after the last refresh.
        check.that(spans and max(spans) <= 1.85, f"{name}: longest of {len(spans)} notes under loss {max(spans, default=-1)} s")
        print(f"  note {name}: {sum(span > 0.75 for span in spans)} notes outlasted a lost release", flush=True)
    check.that(len(heard_notes(two, 2, "flute")) == 20, "p2 heard all 20 of its own notes under loss")
    check.that(len(heard_notes(one, 2, "flute")) >= 16, f"p1 heard {len(heard_notes(one, 2, 'flute'))} of 20 notes under loss")

    check.that(heard_notes(text, 1, "drum") == drum_tune, f"split-screen drum heard once: {heard_notes(text, 1, 'drum')}")
    check.that(heard_notes(text, 2, "flute") == flute_tune, f"split-screen flute heard once: {heard_notes(text, 2, 'flute')}")
    check_camp("split-screen", text, 1)
    check.finish()
    print("Reedwake jam smoke test passed", flush=True)


def test_dual_render():
    """Verify both real Slate windows on Vulkan, including the guest scene capture."""
    with Session(None) as session:
        dual = session.unreal(
            "dual-render", "/Engine/Maps/Entry", "-game", "-windowed", "-ResX=1280", "-ResY=720",
            "-KinweaveDualWindow", "-KinweaveOffline", "-ReedCheckViews",
            exec_cmds=("r.GenerateMeshDistanceFields",), render=True,
        )
        fields = wait_for_regex(dual, r'r.GenerateMeshDistanceFields = "([01])"', timeout=180)
        assert fields.group(1) == "1", "Software Lumen needs mesh distance fields"
        for view in ("pip-view", "moss-view"):
            result = wait_for_regex(dual, rf"ReedTest {view} lit=(\d+)/(\d+) saved=1", timeout=90)
            lit, total = map(int, result.groups())
            assert lit > total // 4, f"Dark scene in {logs / (view + '.png')}"


def test_window_close():
    """Close the guest window, then a networked client's window, and check that each player leaves."""
    with tempfile.TemporaryDirectory() as directory, Session(Path(directory)) as session:
        dual = session.unreal(
            "close-guest", "/Engine/Maps/Entry", "-game", "-KinweaveDualWindow", "-KinweaveOffline",
            "-ReedCloseWindow", "-ReedCheckLeave", render=True,
        )
        rust_port = read_rust_port(session.backend(0, name="close-rust"))
        port = free_udp_port()
        host = session.unreal(
            "close-host", "/Engine/Maps/Entry", "-server", f"-port={port}", f"-KinweavePort={rust_port}",
            "-ReedCheckLeave",
        )
        wait_for(host, "Reedwake ready at revision 0", timeout=90)
        client = session.unreal("close-client", f"127.0.0.1:{port}", "-game", "-ReedCloseWindow", render=True)
        assert wait_for_regex(dual, r"ReedTest left (.*)", timeout=180).group(1).strip() == "bodies=1 seats=1"
        assert dual[0].poll() is None, "Closing the guest window ended the game"
        assert wait_for_regex(host, r"ReedTest left (.*)", timeout=180).group(1).strip() == "bodies=0 seats=0"


def test_player_model():
    """The drawn characters' feet stay where the gait plants them. Needs a renderer, since headless runs draw no body."""
    with Session(None) as session:
        dual = session.unreal(
            "player-model", "/Engine/Maps/Entry", "-game", "-KinweaveDualWindow", "-KinweaveOffline",
            "-ReedTest=feel-run", render=True,
        )
        for slot in (1, 2):
            wait_for(dual, f"ReedTest feel-drawn p{slot}", timeout=180)
        text = dual[1].read_text(errors="replace")
    check = Checks()
    for slot in (1, 2):
        feet = dict(readings(text, f"feel-drawn p{slot}"))[""]
        check.that(feet["stances"] >= 6, f"p{slot}: {feet['stances']:.0f} drawn stances")
        check.that(0 <= feet["planted-speed"] <= 46, f"p{slot}: planted foot slides at {feet['planted-speed']} cm/s")
        check.that(feet["worst-drift"] <= 10, f"p{slot}: worst stance drifts {feet['worst-drift']} cm")
        check.that(0.9 <= feet["head-scale"] <= 1.1, f"p{slot}: head drawn at {feet['head-scale']} of its size")
        check.that(feet["head-travel"] >= 0.5, f"p{slot}: head moves {feet['head-travel']} cm with the walk")
    check.finish()


def test_options():
    """Choose low graphics and quieter music, then read them back in a new process and draw each tab."""
    suffix = f"OptionsCheck{os.getpid()}"
    saved = root / f"game/Saved_{suffix}"
    try:
        for page, label, expected in (
            ("save", "start", "preset=3 fog=1 lumen=1 reflections=1 scale=0 music=1.00 brightness=0.00 mode=2 size=1280x720"),
            ("graphics", "start", "preset=0 fog=0 lumen=0 reflections=0 scale=75 music=0.25 brightness=0.50 mode=2 size=1024x576"),
            ("sound", "start", "preset=0 fog=0 lumen=0 reflections=0 scale=75 music=0.25 brightness=0.50 mode=2 size=1024x576"),
        ):
            with Session(None) as session:
                game = session.unreal(
                    f"options-{page}", "/Engine/Maps/Entry", "-game", "-KinweaveDualWindow", "-KinweaveOffline",
                    "-ReedCheckViews", f"-ReedMenu={page}", f"-saveddirsuffix={suffix}", render=True,
                )
                result = wait_for_regex(game, rf"ReedTest options {label} ([^\r\n]+)", timeout=180)
                assert result.group(1).strip() == expected, f"{page}: {result.group(1)}"
                for view in ("pip-view", "moss-view"):
                    result = wait_for_regex(game, rf"ReedTest {view} lit=(\d+)/(\d+) saved=1", timeout=90)
                    lit, total = map(int, result.groups())
                    assert lit > total // 4, f"Dark {view} with the {page} options"
                    shutil.copy(saved / "ReedTest" / f"{view}.png", logs / f"options-{page}-{view}.png")
    finally:
        shutil.rmtree(saved, ignore_errors=True)


def test_wind_audio():
    """Capture a real flight through SDL3 without using the desktop speakers."""
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / "wind.raw"
        with Session(None) as session:
            rider = session.unreal(
                "wind-audio", "/Engine/Maps/Entry", "-game", "-windowed", "-ResX=960", "-ResY=540",
                "-KinweaveOffline", "-ReedTest=windriding", render=True, audio_file=output,
            )
            wait_for(rider, "SDL disk i/o audio driver", timeout=180)
            channels = int(wait_for_regex(rider, r"Output buffers initialized: .*Channels=(\d+)").group(1))
            rate = int(wait_for_regex(rider, r"Sample Rate:\s+(\d+)").group(1))
            for marker in ("wyrm-launched", "wyrm-thermal-lift", "wyrm-dismounted"):
                wait_for(rider, f"ReedTest {marker}", timeout=60)

        # Linux SDL3 writes interleaved float32. Compare successive increments with
        # signal energy to distinguish the reed rustle from the deeper ridge wind.
        brightness = []
        with output.open("rb") as stream:
            while block := stream.read(rate * channels * 4):
                samples = array("f", block)[::channels]
                if len(samples) < rate:
                    break
                assert max(map(abs, samples)) < 1, "Clipped wind mix"
                energy = sum(x * x for x in samples)
                if energy / rate > 1e-6:
                    brightness.append(sum((a - b) ** 2 for a, b in zip(samples, samples[1:])) / energy)
        assert len(brightness) >= 6, "Missing or silent wind mix"
        lowest = brightness.index(min(brightness))
        assert 0 < lowest < len(brightness) - 1
        assert min(max(brightness[:lowest]), max(brightness[lowest + 1:])) > 3 * brightness[lowest], (
            "Expected the meadow rustle to give way to low wind, then return after descent"
        )


def main():
    suites = {
        "persistence": test_persistence,
        "split": test_split_screen,
        "dual": test_dual_window,
        "latency": test_latency_contest,
        "pip_tap": test_pip_tap,
        "clearing_m3": test_clearing_m3,
        "current_m4": test_current_m4,
        "windriding": test_windriding,
        "locomotion_m6": test_locomotion_m6,
        "basket_m7": test_basket_m7,
        "wyrm_call": test_wyrm_call,
        "locomotion_feel": test_locomotion_feel,
        "camera_zoom": test_camera_zoom,
        "jam": test_jam,
    }
    requested = sys.argv[1:] or list(suites)
    # Opt in separately on hosts with a Vulkan-capable GPU.
    suites["dual_render"] = test_dual_render
    suites["wind_audio"] = test_wind_audio
    suites["options"] = test_options
    suites["player_model"] = test_player_model
    suites["window_close"] = test_window_close
    unknown = [name for name in requested if name not in suites]
    if unknown:
        raise SystemExit(
            f"Unknown suite(s): {', '.join(unknown)}. Choose from: {', '.join(suites)}"
        )
    for name in requested:
        print(f"=== Running suite: {name} ===", flush=True)
        suites[name]()
        print(f"=== Suite passed: {name} ===", flush=True)
    print("Reedwake Unreal verification passed", flush=True)


if __name__ == "__main__":
    main()
