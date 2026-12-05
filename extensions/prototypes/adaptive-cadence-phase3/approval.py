# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Explicit slot selections bound to a verified plan; no renderer access."""
from artifacts import INTEGRITY, PLAN, canonical, fingerprint, load, require, seal
from repair_plan import validate_plan

APPROVAL = "nanotank.cadence.repair-approval"


def selection(plan,mode,indices=()):
    candidate=plan["proposed_indices"]
    require(mode in ("slots","all_proposed","disabled"), "Unsupported approval selection mode")
    require(mode=="slots" or not indices,"Only explicit slot mode accepts frame indices")
    if mode=="all_proposed":
        indices=candidate
    elif mode=="disabled":
        indices=[]
    require(all(type(i) is int for i in indices) and len(set(indices))==len(indices),
            "Use unique integer frame indices")
    require(mode=="disabled" or bool(indices),"There are no chosen proposed slots")
    allowed=set(candidate)
    require(set(indices)<=allowed,"Only proposed slots can be approved")
    decisions=plan["decisions"]
    chosen=[dict(index=i,pts=decisions[i]["pts"],display_duration=decisions[i]["display_duration"],
                 decoded_frame_duration=decisions[i]["decoded_frame_duration"])
            for i in sorted(indices)]
    return seal(APPROVAL,dict(plan_integrity_sha256=plan[INTEGRITY],source=plan["source"],
                             timing_contract_sha256=fingerprint(plan["timing_contract"]),
                             mode=mode,explicit_user_selection=True,slots=chosen,
                             intent="selection_for_future_native_repair",
                             requires_source_and_plan_validation_before_use=True))


def approve(source,plan_path,mode,indices,analyze):
    plan=validate_plan(source,plan_path,analyze)
    return selection(plan,mode,indices)


def validate_approval(source,plan_path,approval_path,analyze):
    approval=load(approval_path,APPROVAL)
    artifact=load(plan_path,PLAN)
    require(approval["plan_integrity_sha256"]==artifact[INTEGRITY],
            "Approval belongs to a different plan")
    plan=validate_plan(source,plan_path,analyze)
    slots=[row["index"] for row in approval["slots"]]
    inputs=slots if approval["mode"]=="slots" else []
    expected=selection(plan,approval["mode"],inputs)
    require(canonical(expected)==canonical(approval),
            "Approval does not match the verified plan and selected native slots")
    return approval
