#!/usr/bin/env python3
"""Interactive reload regression test. Run under a display, e.g. xvfb-run -a make check-hot."""
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent


def wait_for(process, log, text, count=1, timeout=20):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        output = log.read_text(errors="replace")
        if output.count(text) >= count:
            return
        if process.poll() is not None:
            raise AssertionError(f"preview exited early ({process.returncode}):\n{output}")
        time.sleep(0.05)
    raise AssertionError(f"timed out waiting for {text!r}:\n{output}")


def command(*args):
    return subprocess.run([str(ROOT / "build" / "bin" / "anim_dsl_daemon"), *args],
                          capture_output=True, text=True, timeout=10, check=True)


def exercise(binary, daemon):
    with tempfile.TemporaryDirectory(prefix="mu-anim-hot-") as temp:
        folder = Path(temp)
        script, log = folder / "scene.anim", folder / "preview.log"
        script.write_text("c = circle(1)\nshow(c)\n")
        args = [str(ROOT / "build" / "bin" / binary), str(script), "--daemon" if daemon else "--watch",
                "--width", "320", "--height", "240", "--validate", "1"]
        # stdbuf ensures logs are observable even when redirected to a file.
        with log.open("wb") as out:
            process = subprocess.Popen(["stdbuf", "-oL", "-eL", *args], cwd=ROOT,
                                       stdout=out, stderr=subprocess.STDOUT,
                                       start_new_session=True)
            try:
                wait_for(process, log, "Daemon running" if daemon else "Hot reload:")
                script.write_text("c = circle(2)\nshow(c)\n")
                wait_for(process, log, "hot reloaded", 1)
                script.write_text("invalid @@@\n")
                wait_for(process, log, "hot reload failed", 1)
                script.write_text("a = dot()\nstyle(a, colour: RED)\n")
                wait_for(process, log, "hot reload failed", 2)
                replacement = folder / "replacement"
                replacement.write_text(
                    "component Marker(r = 1) { return circle(r) }\n"
                    "c = Marker(r: 1)\n"
                    "orb = sphere(radius: 0.2, u_steps: 8, v_steps: 8)\n"
                    "f = dot(r: 0.1)\n"
                    "f.pos := c.center + UP\n"
                    "p = particle_system(count: 4)\n"
                    "items = [c, f]\n"
                    "show(p)\n"
                    "style(items, stroke: GOLD, stroke_width: 2)\n"
                    "show(items)\n"
                    "cue start\n"
                    "unbind(f, \"pos\")\n"
                    "f.pos := c.center + DOWN\n"
                    "keyframes(c, rate: linear) { at(0s) { pos: (0,0) } at(1s, rate: smooth) { pos: (1,0) } }\n")
                replacement.replace(script)
                wait_for(process, log, "hot reloaded", 2)
                os.kill(process.pid, signal.SIGUSR1)
                wait_for(process, log, "hot reloaded", 3)
                if daemon:
                    assert command("--reload").stdout == "OK\n"
                    wait_for(process, log, "hot reloaded", 4)
                    assert command("--quit").stdout == "OK\n"
                    assert process.wait(timeout=10) == 0
                assert "Validation Error" not in log.read_text(errors="replace")
                print(binary + ": save, error recovery, atomic save and signal OK")
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGTERM)
                    process.wait(timeout=10)


if __name__ == "__main__":
    exercise("anim_dsl_hot", False)
    exercise("anim_dsl_daemon", True)
    print("daemon reload and quit OK")
