#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Repair approved duplicate slots on the native video timeline."""
import argparse
from collections import deque
from fractions import Fraction
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from backend import BackendError, Quality, Rife, Yuv420
from native import (check_trace, decode_cmd, digest, encode_cmd, inspect, require, verify)

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"adaptive-cadence-phase2"))
from analyze import analyze


def write_json(path,value):
    with path.open("x",encoding="utf-8") as file:
        json.dump(value,file,indent=2,ensure_ascii=False,allow_nan=False)
        file.write("\n")


def native_jobs(plan,media):
    events = plan["events"]
    slots = plan["slots"]
    pts = media.pts
    require(plan["schema"]==1 and plan["algorithm"]=="adaptive-cadence-phase2" and
            plan["video_stream"]==media.video["index"], "Unexpected plan schema or video stream")
    require(len(events)==len(slots)==len(pts), "Plan does not cover every native slot")
    require([Fraction(s["target_pts"]) for s in slots]==pts, "Plan changes native presentation times")
    hold = {i for h in plan["protected_holds"] for i in range(h["first"],h["last"]+1)}
    cuts = set(plan["scene_cut_indices"])
    jobs = {i:s for i,s in enumerate(slots) if s["action"]=="interpolate"}
    require(all(i in jobs or (s["action"]=="keep" and s["source"]==i)
                for i,s in enumerate(slots)), "Plan changes an original outside approved slots")
    approval = plan["qualification"]
    require(set(jobs)==set(approval["interpolation_slots"]) and
            (not jobs or approval["status"]=="qualified_plan"), "Plan approval inconsistent")
    for i,job in jobs.items():
        left,right = job["left"],job["right"]
        require(0<=left<i<right<len(pts) and left not in jobs and right not in jobs,
                "Invalid original interpolation anchors")
        require(events[i]["label"]=="artificial_repeat" and events[i]["confidence"]>=.92,
                "Interpolation requires a high-confidence artificial repeat")
        require(hold.isdisjoint(range(left,right+1)) and cuts.isdisjoint(range(left+1,right+1)),
                "Interpolation touches a protected hold or crosses a cut")
        native_l,native_r = Fraction(job["left_source_pts"]),Fraction(job["right_source_pts"])
        a,b = Fraction(job["left_pts"]),Fraction(job["right_pts"])
        require((native_l,native_r)==(pts[left],pts[right]) and a<pts[i]<b and
                Fraction(job["alpha"])==(pts[i]-a)/(b-a), "Plan uses inconsistent anchor timing")
    return jobs


def scope(media,start,duration):
    require(start>=0 and (duration is None or duration>0), "Invalid repair interval")
    first = media.pts[0]+start
    require(media.end is not None, "Native video end is unknown")
    end = media.end if duration is None else first+duration
    require(first<end<=media.end, "Repair interval lies outside the clip")
    return first,end


def selected_plan(source,previous):
    plan = analyze(source)
    if previous:
        stored = json.loads(previous.read_text(encoding="utf-8"))
        keys = ("schema","algorithm","video_stream","source_sha256","timeline","slots",
                "events","scene_cut_indices","protected_holds","qualification")
        require(all(stored.get(k)==plan[k] for k in keys),
                "Saved plan differs from the current source or Phase 2 analysis")
    return plan


def read_frame(decoder,size):
    data = decoder.stdout.read(size)
    require(len(data)==size, "Truncated decoded input")
    return data


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def transport(source,encoded,media,jobs,backend,quality,work,result):
    """Streaming lookahead to each right anchor. Keep hashes from before encoding."""
    options = encode_cmd(source,encoded,media,work)
    frame_size = media.size[0]*media.size[1]*3//2
    last_use = {}
    for i,job in jobs.items():
        for anchor in (job["left"],job["right"]):
            last_use[anchor] = max(last_use.get(anchor,0),i)
    anchors = {}
    pending = deque()
    next_fetch = 0
    original_hashes, submission = [], []
    backend_failed = False
    with tempfile.TemporaryFile() as logs, tempfile.TemporaryFile() as encoder_log:
        decoder = subprocess.Popen(decode_cmd(source,media),stdout=subprocess.PIPE,stderr=logs)
        try:
            encoder = subprocess.Popen(options,stdin=subprocess.PIPE,stderr=encoder_log)
        except BaseException:
            stop(decoder)
            decoder.stdout.close()
            raise
        try:
            for i in range(len(media.frames)):
                job = jobs.get(i)
                needed = job["right"] if job else i
                while next_fetch<=needed:
                    data = read_frame(decoder,frame_size)
                    pending.append(data)
                    if next_fetch in last_use:
                        anchors[next_fetch] = data
                    next_fetch += 1
                original = pending.popleft()
                image = original
                if job and backend_failed:
                    result["skipped"].append(dict(index=i,reason="backend_unavailable_after_failure"))
                elif job:
                    a,b = job["left"],job["right"]
                    alpha = Fraction(job["alpha"])
                    try:
                        candidate = backend.reconstruct(anchors[a],anchors[b],alpha)
                    except BackendError as error:
                        result["skipped"].append(dict(index=i,reason=str(error)))
                        backend_failed = True
                    else:
                        reason,metrics = quality.check(original,anchors[a],anchors[b],alpha,candidate)
                        detail = dict(index=i,pts=job["target_pts"],left=a,right=b,alpha=str(alpha),
                                      anchor_clock=job["anchor_clock"],quality=metrics)
                        if reason:
                            result["quality_rejected"].append(dict(detail,reason=reason))
                        else:
                            image = candidate
                            result["repaired"].append(detail)
                if job:
                    for anchor in (job["left"],job["right"]):
                        if last_use[anchor]==i:
                            anchors.pop(anchor,None)
                original_hashes.append(hashlib.sha256(original).hexdigest())
                submission.append(hashlib.sha256(image).hexdigest())
                encoder.stdin.write(image)
            require(not decoder.stdout.read(1) and decoder.wait()==0, "Decoder produced unexpected frames")
            check_trace(logs,media)
            encoder.stdin.close()
            require(encoder.wait()==0, "Lossless encoder or muxer rejected the input")
        except BrokenPipeError:
            encoder_log.seek(0)
            details = encoder_log.read().decode(errors="replace").strip().splitlines()
            safe = [line.replace(str(source),"<source>").replace(str(encoded),"<output>")
                    .replace(str(work),"<work>") for line in details[-4:]]
            raise ValueError("Lossless encoder or muxer failed: " + " / ".join(safe)) from None
        finally:
            stop(decoder)
            stop(encoder)
            decoder.stdout.close()
            try:
                encoder.stdin.close()
            except BrokenPipeError:
                pass
    repaired = {r["index"] for r in result["repaired"]}
    require({i for i,(before,after) in enumerate(zip(original_hashes,submission,strict=True))
             if before!=after}==repaired, "Pre-encode pixels changed outside verified replacements")
    return submission


def original_copy(source,encoded,media,identity):
    shutil.copyfile(source,encoded)
    require(digest(encoded)==identity, "Exact-copy verification failed")
    return dict(byte_identical=True,frames=len(media.frames),
                frame_pts_and_durations_exact=True,audio_packets_and_samples_exact=True,
                decoded_submission_exact=True,protected_pixels_pre_encode_exact=True,
                time_base=str(media.base),rate_kind=media.rate_kind,video_start=str(media.pts[0]),
                video_end=str(media.end),container_duration=media.format.get("duration"))



def repair(source,output,report,plan,start,duration,backend_factory):
    begun = time.monotonic()
    require(source.resolve()!=output.resolve() and not output.exists() and not report.exists()
            and output.resolve()!=report.resolve(), "Use new independent output and report paths")
    media = inspect(source)
    identity = plan["source_sha256"]
    require(digest(source)==identity, "Source no longer matches the plan")
    jobs = native_jobs(plan,media)
    first,end = scope(media,start,duration)
    selected = {i:s for i,s in jobs.items() if first<=Fraction(s["target_pts"])<end}
    recognized = [e["index"] for e in plan["events"] if e["label"]=="artificial_repeat"]
    result = dict(schema=1,source_sha256=identity,source_kind=media.rate_kind,
                  range_pts=[str(first),str(end)],qualification=plan["qualification"]["status"],
                  recognized=recognized,authorized=sorted(jobs), selected=sorted(selected),
                  repaired=[],quality_rejected=[],suspected_motion_gaps=plan["suspected_motion_gaps"],
                  skipped=[dict(index=i,reason="outside_requested_range" if i in jobs
                                else "no_native_plan_approval") for i in recognized if i not in selected])
    with tempfile.TemporaryDirectory(prefix=".cadence-repair-",dir=output.parent) as directory:
        work = Path(directory)
        encoded = work/("result"+output.suffix.lower())
        if selected:
            color = Yuv420(*media.size,matrix=media.video.get("color_space"),full=media.video.get("color_range")=="pc")
            backend = backend_factory(color,work)
            submitted = transport(source,encoded,media,selected,backend,Quality(color),work,result)
            if not result["repaired"] and source.suffix.lower()==output.suffix.lower():
                result["verification"] = original_copy(source,encoded,media,identity)
            else:
                result["verification"] = verify(source,encoded,media,submitted)
                result["verification"]["protected_pixels_pre_encode_exact"] = True
        else:
            require(source.suffix.lower()==output.suffix.lower(),
                    "A clip with no selected slots uses an exact copy with the original extension")
            result["verification"] = original_copy(source,encoded,media,identity)
        require(digest(source)==identity, "Source was modified during processing")
        result["output_sha256"] = digest(encoded)
        result["repair_seconds"] = round(time.monotonic()-begun,3)
        os.link(encoded,output)
        try:
            write_json(report,result)
        except BaseException:
            output.unlink()
            raise
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    methods = parser.add_subparsers(dest="mode",required=True)
    audit = methods.add_parser("analyze",help="Analyze and save the unchanged Phase 2 plan")
    audit.add_argument("source",type=Path)
    audit.add_argument("--plan",type=Path,required=True)
    tool = methods.add_parser("repair",help="Write and verify a new full-length video")
    tool.add_argument("source",type=Path)
    tool.add_argument("--output",type=Path,required=True)
    tool.add_argument("--report",type=Path)
    tool.add_argument("--plan",type=Path,help="Recheck a previously exported native plan")
    tool.add_argument("--start",type=Fraction,default=Fraction(0),help="Seconds relative to first video PTS")
    tool.add_argument("--duration",type=Fraction,help="Repair only this interval; copy remaining frames")
    tool.add_argument("--rife-bin",type=Path,default=os.getenv("NANOTANK_RIFE_BIN"))
    tool.add_argument("--model",type=Path,default=os.getenv("NANOTANK_RIFE_MODEL"))
    tool.add_argument("--gpu",type=int,default=0,help="Vulkan device, or -1 for CPU")
    args = parser.parse_args()
    args.source = args.source.resolve()
    try:
        if args.mode=="analyze":
            require(not args.plan.exists(), "Use a new plan output path")
            plan = selected_plan(args.source,None)
            write_json(args.plan,plan)
            print(f"Native plan: {len(plan['interpolation'])} approved slots")
        else:
            report = args.report or args.output.with_name(args.output.name+".repair.json")
            require(not args.output.exists() and not report.exists(), "Output or report already exists")
            plan = selected_plan(args.source,args.plan)

            def create(color,work):
                require(args.rife_bin and args.model, "Provide the local RIFE v4 binary and model")
                return Rife(args.rife_bin,args.model,args.gpu,color,work)

            result = repair(args.source,args.output,report,plan,args.start,args.duration,create)
            print(f"Verified {result['verification']['frames']} native frames; "
                  f"{len(result['repaired'])} repaired, {len(result['skipped'])} skipped, "
                  f"{len(result['quality_rejected'])} rejected by quality checks")
    except (ValueError,RuntimeError,OSError) as error:
        parser.exit(2,f"Repair refused: {error}\n")


if __name__=="__main__":
    main()
