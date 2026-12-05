# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""CLI regression for explicit user selection, disable and reapplication."""
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
from plan_checks import FIXTURES, check_plans, filehash, read, require, run, seal, write, Workspace
from approval import APPROVAL


def check(work):
    source,plan,excluded,i=check_plans(work)
    selected,disabled,again,all_slots=(work.path/name for name in (
        "selected.json","disabled.json","selected-again.json","all-remaining.json"))
    digest=filehash(source)
    plan_digest=filehash(plan)
    run(work,"approve",source,"--plan",plan,"--output",work.path/"missing-choice.json",
        refusal="is required")
    require(not (work.path/"missing-choice.json").exists(),"An implicit choice produced approval")
    run(work,"approve",source,"--plan",plan,"--output",selected,"--slot",i)
    approved=read(selected)
    require(approved["slots"]==[dict(index=i,pts=read(plan)["decisions"][i]["pts"],
                display_duration=read(plan)["decisions"][i]["display_duration"],
                decoded_frame_duration=read(plan)["decisions"][i]["decoded_frame_duration"])],
            "Explicit selection recorded an unexpected slot")
    run(work,"validate-approval",source,"--plan",plan,"--approval",selected)
    run(work,"validate-approval",source,"--plan",excluded,"--approval",selected,
        refusal="different plan")
    run(work,"validate-approval",FIXTURES/"T04-lossless.nut","--plan",plan,"--approval",selected,
        refusal="Source content or size differs")
    run(work,"approve",source,"--plan",plan,"--output",disabled,"--none")
    require(read(disabled)["slots"]==[] and read(disabled)["mode"]=="disabled",
            "Disabling repairs retained a selected slot")
    run(work,"validate-approval",source,"--plan",plan,"--approval",disabled)
    run(work,"approve",source,"--plan",plan,"--output",again,"--slot",i)
    require(read(again)==approved and read(selected)==approved,"Reapplication changed approval history")
    run(work,"approve",source,"--plan",excluded,"--output",all_slots,"--all-proposed")
    require([s["index"] for s in read(all_slots)["slots"]]==read(excluded)["proposed_indices"]
            and i not in read(excluded)["proposed_indices"],
            "Explicit all selection included a disabled proposal")
    refusal=work.path/"unqualified.json"
    run(work,"approve",source,"--plan",plan,"--output",refusal,"--slot",0,
        refusal="Only proposed slots")
    require(not refusal.exists(),"Intact frame received approval")
    forged=work.path/"forged-approval.json"
    bad=dict(approved,slots=[dict(approved["slots"][0],index=0)])
    write(forged,seal(APPROVAL,{k:v for k,v in bad.items() if k!="integrity_sha256"}))
    run(work,"validate-approval",source,"--plan",plan,"--approval",forged,
        refusal="Only proposed slots")
    run(work,"approve",source,"--plan",plan,"--output",selected,"--none",
        refusal="new artifact paths")
    require(filehash(source)==digest and filehash(plan)==plan_digest,
            "Approval modified the source or plan")


if __name__=="__main__":
    workspace=Workspace("adaptive-cadence","user-approval-contract")
    check(workspace)
    write(workspace.path/"contract.json",dict(status="passed",checks=[
        "validated_plan","no_implicit_selection","single_slot","wrong_plan",
        "wrong_source","explicit_disable","reapply","all_respects_exclusions",
        "intact_frame_refusal","rehashed_forgery","exclusive_write","source_and_plan_unchanged"]))
    workspace.success()
    print(f"Report test-work/reports/{workspace.id}")
