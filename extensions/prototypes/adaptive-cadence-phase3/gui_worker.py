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
from artifacts import QUICK, INTEGRITY, load, require, seal
from quick_analysis import analyze as quick
from quick_decode import MediaError, signature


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


def verify(source, session, expected):
    from removal import verify_source

    report = verify_source(source, trusted(session/'diagnosis.json', QUICK, expected), progress)
    write_report(session/'verification.json', report)
    return dict(seal=report[INTEGRITY], **{key: report[key] for key in
                ('frames', 'status', 'evidence', 'cadence', 'bit_depth')})


def make_plan(session, expected):
    from removal import VERIFICATION, make_plan as build

    progress(phase='building_native_plan')
    plan = build(trusted(session/'verification.json', VERIFICATION, expected))
    write_report(session/'plan.json', plan)
    return dict(seal=plan[INTEGRITY], **{key: plan[key] for key in
                ('rows', 'cadence', 'frames', 'output_frames', 'rate', 'output_rate',
                 'duration', 'output_duration', 'boundary_delta', 'bit_depth')})


def approve(session, expected):
    from removal import PLAN, approve as build

    plan = trusted(session/'plan.json', PLAN, expected)
    approval = build(plan)
    progress(phase='writing_approval')
    write_report(session/'approval.json', approval)
    return dict(count=approval['removal_count'], seal=approval[INTEGRITY])


def render(source, session, expected, output, encoder, quality):
    from removal import APPROVAL, PLAN, export

    approval = trusted(session/'approval.json', APPROVAL, expected)
    plan = trusted(session/'plan.json', PLAN, approval['plan'])
    require(output is not None, 'Output is required')
    return export(source, output, plan, approval, encoder, quality, progress)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', choices=('quick', 'verify', 'plan', 'approve', 'render'))
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--session', type=Path, required=True)
    parser.add_argument('--tools', type=Path, required=True)
    parser.add_argument('--stream', type=int, required=True)
    parser.add_argument('--gaps', default='')
    parser.add_argument('--seal', default='')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--encoder')
    parser.add_argument('--quality', type=int, default=23)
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
            identity = signature(source)
            result = quick(source, emit, manual=manual, stream_index=stream, share_process_group=True)
            if result['cadence']:
                require(signature(source) == identity, 'Source content or size differs from the diagnosis')
                document = seal(QUICK, dict(report=result, signature=list(identity)))
                write_report(args.session/'diagnosis.json', document)
                result['seal'] = document[INTEGRITY]
        elif args.stage == 'verify':
            result = verify(source, args.session, args.seal)
        elif args.stage == 'plan':
            result = make_plan(args.session, args.seal)
        elif args.stage == 'approve':
            result = approve(args.session, args.seal)
        else:
            result = render(source, args.session, args.seal, args.output, args.encoder, args.quality)
        emit(event='result', data=result)
    except KeyboardInterrupt:
        return 130
    except (OSError, ValueError, MediaError, KeyError, subprocess.SubprocessError) as error:
        # Process errors can include the source file name, paths or tool internals.
        kind = getattr(error, 'kind', None)
        emit(event='error', kind=kind or ('source_changed' if 'Source content or size differs' in str(error)
             else 'media' if isinstance(error, MediaError) else 'stage_failed'))
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
