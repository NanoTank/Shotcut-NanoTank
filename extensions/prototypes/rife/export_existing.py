#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Export an existing four-second 200fps intermediate without repeating RIFE."""
import argparse
from fractions import Fraction
from pathlib import Path

from interpolate import probe
from review import export_reviews
from check_ramp import check_ramp


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, required=True)
    p.add_argument('--work-dir', type=Path, required=True)
    p.add_argument('--bundle', type=Path, default=Path(__file__).resolve().parents[3]/
                   'build/rife-phase1/squashfs-root/usr/bin')
    p.add_argument('--ramp-start', type=Fraction, default=Fraction(1))
    p.add_argument('--ramp-end', type=Fraction, default=Fraction('3.5'))
    p.add_argument('--full-source', action='store_true')
    a=p.parse_args()
    source, work, bundle = a.input.resolve(), a.work_dir.resolve(), a.bundle.resolve()
    info=probe(source, count_frames=True)
    v=next(s for s in info['streams'] if s['codec_type']=='video')
    if Fraction(v['avg_frame_rate']) != 200 or int(v['nb_read_frames']) != 800:
        p.error('Expected an existing 800-frame/200fps intermediate')
    work.mkdir(parents=True, exist_ok=False)
    (work/'interpolated-200fps.mov').symlink_to(source)
    export_reviews(source, bundle, work, a.ramp_start, a.ramp_end, a.full_source)
    result=check_ramp(work,bundle)
    if a.full_source and not result['covers_four_source_seconds']:
        raise RuntimeError('Full-source coverage was not verified')
    print(f'Verified exports: {work}')


if __name__=='__main__':
    main()
