# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise persisted source-bound plans through the real read-only CLI."""
import hashlib
from fractions import Fraction
import json
import os
from pathlib import Path
import shutil
import sys

ROOT=Path(__file__).resolve().parents[3]
sys.path[:0]=[str(ROOT/"extensions/tests"),str(ROOT/"extensions/prototypes/adaptive-cadence-phase3")]
from artifacts import ANALYSIS, PLAN, require, seal, write
from workspace import Workspace

CLI=ROOT/"extensions/prototypes/adaptive-cadence-phase3/analyze_cadence.py"
FIXTURES=ROOT/"build/adaptive-cadence-fixtures/media"


def run(work,*args,refusal=None,script=CLI):
    env=dict(os.environ,NANOTANK_RIFE_BIN="/invalid-local-backend",NANOTANK_RIFE_MODEL="/invalid-local-model")
    completed=work.run([sys.executable,"-B",str(script),*map(str,args)],
                       capture_output=True,timeout=140,env=env)
    err=completed.stderr.decode()
    if refusal is not None:
        require(completed.returncode==2 and refusal in err,"Expected refusal: "+refusal)
    else:
        require(completed.returncode==0,"CLI failed: "+err)
    return completed.stdout.decode()


def filehash(path):
    with path.open("rb") as file:
        return hashlib.file_digest(file,"sha256").hexdigest()


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def check_plans(work):
    source=FIXTURES/"T02-lossless.nut"
    clone=work.path/"same-bytes.nut"
    shutil.copyfile(source,clone)
    identity=filehash(source)
    analysis,plan=(work.path/name for name in ("analysis.json","plan.json"))
    run(work,"analyze",source,"--report",analysis)
    require(not plan.exists() and "native_plan" not in read(analysis),"Analysis created a repair plan")
    run(work,"plan",source,"--analysis",analysis,"--output",plan)
    d=read(plan)
    require(d["user_approval"]=="missing" and len(d["proposed_indices"])==73,"Unexpected unapproved plan")
    require("video" in d["analysis"]["native_metadata"] and
            len(d["decisions"])==len(d["analysis"]["observations"])==599,
            "Persistent plan lacks metadata or decisions")
    # Identity follows the content, independent of directory and basename.
    run(work,"validate",clone,"--plan",plan)
    run(work,"validate",FIXTURES/"T03-lossless.nut","--plan",plan,refusal="Source content or size differs")
    i=d["proposed_indices"][0]
    detail=json.loads(run(work,"inspect","--plan",plan,"--slot",i))
    require(detail["decision"]["pts"]==d["native_plan"]["slots"][i]["target_pts"] and
            detail["decision"]["disposition"]=="proposed_reconstruction" and
            detail["validation_scope"]=="artifact_integrity_only","Incorrect slot inspection")
    run(work,"inspect","--plan",plan,"--slot",599,refusal="outside the plan")
    run(work,"plan",source,"--analysis",analysis,"--output",plan,refusal="new artifact paths")
    edited=work.path/"exclusion.json"
    run(work,"plan",source,"--analysis",analysis,"--output",edited,"--exclude",i)
    q=read(edited)
    require(i not in q["proposed_indices"] and i in q["protected_original_indices"]
            and q["decisions"][i]["reason"]=="excluded_while_planning" and
            q["decisions"][i]["previous_proposal"]==d["native_plan"]["slots"][i],
            "Planning exclusion lost the original or provenance")
    run(work,"validate",source,"--plan",edited)
    forged=work.path/"forged.json"
    d["native_plan"]["slots"][0]["target_pts"]="1/200"
    write(forged,seal(PLAN,{k:v for k,v in d.items() if k!="integrity_sha256"}))
    run(work,"validate",source,"--plan",forged,refusal="Plan actions, timing or evidence differ")
    changed=read(analysis)
    changed["parameters"]["minimum_confirmation_share"]=.1
    forged_evidence=work.path/"forged-analysis.json"
    write(forged_evidence,seal(ANALYSIS,{k:v for k,v in changed.items() if k!="integrity_sha256"}))
    run(work,"plan",source,"--analysis",forged_evidence,"--output",work.path/"blocked.json",
        refusal="Stored analysis does not reproduce")
    invalid=work.path/"duplicate-keys.json"
    invalid.write_text('{"format":"first","format":"second"}')
    run(work,"inspect","--plan",invalid,"--slot",0,refusal="Duplicate JSON key")
    missing_output=work.path/"historical-renderer-output.nut"
    run(work,"repair",source,"--output",missing_output,
        script=CLI.with_name("repair.py"),refusal="Renderer checkpoint is paused")
    require(not missing_output.exists() and filehash(source)==filehash(clone)==identity,
            "A read-only operation changed media")
    vfr=FIXTURES/"T04-lossless.nut"
    observation,vplan=(work.path/name for name in ("vfr-analysis.json","vfr-plan.json"))
    run(work,"analyze",vfr,"--report",observation)
    run(work,"plan",vfr,"--analysis",observation,"--output",vplan)
    r=read(vplan)
    require(r["native_plan"]["timeline"]["format"]=="vfr" and not r["proposed_indices"] and
            len({Fraction(b["pts"])-Fraction(a["pts"]) for a,b in
                 zip(r["decisions"],r["decisions"][1:])})>1,
            "VFR metadata or conservative abstention was lost")
    return source,plan,edited,i


if __name__=="__main__":
    workspace=Workspace("adaptive-cadence","persisted-plan-contract")
    check_plans(workspace)
    write(workspace.path/"contract.json",dict(status="passed",checks=[
        "separate_analysis_and_planning","identical_source_at_new_path","source_mismatch",
        "slot_inspection","exclusive_writes","manual_exclusion","rehashed_forged_action",
        "rehashed_forged_evidence","duplicate_keys","paused_renderer","untouched_source",
        "exact_vfr_abstention"]))
    workspace.success()
    print(f"Report test-work/reports/{workspace.id}")
