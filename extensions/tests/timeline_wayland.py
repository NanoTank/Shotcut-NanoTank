#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the Timeline benchmark in an isolated virtual KWin session."""

import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys

from workspace import Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("runner_args", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    runner_args = args.runner_args
    if runner_args[:1] == ["--"]:
        runner_args = runner_args[1:]
    if not runner_args:
        parser.error("pass the benchmark arguments after --")
    workspace = Workspace("timeline", "virtual-kwin", report_files=("compositor.log", "case-status.txt"))
    try:
        runtime = workspace.path / "runtime"
        runtime.mkdir(mode=0o700)
        status = workspace.path / "case-status.txt"
        session = workspace.path / "run-benchmark"
        runner = Path(__file__).with_name("timeline_phase1.py")
        command = [sys.executable, "-B", str(runner), *runner_args, "--platform", "wayland"]
        session.write_text("#!/bin/sh\n"
                           + shlex.join(command)
                           + "\ncode=$?\nprintf '%s\\n' \"$code\" > "
                           + shlex.quote(str(status)) + "\nexit \"$code\"\n")
        session.chmod(0o700)
        env = os.environ.copy()
        env.pop("DISPLAY", None)
        env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=str(runtime),
                   XDG_CONFIG_HOME=str(workspace.path / "config"),
                   XDG_CACHE_HOME=str(workspace.path / "cache"),
                   XDG_DATA_HOME=str(workspace.path / "data"),
                   XDG_STATE_HOME=str(workspace.path / "state"), WAYLAND_DISPLAY="timeline-probe")
        print(f"Virtual KWin run {workspace.id}", flush=True)
        with (workspace.path / "compositor.log").open("wb") as log:
            process = workspace.run(["dbus-run-session", "--", "kwin_wayland", "--virtual",
                                     "--width", "1280", "--height", "900", "--socket", "timeline-probe",
                                     "--no-lockscreen", "--no-kactivities", "--exit-with-session", str(session)],
                                    env=env, stdout=log, stderr=subprocess.STDOUT, timeout=args.timeout)
        if process.returncode == 0 and status.is_file() and status.read_text().strip() == "0":
            workspace.success()
            return 0
        return 1
    finally:
        workspace.finish()
        print(f"Virtual KWin report {workspace.id}", flush=True)


if __name__ == "__main__":
    sys.exit(main())
