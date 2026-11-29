#!/usr/bin/env python3
"""Build data/f1.json (calendar + sessions + standings) from the Jolpica F1 API (Ergast-compatible).
Stdlib only. Run: python3 -I tools/build_f1_json.py"""
import datetime, json, os, sys, unicodedata, urllib.request

BASE = "https://api.jolpi.ca/ergast/f1"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Jolpica circuitId -> id used in src/circuits.h (bacinger/f1-circuits)
CIRCUIT = {
    "albert_park": "au-1953", "shanghai": "cn-2004", "suzuka": "jp-1962", "bahrain": "bh-2002",
    "jeddah": "sa-2021", "miami": "us-2022", "villeneuve": "ca-1978", "monaco": "mc-1929",
    "catalunya": "es-1991", "red_bull_ring": "at-1969", "silverstone": "gb-1948", "spa": "be-1925",
    "hungaroring": "hu-1986", "zandvoort": "nl-1948", "monza": "it-1922", "madring": "es-2026",
    "baku": "az-2016", "sepang": "my-1999", "marina_bay": "sg-2008", "americas": "us-2012",
    "rodriguez": "mx-1962", "interlagos": "br-1940", "vegas": "us-2023", "losail": "qa-2004",
    "yas_marina": "ae-2009",
}
SESSIONS = [("fp1", "FirstPractice"), ("fp2", "SecondPractice"), ("fp3", "ThirdPractice"),
            ("sq", "SprintQualifying"), ("s", "Sprint"), ("q", "Qualifying")]

def get(path, season="current"):
    req = urllib.request.Request(f"{BASE}/{season}{path}.json?limit=100", headers={"User-Agent": "f1-countdown-esp32"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)["MRData"]

def ascii_(s):
    return unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()

def iso(o):
    t = o["time"] if o.get("time") else "00:00:00Z"
    return f'{o["date"]}T{t}'

def build_races(season):
    out = []
    for r in get("", season)["RaceTable"]["Races"]:
        cid = r["Circuit"]["circuitId"]
        e = {"r": int(r["round"]),
             "name": ascii_(r["raceName"]).replace("Grand Prix", "GP"),
             "loc": ascii_(r["Circuit"]["Location"]["locality"]),
             "circuit": CIRCUIT.get(cid, ""),
             "race": iso(r)}
        for key, field in SESSIONS:
            if field in r: e[key] = iso(r[field])
        out.append(e)
    return out

def drivers_for(season):
    ds = get("/driverStandings", season)["StandingsTable"]["StandingsLists"]
    return [{"p": int(d["position"]), "code": d["Driver"]["code"],
             "name": ascii_(d["Driver"]["familyName"]).upper(),
             "team": d["Constructors"][-1]["constructorId"] if d["Constructors"] else "",
             "pts": int(float(d["points"]))} for d in (ds[0]["DriverStandings"] if ds else [])]

def teams_for(season):
    cs = get("/constructorStandings", season)["StandingsTable"]["StandingsLists"]
    return [{"p": int(c["position"]), "id": c["Constructor"]["constructorId"],
             "name": ascii_(c["Constructor"]["name"]).replace(" F1 Team", ""),
             "pts": int(float(c["points"]))} for c in (cs[0]["ConstructorStandings"] if cs else [])]

season = int(get("")["RaceTable"]["season"])
races = build_races("current")
now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
if races and max(r["race"] for r in races) < now:           # season finished: has the next calendar been published?
    try:
        nxt = build_races(season + 1)
    except Exception:
        nxt = []
    if nxt:
        races, season = nxt, season + 1

# standings: use the calendar season's; before the first points of a new season fall back to the previous one
standings_season = season
drivers, teams = drivers_for(season), teams_for(season)
if not drivers or not teams:
    standings_season = season - 1
    drivers, teams = drivers_for(standings_season), teams_for(standings_season)

def podium_of(rows):
    return [{"code": x["Driver"]["code"], "name": ascii_(x["Driver"]["familyName"]).upper(),
             "team": x["Constructor"]["constructorId"]} for x in rows[:3]]

def last_race_podium(sea):
    rt = get("/last/results", sea)["RaceTable"]
    if rt["Races"] and len(rt["Races"][0]["Results"]) >= 3:
        return {"round": int(rt["round"]), "season": int(rt["season"]), "podium": podium_of(rt["Races"][0]["Results"])}
    return None

results = {}
race_res = last_race_podium(season) or last_race_podium(season - 1)
if race_res:
    results["race"] = race_res
upcoming = [r for r in races if r["race"] > now]
if upcoming:
    q = get(f'/{upcoming[0]["r"]}/qualifying', season)["RaceTable"]["Races"]
    if q and len(q[0]["QualifyingResults"]) >= 3:
        results["quali"] = {"round": upcoming[0]["r"], "season": season, "podium": podium_of(q[0]["QualifyingResults"])}

if not races:
    sys.exit("no races returned; refusing to overwrite data/f1.json")
out = {"season": season, "standings_season": standings_season, "races": races, "drivers": drivers, "teams": teams, "results": results}
path = os.path.join(ROOT, "data", "f1.json")
new = json.dumps(out, separators=(",", ":"), ensure_ascii=True) + "\n"
old = open(path).read() if os.path.exists(path) else ""
if new != old:
    open(path, "w").write(new)
print(f"races {len(races)}, drivers {len(drivers)}, teams {len(teams)}, {len(new)} bytes, {'changed' if new != old else 'unchanged'}")
