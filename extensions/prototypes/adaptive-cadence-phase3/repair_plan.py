# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Build a versioned proposal, and validate it against fresh read-only evidence."""
from fractions import Fraction
import hashlib
from pathlib import Path
import sys

from artifacts import ANALYSIS, PLAN, analysis_core, canonical, fingerprint, load, require, seal, verify

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"adaptive-cadence-phase2"))
from detect import ARTIFICIAL, UNKNOWN
from plan import estimates, make_plan, request

TIME_CONTRACT = dict(preserve_frame_count=True,preserve_exact_presentation_timestamps=True,
                     preserve_individual_frame_durations=True,preserve_clip_start_and_end=True,
                     preserve_rate_kind=True,preserve_audio_timeline_and_sync=True,
                     preserve_unselected_decoded_originals=True,source_overwrite=False,
                     output_requires_new_file_or_nondestructive_timeline=True)


def media_id(source):
    require(source.is_file(),"Source must be a regular file")
    with source.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def check_source(source,record):
    require(source.is_file() and source.stat().st_size==record["bytes"] and
            media_id(source)==record["sha256"],"Source content or size differs from the artifact")


def current_evidence(source,old,analyze):
    check_source(source,old["source"])
    maximum=old["parameters"]["max_refinements"]
    require(type(maximum) is int and maximum>=0,"Invalid recorded refinement limit")
    fresh=analyze(source,maximum)
    require(canonical(analysis_core(fresh))==canonical(analysis_core(old)),
            "Stored analysis does not reproduce from this source, algorithm and toolchain")
    return fresh


def as_fraction(s):
    return Fraction(s) if s is not None else None


def native_from_analysis(report):
    timeline=report["native_timeline"]
    pts=[Fraction(r["pts"]) for r in report["observations"]]
    spans=[as_fraction(x) for x in report["display_spans"]]
    nominal=Fraction(timeline["nominal_interval"])
    search=report["hypothesis_search"]
    confirmed=set(report["confirmed_by_hypothesis"])
    audit=search["attempts"][-1].get("audit") if search["accepted"] else None
    require(not confirmed or (audit and audit["passes"]), "Confirmed slots lack an independent audit")
    classes=[]
    for i,c in enumerate(report["phase2_classes"]):
        if i in confirmed:
            classes.append(dict(label=ARTIFICIAL,confidence=.94,
                                evidence="verified_spatial_content_and_independent_cadence"))
        elif c["label"]==ARTIFICIAL:
            classes.append(dict(label=UNKNOWN,confidence=.55,
                                evidence="phase2_diagnosis_without_independent_cadence_confirmation"))
        else:
            classes.append(c)
    plan=make_plan(pts,spans,Fraction(timeline["time_base"]),report["supported_geometry"],
                   timeline["audio"],nominal,classes,report["phase2_local_context"],
                   report["protected_hold_intervals"],report["phase2_motion_gap_diagnostics"])
    # The Phase 2 optional acquisition grid has no authority over native slots.
    plan.pop("optional_original_cfr")
    plan["original_timing"]=estimates(pts,nominal,classes,None)
    jobs=[]
    for i,slot in enumerate(plan["slots"]):
        if slot["action"]!="interpolate":
            continue
        require(audit and i in confirmed,"Planning tried to authorize an unverified position")
        job=request(pts[i],slot["left"],slot["right"],pts,classes)
        job["evidence_score"]=audit["evidence_f1"]
        plan["slots"][i]=dict(job,duration=slot["duration"])
        jobs.append(job)
    plan["interpolation"]=jobs
    if not audit:
        plan["qualification"]["reasons"].append("no_independently_confirmed_hypothesis")
    return plan


def build(analysis,excluded=()):
    verify(analysis,ANALYSIS)
    native=native_from_analysis(analysis)
    technical=set(native["qualification"]["interpolation_slots"])
    exclusions=sorted(set(excluded))
    require(all(type(i) is int and i in technical for i in exclusions),
            "Only proposed, technically eligible frame indices may be excluded")
    proposed=technical-set(exclusions)
    disabled={i:native["slots"][i] for i in exclusions}
    for i in exclusions:
        slot=native["slots"][i]
        native["slots"][i]=dict(target_pts=slot["target_pts"],duration=slot["duration"],
                                action="keep",source=i)
    kept_targets={native["slots"][i]["target_pts"] for i in proposed}
    native["interpolation"]=[r for r in native["interpolation"] if r["target_pts"] in kept_targets]
    native["qualification"]["interpolation_slots"]=sorted(proposed)
    native["retained_original_indices"]=sorted(set(range(len(native["slots"])))-proposed)
    if exclusions:
        native["qualification"]["reasons"].append("explicit_planning_exclusions")
        if not proposed:
            native["qualification"]["status"]="no_proposed_actions"
    draft=analysis_core(analysis)
    gate={e["index"]:e for e in analysis["hypothesis_search"]["content_gate"]}
    phase2=set(analysis["phase2_diagnostics"])
    confirmed=set(analysis["confirmed_by_hypothesis"])
    decisions=[]
    for i,(observation,slot) in enumerate(zip(analysis["observations"],native["slots"],strict=True)):
        if i in proposed:
            reason="independent_hypothesis_and_verified_content"
        elif i in disabled:
            reason="excluded_while_planning"
        elif observation["hold"]:
            reason="protected_natural_hold"
        elif observation["cut_nearby"]:
            reason="protected_scene_boundary_context"
        elif i in confirmed:
            reason="not_qualified_for_native_interpolation"
        elif i in gate:
            reason="unconfirmed_prediction_"+gate[i]["status"]
        elif i in phase2:
            reason="adaptive_diagnosis_without_verified_hypothesis"
        elif observation["phase2_label"]==UNKNOWN:
            reason="uncertain_original"
        else:
            reason="keep_original"
        row=dict(index=i,pts=slot["target_pts"],display_duration=slot["duration"],
                 decoded_frame_duration=analysis["native_metadata"]["decoded_frame_durations"][i],
                 disposition="proposed_reconstruction" if i in proposed else "keep_original",
                 reason=reason)
        if i in disabled:
            row["previous_proposal"]=disabled[i]
        decisions.append(row)
    uncertain=[r["index"] for r in decisions if r["reason"] in (
        "uncertain_original","adaptive_diagnosis_without_verified_hypothesis",
        "unconfirmed_prediction_unverifiable")]
    return seal(PLAN,dict(source=draft["source"],analysis=draft,
                         analysis_evidence_sha256=fingerprint(draft),
                         timing_contract=TIME_CONTRACT,native_plan=native,
                         decisions=decisions,proposed_indices=sorted(proposed),
                         protected_original_indices=native["retained_original_indices"],
                         uncertain_indices=uncertain,user_exclusions=exclusions,
                         user_approval="missing"))


def create(source,old_path,excluded,analyze):
    old=load(old_path,ANALYSIS)
    return build(current_evidence(source,old,analyze),excluded)


def validate_plan(source,path,analyze):
    plan=load(path,PLAN)
    require(canonical(plan["source"])==canonical(plan["analysis"]["source"]),
            "Plan source disagrees with its embedded evidence")
    current=current_evidence(source,plan["analysis"],analyze)
    expected=build(current,plan["user_exclusions"])
    require(canonical(expected)==canonical(plan),
            "Plan actions, timing or evidence differ from the verified analysis")
    return plan


def inspect_slot(path,i):
    plan=load(path,PLAN)
    rows=plan["decisions"]
    require(0<=i<len(rows),"Frame index is outside the plan")
    analysis=plan["analysis"]
    return dict(validation_scope="artifact_integrity_only",source_id=plan["source"]["id"],
                user_approval=plan["user_approval"],decision=rows[i],
                native_slot=plan["native_plan"]["slots"][i],observation=analysis["observations"][i],
                hypothesis_checks=analysis["hypothesis_search"]["ledger"].get(str(i),[]))
