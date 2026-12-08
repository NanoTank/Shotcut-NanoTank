# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Check offline diagnostics with bounded, controlled inputs."""
import argparse
import csv
import hashlib
import json
import os
import subprocess
from pathlib import Path
import sys
import time

from workspace import ROOT, Workspace


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def prepare(work, image, tool):
    offset = work.run([image, "--appimage-offset"], capture_output=True, check=True).stdout.strip().decode()
    runtime = work.path/"runtime"
    work.run(["unsquashfs", "-quiet", "-no-progress", "-processors", "4", "-offset", offset,
              "-d", runtime, image, "usr/bin/bin/ffmpeg", "usr/bin/bin/ffprobe", "usr/bin/lib",
              "usr/bin/share/shotcut/cadence-python"], check=True, timeout=120)
    bundle = runtime/"usr/bin"
    python = bundle/"share/shotcut/cadence-python/bin/python3"
    sys.path.insert(0, str(tool))
    command = [python, "-IB", tool/"measure.py", bundle]
    return python, bundle, command


def media(work, bundle, path, *, variable):
    size = 96*54
    frame_count = 1320 if not variable else 40
    picture = bytes(i % 251 for i in range(size))
    inverse = bytes(255 - v for v in picture)
    # Lossless frames make the intended luma ordering independent of the legacy verdict.
    frames = b"".join(picture if (i // 2) % 2 == 0 else inverse for i in range(frame_count))
    extra = ["-vf", "settb=1/1000,setpts=33*N+12*floor(N/2)", "-enc_time_base", "1/1000"] if variable else []
    codec = ["-c:v", "libx264", "-pix_fmt", "yuv420p", "-video_track_timescale", "1000"] if variable else [
        "-c:v", "ffv1"]
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/"lib"))
    completed = work.run([bundle/"bin/ffmpeg", "-hide_banner", "-loglevel", "error", "-f", "rawvideo",
                          "-video_size", "96x54", "-pixel_format", "gray", "-framerate", "30",
                          "-i", "pipe:0", *extra, "-fps_mode", "passthrough", *codec,
                          "-metadata", "title=PRIVATE_METADATA_SENTINEL", path],
                         input=frames, capture_output=True, env=env, timeout=30)
    require(completed.returncode == 0, "Controlled media encode failed")


def invoke(work, command, source, **settings):
    options = dict(source=str(source), start="0", frames=240, samples=1, period=None)
    options.update(settings)
    result = work.run(command, input=json.dumps(options).encode(), capture_output=True, timeout=90)
    require(not result.stderr, "Worker emitted unexpected stderr")
    require(b"PRIVATE_" not in result.stdout and str(work.path).encode() not in result.stdout,
            "Private fixture label leaked to worker output")
    events = [json.loads(line) for line in result.stdout.splitlines()]
    require(bool(events), "Worker exited without a classified status")
    return result.returncode, events[-1]


def offline(work, python, tool):
    script = """
import errno, socket, sys
sys.path.insert(0, sys.argv[1])
from local_only import restrict_sockets
restrict_sockets(allow_local=False)
for family in (socket.AF_INET, socket.AF_INET6, socket.AF_UNIX):
    try:
        socket.socket(family)
    except OSError as error:
        assert error.errno == errno.EPERM
    else:
        raise AssertionError('Socket allowed')
"""
    work.run([python, "-IB", "-c", script, tool], check=True, timeout=15)


def phase_metrics():
    from phase_statistics import analyze

    def rows(values):
        return [dict(frame=i, luma_difference_normalized=v) for i, v in enumerate(values, 1)]

    stats = analyze(rows([.001, .2, .3, .001, .2, .3, .4] * 25), 7)
    hints = stats["alternating_gap_hints"]
    require(hints and hints[0]["gaps"] == [3, 4], "Alternating spacings were not found")
    require(len(next(p["phases"] for p in stats["phase_comparisons"] if p["period"] == 7)) == 7,
            "Not all phases were compared")
    flat = analyze(rows([0] * 60), None)
    require(not (flat["periodic_hints"] or flat["alternating_gap_hints"]), "Static data suggested cadence")


def gui(work, python, bundle, tool, source):
    script = """
import csv, json, os, sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from window import Window, filedialog, restrict_sockets, tk
restrict_sockets(allow_local=True)
root = tk.Tk()
app = Window(root, Path(sys.argv[2]))
filedialog.askopenfilename = lambda **_: sys.argv[3]
output = Path(sys.argv[4])
app.pick.invoke()
assert app.frames.get() == '240'
app.frames.set('1200')
app.run_button.invoke()

def abort_on_progress():
    assert app.child is not None
    if not app.status.cget('text').startswith('Stichprobe '):
        root.after(5, abort_on_progress)
        return
    app.cancel_button.invoke()
    root.after(30, retry)

def retry():
    if app.child is not None:
        root.after(30, retry)
        return
    assert app.report is None and app.status.cget('text') == 'Analyse abgebrochen.'
    app.start.set('0,5')
    app.frames.set('60')
    app.period.set('2')
    app.run_button.invoke()
    root.after(30, verify)

def verify():
    if app.child is not None:
        root.after(30, verify)
        return
    assert app.report and len(app.table.get_children()) == 59
    assert len({app.chart.itemcget(i, 'fill') for i in app.chart.find_all() if app.chart.type(i) == 'oval'}) == 2
    app.export_buttons[0].invoke()
    assert any(widget.title() == 'Anonymisierter JSON-Bericht' for widget in root.winfo_children()
               if isinstance(widget, tk.Toplevel))
    for extension, button in zip(('json', 'csv'), app.export_buttons[1:]):
        filedialog.asksaveasfilename = lambda **_: str(output / ('report.' + extension))
        button.invoke()
    document = (output / 'report.json').read_text()
    assert 'PRIVATE_' not in document and sys.argv[3] not in document
    assert json.loads(document)['samples'][0]['frames'] == 60
    from window import save_new
    try:
        save_new(Path(sys.argv[3]), lambda stream: stream.write('replacement'))
    except FileExistsError:
        pass
    else:
        raise AssertionError('The selected source could be overwritten')
    with (output / 'report.csv').open() as stream:
        assert len(list(csv.DictReader(stream))) == 59
    root.destroy()

def fail(*_):
    os._exit(3)
root.report_callback_exception = fail
root.after(5, abort_on_progress)
root.mainloop()
"""
    run = work.run([python, "-IB", "-c", script, tool, bundle, source, work.path],
                   capture_output=True, timeout=60)
    if run.returncode:
        require(False, "GUI, export or cancellation check failed")


def launcher(work, tool):
    tmp = work.path/"launcher"
    tmp.mkdir()
    with subprocess.Popen([tool/"start.sh"], env=dict(os.environ, TMPDIR=str(tmp)),
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) as process:
        try:
            deadline = time.monotonic() + 30
            while process.poll() is None and time.monotonic() < deadline:
                if subprocess.run(["xwininfo", "-name", "NanoTank Kadenzdiagnose"], stdout=subprocess.DEVNULL,
                                  stderr=subprocess.DEVNULL, timeout=5).returncode == 0:
                    break
                time.sleep(.2)
            else:
                raise RuntimeError("The delivered launcher did not open the window")
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=10)
    require(not any(tmp.iterdir()), "Launcher left temporary runtime files")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", required=True, type=Path)
    parser.add_argument("--tool", required=True, type=Path)
    parser.add_argument("--gui", action="store_true")
    args = parser.parse_args()
    tool = args.tool.resolve()
    work = Workspace("adaptive-cadence", "offline-diagnostic", report_files={"checks.json"})
    python, bundle, command = prepare(work, args.image.resolve(), tool)
    offline(work, python, tool)

    source = work.path/"PRIVATE_SELECTION_ä.mp4.mkv"
    media(work, bundle, source, variable=False)
    with source.open("rb") as stream:
        before = hashlib.file_digest(stream, "sha256").digest()
    code, event = invoke(work, command, source, frames=1200)
    require(code == 0 and event["event"] == "result", f"1200-frame search failed: {event.get('code')}")
    report = event["report"]
    sample = report["samples"][0]
    require(sample["frames"] == 1200 and len(sample["pairs"]) == 1199, "Native frame count changed")
    first, second = sample["pairs"][:2]
    require(first["frame"] == 1 and first["luma_difference"] == 0 and first["ssim"] == 1
            and first["motion_mean"] < .00001 and second["luma_difference"] > 0
            and second["luma_difference_normalized"] > 0 and second["ssim"] < 1, "Pair metrics disagree with fixture")
    require(sample["statistics"]["periodic_hints"][0]["period"] == 2, "Automatic phase incorrect")

    code, event = invoke(work, command, source, start="1/2", frames=60, samples=3, period=2)
    require(code == 0 and event["event"] == "result", f"Distributed search failed: {event.get('code')}")
    samples = event["report"]["samples"]
    require(len(samples) == 3 and all(s["frames"] == 60 for s in samples), "Incomplete distributed sampling")
    shared = event["report"]["shared_hints"]["periodic_hints"][0]
    require(shared["period"] == 2 and shared["samples_with_hint"] == 3, "Shared cadence evidence did not agree")
    require(all(abs(s["pairs"][0]["pts_seconds"] - 1/30) < .001 for s in samples),
            "Sample timestamps were not reset to a local origin")
    require(event["report"]["stream"]["timing"] == "cfr_compatible_in_samples", "CFR timing indication failed")

    variable = work.path/"vfr.mp4"
    media(work, bundle, variable, variable=True)
    code, event = invoke(work, command, variable, frames=30)
    require(code == 0 and event["report"]["stream"]["timing"] == "vfr_indicated",
            "Native VFR timing indication failed")
    require(abs(event["report"]["samples"][0]["pairs"][1]["pts_seconds"] - .078) < .0001,
            "VFR timestamps were changed")

    blocked = work.path/"PRIVATE_playlist.m3u"
    blocked.write_text("#EXTM3U\n#EXTINF:3,\nhttp://127.0.0.1:8000/PRIVATE_MEDIA.mp4\n")
    code, event = invoke(work, command, blocked)
    require(code != 0 and event == {"event": "error", "code": "unreadable_video"}, "Playlist was not rejected")
    if args.gui:
        gui(work, python, bundle, tool, source)
        launcher(work, tool)
        with (work.path/"report.csv").open(newline="") as stream:
            require(len(list(csv.DictReader(stream))) == 59, "CSV export lost pair data")
    with source.open("rb") as stream:
        require(before == hashlib.file_digest(stream, "sha256").digest(), "Source bytes changed")
    # Exercise pure statistics with the exact packaged NumPy.
    review = "import sys; sys.path[:0] = sys.argv[1:]; from cadence_diagnostics import phase_metrics; phase_metrics()"
    work.run([python, "-IB", "-c", review, tool, Path(__file__).parent], check=True, timeout=15)

    (work.path/"checks.json").write_text(json.dumps(dict(
        native_frames=1200, distributed_samples=3, vfr=True, automatic_period=2, alternating_gaps=[3, 4],
        private_labels_absent=True, denied_sockets=True, blocked_playlist=True,
        unchanged_input=True, gui=args.gui, launcher=args.gui,
    ), indent=2))
    work.success()
    print(f"Offline-Diagnose geprüft. Bericht {work.id}", flush=True)


if __name__ == "__main__":
    main()
