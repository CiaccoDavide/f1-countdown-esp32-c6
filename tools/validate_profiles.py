#!/usr/bin/env python3
"""Validate data/profiles.json against the schema and data/f1.json. Run: python3 -I tools/validate_profiles.py [profiles.json]"""
import json, os, re, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "data", "profiles.json")
f1 = json.load(open(os.path.join(root, "data", "f1.json")))
errs = []

def e(msg): errs.append(msg)

try:
    raw = open(path, encoding="utf-8").read()
    p = json.loads(raw)
except Exception as ex:
    sys.exit(f"cannot read {path}: {ex}")
if not raw.isascii(): e("file contains non-ASCII characters")

DRV = {"full_name": str, "number": int, "nationality": str, "dob": str, "height_cm": int, "weight_kg": int,
       "birthplace": str, "debut_year": int, "championships": int, "wins": int, "podiums": int, "poles": int,
       "fun_fact": str, "sources": list}
TEAM = {"full_name": str, "base": str, "principal": str, "founded": int, "power_unit": str,
        "championships": int, "wins": int, "chassis": str, "fun_fact": str, "sources": list}
TEAM_RANGES = {"founded": (1900, 2035), "championships": (0, 20), "wins": (0, 400)}
RANGES = {"number": (1, 99), "height_cm": (150, 200), "weight_kg": (50, 95), "debut_year": (1990, 2035),
          "championships": (0, 12), "wins": (0, 150), "podiums": (0, 300), "poles": (0, 150), "founded": (1900, 2035)}

def check(kind, key, obj, schema):
    ranges = TEAM_RANGES if kind == "team" else RANGES
    for f, t in schema.items():
        if f not in obj: e(f"{kind} {key}: missing '{f}'"); continue
        v = obj[f]
        if v is None:
            if f in ("sources", "fun_fact", "full_name"): e(f"{kind} {key}: '{f}' must not be null")
            continue
        if not isinstance(v, t) or isinstance(v, bool): e(f"{kind} {key}: '{f}' should be {t.__name__}"); continue
        if f in ranges and not (ranges[f][0] <= v <= ranges[f][1]): e(f"{kind} {key}: '{f}'={v} out of range")
    if isinstance(obj.get("fun_fact"), str) and len(obj["fun_fact"]) > 60: e(f"{kind} {key}: fun_fact > 60 chars")
    if isinstance(obj.get("sources"), list) and not obj["sources"] and any(
            obj.get(k) is not None for k in schema if k not in ("full_name", "fun_fact", "sources")):
        e(f"{kind} {key}: has values but no sources")
    for extra in set(obj) - set(schema): e(f"{kind} {key}: unknown field '{extra}'")

for k, v in p.get("drivers", {}).items():
    check("driver", k, v, DRV)
    d = v.get("dob")
    if d is not None and not re.fullmatch(r"(19[7-9]\d|200\d|2010)-\d\d-\d\d", d): e(f"driver {k}: bad dob '{d}'")
for k, v in p.get("teams", {}).items(): check("team", k, v, TEAM)
m = p.get("meta", {})
if not re.fullmatch(r"\d{4}-\d\d-\d\d", str(m.get("updated", ""))) or not isinstance(m.get("season"), int):
    e("meta needs updated (YYYY-MM-DD) and season (int)")

want_d = {d["code"] for d in f1["drivers"]}; want_t = {t["id"] for t in f1["teams"]}
for c in sorted(want_d - set(p.get("drivers", {}))): e(f"missing driver {c}")
for c in sorted(want_t - set(p.get("teams", {}))): e(f"missing team {c}")
for c in sorted(set(p.get("drivers", {})) - want_d): print(f"note: driver {c} not in standings")
for c in sorted(set(p.get("teams", {})) - want_t): print(f"note: team {c} not in standings")

if errs:
    print("\n".join(errs)); sys.exit(1)
print("OK")
