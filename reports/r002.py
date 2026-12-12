"""Numbers for R-002 part I (Qwen4-35B-A3B on one RTX 5090: llama.cpp vs seppia), from the pooled runs.

  python reports/r002.py [--out reports/r002-numbers.md]

Rule (METHODOLOGY.md section 5): pooled mean of every valid sample of every valid run, exclusions.toml applied,
with the range and the number of runs. Every number in the article's suite-backed tables comes from here.
"""
import argparse, json, os, statistics, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)
import bench as B, pool as PL

RUNS = ["2026-12-09_overnight-import", "2026-12-10_qcode-v2-import", "2026-12-11_0046_night-2026-12-11", "2026-12-12_0355_night2", "2026-12-12_0550_night3-warm"]


def load():
    runs = [B.find_run(r) for r in RUNS]
    rules = PL.load_exclusions()
    out, vram, busy, applied = PL.pooled(runs, rules)
    return runs, rules, out, vram, applied


def cell(out, s, k, nd=0):
    """'mean' plus '(min-max, N runs)' when there is spread or fewer than 3 runs."""
    per = out.get(s, {}).get(k)
    if not per: return "n/a"
    allv = [x for v in per.values() for x in v]; m = statistics.mean(allv)
    f = (lambda v: f"{v:.{nd}f}")
    rng = f" ({f(min(allv))}-{f(max(allv))}" if max(allv) > min(allv) * 1.005 else " ("
    return f"{f(m)}{rng}{', ' if rng != ' (' else ''}{len(per)} run{'s' if len(per) > 1 else ''})"


def mean(out, s, k):
    per = out.get(s, {}).get(k)
    return statistics.mean([x for v in per.values() for x in v]) if per else None


def short_prompt_energy(runs, rules):
    """J per generated token at the short prompt, from raw records: average board power over the request x request
    time / tokens. At depth 0 the request is almost all decode, so this is close to decode energy; v1-v2 sampled
    power every 0.5 s, so seppia's ~1 s requests carry only 2-3 samples each (rough)."""
    acc = {}
    for rd in runs:
        name = os.path.basename(rd)
        for line in open(os.path.join(rd, "results.jsonl"), encoding="utf-8"):
            r = json.loads(line)
            if r.get("mode") != "single" or r.get("depth") != 0 or r.get("busy") or r.get("error") or r.get("think"): continue
            if PL.excluded(rules, name, r["scenario"], f"J/tok legacy {r['task']}@0"): continue
            if not (r.get("power_w") and r.get("tg_tps") and r.get("tg_n")): continue
            wall = (r.get("ttft") or 0) + (r["tg_n"] - 1) / r["tg_tps"]
            acc.setdefault((r["scenario"], r["task"]), []).append(r["power_w"] * wall / r["tg_n"])
    return {k: (statistics.mean(v), len(v)) for k, v in acc.items()}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--out"); a = ap.parse_args()
    runs, rules, out, vram, applied = load()
    L = ["# R-002 numbers (pooled, exclusions applied)", "", "Runs: " + ", ".join(os.path.basename(r) for r in runs), ""]

    L += ["## Single stream, tok/s (code / prose), 768 tokens, thinking off", "",
          "| scenario | code 0 | code 64K | code 126K | prose 0 | prose 64K | prose 126K | ttft code 126K (s) |", "|:--|--:|--:|--:|--:|--:|--:|--:|"]
    for s in ["llama_base.plain.ud.single", "llama.df3.ud.single", "seppia.plain.ud.single", "seppia.df2.ud.single",
              "llama_base.plain.iq4xs.single", "llama.df3.iq4xs.single", "seppia.df2.iq4xs.single",
              "llama.df3.swift.single", "seppia.plain.swift.single", "seppia.df2.swift.single", "seppia.df2-vision.ud.single"]:
        L.append(f"| {s} | " + " | ".join(cell(out, s, f"tg {t}@{d}") for t in ("code", "prose") for d in ("0", "65K", "126K"))
                 + f" | {cell(out, s, 'ttft code@126K', 1)} |")

    L += ["", "## Short-prompt energy, J per generated token (power x request time / tokens; see docstring)", "",
          "| scenario | code | prose |", "|:--|--:|--:|"]
    en = short_prompt_energy(runs, rules)
    for s in ["llama_base.plain.ud.single", "llama.df3.ud.single", "seppia.plain.ud.single", "seppia.df2.ud.single"]:
        L.append(f"| {s} | " + " | ".join(f"{en[(s, t)][0]:.2f} (n={en[(s, t)][1]})" if (s, t) in en else "n/a" for t in ("code", "prose")) + " |")

    L += ["", "## Thinking on (effort high), 2048 tokens, tok/s", "", "| scenario | code 0 | code 64K | prose 0 | prose 64K |", "|:--|--:|--:|--:|--:|"]
    for s in ["llama.df3.ud.think", "seppia.df2.ud.think", "llama.df3.swift.think", "seppia.df2.swift.think"]:
        L.append(f"| {s} | " + " | ".join(cell(out, s, f"tg {t}@{d}") for t in ("code", "prose") for d in ("0", "65K")) + " |")

    L += ["", "## Agents", "", "| scenario | turns/min | s per turn | peak VRAM MiB |", "|:--|--:|--:|--:|"]
    for s in ["llama.df3.ud.agent1", "seppia.df2.ud.agent1", "llama.df3.ud.agent4", "seppia.df2.ud.agent4", "seppia.df2-park8g.ud.agent4",
              "llama.df3.iq4xs.agent1", "llama.df3.iq4xs.agent4", "seppia.df2-park8g.iq4xs.agent4", "llama.df3.ud.agent1think", "seppia.df2.ud.agent1think"]:
        per = out.get(s, {}).get("turns/min", {})
        runs_txt = " / ".join(f"{statistics.mean(v):.1f}" for v in per.values())
        L.append(f"| {s} | {cell(out, s, 'turns/min', 1)} [per run: {runs_txt}] | {cell(out, s, 'turn s', 2)} | {max(vram.get(s, {0: 0}).values())} |")

    L += ["", "## Concurrent users (1K prompt, 512 tokens each)", "", "| scenario | metric | x1 | x2 | x4 | x8 | x16 |", "|:--|:--|--:|--:|--:|--:|--:|"]
    for s in ["llama.plain-ub512.ud.lanes", "llama.df3-ub512.ud.lanes", "seppia.df2.ud.lanes"]:
        for k, nd in (("agg tok/s", 0), ("ttft max", 2), ("J/tok", 3)):
            L.append(f"| {s} | {k} | " + " | ".join(cell(out, s, f"{k} x{c}", nd) for c in (1, 2, 4, 8, 16)) + " |")

    L += ["", "## Low VRAM (gaming), 32K-token prompt", "", "| scenario | code tok/s @32K | prose tok/s @32K | ttft code @32K (s) | peak VRAM MiB |", "|:--|--:|--:|--:|--:|"]
    for s in ["llama.df3-cmoe8g.ud.single", "llama.df3-cmoe8g.iq4xs.single", "seppia.df2-vram16g.ud.single", "seppia.df2-vram12g.ud.single",
              "seppia.df2-vram12g.iq4xs.single", "seppia.df2-vram10g.iq4xs.single"]:
        v = vram.get(s, {})
        L.append(f"| {s} | {cell(out, s, 'tg code@32K')} | {cell(out, s, 'tg prose@32K')} | {cell(out, s, 'ttft code@32K', 1)} | {min(v.values()) if v else ''}-{max(v.values()) if v else ''} |")

    L += ["", "## Long context", "", "| scenario | code tok/s 500K | code tok/s 1M | ttft 500K (s) | ttft 1M (s) | peak VRAM MiB |", "|:--|--:|--:|--:|--:|--:|"]
    for s in ["seppia.df2-seal3.ud.1m", "seppia.df2-seal3.iq4xs.1m", "llama.df3-kvram.ud.1m"]:
        L.append(f"| {s} | {cell(out, s, 'tg code@500K')} | {cell(out, s, 'tg code@1000K')} | {cell(out, s, 'ttft code@500K', 1)} | {cell(out, s, 'ttft code@1000K', 0)} | {max(vram.get(s, {0: 0}).values())} |")
    L += ["", "| needle scenario | 32K | 131K | 250K | 500K | 1M |", "|:--|--:|--:|--:|--:|--:|"]
    for s in ["llama.plain.ud.needle262k", "llama.plain.iq4xs.needle262k", "llama.plain-kvram.ud.needle1m", "seppia.df2-seal3.ud.needle", "seppia.df2-seal3.iq4xs.needle"]:
        L.append(f"| {s} | " + " | ".join(cell(out, s, f"needles@{d}") for d in ("32K", "131K", "250K", "500K", "1000K")) + " |")

    L += ["", "## Compile-and-run (2 tasks; passes summed over prompts and runs)", "", "| scenario | passed | of | tokens per answer | s per answer |", "|:--|--:|--:|--:|--:|"]
    for s in sorted(k for k in out if k.endswith((".qcode", ".qthink"))):
        d = out[s]; passed = n = 0
        for k, per in d.items():
            if k.startswith("code passes of "):
                per_n = int(k.split("of ")[1].split(" ")[0]); vals = [x for v in per.values() for x in v]
                passed += sum(vals); n += per_n * len(vals)
        tok = [x for k, per in d.items() if k.startswith("tokens per answer") for v in per.values() for x in v]
        sec = [x for k, per in d.items() if k.startswith("s per answer") for v in per.values() for x in v]
        L.append(f"| {s} | {passed:.0f} | {n} | {statistics.mean(tok):.0f} | {statistics.mean(sec):.1f} |" if tok and sec else f"| {s} | {passed:.0f} | {n} | | |")

    # Follow-up (2026-12-13): Swift vs base at effort "xhigh", run next to a game (--allow-busy). Pass rates don't depend
    # on speed, so busy quality records count here (METHODOLOGY.md section 4); their seconds per answer don't.
    import glob, math
    def fisher(a, n1, b, n2):
        K, N = a + b, n1 + n2; p = lambda x: math.comb(n1, x) * math.comb(n2, K - x) / math.comb(N, K)
        return sum(p(x) for x in range(max(0, K - n2), min(K, n1) + 1) if p(x) <= p(a) * (1 + 1e-9))
    X = {}
    for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "runs", "*xhigh-gm*", "results.jsonl"))):
        for line in open(f, encoding="utf-8"):
            r = json.loads(line)
            if r.get("mode") != "quality" or r.get("error"): continue
            x = X.setdefault(r["scenario"], {"pass": 0, "n": 0, "capped": 0, "tok": [], "runs": set(), "per": {}})
            x["pass"] += r["pass"]; x["n"] += r["n"]; x["capped"] += r.get("capped", 0); x["tok"].append(r["tokens_mean"]); x["runs"].add(r["run"])
            pp = x["per"].setdefault(r["prompt"], [0, 0]); pp[0] += r["pass"]; pp[1] += r["n"]
    if X:
        L += ["", "## Compile-and-run, thinking on at effort xhigh (follow-up, next to a game)", "", "| scenario | runs | passed | of | per task | capped | tokens per answer |", "|:--|--:|--:|--:|:--|--:|--:|"]
        for s, x in sorted(X.items()):
            L.append(f"| {s} | {len(x['runs'])} | {x['pass']} | {x['n']} | " + ", ".join(f"p{k}: {v[0]}/{v[1]}" for k, v in sorted(x['per'].items())) + f" | {x['capped']} | {statistics.mean(x['tok']):.0f} |")
        b, w = X.get("seppia.df2.ud.qxhigh-gm"), X.get("seppia.df2.swift.qxhigh-gm")
        if b and w:
            L += ["", f"Fisher exact, base vs Swift at xhigh: p = {fisher(b['pass'], b['n'], w['pass'], w['n']):.3f}"]
            for k in sorted(b["per"]):
                L += [f"- task p{k}: p = {fisher(b['per'][k][0], b['per'][k][1], w['per'][k][0], w['per'][k][1]):.3f}"]
            # Same engine at both efforts: seppia .qthink (effort high) against .qxhigh-gm
            def passed(s):
                d = out.get(s, {}); ps = n = 0
                for k, per in d.items():
                    if k.startswith("code passes of "):
                        vals = [x for v in per.values() for x in v]; ps += sum(vals); n += int(k.split("of ")[1].split(" ")[0]) * len(vals)
                return int(ps), n
            for hi, xh in (("seppia.df2.ud.qthink", b), ("seppia.df2.swift.qthink", w)):
                ph, nh = passed(hi)
                if nh:
                    L += [f"- {hi} high {ph}/{nh} ({100 * ph / nh:.0f}%) -> xhigh {xh['pass']}/{xh['n']} ({100 * xh['pass'] / xh['n']:.0f}%): p = {fisher(ph, nh, xh['pass'], xh['n']):.3f}"]

    L += ["", "## Perplexity", ""] + [f"- {s}: {cell(out, s, 'ppl', 3)}" for s in sorted(out) if s.endswith(".ppl")]

    L += ["", "## Exclusions applied", ""]
    for (reason, decided), where in applied.items():
        L += [f"- {', '.join(sorted(where))} (decided {decided}): {reason}"]
    text = "\n".join(L); print(text)
    if a.out: open(a.out, "w", encoding="utf-8").write(text + "\n")


if __name__ == "__main__":
    main()
