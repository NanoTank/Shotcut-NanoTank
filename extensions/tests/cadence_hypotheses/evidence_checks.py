# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Deterministic checks for the content/clock boundary."""
from fractions import Fraction as F
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"prototypes/adaptive-cadence-phase3"))
from evidence import CONFIRMED, CONTRADICTED, UNKNOWN, Observation, partition
from hypothesis import Model


def point(i,duplicate=False,hold=False,cut=False,t=None):
    return Observation(i,F(i,30) if t is None else t,
                       "artificial_repeat" if duplicate else "intact_original",.99,
                       duplicate,.0 if duplicate else 1.8,.0 if duplicate else .84,
                       .0 if duplicate else 2.0,None,None,None,2.,2.,2.,hold,cut,cut)


def check():
    items=tuple(point(i,i%7==3) for i in range(240))
    windows=partition(len(items))
    assert {w.role for w in windows}=={"derive","screen","audit"}
    assert all(b.start-a.stop==10 for a,b in zip(windows,windows[1:]))
    assert point(3,True).verdict()[0]==CONFIRMED
    assert point(3,True,hold=True).verdict()[0]==UNKNOWN
    assert point(3,True,cut=True).verdict()[0]==UNKNOWN
    assert point(3).verdict()[0]==CONTRADICTED
    assert Model("integer",0,30,F(3),F(7)).predictions(items)=={3,10,17,24}
    assert Model("fractional",0,30,F(2),F(13,3)).predictions(items)=={2,6,11,15,19,24,28}
    assert Model("pattern",0,24,F(2),F(13),(3,6,4)).predictions(items)=={2,5,11,15,18}
    times = (F(0),F(1,20),F(1,11),F(3,20),F(1,5),F(13,50),F(3,10))
    irregular = tuple(point(i,t=t) for i,t in enumerate(times))
    model = Model("time",0,len(times),F(0),F(1,10))
    assert model.predictions(irregular)=={2,4,6}
    return "Evidence and four exact hypothesis families verified"


if __name__=="__main__":
    print(check())
