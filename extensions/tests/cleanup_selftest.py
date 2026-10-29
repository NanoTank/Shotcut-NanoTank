#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Deletion guards and cancellation tests, using only synthetic owned fixtures."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import unittest
from unittest.mock import patch

from workspace import Workspace,Registry,atomic_json,process_table
from filelease import FileLeases


if len(sys.argv)>1 and sys.argv[1]=='--cancel-helper':
    w=Workspace('rife','cancel',project=Path(sys.argv[2]))
    print(json.dumps({'path':str(w.path)}),flush=True)
    leaf="import os,time; from pathlib import Path; Path("+repr(str(w.path/'leaf.pid'))+").write_text(str(os.getpid())); time.sleep(60)"
    parent="import subprocess,sys,time; subprocess.Popen([sys.executable,'-c',"+repr(leaf)+"],start_new_session=True); time.sleep(60)"
    w.run([sys.executable,'-c',parent],check=True)
    raise SystemExit('Cancellation did not happen')


suite=Workspace('cleanup','safety')
fake=suite.path/'fake-project';fake.mkdir()


class CleanupSafety(unittest.TestCase):
    def workspace(self,manual=False):
        return Workspace('speedzoom','case',manual=manual,project=fake,signals=False)

    def test_success_deletes_only_owned_workspace(self):
        sentinel=fake/'user-video.mov';sentinel.write_bytes(b'USER DATA')
        w=self.workspace();(w.path/'export.mkv').write_bytes(b'TEST ONLY')
        (w.path/'external.txt').symlink_to(sentinel)
        (w.path/'external-directory').symlink_to(fake,target_is_directory=True)
        w.success()
        self.assertFalse(w.path.exists());self.assertEqual(sentinel.read_bytes(),b'USER DATA')
        self.assertFalse((w.report_path/'external.txt').exists())

    def test_manual_hold_requires_explicit_release(self):
        w=self.workspace(True);(w.path/'approval.mov').write_bytes(b'REVIEW')
        w.success();self.assertTrue(w.path.exists())
        self.assertEqual(w.registry.remove(w.id,True)['action'],'retain')
        w.registry.approve(w.id)
        self.assertEqual(w.registry.remove(w.id,False)['action'],'would-delete')
        self.assertTrue(w.path.exists());w.registry.remove(w.id,True);self.assertFalse(w.path.exists())

    def test_active_lock_blocks_cleanup_even_if_record_changed(self):
        w=self.workspace();record=dict(w.data,state='passed');atomic_json(w.record_path,record)
        self.assertEqual(w.registry.remove(w.id,True)['reason'],'active lease')
        self.assertTrue(w.path.exists());w.success()

    def test_failed_run_preserves_diagnosis(self):
        w=self.workspace();(w.path/'failure.log').write_text('diagnosis')
        w.finish();self.assertTrue(w.path.exists())
        self.assertEqual(w.registry.remove(w.id,True)['action'],'retain')

    def test_open_file_prevents_cleanup_without_process_inspection(self):
        w=self.workspace();path=w.path/'video.mkv';path.write_bytes(b'OWNED TEST')
        w.data['state']='passed';atomic_json(w.record_path,w.data);w.closed=True;w.lease.close()
        script='import sys,time; f=open(sys.argv[1],"rb"); print("ready",flush=True); time.sleep(30)'
        p=subprocess.Popen([sys.executable,'-c',script,str(path)],stdout=subprocess.PIPE,text=True)
        try:
            self.assertEqual(p.stdout.readline().strip(),'ready')
            result=w.registry.remove(w.id,True)
            self.assertEqual(result['action'],'retain');self.assertEqual(path.read_bytes(),b'OWNED TEST')
        finally:p.terminate();p.wait()
        self.assertEqual(w.registry.remove(w.id,True)['action'],'delete')

    def test_new_reader_requests_abort_a_held_lease(self):
        w=self.workspace();path=w.path/'candidate.png';path.write_bytes(b'TEST ONLY')
        code='import os,sys; os.open(sys.argv[1],os.O_RDONLY|os.O_NONBLOCK)'
        with FileLeases([path]) as lease:
            p=w.run([sys.executable,'-c',code,str(path)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=5)
            self.assertNotEqual(p.returncode,0)
            with self.assertRaisesRegex(RuntimeError,'requested|lost'):lease.verify()
            self.assertEqual(path.stat().st_size,9)
        self.assertEqual(path.read_bytes(),b'TEST ONLY');w.success()

    def test_process_input_and_timeout_cleanup(self):
        w=self.workspace()
        echoed=w.run([sys.executable,'-c','import sys,time; time.sleep(.3); sys.stdout.buffer.write(sys.stdin.buffer.read())'],input=b'owned-input',capture_output=True,check=True)
        self.assertEqual(echoed.stdout,b'owned-input')
        with self.assertRaises(subprocess.TimeoutExpired):
            w.run([sys.executable,'-c','import time; time.sleep(30)'],timeout=.1)
        w.success();self.assertFalse(w.path.exists())

    def test_tracked_files_prevent_deletion(self):
        w=self.workspace();(w.path/'tracked.txt').write_text('tracked sentinel')
        w.data['state']='passed';w.archive();atomic_json(w.record_path,w.data)
        w.closed=True;w.lease.close()
        name=(w.path/'tracked.txt').relative_to(fake).as_posix()
        with patch.object(Registry,'tracked',return_value=[name]):
            with self.assertRaisesRegex(RuntimeError,'Git-tracked'):w.registry.remove(w.id,True)
        self.assertTrue(w.path.exists());w.registry.remove(w.id,True)

    def test_nested_repository_prevents_deletion(self):
        w=self.workspace();(w.path/'.git').mkdir();w.data['state']='passed'
        atomic_json(w.record_path,w.data);w.closed=True;w.lease.close()
        with self.assertRaisesRegex(RuntimeError,'nested Git'):w.registry.remove(w.id,True)
        (w.path/'.git').rmdir();w.registry.remove(w.id,True)

    def test_replaced_or_foreign_directory_prevents_deletion(self):
        w=self.workspace();w.data['state']='passed';atomic_json(w.record_path,w.data)
        w.closed=True;w.lease.close()
        original=w.path.with_name(w.path.name+'-original');w.path.rename(original);w.path.mkdir()
        with self.assertRaisesRegex(RuntimeError,'replaced'):w.registry.remove(w.id,True)
        w.path.rmdir();original.rename(w.path)
        record=dict(w.data,identity=[*w.data['identity'][:2],w.data['identity'][2]+1])
        atomic_json(w.record_path,record)
        with self.assertRaises(RuntimeError):w.registry.remove(w.id,True)
        self.assertTrue(w.path.exists());atomic_json(w.record_path,w.data);w.registry.remove(w.id,True)

    def test_symlinked_component_cannot_escape(self):
        root=fake/'another';root.mkdir(exist_ok=True)
        registry=Registry(root);(registry.root/'rife').symlink_to(fake,target_is_directory=True)
        with self.assertRaisesRegex(RuntimeError,'symlink'):Workspace('rife','escape',project=root,signals=False)

    def test_other_project_root_is_refused_before_creation(self):
        with self.assertRaisesRegex(RuntimeError,'outside'):Registry('/tmp')

    def test_signal_cancels_descendants_in_other_sessions_before_cleanup(self):
        p=subprocess.Popen([sys.executable,__file__,'--cancel-helper',str(fake)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        info=json.loads(p.stdout.readline());path=Path(info['path']);leaf=path/'leaf.pid'
        deadline=time.monotonic()+10
        while not leaf.exists() and time.monotonic()<deadline:time.sleep(.05)
        self.assertTrue(leaf.exists());pid=int(leaf.read_text())
        time.sleep(.3);p.terminate();p.communicate(timeout=15)
        self.assertFalse(path.exists())
        table=process_table();self.assertTrue(pid not in table or table[pid][2]=='Z')

    def test_legacy_plan_removes_exact_png_hardlinks_only(self):
        import hashlib
        import cleanup_inventory as inventory
        project=fake/'legacy-fixture';work=project/'build/rife/test'
        for folder in ('source','x8','delivery'):(work/folder).mkdir(parents=True,exist_ok=True)
        anchor=work/'source/00000001.png';anchor.write_bytes(b'\x89PNG\r\n\x1a\nsource fixture')
        generated=work/'x8/00000001.png';generated.write_bytes(b'\x89PNG\r\n\x1a\ngenerated fixture')
        os.link(generated,work/'delivery/00000001.png')
        final=project/'build/rife/result.mov';final.write_bytes(b'PERSISTENT TEST RESULT')
        (work/'report.json').write_text(json.dumps({'output_sha256':hashlib.sha256(final.read_bytes()).hexdigest()}))
        destination=project/'test-work/reports/inventory'
        with patch.multiple(inventory,ROOT=project,DEVELOPMENT=('build',),RIFE_RUNS={'build/rife/test':'build/rife/result.mov'}),patch.object(inventory,'project_processes',return_value=([],[])):
            inventory.inventory(destination)
            plan=json.loads((destination/'safe-delete-plan.json').read_text())
            self.assertEqual(plan['candidate_count'],2)
            expected=generated.stat().st_blocks*512
            inventory.apply(destination/'safe-delete-plan.json')
            result=json.loads((destination/'cleanup-result.json').read_text())
        self.assertEqual(result['allocated_bytes_reclaimed'],expected)
        self.assertTrue(anchor.exists());self.assertTrue(final.exists());self.assertFalse(generated.exists())


if __name__=='__main__':
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(CleanupSafety))
    if result.wasSuccessful():
        (suite.path/'passed.json').write_text(json.dumps({'tests':result.testsRun,'successful':True})+'\n')
        suite.success();print('Cleanup proof:',suite.report_path)
    raise SystemExit(0 if result.wasSuccessful() else 1)
