# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent 1080p holdouts. Fixture recipes are fixed before detector tuning."""
from array import array
from fractions import Fraction
import math
from pathlib import Path
import random
import subprocess
import sys
import wave

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "cadence_phase1"))
from media import FFMPEG, NTSC, TIMING, VIDEO, convert, expression, run, sha256, verify_pts, write_json

CLOCK = 120_000
END = 8 * CLOCK
CUT = 4 * CLOCK
TARGET_SLOT = int(CLOCK / NTSC)
RECIPES = {
    "H01": ("native-vfr", False),
    "H02": ("jitter-and-bursts", True),
    "H03": ("cadence-switch", True),
    "H04": ("native-cfr", False),
}
LONG_HOLDS = ((132_000, 199_000), (624_000, 712_000))
H04_SINGLE = ((85 * TARGET_SLOT, 86 * TARGET_SLOT), (151 * TARGET_SLOT, 152 * TARGET_SLOT))
PALETTE = ((100, 145, 190), (162, 85, 145), (114, 182, 101))


def schedule(case):
    if case == "H04":
        grid = list(range(0, END, TARGET_SLOT))
        return grid
    rng = random.Random({"H01": 307466, "H02": 978514, "H03": 582107}[case])
    times = [0]
    while times[-1] < END - 9300:
        t = times[-1]
        if case == "H01":
            step = rng.choice((3341, 3593, 4333, 5051, 5159, 5789))
        elif case == "H02":
            step = rng.choice((3319, 3367, 4229, 5417, 6091, 6359, 6701))
            if 355000 < t < 511000:
                step = rng.choice((2969, 3037, 3121, 7927))
        else:
            step = 5005 if t < 270000 else TARGET_SLOT if t < 515000 else 4800 if t < 792000 else 5005
        if t + step >= END - 7000:
            break
        times.append(t + step)
    times.append(END - 4800)
    return times


def sample(case, tick):
    shot = int(tick >= CUT)
    t = (tick - shot * CUT) / CLOCK
    intervals = LONG_HOLDS + (H04_SINGLE if case == "H04" else ())
    hold = next((i for i, (a, b) in enumerate(intervals) if a <= tick <= b), None)
    if hold is not None:
        t = (intervals[hold][0] - shot * CUT) / CLOCK
    t = float(t)
    if case == "H02" and shot == 0:
        t -= .96 * min(max(t - 2.25, 0.), .82)
    offset = {"H01": .8, "H02": -.32, "H03": 1.21, "H04": .25}[case]
    moving = (280 + 141 * t + 140 * math.sin(2.4*t + offset),
              315 + 190 * math.cos(2.1*t - offset))
    slow = (1010 + 74 * math.sin(.42*t + offset), 730 - 21*t)
    crossing = (1640 - 165*t + 82*math.cos(3.2*t), 275 + 112*t)
    return shot, hold, (moving, slow, crossing)


def backgrounds():
    images = []
    rng = random.Random(1683115)
    for bg in (61, 143):
        image = Image.new("L", (1920, 1080), bg)
        draw = ImageDraw.Draw(image)
        for i in range(1900):
            x, y = rng.randrange(1920), rng.randrange(1080)
            shade = bg + rng.randrange(-24, 24)
            draw.rectangle((x, y, x + rng.randrange(4, 92), y + rng.randrange(3, 30)), fill=shade)
        for x in range(-400, 1920, 137):
            draw.line((x, 0, x+355, 1080), fill=bg+19, width=3)
        images.append(image)
    return images


def render(case, ticks, command):
    textures = backgrounds()
    with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
        previous = None
        for tick in ticks:
            scene, hold, centers = sample(case, tick)
            if (scene, centers) != previous:
                planes = (textures[scene].copy(), Image.new("L", (960, 540), 128),
                          Image.new("L", (960, 540), 128))
                for channel, plane in enumerate(planes):
                    draw = ImageDraw.Draw(plane)
                    scale = 2 if channel else 1
                    for i, (x, y) in enumerate(centers):
                        radii = ((51, 38), (118, 71), (32, 96))
                        rx, ry = radii[i]
                        rect = tuple(round(v/scale) for v in (x-rx, y-ry, x+rx, y+ry))
                        ink = PALETTE[i][channel]
                        draw.ellipse(rect, fill=ink)
                        if channel == 0:
                            draw.rectangle(tuple(round(v/scale) for v in (x-8, y-14, x+8, y+14)),
                                           fill=ink + 30)
                pixels = tuple(plane.tobytes() for plane in planes)
                previous = (scene, centers)
            for plane in pixels:
                encoder.stdin.write(plane)
        encoder.stdin.close()
        if encoder.wait():
            raise SystemExit(encoder.returncode)


def make(work, root):
    root.mkdir()
    wav = work.path / "holdout.wav"
    samples = array("h", (round(14000 * math.sin(2*math.pi*823*i/48000))
               if i % 48000 < 1900 else 0 for i in range(8*48000)))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(wav), "wb") as stream:
        stream.setparams((1, 2, 48000, 0, "NONE", "not compressed"))
        stream.writeframes(samples.tobytes())
    manifest = {}
    for case, (recipe, convert_fps) in RECIPES.items():
        ticks = schedule(case)
        script = work.path / f"{case}.filter"
        schedule_file = work.path / f"{case}.pts"
        schedule_file.write_text(" ".join(map(str, ticks)))
        script.write_text(f"settb=1/{CLOCK},setpts={expression(ticks)}")
        original = root / f"{case}-source.nut"
        rate = NTSC if case == "H04" else 25
        cmd = [*FFMPEG, "-v", "error", "-f", "rawvideo", "-pixel_format", "yuv420p",
               "-video_size", "1920x1080", "-framerate", str(rate), "-i", "pipe:0", "-i", str(wav),
               "-filter_script:v", str(script), *VIDEO, *TIMING, "-c:a", "pcm_s16le", str(original)]
        run(work, [sys.executable, "-B", str(Path(__file__).resolve()), case, str(schedule_file), *cmd])
        verify_pts(work, original, ticks)
        native = original
        if convert_fps:
            native = root / f"{case}-lossless.nut"
            info, mapping, _, _ = convert(work, original, native)
            output_ticks = [int(p*CLOCK) for p in info[1]]
        else:
            mapping = list(range(len(ticks)))
            output_ticks = ticks
        bitrates = {}
        for variant, rate_limit in (("high", "5M"), ("low", "410k")):
            dest = root / f"{case}-{variant}.mp4"
            x264 = "lookahead-threads=1:sliced-threads=0" + (":filler=1" if variant == "high" else "")
            command = [*FFMPEG, "-v", "error", "-copyts", "-threads:v", "4", "-i", str(native),
                       "-c:v", "libx264", "-threads:v", "1", "-preset", "fast", "-b:v", rate_limit,
                       "-maxrate", rate_limit, "-bufsize", rate_limit, "-x264-params", x264, "-bf", "3",
                       *TIMING, "-video_track_timescale", str(CLOCK), "-c:a", "aac", "-b:a", "112k",
                       str(dest)]
            run(work, command)
            bitrates[variant] = verify_pts(work, dest, output_ticks)["video_bit_rate_bps"]
        original_states = [sample(case, t) for t in ticks]
        frames = []
        for i, (tick, n) in enumerate(zip(output_ticks, mapping, strict=True)):
            shot, hold, centers = sample(case, tick)
            _, source_hold, _ = original_states[n]
            prev_n = mapping[i-1]
            natural = i > 0 and hold is not None and hold == source_hold == original_states[prev_n][1]
            frames.append(dict(index=i, pts=tick, original_index=n, original_pts=ticks[n],
                               artificial_duplicate=i>0 and n==prev_n and not natural,
                               natural_repetition=natural, intentional_isolated_repeat=natural and hold>=2,
                               scene_change=i>0 and original_states[prev_n][0]!=original_states[n][0],
                               ideal_pose=dict(scene=shot, objects=dict(enumerate(centers)), hold=hold)))
        truth = dict(case=case, clock=CLOCK, frames=frames, scene_duration=END,
                     originals=[dict(pts=t, pose=dict(scene=state[0], objects=dict(enumerate(state[2])),
                                                      hold=state[1]))
                                for t, state in zip(ticks, original_states, strict=True)])
        write_json(root / f"{case}.oracle", truth)
        variants = dict(lossless=native.name, high=f"{case}-high.mp4", low=f"{case}-low.mp4")
        manifest[case] = dict(recipe=recipe, variants=variants, bitrate_bps=bitrates,
                              sha256={k:sha256(root / file) for k,file in variants.items()})
    return manifest


if __name__ == "__main__":
    label, tick_file, *encoder = sys.argv[1:]
    render(label, map(int, Path(tick_file).read_text().split()), encoder)
