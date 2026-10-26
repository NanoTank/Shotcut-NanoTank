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
    digest = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024*1024), b''):digest.update(block)
    return digest.hexdigest()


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


# Storage consolidation uses the same saved snapshots and exclusive file leases
# as legacy cleanup. Review entry points/media remain in place; only byte-identical
# pinned runtime copies become relative symlinks to the retained runtime seed.
RETIRED_OBJECT_BUILDS = ('local', 'local-before-move', 'plain-before-move', 'sdk', 'rife-phase2-sdk')


def storage_usage():
    totals = defaultdict(lambda: Counter(allocated_bytes=0, logical_bytes=0, paths=0))
    seen = set()
    for parent, dirs, files in os.walk(ROOT, followlinks=False):
        entries = [Path(parent)] + [Path(parent)/f for f in files]
        entries += [Path(parent)/d for d in dirs if (Path(parent)/d).is_symlink()]
        dirs[:] = sorted(d for d in dirs if not (Path(parent)/d).is_symlink())
        for p in entries:
            st = p.lstat(); relative = p.relative_to(ROOT)
            top = relative.parts[0] if relative.parts else '(root)'
            key = (st.st_dev, st.st_ino)
            for bucket in {top, '(total)'}:
                totals[bucket]['paths'] += 1
                if stat.S_ISREG(st.st_mode): totals[bucket]['logical_bytes'] += st.st_size
                if key not in seen: totals[bucket]['allocated_bytes'] += st.st_blocks*512
            seen.add(key)
    return dict(totals)


def storage_plan(destination):
    destination = destination.resolve()
    if not destination.is_relative_to(ROOT/'test-work/reports'):
        raise RuntimeError('Storage reports must stay in test-work/reports')
    destination.mkdir(parents=True, exist_ok=False)
    before = storage_usage()
    seed = ROOT/'.local-sdk/runtime/Shotcut.app'
    versions = (seed/'versions').read_text().splitlines()
    tracked = set(subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0'))
    refs, unknown = project_processes()
    actions = []; hashes = {}; records = []
    def fingerprint(p):
        st = p.stat(); key = (st.st_dev, st.st_ino, st.st_mtime_ns, st.st_size)
        if key not in hashes: hashes[key] = sha(p)
        return hashes[key]
    def append(p, kind, reason, source=None):
        relative = p.relative_to(ROOT).as_posix()
        data = snapshot(p)
        if relative in tracked or data['uid'] != os.getuid() or str(p) in refs:
            return
        if any(q.is_symlink() for q in p.parents if q != ROOT):return
        row = dict(path=relative, snapshot=data, action=kind, reason=reason)
        if data['symlink']:row['link'] = os.readlink(p)
        elif data['regular']:row['sha256'] = fingerprint(p)
        else:return
        if source:
            row['source'] = source.relative_to(ROOT).as_posix()
            row['source_sha256'] = fingerprint(source)
            row['source_snapshot'] = snapshot(source)
        actions.append(row)
    for name in RETIRED_OBJECT_BUILDS:
        build = ROOT/'build'/name
        cache = build/'CMakeCache.txt'
        if build.is_symlink() or not cache.is_file():continue
        text = cache.read_text()
        moved = name in ('local-before-move','plain-before-move') and 'CMAKE_PROJECT_NAME:STATIC=shotcut' in text
        if not moved and not any('CMAKE_HOME_DIRECTORY:INTERNAL='+v in text for v in (str(ROOT), '/work')):continue
        for p in build.rglob('*.o'):
            if p.is_file() and not p.is_symlink() and 'CMakeFiles' in p.parts:
                if moved:
                    with p.open('rb') as stream:header=stream.read(18)
                    if not (header[:4]==b'\x7fELF' and header[5]==1 and header[16:18]==b'\x01\x00'):continue
                append(p, 'unlink', 'Rebuildable object in retired build; integration-sdk retained')
    package = ROOT/'build/integration-appimage/Shotcut.AppDir'
    install = ROOT/'build/integration-install'
    manifest = ROOT/'out/nanotank-integration/nanotank-build.json'
    image_name = (ROOT/'out/nanotank-integration/APPIMAGE').read_text().strip()
    image = ROOT/'out/nanotank-integration'/image_name
    expected = image.with_suffix('.AppImage.sha256').read_text().split()[0]
    if image.is_file() and fingerprint(image) == expected and (package/'usr/bin/nanotank-build.json').is_file():
        saved = json.loads(manifest.read_text())
        if json.loads((package/'usr/bin/nanotank-build.json').read_text()) != saved:
            raise RuntimeError('Packaging tree provenance differs from retained AppImage')
        for parent, dirs, files in os.walk(package, followlinks=False):
            links = [d for d in dirs if (Path(parent)/d).is_symlink()]
            dirs[:] = [d for d in dirs if d not in links]
            for name in files+links:
                p = Path(parent)/name; relative = p.relative_to(package).as_posix()
                candidates=[]; generated=False
                if relative.startswith('usr/bin/'):
                    tail = relative[len('usr/bin/'):]
                    candidates=[install/tail,seed/tail]
                    if tail == 'nanotank-build.json':candidates=[manifest]
                    if tail == 'versions':
                        generated=p.read_text()==(seed/'versions').read_text()+f"NanoTank/shotcut {saved['commit']} dirty={saved['dirty']}\n"
                elif relative=='.DirIcon':generated=p.is_symlink() and os.readlink(p)=='org.nanotank.Shotcut.png'
                elif relative=='AppRun':candidates=[ROOT/'extensions/build/AppRun']
                elif relative in ('shotcut.png','org.nanotank.Shotcut.png'):candidates=[ROOT/'icons/shotcut-logo-64.png']
                elif relative=='org.nanotank.Shotcut.svg':candidates=[ROOT/'icons/shotcut-logo-64.svg']
                elif relative=='org.nanotank.Shotcut.desktop':
                    original=(ROOT/'packaging/linux/org.shotcut.Shotcut.desktop').read_text()
                    generated=p.read_text()==original.replace('Name=Shotcut','Name=Shotcut NanoTank').replace('Icon=org.shotcut.Shotcut','Icon=org.nanotank.Shotcut')
                for source in candidates:
                    if p.is_symlink():
                        generated |= source.is_symlink() and os.readlink(p)==os.readlink(source)
                    elif source.is_file() and not source.is_symlink():
                        generated |= p.stat().st_size==source.stat().st_size and fingerprint(p)==fingerprint(source)
                if generated:append(p,'unlink','Verified packaging copy; self-contained SHA256-verified AppImage retained')
                else:records.append(dict(path=str(p.relative_to(ROOT)),decision='retain-unverified-package-file'))
    for marker in (ROOT/'build').rglob('versions'):
        if marker.is_symlink() or not marker.is_file() or marker.is_relative_to(package):continue
        bundle = marker.parent
        if any(q.is_symlink() for q in marker.parents if q != ROOT):continue
        if not all(line in marker.read_text().splitlines() for line in versions):continue
        lib = bundle/'lib'
        if not lib.is_dir() or lib.is_symlink():continue
        for parent, dirs, files in os.walk(lib, followlinks=False):
            dirs[:] = [d for d in dirs if not (Path(parent)/d).is_symlink()]
            for name in files:
                p = Path(parent)/name
                if p.is_symlink() or not p.is_file():continue
                source = seed/p.relative_to(bundle)
                if source.is_symlink() or not source.is_file() or p.samefile(source):continue
                if p.stat().st_size==source.stat().st_size and fingerprint(p)==fingerprint(source):
                    append(p,'shared-runtime-link','Identical pinned runtime library/resource; old review path preserved',source)
    inodes=defaultdict(list)
    for row in actions:
        s=row['snapshot']
        if s['regular']:inodes[(s['dev'],s['ino'])].append(row)
    reclaim=sum(v[0]['snapshot']['blocks'] for v in inodes.values() if len(v)==v[0]['snapshot']['nlink'])
    plan=dict(project=str(ROOT),created=time.time(),before=before,actions=actions,
              allocated_bytes_reclaimable=reclaim,active_project_references=refs,
              inaccessible_processes=unknown,retained=records,
              protected=['.git','out','test-work/integration/combined-o_p95l4b',
                         '.local-sdk/runtime/Shotcut.app','build/integration-sdk','build/integration-install'])
    atomic_path=destination/'storage-plan.json.gz'
    with gzip.open(atomic_path,'wt') as stream:json.dump(plan,stream,indent=2)
    (destination/'retained.json').write_text(json.dumps(records,indent=2)+'\n')
    print(json.dumps(dict(report=str(destination),actions=len(actions),allocated_bytes_reclaimable=reclaim,
                         by_action=dict(Counter(r['action'] for r in actions)),unverified_package_files=len(records)),indent=2))


def apply_storage(plan_path):
    plan_path=plan_path.resolve()
    if not plan_path.is_relative_to(ROOT/'test-work/reports'):raise RuntimeError('Plan must stay in reports')
    with (gzip.open(plan_path,'rt') if plan_path.suffix=='.gz' else plan_path.open()) as stream:plan=json.load(stream)
    if plan['project']!=str(ROOT):raise RuntimeError('Wrong project')
    if (plan_path.parent/'storage-result.json').exists():raise RuntimeError('Plan already applied')
    tracked=set(subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0'))
    refs,unknown=project_processes()
    for row in plan['actions']:
        p=ROOT/row['path']
        if '..' in Path(row['path']).parts or not p.is_relative_to(ROOT/'build') or p.is_symlink()!=row['snapshot']['symlink']:
            raise RuntimeError('Candidate outside allowlisted build storage or replaced')
        if row['path'] in tracked or any(q.is_symlink() for q in p.parents if q!=ROOT):raise RuntimeError('Tracked/redirected candidate')
        if row['action'] not in ('unlink','shared-runtime-link'):raise RuntimeError('Unknown action')
        if row['action']=='unlink':
            retired=any(p.is_relative_to(ROOT/'build'/name) and p.suffix=='.o' and 'CMakeFiles' in p.parts for name in RETIRED_OBJECT_BUILDS)
            package=p.is_relative_to(ROOT/'build/integration-appimage/Shotcut.AppDir')
            if not (retired or package):raise RuntimeError('Deletion outside verified artifact classes')
        if snapshot(p)!=row['snapshot']:raise RuntimeError('Candidate changed: '+row['path'])
        if str(p) in refs:raise RuntimeError('Active candidate')
        if p.is_symlink():
            if os.readlink(p)!=row['link']:raise RuntimeError('Symlink changed')
        elif sha(p)!=row['sha256']:raise RuntimeError('Candidate hash changed')
        if row['action']=='shared-runtime-link':
            source=ROOT/row['source']
            if not source.resolve().is_relative_to(ROOT/'.local-sdk/runtime/Shotcut.app') or source.is_symlink():raise RuntimeError('Unexpected runtime source')
            if sha(source)!=row['source_sha256'] or row['source_sha256']!=row['sha256']:raise RuntimeError('Runtime hash changed')
    before=os.statvfs(ROOT).f_bavail*os.statvfs(ROOT).f_frsize
    completed=[];skipped=[];released=defaultdict(list);replacement_blocks=0
    # Acquire and release per file, preserving active files rather than invalidating
    # the entire audit. Kernel leases cover readers hidden by /proc permissions.
    with (plan_path.parent/'storage-actions.jsonl').open('x',buffering=1) as journal:
        for row in plan['actions']:
            p=ROOT/row['path'];s=row['snapshot'];key=(s['dev'],s['ino'])
            expected=dict(s);expected['nlink']-=len(released[key])
            if snapshot(p)!=expected:raise RuntimeError('Candidate changed during application')
            try:
                with FileLeases([p] if s['regular'] else []) as lease:
                    lease.verify()
                    if row['action']=='shared-runtime-link':
                        source=ROOT/row['source']
                        if snapshot(source)!=row['source_snapshot']:raise RuntimeError('Shared runtime changed')
                        temporary=p.with_name(p.name+'.storage-link')
                        if temporary.exists() or temporary.is_symlink():raise RuntimeError('Temporary link exists')
                        temporary.symlink_to(os.path.relpath(source,p.parent))
                        try:
                            lease.verify();os.replace(temporary,p)
                        finally:
                            if temporary.is_symlink():temporary.unlink()
                    else:p.unlink()
                if row['action']=='shared-runtime-link':replacement_blocks+=p.lstat().st_blocks*512
                completed.append(row);released[key].append(row)
                journal.write(json.dumps(dict(path=row['path'],action=row['action']))+'\n')
            except (OSError,RuntimeError) as error:
                skipped.append(dict(path=row['path'],reason=str(error)))
    # Remove only directories rendered empty inside the verified packaging tree.
    package=ROOT/'build/integration-appimage/Shotcut.AppDir'
    if package.is_dir():
        for parent,dirs,files in os.walk(package,topdown=False,followlinks=False):
            try:Path(parent).rmdir()
            except OSError:pass
    reclaimed=sum(v[0]['snapshot']['blocks'] for v in released.values()
                  if v and v[0]['snapshot']['regular'] and len(v)==v[0]['snapshot']['nlink'])
    result=dict(completed=len(completed),skipped=skipped,allocated_bytes_removed=reclaimed,
                replacement_allocated_bytes=replacement_blocks,allocated_bytes_reclaimed=reclaimed-replacement_blocks,
                filesystem_free_delta=os.statvfs(ROOT).f_bavail*os.statvfs(ROOT).f_frsize-before,
                exclusive_kernel_leases=True,after=storage_usage())
    (plan_path.parent/'storage-result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='after'},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--report',type=Path);p.add_argument('--apply-plan',type=Path)
    p.add_argument('--storage-report',type=Path);p.add_argument('--apply-storage-plan',type=Path)
    a=p.parse_args()
    if a.storage_report:storage_plan(a.storage_report)
    elif a.apply_storage_plan:apply_storage(a.apply_storage_plan)
    elif a.apply_plan:apply(a.apply_plan)
    elif a.report:inventory(a.report.resolve())
    else:p.error('Use --report for dry-run, or --apply-plan for the exact previously saved safe list')
