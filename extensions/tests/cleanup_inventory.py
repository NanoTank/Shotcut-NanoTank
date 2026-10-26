#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Legacy inventory and narrowly allowlisted, per-file cleanup. Dry-run by default."""
import argparse
from collections import Counter,defaultdict
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import time
from filelease import FileLeases

ROOT=Path(__file__).resolve().parents[2]
DEVELOPMENT=('build','appdata','out','staging','.local-sdk','install','vendor','test-work')
# These are completed test runs, not user output directories. Only intermediate
# PNGs from numbered RIFE passes are eligible, never source anchors or MOV files.
RIFE_RUNS={
 'build/rife-phase1b-real/interpolation':'build/rife-phase1b-real/interpolated-200fps.mov',
 'build/rife-phase1/diagnostic-work':'build/rife-phase1/diagnostic-200fps.mov',
 **{f'build/rife-phase1/slice-x{n}':f'build/rife-phase1/slice-x{n}.mov' for n in (2,4,16)},
 'build/rife-phase1b-check/final/interpolation':'build/rife-phase1b-check/final/interpolated-200fps.mov',
 'build/rife-phase1b-check/eof':'build/rife-phase1b-check/eof.mov',
}


def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()


def project_processes(all_users=False):
    """Record project references only; never dump command lines or environments."""
    references=set();unknown=[]
    prefix=str(ROOT)+'/'
    for entry in Path('/proc').iterdir():
        if not entry.name.isdigit():continue
        try:
            if not all_users and entry.stat().st_uid != os.getuid():continue
            for target in (entry/'cwd',entry/'exe'):
                try:
                    path=os.readlink(target).removesuffix(' (deleted)')
                    if path.startswith(prefix):references.add(path)
                except OSError:pass
            for fd in (entry/'fd').iterdir():
                try:
                    path=os.readlink(fd).removesuffix(' (deleted)')
                    if path.startswith(prefix):references.add(path)
                except OSError:pass
            for arg in (entry/'cmdline').read_bytes().split(b'\0'):
                text=arg.decode(errors='replace')
                if text.startswith(prefix) and '\n' not in text and len(text)<4096:references.add(text)
            for line in (entry/'maps').read_text().splitlines():
                values=line.split(maxsplit=5)
                if len(values)==6 and values[5].startswith(prefix):references.add(values[5])
        except PermissionError:unknown.append(entry.name)
        except (ProcessLookupError,FileNotFoundError):pass
    return sorted(references),unknown


def active_run(run, refs):
    prefix=str(ROOT/run)+'/'
    return any(p==prefix[:-1] or p.startswith(prefix) for p in refs)


def approved_runs(refs):
    result={}
    for run,output in RIFE_RUNS.items():
        work=ROOT/run;final=ROOT/output;report=work/'report.json'
        try:
            if work.is_symlink() or final.is_symlink() or active_run(run,refs):continue
            r=json.loads(report.read_text())
            if not (work/'source').is_dir() or not list((work/'source').glob('*.png')):continue
            if sha(final)!=r['output_sha256']:continue
            result[run]={'output':output,'output_sha256':r['output_sha256'],
                         'reason':'completed run; keep source anchors, final video and all reports; numbered RIFE intermediate PNGs reproducible'}
        except (OSError,ValueError,KeyError):continue
    return result


def snapshot(path):
    s=path.lstat()
    return dict(size=s.st_size,blocks=s.st_blocks*512,uid=s.st_uid,dev=s.st_dev,ino=s.st_ino,
                mtime_ns=s.st_mtime_ns,nlink=s.st_nlink,symlink=stat.S_ISLNK(s.st_mode),regular=stat.S_ISREG(s.st_mode))


def eligible(relative, data, runs, tracked):
    if relative in tracked or not data['regular'] or data['uid']!=os.getuid():return None
    for run in runs:
        prefix=run+'/'
        if relative.startswith(prefix):
            tail=relative[len(prefix):].split('/')
            if len(tail)==2 and tail[0] in ('x2','x4','x8','x16','delivery') and re.fullmatch(r'\d{8}\.png',tail[1]):
                p=ROOT/relative
                if any(parent.is_symlink() for parent in p.parents if parent!=ROOT):return None
                with p.open('rb') as f:
                    if f.read(8)==b'\x89PNG\r\n\x1a\n':return run
    return None


def inventory(destination):
    if not destination.is_relative_to(ROOT/'test-work/reports'):
        raise RuntimeError('Inventory reports must stay inside project test-work/reports')
    destination.mkdir(parents=True,exist_ok=False)
    refs,unknown=project_processes()
    runs=approved_runs(refs)
    tracked=set(subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0'))
    status=subprocess.check_output(['git','status','--short'],cwd=ROOT,text=True)
    (destination/'git-status-before.txt').write_text(status)
    totals=defaultdict(lambda:Counter(files=0,logical_bytes=0,allocated_bytes=0))
    kinds=defaultdict(lambda:Counter(files=0,logical_bytes=0))
    seen=set();candidates=[];candidate_inodes=defaultdict(list)
    with gzip.open(destination/'all-files.jsonl.gz','wt') as listing:
        for base in DEVELOPMENT:
            start=ROOT/base
            if not start.exists() or start.is_symlink():continue
            for parent,dirs,files in os.walk(start,followlinks=False):
                # Inventory own report files separately after the snapshot, avoiding self-read.
                if Path(parent)==destination:dirs[:]=[];continue
                symlinks=[d for d in dirs if (Path(parent)/d).is_symlink()]
                dirs[:]=[d for d in dirs if d not in symlinks]
                for name in sorted(files+symlinks):
                    p=Path(parent)/name
                    try:s=snapshot(p)
                    except FileNotFoundError:continue
                    relative=p.relative_to(ROOT).as_posix()
                    suffix=p.suffix.lower() or '(none)'
                    if '.so' in p.name:suffix='.so*'
                    bucket='/'.join(p.relative_to(ROOT).parts[:2])
                    totals[bucket].update(files=1,logical_bytes=s['size'])
                    if s['regular'] and (s['dev'],s['ino']) not in seen:
                        totals[bucket]['allocated_bytes']+=s['blocks'];seen.add((s['dev'],s['ino']))
                    kinds[suffix].update(files=1,logical_bytes=s['size'])
                    run=eligible(relative,s,runs,tracked)
                    row=dict(path=relative,type=suffix,tracked=relative in tracked,**s,
                             decision='safe-intermediate' if run else 'retain-or-proposal')
                    listing.write(json.dumps(row)+'\n')
                    if run:
                        row['run']=run;candidates.append(row);candidate_inodes[(s['dev'],s['ino'])].append(row)
    allocated=sum(v[0]['blocks'] for v in candidate_inodes.values() if len(v)==v[0]['nlink'])
    plan=dict(project=str(ROOT),created=time.time(),runs=runs,files=candidates,
              candidate_count=len(candidates),logical_bytes=sum(f['size'] for f in candidates),
              allocated_bytes_reclaimable=allocated,active_project_references=refs,
              inaccessible_processes=unknown)
    (destination/'safe-delete-plan.json').write_text(json.dumps(plan,indent=2)+'\n')
    summary=dict(directories=dict(sorted(totals.items())),file_types=dict(sorted(kinds.items())),
                 safe_candidates={k:plan[k] for k in ('candidate_count','logical_bytes','allocated_bytes_reclaimable')})
    (destination/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    lines=['# Dry-run: retained directories / proposals only','',
           'No deletion of old build trees, SDKs, caches, source media, final RIFE MOVs, reference inputs or pending manual reviews.',
           'All other files are retained. Decisions below require review of provenance/dependencies before deletion.','']
    for path,total in sorted(totals.items(),key=lambda v:v[1]['logical_bytes'],reverse=True):
        reason='shared SDK/build, references, pending review or provenance not verified'
        if 'rife-phase2' in path or 'rife-gui' in path:reason='pending RIFE GUI manual review / intentionally persistent results'
        if 'scrolltext' in path:reason='ScrollText legacy regression/reference/review bundle; retain until provenance and dependencies approved'
        if 'p2-' in path or 'ae-' in path:reason='SpeedZoom legacy exports/build/reference; proposal only, no blanket deletion'
        lines.append(f'- `{path}`: {total["logical_bytes"]} bytes — {reason}.')
    (destination/'proposals.md').write_text('\n'.join(lines)+'\n')
    print(json.dumps({'report':str(destination),'safe':summary['safe_candidates']},indent=2))


def apply(plan_path):
    plan_path=plan_path.resolve()
    if not plan_path.is_relative_to(ROOT/'test-work/reports'):raise RuntimeError('Plan must be in project test-work/reports')
    plan=json.loads(plan_path.read_text())
    if plan['project']!=str(ROOT):raise RuntimeError('Wrong project')
    if (plan_path.parent/'cleanup-result.json').exists():raise RuntimeError('Plan already applied')
    refs,unknown=project_processes()
    # Protected desktop services need no elevated inspection: exclusive kernel
    # leases below verify absence of readers/writers/mappings globally instead.
    tracked=set(subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0'))
    runs=approved_runs(refs)
    files=plan['files']
    for row in files:
        p=ROOT/row['path']
        if p.is_absolute() and not p.resolve().is_relative_to(ROOT):raise RuntimeError('Escaped project')
        if snapshot(p)!={k:row[k] for k in snapshot(p)}:raise RuntimeError(f'File changed: {row["path"]}')
        if eligible(row['path'],row,runs,tracked)!=row['run']:raise RuntimeError(f'No longer eligible: {row["path"]}')
        if str(p) in refs:raise RuntimeError('File currently in use')
    before=os.statvfs(ROOT).f_bavail*os.statvfs(ROOT).f_frsize
    removed=[];inodes=defaultdict(list)
    with FileLeases([ROOT/row['path'] for row in files]) as leases,(plan_path.parent/'cleanup-actions.jsonl').open('x',buffering=1) as journal:
        for row in files:
            p=ROOT/row['path']
            # Exact regular-file list, no rm -rf, no directory or wildcard deletion.
            actual=snapshot(p);expected={k:row[k] for k in actual}
            expected['nlink']-=len(inodes[(row['dev'],row['ino'])])
            if actual!=expected:raise RuntimeError('File changed during cleanup')
            if leases.broken:raise RuntimeError('New access to candidate detected; stopped')
            p.unlink();removed.append(row['path']);inodes[(row['dev'],row['ino'])].append(row)
            journal.write(json.dumps({'deleted':row['path'],'dev':row['dev'],'ino':row['ino']})+'\n')
    after=os.statvfs(ROOT).f_bavail*os.statvfs(ROOT).f_frsize
    reclaimed=sum(v[0]['blocks'] for v in inodes.values() if len(v)==v[0]['nlink'])
    result=dict(removed_files=removed,count=len(removed),allocated_bytes_reclaimed=reclaimed,
                filesystem_free_before=before,filesystem_free_after=after,filesystem_free_delta=after-before,
                exclusive_kernel_leases=True,protected_processes=unknown)
    (plan_path.parent/'cleanup-result.json').write_text(json.dumps(result,indent=2)+'\n')
    (plan_path.parent/'git-status-after.txt').write_text(subprocess.check_output(['git','status','--short'],cwd=ROOT,text=True))
    print(json.dumps({k:v for k,v in result.items() if k!='removed_files'},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--report',type=Path);p.add_argument('--apply-plan',type=Path)
    a=p.parse_args()
    if a.apply_plan:apply(a.apply_plan)
    elif a.report:inventory(a.report.resolve())
    else:p.error('Use --report for dry-run, or --apply-plan for the exact previously saved safe list')
