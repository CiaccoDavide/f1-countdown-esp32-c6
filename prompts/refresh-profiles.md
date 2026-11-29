# Prompt: refresh driver & constructor profiles

> Run this prompt with an AI agent that can browse the web, read/write files in this repo and run Python.
> Suggested cadence: right after the final race of a season, when the next season's grid is confirmed
> (pre-season), and roughly mid-season (new drivers, team changes, updated career stats).

## Goal
Produce `data/profiles.json` for the F1 countdown device (ESP32-C6, 320x172 screen).
The device joins this file with the standings in `data/f1.json` (drivers by `code`, teams by `id`)
and shows a detail panel when the user taps a row: age, height, weight, nationality, titles, wins, ...
Accuracy matters more than completeness: **never guess**; use `null` for anything you cannot verify.

## Steps
1. Read `data/f1.json`. The `drivers[].code` (e.g. `ANT`) and `teams[].id` (e.g. `mercedes`, `red_bull`,
   `rb`, `aston_martin`, ...) are the keys you must use. Every driver and team in the standings needs an entry.
   Also read the existing `data/profiles.json` (if any) and keep still-valid values.
2. For each driver collect (sources in priority order: formula1.com driver page, the team's official
   site, FIA documents, then Wikipedia/Wikidata as fallback; cross-check dob/height/weight with at
   least two sources when possible):
   - `full_name` (ASCII), `number` (permanent race number), `nationality` (adjective, e.g. "Italian"),
     `dob` (`YYYY-MM-DD`), `height_cm`, `weight_kg`, `birthplace` ("City, Country"),
     `debut_year` (first F1 race start), `championships`, `wins`, `podiums`, `poles` (career totals,
     up to and including the latest completed race), `fun_fact` (<= 60 chars, factual, no hype),
     `sources` (list of URLs you actually used).
3. For each team collect: `full_name`, `base` ("Town, Country"), `principal` (team principal),
   `founded` (year the team/entry was founded), `power_unit` (engine supplier), `championships`
   (constructors' titles), `wins` (all-time), `chassis` (current car name), `fun_fact`, `sources`.
4. Write `data/profiles.json` with exactly this shape (keys sorted by standings position):
```json
{
  "meta": {"updated": "YYYY-MM-DD", "season": 2026},
  "drivers": {
    "ANT": {"full_name": "...", "number": 12, "nationality": "...", "dob": "2006-08-25",
            "height_cm": 175, "weight_kg": 66, "birthplace": "...", "debut_year": 2025,
            "championships": 0, "wins": 0, "podiums": 0, "poles": 0,
            "fun_fact": "...", "sources": ["https://..."]}
  },
  "teams": {
    "mercedes": {"full_name": "...", "base": "...", "principal": "...", "founded": 1954,
                 "power_unit": "...", "championships": 0, "wins": 0, "chassis": "...",
                 "fun_fact": "...", "sources": ["https://..."]}
  }
}
```
5. Rules
   - Output must be valid JSON, **ASCII only** (fold accents: "Hulkenberg", "Perez", "Sao Paulo").
   - Metric units; integers for all numeric fields; `null` when unknown or not publicly stated
     (driver weight is often not published - leave it `null` rather than estimating).
   - Do not invent or round-trip values from memory; every non-null stat must be backed by a URL in `sources`.
   - Keep `fun_fact` short and verifiable; use `""` if nothing solid.
   - Keep entries for drivers/teams that are still in `data/f1.json`; add new ones; remove nobody
     until the standings themselves drop them.
6. Validate: `python3 -I tools/validate_profiles.py` must print `OK` (fix every reported problem).
7. Review `git diff data/profiles.json`, then commit with the message `Update profiles` and push.
   The device refetches the file within 24 hours.

## Report back
A short summary: how many drivers/teams updated, which fields remain `null`, anything surprising
(e.g. a team rename, a driver number change, conflicting sources).
