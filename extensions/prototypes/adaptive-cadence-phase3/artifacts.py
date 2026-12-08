# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Versioned JSON artifacts with canonical integrity seals and exclusive writes."""
import hashlib
import json

QUICK = "nanotank.cadence.session-diagnosis"
ANALYSIS = "nanotank.cadence.analysis"
PLAN = "nanotank.cadence.repair-plan"
VERSION = 1
INTEGRITY = "integrity_sha256"


def require(condition,message):
    if not condition:
        raise ValueError(message)


def canonical(document):
    return json.dumps(document,sort_keys=True,ensure_ascii=False,allow_nan=False,
                      separators=(",",":")).encode("utf-8")


def fingerprint(document):
    return hashlib.sha256(canonical(document)).hexdigest()


def seal(kind,payload):
    document=dict(payload,format=kind,version=VERSION)
    # Normalize generated numeric index keys to JSON strings before sorting.
    # Otherwise round-tripping an index ledger would change key ordering.
    document=json.loads(json.dumps(document,ensure_ascii=False,allow_nan=False),
                        object_pairs_hook=unique_object)
    return dict(document,**{INTEGRITY:fingerprint(document)})


def verify(document,kind):
    require(isinstance(document,dict) and document.get("format")==kind and
            type(document.get("version")) is int and document["version"]==VERSION,
            f"Unsupported {kind} format or version")
    content={k:v for k,v in document.items() if k!=INTEGRITY}
    require(document.get(INTEGRITY)==fingerprint(content),f"{kind} integrity check failed")
    return document


def unique_object(pairs):
    result={}
    for key,value in pairs:
        require(key not in result,f"Duplicate JSON key: {key}")
        result[key]=value
    return result


def nonfinite(value):
    raise ValueError(f"Nonfinite JSON value: {value}")


def load(path,kind):
    with path.open(encoding="utf-8") as file:
        document=json.load(file,object_pairs_hook=unique_object,parse_constant=nonfinite)
    return verify(document,kind)


def require_new(paths):
    require(len({p.resolve() for p in paths})==len(paths) and all(
        p.parent.is_dir() and not p.exists() and not p.is_symlink() for p in paths),
        "Use distinct, new artifact paths in existing directories")


def write(path,document):
    with path.open("x",encoding="utf-8") as file:
        if isinstance(document,str):
            file.write(document)
        else:
            json.dump(document,file,indent=2,ensure_ascii=False,allow_nan=False)
            file.write("\n")


def analysis_core(document):
    """Retain every decision input. Exclude only the runtime and outer seal."""
    return {k:v for k,v in document.items() if k not in (INTEGRITY,"processing")}
