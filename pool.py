"""Pool several runs of the same suite: per scenario and metric, mean, spread and per-run means.

  python pool.py RUN [RUN ...] [--out FILE] [--json FILE]

Runs are matched with bench.find_run (any unique part of the name). Busy and spilled records are dropped, and
the entries of exclusions.toml are applied (--no-exclusions to see everything); both are listed under the table.
"Spread" is (max - min) / mean over all samples of all runs; "runs" lists each run's own mean, so a run that
differs from the others (e.g. a different server launch) shows up even when its samples agree among themselves.
"""
import argparse, fnmatch, json, os, statistics, sys, tomllib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bench as B


def load_exclusions(path=os.path.join(os.path.dirname(os.path.abspath(__file__)), "exclusions.toml")):
    return tomllib.load(open(path, "rb")).get("exclude", []) if os.path.exists(path) else []


def excluded(rules, run, scenario, metric):
    for r in rules:
        if (r["run"] == "*" or run.startswith(r["run"]) or r["run"] in run) and any(fnmatch.fnmatch(scenario, p) for p in r["scenarios"]) \
                and (not r.get("metrics") or any(fnmatch.fnmatch(metric, p) for p in r["metrics"])):
            return r
    return None


def pooled(runs, rules=()):
    out = {}   # scenario -> metric -> {run: [samples]}
    vram = {}  # scenario -> {run: peak}
    busy = {}; applied = {}
    for rd in runs:
        name = os.path.basename(rd)
        ms, info = B.metrics(rd)
        for s, d in ms.items():
            if info[s]["busy"] or info[s].get("spill"):
                busy.setdefault(s, []).append(name + (" (spill)" if info[s].get("spill") else "")); continue
            for k, v in d.items():
                r = excluded(rules, name, s, k)
                if r: applied.setdefault((r["reason"], r.get("decided", "")), set()).add(f"{s} in {name}"); continue
                out.setdefault(s, {}).setdefault(k, {})[name] = v
            if info[s]["vram"] and not excluded(rules, name, s, "peak VRAM"): vram.setdefault(s, {})[name] = info[s]["vram"]
    return out, vram, busy, applied


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("runs", nargs="+"); ap.add_argument("--out"); ap.add_argument("--json")
    ap.add_argument("--no-exclusions", action="store_true")
    a = ap.parse_args()
    runs = [B.find_run(r) for r in a.runs]
    out, vram, busy, applied = pooled(runs, () if a.no_exclusions else load_exclusions())
    lines = ["# pooled: " + ", ".join(os.path.basename(r) for r in runs), "",
             "| scenario | metric | mean | n | min-max | spread | per-run means |", "|:--|:--|--:|--:|:--|--:|:--|"]
    js = {}
    for s, d in out.items():
        for k, per in d.items():
            allv = [x for v in per.values() for x in v]
            m = statistics.mean(allv)
            sp = (max(allv) - min(allv)) / m * 100 if m and len(allv) > 1 else 0
            rm = [statistics.mean(v) for v in per.values()]
            lines.append(f"| {s} | {k} | {B.fmt(m)} | {len(allv)} | {B.fmt(min(allv))}-{B.fmt(max(allv))} | {sp:.0f}% | {' / '.join(B.fmt(x) for x in rm)} |")
            js.setdefault(s, {})[k] = {"mean": m, "n": len(allv), "min": min(allv), "max": max(allv),
                                        "sd": statistics.stdev(allv) if len(allv) > 1 else 0, "run_means": rm}
        if s in vram:
            lines.append(f"| {s} | peak VRAM MiB | {max(vram[s].values())} | | {min(vram[s].values())}-{max(vram[s].values())} | | |")
            js.setdefault(s, {})["peak_vram_mib"] = {"max": max(vram[s].values()), "min": min(vram[s].values())}
    if busy: lines += ["", "Dropped (busy or spill): " + ", ".join(f"{s} in {r}" for s, r in busy.items())]
    if applied:
        lines += ["", "## Exclusions applied (exclusions.toml)"]
        for (reason, decided), where in applied.items():
            lines += ["", f"- **{', '.join(sorted(where))}**" + (f" (decided {decided} seeing the data)" if decided else ""), f"  {reason}"]
    text = "\n".join(lines); print(text)
    if a.out: open(a.out, "w", encoding="utf-8").write(text + "\n")
    if a.json: json.dump(js, open(a.json, "w", encoding="utf-8"), indent=1)


if __name__ == "__main__":
    main()
