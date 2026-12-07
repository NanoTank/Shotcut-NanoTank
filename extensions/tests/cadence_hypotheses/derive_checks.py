# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Check that each initial hypothesis is derived without reviewing later windows."""
from fractions import Fraction as F
import random

from evidence_checks import point
from evidence import partition
from derive import derive
from hypothesis import Model


def check():
    n=480
    windows=partition(n)
    regular={i for i in range(11,n,7)}
    examples=[
        (set(regular),"integer"),
        ({round(2+k*F(31,7)) for k in range(110) if 2+k*F(31,7)<n},"fractional"),
        ({i for i in range(n) if (i-3)%16 in (0,4,11)},"pattern"),
        ({round(3+k*F(211,35)) for k in range(90) if 3+k*F(211,35)<n},"fractional"),
    ]
    for expected,family in examples:
        items=tuple(point(i,i in expected) for i in range(n))
        best=derive(items,windows,F(1,30))[0]
        assert best.hypothesis.models[0].family==family and best.fit_f1>.97,best
        altered=tuple(point(i,(i in expected) if any(w.role=="derive" and w.start<=i<w.stop
                                                   for w in windows) else i%3==0)
                      for i in range(n))
        assert derive(altered,windows,F(1,30))[:5]==derive(items,windows,F(1,30))[:5]
    rng=random.Random(27124)
    times=[F(0)]
    for _ in range(n-1):
        times.append(times[-1]+F(rng.randrange(22,51),1000))
    empty=tuple(point(i,t=t) for i,t in enumerate(times))
    expected=Model("time",0,n,F(81,1000),F(27,100)).predictions(empty)
    timed=tuple(point(i,i in expected,t=t) for i,t in enumerate(times))
    best=derive(timed,windows,F(1,30))[0]
    assert best.hypothesis.models[0].family=="time" and best.fit_f1>.90,best
    assert not derive(empty,windows,F(1,30))
    return "Four initial model families verified against unseen-window perturbations"


if __name__=="__main__":
    print(check())
