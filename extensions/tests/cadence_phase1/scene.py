# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Continuous-time scene, rendered directly to planar 8-bit YUV 4:2:0."""
import argparse
from fractions import Fraction
from functools import lru_cache
import math
from pathlib import Path
import random
import subprocess
import sys
import wave
from array import array

from PIL import Image, ImageDraw

WIDTH, HEIGHT = 1920, 1080
CLOCK = 120_000
AUDIO_RATE = 48_000
DURATION = 20 * CLOCK
CUTS = tuple(s * CLOCK for s in (5, 10, 15))
HOLDS = ((288_000, 402_000), (864_000, 883_200), (1_470_000, 1_626_000),
         (2_124_000, 2_196_000))
CUES = tuple(s * CLOCK for s in (1, 4, 6, 9, 11, 14, 16, 19))
FLASH = 16_000
TONE_SAMPLES = 3_840
PANEL = (32, 32, 176, 128)
SCENE_LUMA = (54, 112, 190, 81)
COLORS = {"horizontal": (185, 87, 220), "vertical": (192, 210, 82),
          "rotor": (215, 54, 144), "pan_anchor": (200, 185, 195)}


def state(tick):
    """Object centers are in luma pixels, angle in radians, time in clock ticks."""
    scene = sum(tick >= cut for cut in CUTS)
    begin, end = HOLDS[scene]
    stopped = min(max(tick - begin, 0), end - begin)
    t = float((tick - scene * 5 * CLOCK - stopped) / CLOCK)
    phase = scene * 0.63
    pan = (110 + 96 * math.sin(1.3 * t + phase),
           65 + 52 * math.cos(1.65 * t + phase)) if scene in (1, 3) else (0., 0.)
    objects = {
        "horizontal": (956 + 667 * math.sin(1.47 * t + phase), 317.),
        "vertical": (1412., 542 + 322 * math.cos(1.91 * t + phase)),
        "rotor": (593 + 148 * math.sin(2.07 * t - phase),
                  787 + 95 * math.cos(1.61 * t + phase)),
    }
    if scene in (1, 3):
        objects["pan_anchor"] = (1854 - pan[0], 961 - pan[1])
    return {"scene": scene, "objects": objects, "rotor_angle": phase + t + .37 * t * t,
            "pan": pan, "hold": scene if begin <= tick < end else None,
            "flash": any(cue <= tick < cue + FLASH for cue in CUES)}


@lru_cache(maxsize=4)
def texture(scene):
    rng = random.Random(731 + scene)
    luma = SCENE_LUMA[scene]
    image = Image.new("L", (WIDTH + 248, HEIGHT + 140), luma)
    draw = ImageDraw.Draw(image)
    for y in range(12, image.height, 48):
        for x in range(12, image.width, 56):
            level = luma + rng.randint(-16, 16)
            draw.rectangle((x, y, x + rng.randint(8, 41), y + rng.randint(8, 34)),
                           fill=level, outline=level + 12, width=2)
            for _ in range(3):
                u, v = x + rng.randrange(45), y + rng.randrange(39)
                draw.line((u, v, u + rng.randrange(3, 10), v), fill=luma + rng.randint(-27, 24))
    for offset in range(64, image.width, 174):
        draw.line((offset, 160, offset + 65, image.height), fill=luma + 20, width=3)
    return image


def vertices(x, y, radius_x, radius_y, angle):
    cosine, sine = math.cos(angle), math.sin(angle)
    return [(x + a * cosine - b * sine, y + a * sine + b * cosine)
            for a, b in ((-radius_x, -radius_y), (radius_x, -radius_y),
                         (radius_x, radius_y), (-radius_x, radius_y))]


def render(tick):
    pose = state(tick)
    x, y = map(round, pose["pan"])
    planes = (texture(pose["scene"]).crop((x, y, x + WIDTH, y + HEIGHT)),
              Image.new("L", (WIDTH // 2, HEIGHT // 2), 128),
              Image.new("L", (WIDTH // 2, HEIGHT // 2), 128))
    for channel, plane in enumerate(planes):
        scale = 1 if channel == 0 else 2
        draw = ImageDraw.Draw(plane)
        for name, (x, y) in pose["objects"].items():
            if name == "rotor":
                points = vertices(x, y, 85, 33, pose["rotor_angle"])
            else:
                radius_x, radius_y = {"horizontal": (66, 29), "vertical": (28, 62),
                                      "pan_anchor": (27, 27)}[name]
                points = vertices(x, y, radius_x, radius_y, 0)
            draw.polygon([(round((u - .5) / scale), round((v - .5) / scale))
                          for u, v in points], fill=COLORS[name][channel])
        if channel == 0:
            draw.rectangle(PANEL, fill=235 if pose["flash"] else 18)
            draw.rectangle((1700, 32, 1888, 128), fill=SCENE_LUMA[pose["scene"]])
    return tuple(plane.tobytes() for plane in planes)


def cfr(rate):
    step = Fraction(CLOCK) / rate
    if step.denominator != 1:
        raise ValueError(f"Unrepresentable test rate {rate}")
    return list(range(0, DURATION, int(step)))


def vfr(wide):
    steps = (3000, 3500, 4000, 5100, 6200, 7300, 8000) if wide else (
        4000, 4200, 4600, 4800, 5100, 5500, 6000)
    rng = random.Random(285 if wide else 137)
    times = [0]
    # The last 25 fps sample lasts exactly 4800 ticks. Reserve time for two
    # more intervals, adjusting their lengths so the track ends at 20 s.
    tail = 4800
    while DURATION - times[-1] > tail + 2 * max(steps):
        offset = (times[-1] // (2 * CLOCK)) % 3
        intervals = (steps[:5], steps, steps[2:])[offset]
        step = rng.choice(intervals)
        remaining = DURATION - times[-1] - step - tail
        if remaining < 2 * min(steps):
            break
        times.append(times[-1] + step)
    remaining = DURATION - times[-1] - tail
    count = math.ceil(remaining / max(steps))
    for i in range(count):
        times.append(times[-1] + (remaining + i) // count)
    assert times[-1] == DURATION - tail
    assert min(steps) <= min(b-a for a, b in zip(times, times[1:]))
    assert max(b-a for a, b in zip(times, times[1:])) <= max(steps)
    return times


def audio(path):
    tone_starts = {cue * AUDIO_RATE // CLOCK: i for i, cue in enumerate(CUES)}
    samples = array("h", [0]) * (DURATION * AUDIO_RATE // CLOCK)
    for start, i in tone_starts.items():
        # A steep, short envelope gives a well-defined onset with no hard DC step.
        for n in range(TONE_SAMPLES):
            envelope = min(1., n / 24, (TONE_SAMPLES - 1 - n) / 240)
            samples[start+n] = round(24_000 * envelope *
                                     math.sin(2 * math.pi * (620 + 81 * i) * n / AUDIO_RATE))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(path), "wb") as stream:
        stream.setparams((1, 2, AUDIO_RATE, 0, "NONE", "not compressed"))
        stream.writeframes(samples.tobytes())


def render_video(ticks, command):
    with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
        previous_key = None
        for tick in ticks:
            pose = state(tick)
            # Avoid redrawing identical held frames, while each sample retains its own PTS.
            key = (pose["scene"], pose["hold"], pose["flash"])
            if pose["hold"] is None or key != previous_key:
                image = render(tick)
            previous_key = key
            for plane in image:
                encoder.stdin.write(plane)
        encoder.stdin.close()
        if encoder.wait():
            raise SystemExit(encoder.returncode)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("timestamps", type=Path)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    render_video(map(int, args.timestamps.read_text().split()), args.command)
