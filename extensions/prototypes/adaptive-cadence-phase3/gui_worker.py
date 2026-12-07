# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Private Shotcut worker for diagnosis, verification, plan and approval."""
import argparse
import json
import os
from pathlib import Path
import signal
import subprocess
import sys

# Isolated Python deliberately excludes the script directory from sys.path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from artifacts import ANALYSIS, PLAN, INTEGRITY, load, require
from quick_analysis import analyze as quick
from quick_decode import MediaError


def emit(document=None, **fields):
    print(json.dumps(document if document is not None else fields, ensure_ascii=False,
                     separators=(",", ":"), allow_nan=False), flush=True)


def progress(**fields):
    emit(event="progress", **fields)


def trusted(path, kind, expected):
    document = load(path, kind)
    require(document[INTEGRITY] == expected, "Session artifact changed")
    return document


def write_report(destination, document):
    staged = destination.with_suffix('.pending')
    try:
        with staged.open('x', encoding='utf-8') as output:
            json.dump(document, output, ensure_ascii=False, separators=(',', ':'), allow_nan=False)
        os.link(staged, destination)
    finally:
        staged.unlink(missing_ok=True)


def verify(source, session, stream):
    from analysis_engine import analyze

    report = analyze(source, stream_index=stream, progress=progress)
    write_report(session/'verification.json', report)
    search = report['hypothesis_search']
    audit = search['attempts'][-1].get('audit', {}) if search['accepted'] else {}
    return dict(seal=report[INTEGRITY], frames=report['native_timeline']['frames'],
                format=report['native_timeline']['format'], confirmed=len(report['confirmed_by_hypothesis']),
                accepted=search['accepted'], audit={k: audit[k] for k in ('confirmed', 'contradicted',
                                                'coverage_share', 'confirmation_share') if k in audit})


def make_plan(source, session, expected):
    from repair_plan import build, check_source

    progress(phase='checking_source_identity')
    report = trusted(session/'verification.json', ANALYSIS, expected)
    check_source(source, report['source'])
    progress(phase='building_native_plan')
    plan = build(report)
    write_report(session/'plan.json', plan)
    decisions, slots = plan['decisions'], plan['native_plan']['slots']
    evidence = {r['index']:r['reason'] for r in report['hypothesis_search']['content_gate']}
    proposed = [dict(index=i, pts=decisions[i]['pts'], duration=decisions[i]['display_duration'],
                     reason=evidence[i], left=slots[i]['left'], right=slots[i]['right'])
                for i in plan['proposed_indices']]
    return dict(seal=plan[INTEGRITY], proposed=proposed,
                preserved=len(plan['protected_original_indices']), uncertain=len(plan['uncertain_indices']),
                qualification=plan['native_plan']['qualification']['reasons'])


def approve(source, session, expected):
    from approval import selection
    from repair_plan import check_source

    progress(phase='checking_source_identity')
    plan = trusted(session/'plan.json', PLAN, expected)
    check_source(source, plan['source'])
    slots = json.loads((session/'selection.json').read_text(encoding='utf-8'))
    approval = selection(plan, 'slots', slots)
    progress(phase='writing_approval')
    write_report(session/'approval.json', approval)
    return dict(count=len(approval['slots']), seal=approval[INTEGRITY])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', choices=('quick', 'verify', 'plan', 'approve'))
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--session', type=Path, required=True)
    parser.add_argument('--tools', type=Path, required=True)
    parser.add_argument('--stream', type=int, required=True)
    parser.add_argument('--gaps', default='')
    parser.add_argument('--seal', default='')
    args = parser.parse_args()

    def stop(*_):
        raise KeyboardInterrupt

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    try:
        os.environ['PATH'] = str(args.tools.resolve(strict=True))
        # Full verification uses TemporaryFile for native-timestamp records.
        os.environ['TMPDIR'] = str(args.session.resolve(strict=True))
        source = args.source.resolve(strict=True)
        require(source.is_file(), 'Source must be a regular file')
        stream = args.stream if args.stream >= 0 else None
        if args.stage == 'quick':
            manual = tuple(map(int, args.gaps.split(','))) if args.gaps else ()
            require(len(manual) <= 4 and all(2 <= n <= 30 for n in manual), 'Invalid manual cadence')
            result = quick(source, emit, manual=manual, stream_index=stream, share_process_group=True)
        elif args.stage == 'verify':
            result = verify(source, args.session, stream)
        elif args.stage == 'plan':
            result = make_plan(source, args.session, args.seal)
        else:
            result = approve(source, args.session, args.seal)
        emit(event='result', data=result)
    except KeyboardInterrupt:
        return 130
    except (OSError, ValueError, MediaError, KeyError, subprocess.SubprocessError) as error:
        # Process errors can include the source file name, paths or tool internals.
        emit(event='error', kind='source_changed' if 'Source content or size differs' in str(error)
             else 'media' if isinstance(error, MediaError) else 'stage_failed')
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
