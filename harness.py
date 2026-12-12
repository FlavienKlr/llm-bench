"""Measurement modes. Engine-agnostic: everything goes through an OpenAI-compatible HTTP API.

Timing is client-side with streaming, so every engine is measured the same way:
  ttft   = request sent -> first content token
  tg_tps = (completion_tokens - 1) / (last token - first token)       (decode only)
  agg    = all completion tokens / wall clock of the whole batch        (prefill + queueing included)

Energy (v3+): GPU board power is sampled every 100 ms by one long-running nvidia-smi and integrated over time.
  single: j_per_tok = energy between the first and last token / (tokens - 1)  (decode only)
          j_per_req = energy from request sent to last token                  (prefill + decode)
  lanes:  j_per_tok = energy over the whole batch / all generated tokens
v1-v2 recorded j_per_tok as average power over the request / decode speed (prefill power counted against decode
tokens, 0.5 s polling); those records carry no "energy_def" and are reported under a separate metric name.

Timing code (ttft, tg_tps, agg) is unchanged since ebench.py (v1), so speed results stay comparable across
versions. Change it only together with HARNESS_VERSION.
"""
import base64, glob, json, os, random, re, subprocess, threading, time, urllib.request

HARNESS_VERSION = "3"   # 1 = ebench.py (2026-12-09); 2 = same, packaged as llm-bench; 3 = 100 ms GPU sampling,
                        # integrated energy, clocks/thermals, spill detection, per-request traces (timing unchanged)
HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "data")
LOCK = threading.Lock()

TASKS = {
    "code": "Using the code above as context, write a complete, self-contained C++17 implementation of a thread-safe LRU cache "
            "template class with get/put/erase, capacity eviction, and unit tests using plain asserts. Output only code.",
    "prose": "Ignore the code above. Write a long, flowing essay (no lists, no code) about the history of the printing press "
             "and how it changed European society, politics and religion.",
}
CITIES = ["Lisbon", "Osaka", "Nairobi", "Quito", "Tallinn", "Hanoi", "Perth", "Reykjavik", "Lagos", "Montreal"]
SINGLE_DEPTHS = [0, 32768, 65536, 126000, 250000, 500000, 1000000]
NEEDLE_DEPTHS = [32768, 131072, 250000, 500000, 1000000]
LANE_CONC = [1, 2, 4, 8, 16, 32, 64]

DEFAULTS = {"depths": "0,65536,126000", "tasks": "code,prose", "reps": 2, "n": 768, "conc": "1,2,4,8,16",
            "lanes": 1, "turns": 20, "samples": 20}


# ---------------------------------------------------------------- prompt pack (built once; the shipped pack is the reference)
def build_pack(source_repo, tokenizer_json, out_path):
    from tokenizers import Tokenizer
    parts = []
    for pat in ["src/*.cpp", "common/*.cpp", "tools/server/*.cpp", "ggml/src/*.c", "ggml/src/ggml-cuda/*.cu"]:
        for f in sorted(glob.glob(os.path.join(source_repo, pat))):
            with open(f, encoding="utf-8", errors="replace") as fh:
                parts.append(f"// ===== {os.path.relpath(f, source_repo)} =====\n" + fh.read())
    tk = Tokenizer.from_file(tokenizer_json)
    ids = tk.encode("\n".join(parts), add_special_tokens=False).ids
    while len(ids) < 1_100_000: ids = ids + ids
    det = lambda a: tk.decode(a)
    pack = {"single": {str(d): det(ids[:d]) if d else "" for d in SINGLE_DEPTHS}, "lanes": {}, "needle": {}}
    for conc in LANE_CONC:
        pack["lanes"][str(conc)] = [det(ids[(s := (conc * 7919 + i * 1024) % (len(ids) - 1024)):s + 1024]) for i in range(conc)]
    rnd = random.Random(7)
    for depth in NEEDLE_DEPTHS:
        body = ids[:depth]
        codes = {c: rnd.randrange(100000, 999999) for c in CITIES}
        positions = sorted(int(depth * (0.05 + 0.1 * i)) for i in range(len(CITIES)))
        out, prev = [], 0
        for pos, c in zip(positions, CITIES):
            out.append(det(body[prev:pos])); out.append(f"\n// NOTE: the access code for {c} is {codes[c]}.\n"); prev = pos
        out.append(det(body[prev:]))
        pack["needle"][str(depth)] = {"text": "".join(out), "codes": codes}
    pack["agent"] = {"system": det(ids[:12000]), "chunks": [det(ids[12000 + 2500 * k: 12000 + 2500 * (k + 1)]) for k in range(400)]}
    json.dump(pack, open(out_path, "w", encoding="utf-8"))


# ---------------------------------------------------------------- client
class Srv:
    url = "http://127.0.0.1:8090"; model = None; stats_path = None


def chat_stream(messages, max_tokens, temp=None, seed=42, cache=True, think=""):
    # think = "" -> thinking off (every pre-2026-12-12 result). think = "<effort>" -> thinking on at that reasoning
    # effort; reasoning deltas then count as generated tokens for TTFT and tok/s like content deltas.
    body = {"messages": messages, "max_tokens": max_tokens, "seed": seed, "stream": True,
            "stream_options": {"include_usage": True}, "chat_template_kwargs": {"enable_thinking": False}}
    if think:
        body["chat_template_kwargs"] = {"enable_thinking": True, "reasoning_effort": think}; body["reasoning_effort"] = think
    if Srv.model: body["model"] = Srv.model
    if not cache: body["cache_prompt"] = False
    if temp is not None: body["temperature"] = temp
    req = urllib.request.Request(Srv.url + "/v1/chat/completions", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    t0 = time.time(); first = last = None; content = []; reasoning = []; chunks = []; usage = {}; timings = {}; n_chunks = 0
    with urllib.request.urlopen(req, timeout=7200) as r:
        for raw in r:
            line = raw.decode("utf-8", "replace").strip()
            if not line.startswith("data:"): continue
            data = line[5:].strip()
            if data == "[DONE]": break
            ev = json.loads(data)
            if ev.get("usage"): usage = ev["usage"]
            if ev.get("timings"): timings = ev["timings"]
            for ch in ev.get("choices", []):
                d = ch.get("delta", {}).get("content")
                rd = ch.get("delta", {}).get("reasoning_content") if think else None
                if d or rd:
                    now = time.time()
                    if first is None: first = now
                    last = now; n_chunks += 1
                    if d: content.append(d)
                    if rd: reasoning.append(rd)
                    chunks.append((round((now - t0) * 1000, 1), len(d or "") + len(rd or "")))
    end = time.time()
    n = usage.get("completion_tokens") or n_chunks
    tg = (n - 1) / (last - first) if first and last and last > first and n > 1 else None
    return {"ttft": (first - t0) if first else None, "wall": end - t0, "n": n, "tg_tps": tg,
            "prompt_tokens": usage.get("prompt_tokens"), "content": "".join(content), "srv": timings,
            "t0": t0, "first": first, "last": last, "end": end, "chunks": chunks, "reasoning": "".join(reasoning), "seed": seed}


def chat_once(messages, max_tokens, **sampling):
    body = {"messages": messages, "max_tokens": max_tokens, "stream": False, **sampling}
    if Srv.model: body["model"] = Srv.model
    req = urllib.request.Request(Srv.url + "/v1/chat/completions", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    t0 = time.time()
    with urllib.request.urlopen(req, timeout=1800) as r:
        out = json.loads(r.read())
    return time.time() - t0, out["choices"][0]["message"].get("content") or "", out.get("usage", {})


def server_stats():
    if not Srv.stats_path: return {}
    try:
        with urllib.request.urlopen(Srv.url + Srv.stats_path, timeout=5) as r: return json.loads(r.read())
    except Exception: return {}


def gpu_now():
    o = subprocess.run(["nvidia-smi", "--query-gpu=memory.used,utilization.gpu,power.draw",
                        "--format=csv,noheader,nounits"], capture_output=True, text=True).stdout
    m, u, p = [float(x) for x in o.strip().splitlines()[0].split(",")]
    return int(m), u, p


THROTTLE_HW = 0x8 | 0x20 | 0x40 | 0x80   # HW slowdown, SW/HW thermal slowdown, power brake (not the normal power cap 0x4)


class GpuPoll:
    """One nvidia-smi streaming every 100 ms (timestamped samples), plus on Windows the adapters' shared-memory
    counter: VRAM that overflows into system memory shows up there (WDDM spills silently, everything slows to PCIe)."""
    FIELDS = ["memory.used", "utilization.gpu", "power.draw.instant", "clocks.sm", "temperature.gpu", "clocks_event_reasons.active"]

    def __init__(self, interval_ms=100):
        self.peak = 0; self.s = []; self.stop = False; self.w0 = time.time(); self.shared = []
        fields = self.FIELDS
        if subprocess.run(["nvidia-smi", f"--query-gpu={','.join(fields)}", "--format=csv,noheader,nounits"],
                          capture_output=True, text=True).returncode != 0:
            fields = ["memory.used", "utilization.gpu", "power.draw"]   # older drivers
        self.nf = len(fields)
        try:
            self.proc = subprocess.Popen(["nvidia-smi", f"--query-gpu={','.join(fields)}", "--format=csv,noheader,nounits",
                                          "-lms", str(interval_ms)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
            threading.Thread(target=self.run, daemon=True).start()
        except Exception: self.proc = None
        self.tp = None
        if os.name == "nt":
            try:
                self.tp = subprocess.Popen(["typeperf", r"\GPU Adapter Memory(*)\Shared Usage", "-si", "1"], stdout=subprocess.PIPE,
                                           stderr=subprocess.DEVNULL, text=True, bufsize=1)
                threading.Thread(target=self.run_shared, daemon=True).start()
            except Exception: self.tp = None

    def run(self):
        for line in self.proc.stdout:
            if self.stop: break
            parts = [x.strip() for x in line.split(",")]
            if len(parts) < self.nf or not parts[0].replace(".", "").isdigit(): continue
            try:
                mem, util, power = int(float(parts[0])), float(parts[1]), float(parts[2])
                sm = float(parts[3]) if self.nf > 3 else None; temp = float(parts[4]) if self.nf > 4 else None
                rs = int(parts[5], 16) if self.nf > 5 else 0
            except ValueError: continue
            self.peak = max(self.peak, mem); self.s.append((time.time(), mem, util, power, sm, temp, rs))

    def run_shared(self):
        for line in self.tp.stdout:
            if self.stop: break
            vals = re.findall(r'"([\d.]+)"', line)
            # the timestamp column is not purely numeric, so vals holds one value per adapter
            if vals: self.shared.append((time.time(), max(float(v) for v in vals) / 2**20))

    def close(self):
        self.stop = True
        for p in (self.proc, self.tp):
            if p:
                try: p.kill()
                except Exception: pass

    def window(self): self.w0 = time.time()

    def _since(self, t0=None): return [x for x in self.s if x[0] >= (self.w0 if t0 is None else t0)]

    def avg(self):
        w = self._since()
        if not w: return None, None
        return round(sum(x[2] for x in w) / len(w)), round(sum(x[3] for x in w) / len(w))

    def energy(self, t0, t1):
        """Joules between t0 and t1: trapezoid over the samples, power held flat to the window edges."""
        if not t0 or not t1 or t1 <= t0: return None
        pts = [(t, p) for t, _, _, p, *_ in self.s]
        if not pts: return None
        inside = [x for x in pts if t0 <= x[0] <= t1]
        before = [x for x in pts if x[0] < t0][-1:]; after = [x for x in pts if x[0] > t1][:1]
        if not inside and not (before and after): return None
        p0 = (before or inside)[-1 if before else 0][1]; p1 = (after or inside)[0 if after else -1][1]
        seq = [(t0, p0)] + inside + [(t1, p1)]
        return sum((b[0] - a[0]) * (a[1] + b[1]) / 2 for a, b in zip(seq, seq[1:]))

    def health(self, t0=None):
        """Thermals and clocks over a window: max temperature, lowest SM clock under load, HW throttle seen."""
        w = [x for x in self._since(t0) if x[4] is not None]
        if not w: return {}
        busy = [x for x in w if x[2] >= 50] or w
        rs = 0
        for x in w: rs |= x[6]
        return {"temp_max": max(x[5] for x in w), "sm_clock_min": min(x[4] for x in busy), "throttle_hw": bool(rs & THROTTLE_HW),
                "throttle_reasons": hex(rs)}

    def shared_delta_mib(self, baseline):
        if baseline is None or not self.shared: return None
        return round(max(v for _, v in self.shared) - baseline)


class Out:
    path = None; trace_path = None; annotate = None
def emit(rec):
    if Out.annotate:
        try: rec = {**rec, **Out.annotate()}
        except Exception: pass
    with LOCK:
        print("   " + json.dumps({k: v for k, v in rec.items() if k not in ("per_turn", "answer", "answers", "server")})[:300], flush=True)
        with open(Out.path, "a", encoding="utf-8") as f: f.write(json.dumps(rec) + "\n")


def trace(kind, key, r, **extra):
    """One line per request in traces/<scenario>.jsonl: when each streamed chunk arrived (ms after the request
    was sent, chars in the chunk), token counts, seed and the generated text. A chunk may hold more than one token."""
    if not Out.trace_path or not r: return
    rec = {"kind": kind, **key, "seed": r.get("seed"), "prompt_tokens": r.get("prompt_tokens"), "n": r.get("n"),
           "ttft_ms": round(r["ttft"] * 1000, 1) if r.get("ttft") else None, "wall_ms": round(r.get("wall", 0) * 1000, 1),
           "chunks": r.get("chunks"), "content": r.get("content"), **({"reasoning": r["reasoning"]} if r.get("reasoning") else {}), **extra}
    with LOCK:
        with open(Out.trace_path, "a", encoding="utf-8") as f: f.write(json.dumps(rec, ensure_ascii=False) + "\n")


# ---------------------------------------------------------------- modes (single/lanes/needle/agent: unchanged from ebench.py)
def m_single(a, P, gp, base):
    think = getattr(a, "think", "")
    for depth in [int(x) for x in a.depths.split(",")]:
        ctx = P["single"][str(depth)]
        for task in a.tasks.split(","):
            for rep in range(a.reps):
                # unique first line per request: engines that ignore cache_prompt=false (seppia) can't reuse the prefix
                msg = f"[request {a.label}-{depth}-{task}-{rep}]\n" + (ctx + "\n\n" if ctx else "") + TASKS[task]
                gp.window()
                r = chat_stream([{"role": "user", "content": msg}], a.n, seed=42 + rep, cache=False, think=think)
                util, power = gp.avg()
                time.sleep(0.25)   # let the 100 ms sampler pass the end of the request
                e_dec = gp.energy(r["first"], r["last"]); e_req = gp.energy(r["t0"], r["last"])
                st = server_stats().get("last_request", {})
                trace("single", {"depth": depth, "task": task, "rep": rep}, r)
                emit({**base, "mode": "single", **({"think": think} if think else {}), "depth": depth, "task": task, "rep": rep, "prompt_tokens": r["prompt_tokens"],
                      "ttft": round(r["ttft"] or 0, 2), "pp_tps": round((r["prompt_tokens"] or 0) / r["ttft"], 1) if r["ttft"] else None,
                      "tg_n": r["n"], "tg_tps": round(r["tg_tps"] or 0, 1),
                      "srv_tg": round(r["srv"].get("predicted_per_second") or st.get("decode_tok_s") or 0, 1),
                      "srv_pp": round(r["srv"].get("prompt_per_second") or st.get("prefill_tok_s") or 0, 1),
                      "spec_tpr": st.get("spec_tokens_per_round"), "draft_n": r["srv"].get("draft_n"), "draft_acc": r["srv"].get("draft_n_accepted"),
                      "gpu_util": util, "power_w": power,
                      "j_per_tok": round(e_dec / (r["n"] - 1), 3) if e_dec and r["n"] and r["n"] > 1 else None,
                      "j_per_req": round(e_req, 1) if e_req else None, "energy_def": "decode",
                      "peak_vram": gp.peak, **gp.health(r["t0"])})


def m_lanes(a, P, gp, base):
    for conc in [int(x) for x in a.conc.split(",")]:
        ctxs = P["lanes"][str(conc)]; res = [None] * conc
        def worker(i):
            try: res[i] = chat_stream([{"role": "user", "content": f"[lane {a.label}-{conc}-{i}]\n" + ctxs[i] + "\n\n" + TASKS[a.tasks.split(",")[0]]}], a.n, seed=42 + i, cache=False)
            except Exception as e: res[i] = {"error": repr(e)[:150], "n": 0, "ttft": None, "tg_tps": None, "wall": 0}
        gp.window(); t0 = time.time()
        th = [threading.Thread(target=worker, args=(i,)) for i in range(conc)]
        [t.start() for t in th]; [t.join() for t in th]
        wall = time.time() - t0; util, power = gp.avg()
        time.sleep(0.25); e = gp.energy(t0, t0 + wall)
        for i, r in enumerate(res):
            if not r.get("error"): trace("lanes", {"conc": conc, "i": i}, r)
        ok = [r for r in res if not r.get("error")]
        gen = sum(r["n"] for r in ok); tgs = [r["tg_tps"] for r in ok if r["tg_tps"]]
        agg = gen / wall if wall else 0
        emit({**base, "mode": "lanes", "conc": conc, "errors": conc - len(ok),
              "error_sample": next((r["error"] for r in res if r.get("error")), None),
              "agg_tps": round(agg, 1), "per_req_tg": round(sum(tgs) / len(tgs), 1) if tgs else None,
              "min_req_tg": round(min(tgs), 1) if tgs else None,
              "ttft_avg": round(sum(r["ttft"] or 0 for r in ok) / max(1, len(ok)), 2),
              "ttft_max": round(max((r["ttft"] or 0 for r in ok), default=0), 2), "wall": round(wall, 1),
              "gpu_util": util, "power_w": power, "j_per_tok": round(e / gen, 3) if e and gen else None, "energy_def": "integrated",
              "peak_vram": gp.peak, **gp.health(t0)})


def m_needle(a, P, gp, base):
    for depth in [int(x) for x in a.depths.split(",")]:
        nd = P["needle"][str(depth)]
        msg = f"[needle {a.label}-{depth}]\n" + nd["text"] + ("\n\nSomewhere in the text above are lines of the form 'the access code for <city> is <number>'. "
                            "List every city with its access code, one per line as 'City: number'. Output nothing else.")
        gp.window()
        r = chat_stream([{"role": "user", "content": msg}], 200, temp=0, cache=False)
        found = {c: str(v) in r["content"] and c in r["content"] for c, v in nd["codes"].items()}
        trace("needle", {"depth": depth}, r)
        emit({**base, "mode": "needle", "depth": depth, "score": f"{sum(found.values())}/{len(found)}", "found": sum(found.values()),
              "missed_pos_pct": [5 + 10 * CITIES.index(c) for c, ok in found.items() if not ok],
              "ttft": round(r["ttft"] or 0, 1), "prompt_tokens": r["prompt_tokens"], "peak_vram": gp.peak, "answer": r["content"][:300]})


def m_agent(a, P, gp, base):
    think = getattr(a, "think", "")
    stats = [[] for _ in range(a.lanes)]
    def lane(li):
        rnd = random.Random(li)
        msgs = [{"role": "system", "content": "You are a coding agent. Reference material:\n" + P["agent"]["system"]}]
        for turn in range(a.turns):
            tool = P["agent"]["chunks"][rnd.randrange(0, len(P["agent"]["chunks"]))]
            msgs.append({"role": "user", "content": f"Tool output (turn {turn}):\n{tool}\n\n"
                         "Summarize what this code does in a few sentences, then propose one concrete improvement with a short code snippet."})
            # thinking on: cap a.n (reasoning + answer); only the answer goes back into the history
            r = chat_stream(msgs, a.n if think else 384, seed=1000 * li + turn, cache=True, think=think)
            trace("agent", {"lane": li, "turn": turn}, r)
            msgs.append({"role": "assistant", "content": r["content"]})
            stats[li].append({"turn": turn, "ttft": r["ttft"], "wall": r["wall"], "n": r["n"], "tg_tps": r["tg_tps"], "chars": len(r["content"])})
    gp.window(); t0 = time.time()
    th = [threading.Thread(target=lane, args=(i,)) for i in range(a.lanes)]
    [t.start() for t in th]; [t.join() for t in th]
    wall = time.time() - t0; util, power = gp.avg()
    time.sleep(0.25); e = gp.energy(t0, t0 + wall)
    allt = [x for s in stats for x in s]; later = [x for x in allt if x["turn"] >= 1]
    emit({**base, "mode": "agent", **({"think": think, "empty_answers": sum(1 for x in allt if not x.get("chars"))} if think else {}), "lanes": a.lanes, "turns": a.turns, "wall": round(wall, 1),
          "turns_per_min": round(len(allt) / wall * 60, 1),
          "turn_wall_avg": round(sum(x["wall"] for x in later) / len(later), 2),
          "turn_wall_p95": round(sorted(x["wall"] for x in later)[int(0.95 * (len(later) - 1))], 2),
          "ttft_avg": round(sum(x["ttft"] or 0 for x in later) / len(later), 2),
          "tg_avg": round(sum(x["tg_tps"] or 0 for x in later) / len(later), 1),
          "gpu_util": util, "power_w": power, "j_per_turn": round(e / len(allt), 1) if e and allt else None,
          "peak_vram": gp.peak, **gp.health(t0), "per_turn": stats})


# ---------------------------------------------------------------- vision: answers checked against expected keywords
VISION = [
    ("vision-news.jpeg", "What newspaper is this, what is the main headline, and what date is printed? Answer in one line each.",
     [r"new york times", r"men walk on moon", r"july\s*21,?\s*1969|1969"]),
    ("vision-news.jpeg", "Transcribe the second headline exactly.",
     [r"astronauts land on plain", r"collect rocks", r"plant flag"]),
    ("vision-diagram.png", "Describe this diagram in two sentences: what operation does it illustrate and what are the shapes involved?",
     [r"matri(x|ces)", r"multipl"]),
]


def m_vision(a, P, gp, base):
    for img, q, expect in VISION:
        path = os.path.join(DATA, img)
        ext = "png" if img.endswith("png") else "jpeg"
        data = base64.b64encode(open(path, "rb").read()).decode()
        msg = [{"role": "user", "content": [{"type": "image_url", "image_url": {"url": f"data:image/{ext};base64,{data}"}},
                                            {"type": "text", "text": q}]}]
        gp.window()
        try:
            dt, ans, usage = chat_once(msg, 2048, temperature=0, chat_template_kwargs={"enable_thinking": False})
        except Exception as e:
            emit({**base, "mode": "vision", "image": img, "question": q, "error": repr(e)[:300]}); continue
        trace("vision", {"image": img, "question": q}, {"content": ans, "n": usage.get("completion_tokens"),
              "prompt_tokens": usage.get("prompt_tokens"), "wall": dt})
        low = ans.lower()
        hits = [bool(re.search(p, low)) for p in expect]
        emit({**base, "mode": "vision", "image": img, "question": q, "s": round(dt, 2), "prompt_tokens": usage.get("prompt_tokens"),
              "hits": sum(hits), "of": len(hits), "peak_vram": gp.peak, "answer": ans[:1500]})


# ---------------------------------------------------------------- quality: compile-and-run C++ tasks
QPROMPTS = [
    "Write a complete, self-contained C++17 program implementing a thread-safe LRU cache template class with get/put/erase "
    "and capacity eviction. Include a main() with unit tests using plain assert (include <cassert>) that exercise eviction order, "
    "updates of existing keys, erase, and concurrent access from 4 std::threads. Keep the whole program under 200 lines. Output only one ```cpp code block.",
    "Write a complete, self-contained C++17 program implementing an interval tree that supports insert, erase and "
    "query(all intervals overlapping a point). Include a main() with plain assert-based tests (include <cassert>) covering "
    "overlaps, touching endpoints, erase and an empty tree. Keep the whole program under 200 lines. Output only one ```cpp code block.",
]


def _compile_run(code, d, i, compiler):
    f = os.path.join(d, f"s{i}.cpp"); open(f, "w", encoding="utf-8").write(code)
    exe = os.path.join(d, f"s{i}.exe")
    if compiler.get("kind", "msvc") == "msvc":
        bat = os.path.join(d, f"b{i}.bat")
        open(bat, "w").write(f'@call "{compiler["vcvars"]}" >nul\r\n@cl /nologo /std:c++17 /EHsc /O1 /utf-8 /Zc:lambda /Zc:__cplusplus /permissive- '
                             f'"{f}" /Fe"{exe}" /Fo"{d}\\\\" >"{f}.log" 2>&1\r\n')
        subprocess.run(["cmd", "/c", bat], capture_output=True)
    else:
        cmd = compiler.get("command", "g++ -std=c++17 -O1 -pthread").split() + [f, "-o", exe]
        with open(f + ".log", "w") as lg: subprocess.run(cmd, stdout=lg, stderr=subprocess.STDOUT)
    if not os.path.exists(exe): return "compile_fail"
    try:
        r = subprocess.run([exe], capture_output=True, timeout=20, cwd=d)
        return "pass" if r.returncode == 0 else "test_fail"
    except subprocess.TimeoutExpired:
        subprocess.run(["taskkill", "/F", "/IM", os.path.basename(exe)] if os.name == "nt" else ["pkill", "-f", exe], capture_output=True)
        return "timeout"


def m_quality(a, P, gp, base):
    # think = "" (default): thinking off, 8K cap. think = "<effort>": thinking on at that reasoning effort, 32K cap,
    # and per prompt the completion tokens (reasoning + answer) and wall seconds per sample are recorded too.
    # params.cap overrides the cap (e.g. 65536 for effort "xhigh"); answers that used the whole cap count as "capped".
    think = getattr(a, "think", "")
    kw = {"chat_template_kwargs": {"enable_thinking": False}} if not think else \
         {"chat_template_kwargs": {"enable_thinking": True, "reasoning_effort": think}, "reasoning_effort": think}
    cap = int(getattr(a, "cap", 0) or (32768 if think else 8192))
    for pi, prompt in enumerate(QPROMPTS):
        d = os.path.join(a.workdir, "qcode", f"p{pi}"); os.makedirs(d, exist_ok=True)
        res = {}; toks = []; walls = []
        for i in range(a.samples):
            dt, src, usage = chat_once([{"role": "user", "content": f"[sample {i}]\n" + prompt}], cap, **kw)
            src = re.sub(r"(?s)^.*</think>", "", src)   # in case reasoning comes inline instead of in reasoning_content
            if usage.get("completion_tokens"): toks.append(usage["completion_tokens"])
            if (usage.get("completion_tokens") or 0) >= cap: res["capped"] = res.get("capped", 0) + 1
            walls.append(dt)
            if src.count("```") == 1: res["truncated"] = res.get("truncated", 0) + 1
            m = re.search(r"```(?:cpp|c\+\+)?\s*\n(.*?)```", src, re.S)
            code = m.group(1) if m else re.sub(r"^\s*```[a-zA-Z+]*\s*\n", "", src)
            out = _compile_run(code, d, i, a.compiler); res[out] = res.get(out, 0) + 1
            trace("quality", {"prompt": pi, "sample": i}, {"content": src, "n": usage.get("completion_tokens"),
                  "prompt_tokens": usage.get("prompt_tokens"), "wall": dt}, outcome=out)
        extra = {"think": think, "cap": cap, "tokens_mean": round(sum(toks) / len(toks)) if toks else None,
                 "tokens_median": sorted(toks)[len(toks) // 2] if toks else None, "tokens_max": max(toks) if toks else None,
                 "s_mean": round(sum(walls) / len(walls), 1)} if think else {}
        emit({**base, "mode": "quality", "prompt": pi, "n": a.samples, **res, "pass": res.get("pass", 0),
              "pass_rate": round(res.get("pass", 0) / a.samples, 3), **extra})


MODES = {"single": m_single, "lanes": m_lanes, "needle": m_needle, "agent": m_agent, "vision": m_vision, "quality": m_quality}


# ---------------------------------------------------------------- perplexity (offline command, no server)
def parse_ppl(text):
    m = re.search(r"Final estimate: PPL = ([\d.]+) \+/- ([\d.]+)", text)          # llama-perplexity
    if m: return float(m.group(1)), float(m.group(2))
    m = re.search(r"^OVERALL\s+\d+\s+\d+\s+[\d.]+\s+([\d.]+)", text, re.M)         # seppia ppl
    if m: return float(m.group(1)), None
    return None, None
