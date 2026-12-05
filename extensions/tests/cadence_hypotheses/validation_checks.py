# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Check sealed confirmation, single-event conflicts, and conservative stops."""
from fractions import Fraction as F

from evidence_checks import point
from evidence import partition
from refine_checks import shifted
from validate import process


def check():
    n=560
    windows=partition(n)
    audit={i for w in windows if w.role=="audit" for i in range(w.start,w.stop)}
    screen={i for w in windows if w.role=="screen" for i in range(w.start,w.stop)}
    known={i for i in range(n) if i%7==3}
    omitted=next(iter(sorted(known & screen)))
    protected=next(iter(sorted(known & audit)))
    items=tuple(point(i,i in known and i!=omitted,hold=i==protected) for i in range(n))
    tested=process(items,windows,F(1,30))
    assert tested["accepted"] and tested["termination"]=="independently_confirmed"
    assert tested["ledger"][omitted][0]["image_verdict"]=="contradicted"
    assert tested["ledger"][protected][0]["image_verdict"]=="unverifiable"
    assert not {omitted,protected}&set(tested["confirmed_positions"])
    corrupt=tuple(point(i,i in known and i not in audit) for i in range(n))
    rejected=process(corrupt,windows,F(1,30))
    assert rejected["termination"]=="independent_audit_failed" and not rejected["confirmed_positions"]
    assert len(rejected["attempts"])==1
    assert tested["attempts"][0]["hypothesis"]==rejected["attempts"][0]["hypothesis"]
    shifted_items=tuple(point(i,shifted(i)) for i in range(n))
    revised=process(shifted_items,windows,F(1,30))
    assert len(revised["attempts"])>=2 and len(revised["accepted"]["models"])==2,revised["termination"]
    assert any(len(attempts)>=2 for attempts in revised["ledger"].values())
    limited=process(shifted_items,windows,F(1,30),0)
    assert limited["termination"]=="refinement_limit" and len(limited["attempts"])==1
    assert process(tuple(point(i) for i in range(n)),windows,F(1,30))["termination"]=="no_initial_hypothesis"
    return "Sealed audit, tolerated conflict, protected hold, retained ledger and bounded refinement verified"


if __name__=="__main__":
    print(check())
