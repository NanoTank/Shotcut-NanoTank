# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Build a local test corpus and an independent, machine-readable oracle."""
import argparse
import errno
from fractions import Fraction
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from workspace import ROOT, Workspace

from media import (CLOCK_BASE, FILM, NTSC, convert, direct, h264, require, run,
                   sha256, verify_pts, write_json)
from scene import (AUDIO_RATE, CLOCK, CUES, CUTS, DURATION, FLASH, HEIGHT, HOLDS,
                   TONE_SAMPLES, WIDTH, audio, cfr, state, vfr)

VARIANTS = ("lossless", "high", "low")
CASES = {
    "T01": ("T01", (), Fraction(25)),
    "T02": ("T01", (NTSC,), NTSC),
    "T03": ("ref-film", (NTSC,), NTSC),
    "T04": ("T04", (), None),
    "T05": ("T04", (NTSC,), NTSC),
    "T06": ("source-vfr-wide", (NTSC,), NTSC),
    "T07": ("T07", (), NTSC),
    "T08": ("T01", (NTSC, Fraction(24), NTSC), NTSC),
}


def held_key(pose):
    if pose["hold"] is not None:
        return pose["hold"], pose["flash"]
    return None


def tick_values(times):
    ticks = [t * CLOCK for t in times]
    require(all(t.denominator == 1 for t in ticks), "PTS not representable in scene clock")
    return [int(tick) for tick in ticks]


def truth(case, source_name, source_ticks, expected, stages, ticks, mapping):
    originals = [dict(id=f"{source_name}:{i}", pts=tick, pose=state(tick))
                 for i, tick in enumerate(source_ticks)]
    frames = []
    for i, (tick, original) in enumerate(zip(ticks, mapping, strict=True)):
        source = originals[original]
        ideal = state(tick)
        inserted = i > 0 and original == mapping[i-1]
        hold = held_key(source["pose"])
        natural = (i > 0 and hold is not None
                   and hold == held_key(originals[mapping[i-1]]["pose"])
                   and hold == held_key(ideal) == held_key(frames[-1]["ideal_pose"]))
        frames.append(dict(index=i, pts=tick, original_id=source["id"],
                           original_index=original, original_pts=source["pts"],
                           inserted_duplicate=inserted, artificial_duplicate=inserted and not natural,
                           natural_repetition=natural, ideal_pose=ideal,
                           scene_change=i > 0 and source["pose"]["scene"]
                           != originals[mapping[i-1]]["pose"]["scene"]))
    used = set(mapping)
    return dict(schema=1, case=case, clock=CLOCK, scene_duration=DURATION,
                expected_video_end=expected, originals=originals, frames=frames,
                omitted_original_ids=[o["id"] for i, o in enumerate(originals) if i not in used],
                stages=stages, natural_holds=HOLDS, scene_cuts=CUTS,
                audio=dict(sample_rate=AUDIO_RATE, sample_count=DURATION * AUDIO_RATE // CLOCK,
                           expected_sync_offset_samples=0, flash_length_ticks=FLASH,
                           sound_length_samples=TONE_SAMPLES,
                           markers=[dict(pts=t, sample=t * AUDIO_RATE // CLOCK, frequency_hz=620+81*i)
                                    for i, t in enumerate(CUES)]))


def build(work, root, selected):
    media = root / "media"
    oracle = root / "truth"
    media.mkdir(parents=True)
    oracle.mkdir()
    wav = work.path / "oracle.wav"
    audio(wav)
    manifest = dict(schema=1, clock=CLOCK, width=WIDTH, height=HEIGHT, cases={},
                    ffmpeg=run(work, ["ffmpeg", "-version"]).decode().splitlines()[0])
    schedules = {"master-120": (cfr(Fraction(120)), Fraction(120), False),
                 "T01": (cfr(Fraction(25)), Fraction(25), False),
                 "ref-film": (cfr(FILM), FILM, False),
                 "ref-24": (cfr(Fraction(24)), Fraction(24), False),
                 "T07": (cfr(NTSC), NTSC, False),
                 "T04": (vfr(False), Fraction(25), True),
                 "source-vfr-wide": (vfr(True), Fraction(25), True)}
    direct_files = {}
    needed = {CASES[case][0] for case in selected} | {"T07"}
    if set(selected) == set(CASES):
        needed.update(schedules)
    for name, (ticks, rate, variable) in schedules.items():
        if name not in needed:
            continue
        print(f"Render {name}: {len(ticks)} frames", flush=True)
        path = media / (name + "-lossless.nut")
        timing = direct(work, path, ticks, rate, wav, variable=variable)
        expected_end = DURATION if variable else ticks[-1] + int(CLOCK / rate)
        require(Fraction(timing["video_end"]) == expected_end * CLOCK_BASE,
                f"Unexpected final frame duration in {name}")
        direct_files[name] = dict(file=path.name, nominal_rate=str(rate), variable=variable,
                                  frames=len(ticks), timing=timing, sha256=sha256(path))
    manifest["direct_renders"] = direct_files

    for case in selected:
        print(f"Prepare {case} lossless and H.264", flush=True)
        source_name, rates, target_rate = CASES[case]
        source_ticks = schedules[source_name][0]
        source = media / direct_files[source_name]["file"]
        ticks, mapping, stages = source_ticks, list(range(len(source_ticks))), []
        for i, rate in enumerate(rates):
            name = case if i == len(rates)-1 else f"{case}-stage-{i+1}"
            output = media / (name + "-lossless.nut")
            info, local_map, _, performance = convert(work, source, output, rate)
            output_ticks = tick_values(info[1])
            omitted = sorted(set(range(len(ticks))) - set(local_map))
            stages.append(dict(input=source.name, output=output.name, rate=str(rate),
                               input_pts=ticks, output_pts=output_ticks,
                               selected_input_indices=local_map, omitted_input_indices=omitted,
                               duplicated_output_indices=[j for j in range(1, len(local_map))
                                                          if local_map[j] == local_map[j-1]],
                               performance=performance))
            mapping = [mapping[j] for j in local_map]
            source, ticks = output, output_ticks
        expected = DURATION if target_rate is None else cfr(target_rate)[-1] + int(CLOCK / target_rate)
        labels = truth(case, source_name, source_ticks, expected, stages, ticks, mapping)
        write_json(oracle / f"{case}.json", labels)
        entry = dict(native_reference=direct_files[source_name if case == "T04"
                                                    else "T01" if case == "T01" else "T07"]["file"],
                     target_reference=direct_files["T07"]["file"], truth=f"{case}.json", variants={})
        for variant in VARIANTS:
            path = source if variant == "lossless" else media / f"{case}-{variant}.mp4"
            timing = (verify_pts(work, path, ticks) if variant == "lossless"
                      else h264(work, source, path, ticks, variant))
            entry["variants"][variant] = dict(file=path.name, timing=timing, sha256=sha256(path),
                                               bytes=path.stat().st_size)
        manifest["cases"][case] = entry
    write_json(root / "manifest.json", manifest)
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--export-fixtures", type=Path, help="New directory for persistent generated fixtures")
    parser.add_argument("--case", action="append", choices=CASES)
    args = parser.parse_args()
    workspace = Workspace("adaptive-cadence", "corpus")
    root = workspace.path / "corpus"
    if args.export_fixtures:
        destination = args.export_fixtures.resolve()
        if destination.exists() or not destination.parent.is_dir():
            parser.error("Export directory must be new, with an existing parent")
        if destination.is_relative_to(ROOT):
            rel = destination.relative_to(ROOT)
            ignored = workspace.run(["git", "check-ignore", "-q", "--", str(rel)],
                                    cwd=ROOT, capture_output=True)
            if ignored.returncode != 0 or rel.parts[0] == "test-work":
                parser.error("Use an ignored persistent path such as build/cadence-fixtures")
    build(workspace, root, tuple(dict.fromkeys(args.case or CASES)))
    if args.export_fixtures:
        try:
            root.rename(destination)
        except OSError as error:
            if error.errno != errno.EXDEV:
                raise
            shutil.copytree(root, destination)
    workspace.success()
    print(f"Run {workspace.id}", flush=True)


if __name__ == "__main__":
    main()
