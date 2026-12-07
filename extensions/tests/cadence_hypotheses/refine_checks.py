# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Ensure contradictions are retained and justify a local alternative."""
from fractions import Fraction as F

from evidence_checks import point
from evidence import partition
from derive import derive
from refine import feedback, inspect_windows, refine


def shifted(index):
    return index%7==3 if index<280 else index%6==1


def check():
    n=560
    w=partition(n)
    items=tuple(point(i,shifted(i)) for i in range(n))
    choices=derive(items,w,F(1,30))
    first=choices[0]
    screen=inspect_windows(items,w,first.hypothesis,"screen")
    signals=feedback(screen,first.hypothesis)
    assert "localized_conflicts_or_phase_shift" in signals,(first,signals)
    assert any(r["image_verdict"]=="contradicted" for q in screen for r in q["predicted"])
    next_=refine(items,w,F(1,30),choices,first,signals,{first.hypothesis.predictions(items)})
    assert next_ and len(next_.hypothesis.models)==2 and next_.fit_f1>.93,(first,next_)
    assert next_.hypothesis.models[0].period==7 and next_.hypothesis.models[1].period==6
    assert refine(items,w,F(1,30),choices,first,[],{first.hypothesis.predictions(items)}) is None
    return "Independent contradictions retained; local 7-to-6 model rederived"


if __name__=="__main__":
    print(check())
