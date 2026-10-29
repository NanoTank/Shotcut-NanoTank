#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused storage-plan guards; only generated fixtures in central test storage."""
import json
import os
from pathlib import Path
import unittest
from unittest.mock import patch
from workspace import Workspace
import cleanup_inventory as cleanup

w=Workspace('cleanup','storage-safety');fake=w.path/'project';fake.mkdir()
(fake/'test-work/reports').mkdir(parents=True)
class StorageSafety(unittest.TestCase):
    def plan(self, name, change=None):
        target=fake/f'build/local/CMakeFiles/{name}.o';target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(b'REBUILDABLE OBJECT')
        report=fake/'test-work/reports'/name;report.mkdir()
        row=dict(path=str(target.relative_to(fake)),snapshot=cleanup.snapshot(target),action='unlink',sha256=cleanup.sha(target))
        if change:change(row)
        plan=report/'storage-plan.json';plan.write_text(json.dumps(dict(project=str(fake),actions=[row])))
        return target,plan
    def run_plan(self, plan):
        with patch.object(cleanup,'ROOT',fake),patch.object(cleanup,'project_processes',return_value=([],[])),patch('subprocess.check_output',return_value=b''):
            cleanup.apply_storage(plan)
    def test_exact_object_deleted(self):
        target,plan=self.plan('exact');self.run_plan(plan);self.assertFalse(target.exists())
    def test_changed_file_preserved(self):
        target,plan=self.plan('changed');target.write_bytes(b'changed')
        with self.assertRaises(RuntimeError):self.run_plan(plan)
        self.assertTrue(target.exists())
    def test_unknown_build_class_preserved(self):
        target,plan=self.plan('unknown',lambda row:row.update(path='build/integration-sdk/private.o'))
        protected=fake/'build/integration-sdk/private.o';protected.parent.mkdir();protected.write_bytes(target.read_bytes())
        data=json.loads(plan.read_text());data['actions'][0]['snapshot']=cleanup.snapshot(protected);plan.write_text(json.dumps(data))
        with self.assertRaises(RuntimeError):self.run_plan(plan)
        self.assertTrue(protected.exists())
    def test_open_file_preserved(self):
        target,plan=self.plan('open')
        with target.open('rb'):self.run_plan(plan)
        self.assertTrue(target.exists())
    def test_identical_runtime_link(self):
        target,plan=self.plan('runtime')
        source=fake/'.local-sdk/runtime/Shotcut.app/lib/test.so';source.parent.mkdir(parents=True);source.write_bytes(target.read_bytes())
        data=json.loads(plan.read_text());data['actions'][0].update(action='shared-runtime-link',source=str(source.relative_to(fake)),source_sha256=cleanup.sha(source),source_snapshot=cleanup.snapshot(source));plan.write_text(json.dumps(data))
        self.run_plan(plan);self.assertTrue(target.is_symlink());self.assertEqual(target.read_bytes(),source.read_bytes())
result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(StorageSafety))
if result.wasSuccessful():
    (w.path/'passed.json').write_text(json.dumps(dict(tests=result.testsRun,success=True))+'\n');w.success();print(w.report_path)
raise SystemExit(not result.wasSuccessful())
