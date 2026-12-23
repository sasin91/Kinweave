"""Loopback smoke test using an uncooked Unreal server, two clients and a disposable Rust world."""
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[1]
editor = Path(os.environ.get("UE_ROOT", "/opt/unreal-engine")) / "Engine/Binaries/Linux/UnrealEditor"
project = root / "game/Kinweave.uproject"
logs = root / "game/Saved/ReedTest"
logs.mkdir(parents=True, exist_ok=True)
children = []


def launch(name, command, **options):
    log = logs / f"{name}.log"
    with log.open("wb") as out:
        process = subprocess.Popen(command, stdout=out, stderr=subprocess.STDOUT, **options)
    children.append(process)
    return process, log


def stop(process):
    if process.poll() is None:
        process.send_signal(signal.SIGINT)
        try:
            process.wait(12)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            print(f"Forced exit after shutdown timeout (PID {process.pid})", flush=True)


def wait_for(child, message, timeout=40):
    process, log = child
    deadline = time.monotonic() + timeout
    while process.poll() is None and time.monotonic() < deadline:
        if message in log.read_text(errors="replace"):
            print(log.stem, message, flush=True)
            return
        time.sleep(.15)
    raise RuntimeError(f"Missing {message} in {log}, exit code {process.poll()}")


def unreal(name, *args):
    return launch(name, [editor, project, *args, "-nullrhi", "-nosound", "-unattended", "-nosplash",
                         "-NoShaderCompile", "-NoP4", "-stdout", "-FullStdOutLogOutput", "-NoLiveCoding",
                         "-MULTIHOME=127.0.0.1", "-ExecCmds=t.MaxFPS 60", f"-abslog={logs}/{name}-engine.log"])


def server(revision):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    host = unreal(f"server-{revision}", "/Engine/Maps/Entry", "-server", f"-port={port}", f"-KinweavePort={rust_port}")
    wait_for(host, f"Reedwake ready at revision {revision}", 90)
    return host, f"127.0.0.1:{port}"


def client(name, action):
    peer = unreal(name, address, "-game", f"-ReedTest={action}")
    wait_for(peer, "ReedTest holder=0")
    return peer


def backend(port):
    child = launch(f"rust-{port}", [root / "web/target/debug/clearing"], cwd=world,
                   env={**os.environ, "KINWEAVE_PORT": str(port), "KINWEAVE_DATA": str(world)})
    wait_for(child, "listening ")
    return child


def committed(revision, bonds):
    file = world / "reedwake-v1.json"
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if file.exists():
            save = json.loads(file.read_text())
            if save["revision"] == revision and [c["bond"] for c in save["state"]["creatures"]] == bonds:
                print("Committed", revision, "bonds", bonds, flush=True)
                return
        time.sleep(.1)
    raise RuntimeError(f"Expected revision {revision} with bonds {bonds}")


with tempfile.TemporaryDirectory() as directory:
    world = Path(directory)
    try:
        rust = backend(0)
        rust_port = rust[1].read_text().splitlines()[0].split(":")[-1]
        host, address = server(0)
        first = client("first", "watch")
        second = client("second", "hold")
        for peer in (first, second):
            wait_for(peer, "ReedTest holder=2")
            wait_for(peer, "ReedTest p2 inspect")
        committed(1, [0, 1])
        stop(rust[0])
        rust = backend(rust_port)
        wait_for(host, "Reedwake ready at revision 1")
        # A Rust restart must leave the Unreal server's possession intact.
        assert first[1].read_text(errors="replace").count("ReedTest holder=0") == 1
        stop(second[0])
        wait_for(host, "UNetDriver::RemoveClientConnection")
        second = client("rejoin", "kick")
        assert first[1].read_text(errors="replace").count("ReedTest holder=0") == 2
        for peer in (first, second):
            wait_for(peer, "ReedTest p2 chase")
            wait_for(peer, "ReedTest ball moved")
        committed(2, [0, 2])
        for peer in (first, second, host):
            stop(peer[0])

        host, address = server(2)
        first = client("thrower", "throw")
        second = client("catcher", "watch")
        for peer in (first, second):
            wait_for(peer, "ReedTest holder=1")
            wait_for(peer, "ReedTest p1 nudge")
            wait_for(peer, "ReedTest p1 chase")
            wait_for(peer, "ReedTest ball moved")
        committed(4, [2, 2])
        print("Reedwake network smoke test passed")
    finally:
        for process in reversed(children):
            stop(process)
