#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Central test-owned workspaces. Never use these directories for user media.

Only registered runs under test-work/<component>/ may be removed. Shared builds,
SDK caches, legacy directories and production RIFE output are never adopted.
"""
import argparse
import atexit
import fcntl
import json
import os
from pathlib import Path
import re
import shutil
import signal
import stat
import subprocess
import tempfile
import time
import uuid
from filelease import FileLeases

ROOT = Path(__file__).resolve().parents[2]
SLUG = re.compile(r'^[a-z][a-z0-9_-]{0,47}$')


def process_table():
    table={}
    for path in Path('/proc').glob('[0-9]*/stat'):
        try:
            fields=path.read_text().rsplit(')',1)[1].split()
            table[int(path.parent.name)]=(int(fields[1]),fields[19],fields[0])
        except (OSError,IndexError,ValueError):pass
    return table


def remember_children(known):
    table=process_table()
    changed=True
    while changed:
        changed=False
        for pid,(parent,start,state) in table.items():
            if pid not in known and parent in known and parent in table and table[parent][1]==known[parent]:
                known[pid]=start;changed=True
    return table


def stop_children(known):
    table=remember_children(known)
    def living(table):
        return [p for p,t in known.items() if p in table and table[p][1]==t and table[p][2]!='Z']
    for pid in reversed(living(table)):
        try:os.kill(pid,signal.SIGTERM)
        except ProcessLookupError:pass
    deadline=time.monotonic()+5
    while living(process_table()) and time.monotonic()<deadline:time.sleep(.05)
    for pid in living(process_table()):
        try:os.kill(pid,signal.SIGKILL)
        except ProcessLookupError:pass
    deadline=time.monotonic()+2
    while living(process_table()) and time.monotonic()<deadline:time.sleep(.05)
    if living(process_table()):raise RuntimeError('Owned subprocesses still active; retain workspace')


def atomic_json(path, value):
    temp = path.with_name(path.name+'.'+uuid.uuid4().hex+'.tmp')
    temp.write_text(json.dumps(value, indent=2)+'\n')
    os.replace(temp, path)


class Registry:
    def __init__(self, project=ROOT):
        self.project = Path(project).resolve()
        if self.project!=ROOT and not self.project.is_relative_to(ROOT/'test-work'):
            raise RuntimeError('Cleanup root is outside the ShotcutNanoTank project')
        self.root = self.project/'test-work'
        if self.root.is_symlink():
            raise RuntimeError('test-work must not be a symlink')
        self.root.mkdir(exist_ok=True)
        self.registry = self.root/'.registry'
        if self.registry.is_symlink():
            raise RuntimeError('registry must not be a symlink')
        self.registry.mkdir(exist_ok=True)

    def record(self, run_id):
        if not re.fullmatch(r'[0-9a-f]{32}', run_id):
            raise RuntimeError('Invalid registered run ID')
        path = self.registry/(run_id+'.json')
        if path.is_symlink():
            raise RuntimeError('Registry record is a symlink')
        data = json.loads(path.read_text())
        if data['id'] != run_id:
            raise RuntimeError('Record identity mismatch')
        return path, data

    def checked_path(self, data):
        component, name = data['component'], data['name']
        if not SLUG.fullmatch(component) or '/' in name or name in ('.','..'):
            raise RuntimeError('Invalid workspace location')
        parent = self.root/component
        path = parent/name
        if self.root.is_symlink() or parent.is_symlink() or path.is_symlink():
            raise RuntimeError('Refusing symlinked workspace ancestry')
        st = path.lstat()
        if st.st_uid != os.getuid():
            raise RuntimeError('Workspace belongs to another user')
        if not stat.S_ISDIR(st.st_mode) or [st.st_dev, st.st_ino, st.st_uid] != data['identity']:
            raise RuntimeError('Workspace was replaced or ownership changed')
        marker = path/'.test-owner.json'
        if marker.is_symlink() or json.loads(marker.read_text()) != {'id':data['id'],'token':data['token']}:
            raise RuntimeError('Workspace ownership marker mismatch')
        if path.resolve().parent != parent.resolve() or parent.resolve().parent != self.root:
            raise RuntimeError('Workspace escaped test-work')
        return path

    def tracked(self):
        return subprocess.check_output(['git','ls-files','-z'], cwd=self.project).decode().split('\0')

    def remove(self, run_id, apply=False):
        record, data = self.record(run_id)
        with (self.registry/(run_id+'.lock')).open('a+') as lease:
            try:
                fcntl.flock(lease, fcntl.LOCK_EX|fcntl.LOCK_NB)
            except BlockingIOError:
                return {'id':run_id,'action':'retain','reason':'active lease'}
            record,data=self.record(run_id)
            table=process_table()
            if any(pid in table and table[pid][1]==start and table[pid][2]!='Z' for pid,start in data.get('children',[])):
                return {'id':run_id,'action':'retain','reason':'owned subprocesses still active'}
            if data['state'] not in ('passed','approved','cancelled'):
                return {'id':run_id,'action':'retain','reason':data['state']}
            if data['retention']=='manual' and data['state']!='approved':
                return {'id':run_id,'action':'retain','reason':'manual approval pending'}
            path = self.checked_path(data)
            relative = path.relative_to(self.project).as_posix()+'/'
            if any(p.startswith(relative) for p in self.tracked() if p):
                raise RuntimeError('Workspace contains Git-tracked files')
            for _,dirs,files in os.walk(path,followlinks=False):
                if '.git' in dirs or '.git' in files:
                    raise RuntimeError('Workspace contains a nested Git repository')
            if not shutil.rmtree.avoids_symlink_attacks:
                raise RuntimeError('Safe directory deletion unavailable on this platform')
            result={'id':run_id,'path':str(path.relative_to(self.project)), 'action':'delete' if apply else 'would-delete'}
            if apply:
                files=[Path(p)/f for p,_,fs in os.walk(path,followlinks=False) for f in fs if not (Path(p)/f).is_symlink()]
                inodes={}
                for f in files:
                    s=f.stat();key=(s.st_dev,s.st_ino)
                    if key not in inodes:inodes[key]=[s.st_blocks*512,s.st_nlink,0]
                    inodes[key][2]+=1
                reclaimed=sum(blocks for blocks,links,count in inodes.values() if links==count)
                try:
                    with FileLeases(files):shutil.rmtree(path)
                except (OSError,RuntimeError) as e:
                    return {'id':run_id,'action':'retain','reason':f'File in use or exclusive access unavailable: {e}'}
                data['state']='cleaned';data['cleaned_at']=time.time()
                data['cleanup']={'files':len(files),'allocated_bytes_reclaimed':reclaimed}
                atomic_json(record,data)
            return result

    def approve(self, run_id):
        record,data=self.record(run_id)
        with (self.registry/(run_id+'.lock')).open('a+') as lease:
            fcntl.flock(lease,fcntl.LOCK_EX|fcntl.LOCK_NB)
            self.checked_path(data)
            if data['state'] not in ('review','failed'):
                raise RuntimeError('Only a completed pending review or diagnosed failure can be released')
            data['state']='approved';atomic_json(record,data)


class Workspace:
    def __init__(self, component, label, *, manual=False, project=ROOT, signals=True, report_files=None):
        if not SLUG.fullmatch(component) or not SLUG.fullmatch(label) or component=='reports':
            raise ValueError('Component and label must be simple slugs')
        self.registry=Registry(project)
        parent=self.registry.root/component
        if parent.is_symlink():raise RuntimeError('Component directory is a symlink')
        parent.mkdir(exist_ok=True)
        self.path=Path(tempfile.mkdtemp(prefix=label+'-',dir=parent))
        self.id=uuid.uuid4().hex
        self.report_path=self.registry.root/'reports'/self.id
        self.record_path=self.registry.registry/(self.id+'.json')
        st=self.path.stat()
        self.data=dict(id=self.id,component=component,name=self.path.name,token=uuid.uuid4().hex,
                       identity=[st.st_dev,st.st_ino,st.st_uid],state='active',
                       retention='manual' if manual else 'automatic',pid=os.getpid(),created_at=time.time(),children=[])
        atomic_json(self.path/'.test-owner.json',{'id':self.id,'token':self.data['token']})
        atomic_json(self.record_path,self.data)
        self.lease=(self.registry.registry/(self.id+'.lock')).open('a+')
        fcntl.flock(self.lease,fcntl.LOCK_EX|fcntl.LOCK_NB)
        self.closed=False;self.cancelled=False;self.handlers={}
        self.report_files = frozenset(report_files) if report_files is not None else None
        if signals:
            for sig in (signal.SIGTERM,signal.SIGINT):
                self.handlers[sig]=signal.getsignal(sig)
                signal.signal(sig,self.interrupt)
        atexit.register(self.finish)

    def interrupt(self, *_):
        if self.cancelled:return
        self.cancelled=True
        raise KeyboardInterrupt('Test cancelled')

    def run(self, args, **kwargs):
        """subprocess.run equivalent with an owned, cancellable process group."""
        check=kwargs.pop('check',False);timeout=kwargs.pop('timeout',None)
        capture=kwargs.pop('capture_output',False)
        if capture:kwargs.update(stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        input_data=kwargs.pop('input',None)
        if input_data is not None:
            if 'stdin' in kwargs:raise ValueError('stdin and input cannot both be supplied')
            kwargs['stdin']=subprocess.PIPE
        child=subprocess.Popen(args,start_new_session=True,**kwargs)
        table=process_table();known={child.pid:table[child.pid][1]} if child.pid in table else {}
        deadline=time.monotonic()+timeout if timeout else None
        try:
            while True:
                remember_children(known)
                new=[list(item) for item in known.items() if list(item) not in self.data['children']]
                if new:
                    self.data['children'].extend(new)
                    atomic_json(self.record_path,self.data)
                try:
                    out,err=child.communicate(input=input_data,timeout=.25)
                    break
                except subprocess.TimeoutExpired:
                    input_data=None
                    if deadline and time.monotonic()>deadline:raise
            result=subprocess.CompletedProcess(args,child.returncode,out,err)
            if check:result.check_returncode()
            return result
        finally:
            # Descendants may start their own sessions (GUI -> worker -> RIFE).
            # Track PID start times, not just one process group, before cleanup.
            stop_children(known)
            child.wait()

    def archive(self):
        if self.report_path.parent.is_symlink() or self.report_path.is_symlink():
            raise RuntimeError('Report directory is a symlink')
        self.report_path.mkdir(parents=True,exist_ok=True)
        budget=5*1024*1024
        for parent,dirs,files in os.walk(self.path,followlinks=False):
            dirs[:]=[d for d in dirs if not (Path(parent)/d).is_symlink()]
            for name in sorted(files):
                path=Path(parent)/name
                if path.suffix not in ('.json','.log','.txt','.xml','.mlt','.framemd5','.audio-sha256'):
                    continue
                relative = path.relative_to(self.path)
                if self.data['state'] == 'passed' and self.report_files is not None:
                    if relative.as_posix() not in self.report_files:
                        continue
                if path.is_symlink() or not path.is_file():continue
                size=path.stat().st_size
                if size>1024*1024 or size>budget:continue
                target=self.report_path/relative
                target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(path,target);budget-=size
        atomic_json(self.report_path/'workspace-summary.json',self.data)

    def success(self):
        self.data['state']='review' if self.data['retention']=='manual' else 'passed'
        self.finish()

    def finish(self):
        if self.closed:return
        self.closed=True
        if self.data['state']=='active':
            self.data['state']='cancelled' if self.cancelled else 'failed'
        self.data['finished_at']=time.time()
        try:
            self.registry.checked_path(self.data)
            self.archive()
            atomic_json(self.record_path,self.data)
        finally:
            fcntl.flock(self.lease,fcntl.LOCK_UN);self.lease.close()
            for sig,handler in self.handlers.items():signal.signal(sig,handler)
        if self.data['state']=='cancelled':
            # Incomplete cancelled jobs are not pending manual review.
            self.data['retention']='automatic';atomic_json(self.record_path,self.data)
        self.registry.remove(self.id,apply=True)
        _,self.data=self.registry.record(self.id)
        atomic_json(self.report_path/'workspace-summary.json',self.data)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('command',choices=('list','cleanup','approve'))
    p.add_argument('--id');p.add_argument('--apply',action='store_true')
    a=p.parse_args();registry=Registry()
    if a.command=='approve':
        if not a.id:p.error('--id is required; approval is always explicit')
        registry.approve(a.id);return
    for file in sorted(registry.registry.glob('*.json')):
        if a.id and file.stem!=a.id:continue
        if a.command=='list':print(file.read_text())
        else:
            try:print(json.dumps(registry.remove(file.stem,apply=a.apply)))
            except Exception as e:print(json.dumps({'id':file.stem,'action':'retain','reason':str(e)}))


if __name__=='__main__':main()
