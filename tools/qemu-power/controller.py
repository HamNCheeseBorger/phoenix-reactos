#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the Phase 3S diskless VM regression. Never use with a production VM."""
import argparse
import json
import os
from pathlib import Path
import socket
import time


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def run(path, cycles=0):
    root = Path(path)
    info = root.stat()
    require(info.st_uid == os.getuid() and not info.st_mode & 0o077,
            "Use an owner-only test directory")
    require(root.name.startswith("new"), "Expected a new test VM")
    log = root / "serial.log"
    offset = 0

    def wait(marker, timeout=35):
        nonlocal offset
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            data = log.read_bytes().replace(b"\r", b"")
            target = (marker + "\n").encode("ascii")
            start = data.find(target, offset)
            if start >= 0:
                print(marker, flush=True)
                offset = start + len(target)
                return
            time.sleep(.05)
        raise TimeoutError(marker)

    with socket.socket(socket.AF_UNIX) as port, socket.socket(socket.AF_UNIX) as qmp:
        # Let the boot helper finish typing before taking the QMP connection.
        wait("PHXVM LISTEN", 240)
        for stream, name in [(qmp, "qmp.sock"), (port, "pm.sock")]:
            stream.settimeout(6)
            stream.connect(str(root / name))
        events = []
        with qmp.makefile("rwb") as conn:
            require("QMP" in json.loads(conn.readline()), "Missing QMP greeting")

            def call(op):
                conn.write((json.dumps({"execute": op}) + "\n").encode("ascii"))
                conn.flush()
                while True:
                    answer = json.loads(conn.readline())
                    if "event" in answer:
                        events.append(answer["event"])
                        continue
                    require("return" in answer, str(answer))
                    return answer["return"]

            def state(value, event=None):
                reply = call("query-status")
                require(reply["status"] == value and reply["running"] == (value == "running"),
                        str(reply))
                if event:
                    require(event in events, "Missing " + event)
                print("QMP", event or "INITIAL", value, flush=True)

            def send(command):
                port.sendall(command.encode("ascii"))
                wait("PHXVM ACK " + command + " 00000000", 8)

            call("qmp_capabilities")
            require(call("query-name")["name"] == "PhoenixReactOS-Phase3S-" + root.name,
                    "Unexpected guest")
            state("running")
            send("H")
            # Standalone mode runs on a timer with any guest application.
            # Regression mode also waits for receipt by the test windows.
            for n in range(1, (cycles or 2) + 1):
                cycle = str(n)
                if cycles:
                    time.sleep(5)
                else:
                    wait("PHXAPP READY " + cycle)
                try:
                    send("S")
                    if cycles:
                        time.sleep(2)
                    else:
                        wait("PHXAPP SUSPEND " + cycle)
                    events.clear()
                    try:
                        call("stop")
                        state("paused", "STOP")
                        time.sleep(1)
                    finally:
                        call("cont")
                    state("running", "RESUME")
                except Exception:
                    # Clear pending preparation without inventing a wake.
                    port.sendall(b"C")
                    raise
                send("R")
                if not cycles:
                    wait("PHXAPP RESUME " + cycle)
            if cycles:
                time.sleep(2)
            else:
                wait("PHXAPP DETACH")
            port.sendall(b"X")
            wait("PHXVM END 00000000")
            if not cycles:
                wait("PHXVM UNLOADED")
                wait("PHXAPP COMPLETE")
            print("PASS", cycles or 2, "verified QMP pause/resume cycles", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", help="private QEMU directory")
    parser.add_argument("--cycles", type=int, choices=range(1, 11),
                        help="timed VM cycles independent of the regression app")
    args = parser.parse_args()
    run(args.directory, args.cycles)
