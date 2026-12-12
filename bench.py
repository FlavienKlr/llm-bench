"""llm-bench: repeatable LLM-server benchmarks, comparable across engines, machines and updates.

  python bench.py doctor                      check machine.toml (paths, versions, GPU idle)
  python bench.py plan  SUITE [-t TAGS] [-o IDS]   list what would run, with time estimates
  python bench.py run   SUITE [-t TAGS] [-o IDS] [--name N] [--allow-busy] [--resume RUN]
  python bench.py report  RUN                 one table per run (RUN = runs/<dir> or a unique part of its name)
  python bench.py compare RUN_A RUN_B         per-scenario deltas + what changed (engine commit, driver, model, ...)
  python bench.py list                        runs, newest last
  python bench.py stop                        kill a running bench (runner tree + server on the bench port)
  python bench.py import-legacy FILE.jsonl MAP.toml NAME     turn old ebench results into a run

SUITE = suites/<name>.toml or its name. -t: comma-separated tags (a scenario runs if it has any of them;
'all' = everything). -o: comma-separated scenario ids or fnmatch patterns (llama.*.single).
See README.md.
"""
import argparse, datetime, fnmatch, glob, hashlib, json, os, platform, re, shlex, socket, statistics, subprocess, sys, time, tomllib, types
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # works under python -I too
import harness as H

HERE = os.path.dirname(os.path.abspath(__file__))
RUNS = os.environ.get("LLM_BENCH_RUNS") or os.path.join(HERE, "runs")
KIND = {  # per engine kind: health path, stats path, how to print its version
    "llama": {"health": "/health", "stats": None, "version": ["--version"]},
    "seppia": {"health": "/health", "stats": "/v1/stats", "version": ["--version"]},
    "openai": {"health": "/v1/models", "stats": None, "version": None},   # any already-running server (vLLM, ...): set url
    "tool": {"health": None, "stats": None, "version": ["--version"]},
    # launched through a wrapper (e.g. wsl.exe ... serve.sh) that runs a container in the foreground; the engine's
    # `stop` commands remove the container afterwards (killing the client does not stop a container)
    "docker": {"health": "/health", "stats": None, "version": None},
}


# ---------------------------------------------------------------- config
def load_machine():
    p = os.environ.get("LLM_BENCH_MACHINE") or os.path.join(HERE, "machine.toml")
    if not os.path.exists(p): sys.exit(f"{p} missing: copy machine.example.toml to machine.toml and fill in your paths")
    m = tomllib.load(open(p, "rb"))
    m.setdefault("machine", {}).setdefault("port", 8090)
    m["machine"].setdefault("idle_max_vram_mib", 1500); m["machine"].setdefault("idle_max_util", 15)
    for k, v in list(m.get("models", {}).items()):
        if "*" in v:
            hits = sorted(glob.glob(v)); m["models"][k] = hits[-1].rstrip("\\/") if hits else v
    return m


def load_suite(name):
    p = name if os.path.exists(name) else os.path.join(HERE, "suites", name + (".toml" if not name.endswith(".toml") else ""))
    s = tomllib.load(open(p, "rb")); s["_path"] = p
    ids = [sc["id"] for sc in s["scenario"]]
    if len(ids) != len(set(ids)): sys.exit("duplicate scenario ids in suite")
    return s


def resolve(text, m, suite):
    """Expand {model.x}, {engine.x}, {port}, {data}, {var.x} (vars may nest). Values with spaces get quoted."""
    q = lambda v: f'"{v}"' if " " in str(v) and not str(v).startswith('"') else str(v)
    def sub(mt):
        ns, key = mt.group(1), mt.group(2)
        if ns == "model":
            if key not in m.get("models", {}): raise KeyError(f"model '{key}' not in machine.toml [models]")
            return q(m["models"][key])
        if ns == "engine": return q(m["engines"][key]["exe"])
        if ns == "var": return suite.get("vars", {})[key]
        raise KeyError(ns)
    for _ in range(10):
        new = re.sub(r"\{(model|engine|var)\.([\w-]+)\}", sub, text)
        new = new.replace("{port}", str(m["machine"]["port"])).replace("{data}", q(H.DATA))
        if new == text: break
        text = new
    return text


def argv_of(sc, m, suite):
    eng = m["engines"][sc["engine"]]
    args = [a[1:-1] if len(a) > 1 and a[0] == a[-1] == '"' else a for a in shlex.split(resolve(sc.get("args", ""), m, suite), posix=False)]
    return [eng["exe"]] + list(eng.get("prefix_args", [])) + args


def missing_for(sc, m, suite):
    """Why a scenario can't run on this machine (missing engine or model), or None."""
    if sc["engine"] not in m.get("engines", {}): return f"engine '{sc['engine']}' not configured"
    try: argv_of(sc, m, suite)
    except KeyError as e: return str(e).strip("'\"")
    return None


def select(suite, tags, only):
    out = []
    for sc in suite["scenario"]:
        if only and not any(fnmatch.fnmatch(sc["id"], p) for p in only): continue
        if tags and "all" not in tags and not set(tags) & set(sc.get("tags", [])): continue
        if not tags and not only and "slow" in sc.get("tags", []): continue
        out.append(sc)
    return out


# ---------------------------------------------------------------- metadata (what makes two runs comparable)
def sh(cmd, cwd=None):
    try: return subprocess.run(cmd, capture_output=True, text=True, cwd=cwd, timeout=60).stdout.strip()
    except Exception as e: return f"ERR {e!r}"[:200]


def file_fp(path, cache):
    """Fast identity: size + sha256 of the first and last 16 MiB (cached by path/size/mtime)."""
    if not os.path.exists(path): return None
    if os.path.isdir(path):
        return {"dir": True, "files": {os.path.basename(f): file_fp(f, cache) for f in sorted(glob.glob(os.path.join(path, "*"))) if os.path.isfile(f)}}
    st = os.stat(path); key = f"{path}|{st.st_size}|{int(st.st_mtime)}"
    if key not in cache:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            h.update(f.read(16 << 20))
            if st.st_size > 32 << 20: f.seek(-(16 << 20), 2); h.update(f.read())
        cache[key] = {"size": st.st_size, "fp": h.hexdigest()[:16]}
    return cache[key]


def save_patch(repo, path):
    """The engine's uncommitted changes as one diff, new (untracked) files included, so the exact build can be
    rebuilt later: git checkout <commit> && git apply <diff>."""
    parts = [sh(["git", "diff", "--binary", "HEAD"], repo)]
    for f in sh(["git", "ls-files", "--others", "--exclude-standard"], repo).splitlines():
        if not f.strip(): continue
        if os.path.getsize(os.path.join(repo, f)) > 2 << 20: parts.append(f"# untracked file not included (over 2 MiB): {f}"); continue
        r = subprocess.run(["git", "diff", "--binary", "--no-index", "/dev/null", f], capture_output=True, text=True, cwd=repo)
        parts.append(r.stdout)
    text = "\n".join(p for p in parts if p.strip())
    if text:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "w", encoding="utf-8", newline="\n").write(text + "\n")
    return text


def engine_meta(name, e, rundir=None):
    out = {"kind": e.get("kind"), "exe": e["exe"]}
    if e.get("prs"): out["prs"] = e["prs"]   # human list of applied PRs (machine.toml), the diff below is the truth
    for k in ("image", "weights"):   # docker engines: pinned image digest, weights repo + revision
        if e.get(k): out[k] = e[k]
    v = KIND.get(e.get("kind"), {}).get("version")
    if v and os.path.exists(e["exe"]):   # llama.cpp prints its version on stderr
        try: txt = subprocess.run([e["exe"]] + v, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60).stdout
        except Exception as ex: txt = f"ERR {ex!r}"[:200]
        keep = [l for l in txt.splitlines() if l.strip() and not l.startswith(("ggml_cuda_init", "  Device", "load_backend"))]
        out["version"] = "\n".join(keep)[-300:]
    if e.get("repo"):
        r = e["repo"]
        out["commit"] = sh(["git", "rev-parse", "--short=10", "HEAD"], r)
        out["describe"] = sh(["git", "describe", "--tags", "--always", "--dirty"], r)
        diff = sh(["git", "diff", "HEAD"], r)
        out["dirty_files"] = len([l for l in sh(["git", "status", "--porcelain", "-uno"], r).splitlines() if l.strip()])
        out["patch_fp"] = hashlib.sha256(diff.encode()).hexdigest()[:12] if diff else None
        if rundir and diff:
            full = save_patch(r, os.path.join(rundir, "patches", f"{name}.diff"))
            out["patch_file"] = f"patches/{name}.diff"; out["untracked_files"] = full.count("\nnew file mode") + full.startswith("new file mode")
    return out


def cuda_versions():
    head = sh(["nvidia-smi"])
    drv = re.search(r"CUDA (?:UMD )?Version:\s*([\d.]+)", head)
    nv = re.search(r"release ([\d.]+)", sh(["nvcc", "--version"]))
    return (drv.group(1) if drv else None), (nv.group(1) if nv else None)


def machine_meta(m, scenarios, suite, rundir=None):
    cache_p = os.path.join(RUNS, ".fp-cache.json")
    cache = json.load(open(cache_p)) if os.path.exists(cache_p) else {}
    gpu = sh(["nvidia-smi", "--query-gpu=name,driver_version,memory.total,power.limit,pcie.link.gen.max,pcie.link.width.max", "--format=csv,noheader"])
    used_eng = sorted({sc["engine"] for sc in scenarios})
    used_models = sorted({k for sc in scenarios for k in re.findall(r"\{model\.([\w-]+)\}", resolve_vars_only(sc.get("args", ""), suite))})
    meta = {
        "machine": m["machine"].get("name", socket.gethostname()), "host": socket.gethostname(),
        "os": platform.platform(), "cpu": platform.processor(), "cpu_count": os.cpu_count(),
        "ram_gb": ram_gb(), "gpu": gpu, "compute_cap": sh(["nvidia-smi", "--query-gpu=compute_cap", "--format=csv,noheader"]),
        "cuda_driver": cuda_versions()[0], "cuda_toolkit": cuda_versions()[1],
        "python": platform.python_version(), "harness_version": H.HARNESS_VERSION,
        "harness_fp": hashlib.sha256(open(os.path.join(HERE, "harness.py"), "rb").read()).hexdigest()[:12],
        "bench_commit": sh(["git", "rev-parse", "--short=10", "HEAD"], HERE),
        "suite": os.path.basename(suite["_path"]), "suite_fp": hashlib.sha256(open(suite["_path"], "rb").read()).hexdigest()[:12],
        "prompt_pack": file_fp(os.path.join(H.DATA, "prompt-pack.json"), cache),
        "engines": {n: engine_meta(n, m["engines"][n], rundir) for n in used_eng},
        "models": {k: {"path": m["models"][k], **(file_fp(m["models"][k], cache) or {"missing": True})} for k in used_models if k in m["models"]},
    }
    json.dump(cache, open(cache_p, "w"), indent=0)
    return meta


def resolve_vars_only(text, suite):
    for _ in range(10):
        new = re.sub(r"\{var\.([\w-]+)\}", lambda mt: suite.get("vars", {})[mt.group(1)], text)
        if new == text: return new
        text = new
    return text


def ram_gb():
    try:
        if os.name == "nt":
            import ctypes
            class MS(ctypes.Structure):
                _fields_ = [("l", ctypes.c_ulong), ("load", ctypes.c_ulong), ("total", ctypes.c_ulonglong)] + [(f"x{i}", ctypes.c_ulonglong) for i in range(6)]
            s = MS(); s.l = ctypes.sizeof(MS); ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s))
            return round(s.total / 2**30)
        return round(os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_PHYS_PAGES") / 2**30)
    except Exception: return None


def free_ram_gb():
    try:
        if os.name == "nt":
            import ctypes
            class MS(ctypes.Structure):
                _fields_ = [("l", ctypes.c_ulong), ("load", ctypes.c_ulong), ("total", ctypes.c_ulonglong), ("avail", ctypes.c_ulonglong)] + [(f"x{i}", ctypes.c_ulonglong) for i in range(5)]
            s = MS(); s.l = ctypes.sizeof(MS); ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s))
            return s.avail / 2**30
        return os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_AVPHYS_PAGES") / 2**30
    except Exception: return None


# ---------------------------------------------------------------- guards
def idle_state(m, samples=9, gap=0.5):
    # Median of several samples: one nvidia-smi reading of utilisation swings 5-40 % on an idle Windows desktop
    # (compositor), while a real workload (game, model) keeps it high and adds VRAM on every sample.
    try: rs = [H.gpu_now() for _ in range(samples) if time.sleep(gap) is None]
    except Exception: return True, "nvidia-smi unavailable"
    used = sorted(r[0] for r in rs)[samples // 2]; util = sorted(r[1] for r in rs)[samples // 2]
    busy = used > m["machine"]["idle_max_vram_mib"] or util > m["machine"]["idle_max_util"]
    st = f"{used} MiB used, {util:.0f}% util (median of {samples})"
    need, free = m["machine"].get("idle_min_free_ram_gb", 0), free_ram_gb()
    if need and free is not None:
        # Low free RAM skews results (paging, pinned-memory fallbacks such as seppia's KV parking turning itself off)
        busy |= free < need; st += f", {free:.1f} GB RAM free"
    return not busy, st


def port_free(port):
    with socket.socket() as s:
        return s.connect_ex(("127.0.0.1", port)) != 0


def pid_alive(pid):
    if os.name == "nt":
        return str(pid) in sh(["tasklist", "/FI", f"PID eq {pid}", "/NH"])
    try: os.kill(pid, 0); return True
    except OSError: return False


class RunLock:
    path = os.path.join(RUNS, ".lock")
    def __enter__(self):
        if os.path.exists(self.path):
            info = json.load(open(self.path))
            if pid_alive(info["pid"]): sys.exit(f"another bench is running (pid {info['pid']}, {info['run']}): one chain at a time")
        return self
    def take(self, run): json.dump({"pid": os.getpid(), "run": run}, open(self.path, "w"))
    def __exit__(self, *a):
        if os.path.exists(self.path) and json.load(open(self.path)).get("pid") == os.getpid(): os.remove(self.path)


# ---------------------------------------------------------------- run
def model_files(sc, m, suite):
    """Every file a scenario's {model.x} paths point to: split GGUFs bring their sibling parts, folders their files."""
    out = []
    for k in re.findall(r"\{model\.([\w-]+)\}", resolve_vars_only(sc.get("args", ""), suite)):
        p = m.get("models", {}).get(k)
        if not p or not os.path.exists(p): continue
        if os.path.isdir(p): out += [f for f in sorted(glob.glob(os.path.join(p, "*"))) if os.path.isfile(f)]
        elif re.search(r"-\d{5}-of-\d{5}\.gguf$", p): out += sorted(glob.glob(re.sub(r"-\d{5}-of-(\d{5})\.gguf$", r"-*-of-\1.gguf", p)))
        else: out.append(p)
    return list(dict.fromkeys(out))


def warm_files(paths):
    """Read every file once so it sits in the OS file cache. Engines that mmap weights lazily (llama.cpp's 20 GB
    engram table) otherwise run 10-20 % slower after other big files pushed them out: measured 2026-12-12."""
    t0 = time.time(); n = 0; buf = bytearray(16 << 20)
    for p in paths:
        with open(p, "rb", buffering=0) as f:
            while (k := f.readinto(buf)): n += k
    return round(time.time() - t0, 1), round(n / 2**30, 1)


def spill_flags(gp, total_mib, margin_mib, shared0):
    """Objective spill check instead of judging slow runs afterwards. On Windows the adapters' shared (system)
    memory counter shows the overflow directly: spill = it grew by more than 256 MiB while the server ran.
    Peak VRAM near the card's total is only a warning there (a 4-agent llama.cpp run sat at 32.1 of 32.6 GB with
    turn times exactly 4x the 1-agent ones, i.e. no spill); without the counter (Linux) it is the best signal."""
    d = gp.shared_delta_mib(shared0)
    near = bool(total_mib and gp.peak >= total_mib - margin_mib)
    return {"vram_near_full": near, "shared_delta_mib": d, "spill": bool(d and d > 256) if d is not None else near}


def run_scenario(sc, m, suite, rundir, busy, warm=True):
    eng = m["engines"][sc["engine"]]; kind = KIND[eng.get("kind", "llama")]
    params = {**H.DEFAULTS, **suite.get("defaults", {}).get("params", {}), **sc.get("params", {})}
    a = types.SimpleNamespace(label=sc["id"], workdir=os.path.join(rundir, "work", sc["id"]), compiler=m.get("quality", {}), **params)
    for k in ("depths", "tasks", "conc"): setattr(a, k, str(getattr(a, k)))
    url = eng.get("url") or f"http://127.0.0.1:{m['machine']['port']}"
    H.Srv.url, H.Srv.model, H.Srv.stats_path = url, eng.get("model_name"), kind["stats"]
    base = {"scenario": sc["id"], "run": os.path.basename(rundir), "engine": sc["engine"], "busy": busy, "harness_version": H.HARNESS_VERSION}
    log_path = os.path.join(rundir, "logs", sc["id"] + ".log")

    if sc["mode"] == "ppl":
        t0 = time.time()
        with open(log_path, "w", encoding="utf-8", errors="replace") as lg:
            rc = subprocess.run(argv_of(sc, m, suite), stdout=lg, stderr=subprocess.STDOUT, cwd=H.DATA).returncode
        ppl, err = H.parse_ppl(open(log_path, encoding="utf-8", errors="replace").read())
        if ppl is None: raise RuntimeError(f"ppl not found in log (exit {rc})")
        H.emit({**base, "mode": "ppl", "ppl": ppl, "ppl_se": err, "s": round(time.time() - t0, 1)}); return

    if warm and m["machine"].get("warm_cache", True) and (files := model_files(sc, m, suite)):
        base["warm_s"], base["warm_gb"] = warm_files(files)
    gp = H.GpuPoll(); time.sleep(1.5); base["idle_vram"] = gp.peak
    t_w = time.time()
    while gp.tp and not gp.shared and time.time() - t_w < 5: time.sleep(0.2)   # typeperf needs ~2 s for its first sample
    shared0 = min((v for _, v in gp.shared), default=None)   # idle baseline, before the server starts
    total = int(sh(["nvidia-smi", "--query-gpu=memory.total", "--format=csv,noheader,nounits"]).split()[0] or 0)
    H.Out.trace_path = os.path.join(rundir, "traces", sc["id"] + ".jsonl"); os.makedirs(os.path.dirname(H.Out.trace_path), exist_ok=True)
    H.Out.annotate = lambda: spill_flags(gp, total, m["machine"].get("spill_margin_mib", 512), shared0)
    srv = None; t0 = time.time()
    if eng.get("kind") != "openai":
        if not port_free(m["machine"]["port"]): raise RuntimeError(f"port {m['machine']['port']} already in use: stop that server first")
        srv = subprocess.Popen(argv_of(sc, m, suite), stdout=open(log_path, "w"), stderr=subprocess.STDOUT)
    try:
        while True:
            if srv and srv.poll() is not None: raise RuntimeError(f"server exited {srv.returncode} (see logs/{sc['id']}.log)")
            try:
                with urllib.request.urlopen(url + kind["health"], timeout=2) as r:
                    if r.status == 200: break
            except Exception: time.sleep(1)
            if time.time() - t0 > 1800: raise RuntimeError("server never became healthy")
        base["load_s"] = round(time.time() - t0, 1)
        P = PACK.get()
        H.chat_stream([{"role": "user", "content": "Say hi."}], 16, cache=False)   # untimed warmup, same for every engine
        H.MODES[sc["mode"]](a, P, gp, base)
    finally:
        gp.close(); H.Out.annotate = None
        if srv:
            srv.terminate()
            try: srv.wait(30)
            except Exception: srv.kill()
        run_stop_cmds(eng)
        if srv: time.sleep(3)


def run_stop_cmds(eng):
    for c in eng.get("stop", []):
        try: subprocess.run(c, shell=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
        except Exception: pass


class PACK:
    p = None
    @classmethod
    def get(cls):
        if cls.p is None: cls.p = json.load(open(os.path.join(H.DATA, "prompt-pack.json"), encoding="utf-8"))
        return cls.p


def done_ids(rundir):
    p = os.path.join(rundir, "results.jsonl")
    if not os.path.exists(p): return set()
    return {r["scenario"] for r in map(json.loads, open(p, encoding="utf-8")) if not r.get("error")}


def cmd_run(a):
    m, suite = load_machine(), load_suite(a.suite)
    scs = select(suite, a.tags, a.only)
    skip = {sc["id"]: why for sc in scs if (why := missing_for(sc, m, suite))}
    scs = [sc for sc in scs if sc["id"] not in skip]
    for i, why in skip.items(): print(f"skip {i}: {why}")
    if not scs: sys.exit("nothing to run")
    with RunLock() as lock:
        if a.resume:
            rundir = find_run(a.resume); done = done_ids(rundir)
            scs = [sc for sc in scs if sc["id"] not in done]
        else:
            stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H%M")
            rundir = os.path.join(RUNS, f"{stamp}_{a.name or (suite['suite']['name'] + '-' + '+'.join(a.tags or ['default']))}")
            os.makedirs(os.path.join(rundir, "logs"), exist_ok=True)
            meta = machine_meta(m, scs, suite, rundir)
            meta.update({"started": datetime.datetime.now().isoformat(timespec="seconds"), "tags": a.tags, "only": a.only,
                         "allow_busy": a.allow_busy, "warm_cache": not a.no_warm, "scenarios": [sc["id"] for sc in scs], "note": a.note})
            json.dump(meta, open(os.path.join(rundir, "meta.json"), "w"), indent=1)
        lock.take(os.path.basename(rundir))
        H.Out.path = os.path.join(rundir, "results.jsonl")
        prog = open(os.path.join(rundir, "progress.txt"), "a", buffering=1)
        est = sum(sc.get("est_min", 5) for sc in scs)
        print(f"run {os.path.basename(rundir)}: {len(scs)} scenarios, ~{est:.0f} min"); prog.write(f"START {time.strftime('%H:%M:%S')} {len(scs)} scenarios ~{est:.0f} min\n")
        for k, sc in enumerate(scs, 1):
            idle, state = idle_state(m)
            if not idle and not a.allow_busy:
                msg = f"ABORT-NOT-IDLE before {sc['id']} ({state}). Resume later: python bench.py run {a.suite} --resume {os.path.basename(rundir)}"
                print(msg); prog.write(msg + "\n"); sys.exit(3)
            line = f"[{k}/{len(scs)}] {time.strftime('%H:%M:%S')} {sc['id']}" + ("" if idle else f"  BUSY ({state})")
            print(line, flush=True); prog.write(line + "\n")
            try: run_scenario(sc, m, suite, rundir, busy=not idle, warm=not a.no_warm)
            except KeyboardInterrupt: prog.write("INTERRUPTED\n"); raise
            except Exception as e:
                H.emit({"scenario": sc["id"], "run": os.path.basename(rundir), "mode": sc["mode"], "error": repr(e)[:400]})
                prog.write(f"FAILED {sc['id']}: {e!r}"[:400] + "\n")
        prog.write(f"DONE {time.strftime('%H:%M:%S')}\n")
        meta_p = os.path.join(rundir, "meta.json"); meta = json.load(open(meta_p))
        meta["finished"] = datetime.datetime.now().isoformat(timespec="seconds"); json.dump(meta, open(meta_p, "w"), indent=1)
    print(report_text(rundir))


# ---------------------------------------------------------------- report / compare
def find_run(q):
    if os.path.isdir(q): return q
    hits = [d for d in sorted(glob.glob(os.path.join(RUNS, "*"))) if os.path.isdir(d) and q in os.path.basename(d)]
    if len(hits) != 1: sys.exit(f"run '{q}': {len(hits)} matches {[os.path.basename(h) for h in hits]}")
    return hits[0]


def metrics(rundir):
    """{scenario: {metric: [samples]}} plus {scenario: info}."""
    out, info = {}, {}
    for r in map(json.loads, open(os.path.join(rundir, "results.jsonl"), encoding="utf-8")):
        s = r["scenario"]; d = out.setdefault(s, {}); i = info.setdefault(s, {"busy": False, "spill": False, "errors": 0, "vram": 0})
        if r.get("error"): i["errors"] += 1; i["last_error"] = r["error"]; continue
        i["busy"] |= bool(r.get("busy")); i["spill"] |= bool(r.get("spill")); i["vram"] = max(i["vram"], r.get("peak_vram") or 0)
        add = lambda k, v: d.setdefault(k, []).append(v) if v is not None else None
        md = r["mode"]
        if md == "single":
            add(f"tg {r['task']}@{dk(r['depth'])}", r["tg_tps"]); add(f"ttft {r['task']}@{dk(r['depth'])}", r["ttft"])
            # v1-v2 "J/tok" was average request power / decode speed: kept under its own name so it never lines up
            # with v3's integrated decode energy in compare
            if r.get("j_per_tok"): add(f"{'J/tok decode' if r.get('energy_def') else 'J/tok legacy'} {r['task']}@{dk(r['depth'])}", r["j_per_tok"])
            if r.get("j_per_req"): add(f"J/request {r['task']}@{dk(r['depth'])}", r["j_per_req"])
        elif md == "lanes":
            add(f"agg tok/s x{r['conc']}", r["agg_tps"]); add(f"ttft max x{r['conc']}", r["ttft_max"]); add(f"J/tok x{r['conc']}", r.get("j_per_tok"))
        elif md == "agent":
            add("turns/min", r["turns_per_min"]); add("turn s", r["turn_wall_avg"]); add("turn p95 s", r["turn_wall_p95"])
        elif md == "needle":
            add(f"needles@{dk(r['depth'])}", r.get("found", int(r["score"].split("/")[0])))
        elif md == "vision":
            add("vision hits per question", r["hits"])
        elif md == "quality":
            add(f"code passes of {r['n']} (prompt {r['prompt']})", r["pass"])
            if r.get("think"):
                add(f"tokens per answer (prompt {r['prompt']})", r.get("tokens_mean")); add(f"s per answer (prompt {r['prompt']})", r.get("s_mean"))
        elif md == "ppl":
            add("ppl", r["ppl"])
    return out, info


def dk(d): return f"{d // 1000}K" if d >= 1000 else str(d)

LOWER_BETTER = ("ttft", "turn s", "turn p95", "J/", "ppl", "tokens per answer", "s per answer")
def lower_better(k): return k.startswith(LOWER_BETTER)


def fmt(v):
    return "-" if v is None else (f"{v:.0f}" if abs(v) >= 100 else f"{v:.3g}" if abs(v) < 10 else f"{v:.1f}")


def report_text(rundir):
    ms, info = metrics(rundir)
    meta = json.load(open(os.path.join(rundir, "meta.json")))
    lines = [f"# {os.path.basename(rundir)}", f"{meta.get('machine')} | {meta.get('gpu')} | harness v{meta.get('harness_version')}", ""]
    for n, e in meta.get("engines", {}).items():
        lines.append(f"- engine {n}: {e.get('describe') or e.get('commit') or ''} {(e.get('version') or '').splitlines()[0] if e.get('version') else ''}"
                     + (f" +patch {e['patch_fp']} ({e['dirty_files']} files)" if e.get("patch_fp") else ""))
    lines += ["", "| scenario | metric | mean | n | min-max |", "|:--|:--|--:|--:|:--|"]
    for s, d in ms.items():
        flag = (" (BUSY)" if info[s]["busy"] else "") + (" (SPILL)" if info[s]["spill"] else "")
        if info[s]["errors"] and not d: lines.append(f"| {s}{flag} | ERROR | {info[s]['last_error'][:80]} | | |"); continue
        for k, v in d.items():
            lines.append(f"| {s}{flag} | {k} | {fmt(statistics.mean(v))} | {len(v)} | {fmt(min(v))}-{fmt(max(v))} |")
        if info[s]["vram"]: lines.append(f"| {s}{flag} | peak VRAM MiB | {info[s]['vram']} | | |")
    return "\n".join(lines)


def meta_diff(ma, mb):
    out = []
    for key in ("machine", "gpu", "os", "harness_version", "harness_fp", "suite_fp"):
        if ma.get(key) != mb.get(key): out.append(f"- {key}: `{ma.get(key)}` -> `{mb.get(key)}`")
    if (ma.get("prompt_pack") or {}).get("fp") != (mb.get("prompt_pack") or {}).get("fp"): out.append("- prompt pack changed: prompts differ, compare with care")
    for n in sorted(set(ma.get("engines", {})) | set(mb.get("engines", {}))):
        ea, eb = ma.get("engines", {}).get(n, {}), mb.get("engines", {}).get(n, {})
        for k in ("commit", "describe", "patch_fp", "version"):
            if ea.get(k) != eb.get(k) and (ea.get(k) or eb.get(k)):
                out.append(f"- engine {n} {k}: `{str(ea.get(k)).splitlines()[0] if ea.get(k) else None}` -> `{str(eb.get(k)).splitlines()[0] if eb.get(k) else None}`")
    for k in sorted(set(ma.get("models", {})) | set(mb.get("models", {}))):
        fa, fb = ma.get("models", {}).get(k, {}).get("fp"), mb.get("models", {}).get(k, {}).get("fp")
        if fa != fb: out.append(f"- model {k}: {fa} -> {fb}")
    return out


def cmd_compare(a):
    ra, rb = find_run(a.a), find_run(a.b)
    (ma, ia), (mb, ib) = metrics(ra), metrics(rb)
    mta, mtb = json.load(open(os.path.join(ra, "meta.json"))), json.load(open(os.path.join(rb, "meta.json")))
    lines = [f"# {os.path.basename(ra)}  ->  {os.path.basename(rb)}", "", "## What changed", *(meta_diff(mta, mtb) or ["- nothing recorded (same versions)"]), ""]
    if mta.get("imported") or mtb.get("imported"): lines.append("Note: an imported run has partial metadata.\n")
    lines += [f"Changes within noise (max of +/-{a.threshold}% and the spread of repeated samples) are marked `~`.", "",
              "| scenario | metric | A | B | change | |", "|:--|:--|--:|--:|--:|:-:|"]
    for s in [s for s in ma if s in mb]:
        bz = " (BUSY)" if ia[s]["busy"] or ib[s]["busy"] else ""
        for k in [k for k in ma[s] if k in mb[s]]:
            va, vb = ma[s][k], mb[s][k]
            xa, xb = statistics.mean(va), statistics.mean(vb)
            if not xa: continue
            pct = (xb - xa) / xa * 100
            spread = max([(max(v) - min(v)) / statistics.mean(v) * 100 for v in (va, vb) if len(v) > 1 and statistics.mean(v)] or [0])
            better = (pct < 0) if lower_better(k) else (pct > 0)
            mark = "~" if abs(pct) <= max(a.threshold, spread) else ("better" if better else "WORSE")
            lines.append(f"| {s}{bz} | {k} | {fmt(xa)} | {fmt(xb)} | {pct:+.1f}% | {mark} |")
    only_a, only_b = sorted(set(ma) - set(mb)), sorted(set(mb) - set(ma))
    if only_a: lines += ["", "Only in A: " + ", ".join(only_a)]
    if only_b: lines += ["", "Only in B: " + ", ".join(only_b)]
    text = "\n".join(lines); print(text)
    if a.out: open(a.out, "w", encoding="utf-8").write(text + "\n")


def cmd_report(a):
    text = report_text(find_run(a.run)); print(text)
    if a.out: open(a.out, "w", encoding="utf-8").write(text + "\n")


def cmd_plan(a):
    m, suite = load_machine(), load_suite(a.suite)
    tot = 0
    for sc in select(suite, a.tags, a.only):
        why = missing_for(sc, m, suite)
        if not why: tot += sc.get("est_min", 5)
        print(f"{'SKIP ' if why else ''}{sc['id']:42} {sc['mode']:8} ~{sc.get('est_min', 5):>4} min  [{','.join(sc.get('tags', []))}]" + (f"  ({why})" if why else ""))
        if a.verbose and not why: print("    " + " ".join(argv_of(sc, m, suite)))
    print(f"total ~{tot:.0f} min")


def cmd_stop(a):
    """Kill a running bench completely: the locked runner's process tree, then whatever listens on the bench port."""
    m = load_machine(); killed = []
    for e in m.get("engines", {}).values(): run_stop_cmds(e)
    lock = os.path.join(RUNS, ".lock")
    if os.path.exists(lock):
        pid = json.load(open(lock))["pid"]
        if pid_alive(pid):
            sh(["taskkill", "/T", "/F", "/PID", str(pid)] if os.name == "nt" else ["pkill", "-TERM", "-P", str(pid)]); killed.append(pid)
            if os.name != "nt": sh(["kill", "-9", str(pid)])
        os.remove(lock)
    if os.name == "nt":
        out = sh(["powershell", "-NoProfile", "-Command",
                  f"(Get-NetTCPConnection -LocalPort {m['machine']['port']} -State Listen -ErrorAction SilentlyContinue).OwningProcess"])
        for pid in {p for p in out.split() if p.isdigit() and p != "0"}:
            sh(["taskkill", "/T", "/F", "/PID", pid]); killed.append(int(pid))
    else:
        for pid in sh(["lsof", "-t", f"-iTCP:{m['machine']['port']}", "-sTCP:LISTEN"]).split():
            sh(["kill", "-9", pid]); killed.append(int(pid))
    time.sleep(3)
    idle, st = idle_state(m)
    print(f"killed {killed or 'nothing'}; GPU {'idle' if idle else 'BUSY'} ({st}); port {'free' if port_free(m['machine']['port']) else 'STILL IN USE'}")


def cmd_doctor(a):
    m = load_machine(); ok = True
    for n, e in m.get("engines", {}).items():
        ex = os.path.exists(e["exe"]); ok &= ex
        print(f"engine {n:12} {'ok ' if ex else 'MISSING'} {e['exe']}")
        if ex: print("   ", (engine_meta(n, e).get("version") or "").splitlines()[:1])
    for k, p in m.get("models", {}).items():
        ex = os.path.exists(p); ok &= ex
        print(f"model  {k:12} {'ok ' if ex else 'MISSING'} {p}")
    idle, st = idle_state(m)
    print(f"GPU: {'idle' if idle else 'BUSY'} ({st}); port {m['machine']['port']} {'free' if port_free(m['machine']['port']) else 'IN USE'}")
    print("prompt pack:", "ok" if os.path.exists(os.path.join(H.DATA, "prompt-pack.json")) else "MISSING (python bench.py pack ...)")
    sys.exit(0 if ok else 1)


def cmd_list(a):
    for d in sorted(glob.glob(os.path.join(RUNS, "*"))):
        if not os.path.isdir(d): continue
        mt = json.load(open(os.path.join(d, "meta.json"))) if os.path.exists(os.path.join(d, "meta.json")) else {}
        n = sum(1 for _ in open(os.path.join(d, "results.jsonl"))) if os.path.exists(os.path.join(d, "results.jsonl")) else 0
        print(f"{os.path.basename(d):50} {n:4} records  {'imported ' if mt.get('imported') else ''}{'finished' if mt.get('finished') else ''}")


def cmd_import(a):
    """Old ebench.py records -> a run. MAP.toml: [labels] old = "new.scenario.id"; [meta] free-form facts."""
    mp = tomllib.load(open(a.map, "rb")); labels = mp["labels"]
    rundir = os.path.join(RUNS, a.name); os.makedirs(rundir, exist_ok=True)
    n = 0
    with open(os.path.join(rundir, "results.jsonl"), "w", encoding="utf-8") as out:
        for line in open(a.file, encoding="utf-8"):
            try: r = json.loads(line)
            except Exception: continue
            if r.get("label") not in labels or r.get("busy") or r.get("error"): continue
            r = {**r, "scenario": labels[r["label"]], "run": a.name, "harness_version": "1", "legacy_label": r["label"]}
            r.pop("server", None); out.write(json.dumps(r) + "\n"); n += 1
    meta = {}
    if a.suite:   # same binaries/models still on disk -> record their identity now (say so in the map's [meta] notes if not)
        m, suite = load_machine(), load_suite(a.suite)
        meta = machine_meta(m, [sc for sc in suite["scenario"] if sc["id"] in set(labels.values())], suite)
    meta.update({**mp.get("meta", {}), "imported": True, "imported_from": a.file, "harness_version": "1",
                 "scenarios": sorted(set(labels.values()))})
    json.dump(meta, open(os.path.join(rundir, "meta.json"), "w"), indent=1)
    print(f"{n} records -> {rundir}")


def cmd_pack(a):
    H.build_pack(a.source_repo, a.tokenizer, os.path.join(H.DATA, "prompt-pack.json"))
    print("written; note: a new pack makes runs incomparable with older ones (compare flags it)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    def sel(p):
        p.add_argument("suite"); p.add_argument("-t", "--tags", type=lambda s: s.split(","), default=None)
        p.add_argument("-o", "--only", type=lambda s: s.split(","), default=None)
    p = sp.add_parser("run"); sel(p); p.add_argument("--name"); p.add_argument("--note"); p.add_argument("--allow-busy", action="store_true")
    p.add_argument("--resume"); p.add_argument("--no-warm", action="store_true", help="skip reading model files into the OS cache first")
    p.set_defaults(f=cmd_run)
    p = sp.add_parser("plan"); sel(p); p.add_argument("-v", "--verbose", action="store_true"); p.set_defaults(f=cmd_plan)
    p = sp.add_parser("report"); p.add_argument("run"); p.add_argument("--out"); p.set_defaults(f=cmd_report)
    p = sp.add_parser("compare"); p.add_argument("a"); p.add_argument("b"); p.add_argument("--threshold", type=float, default=5.0)
    p.add_argument("--out"); p.set_defaults(f=cmd_compare)
    sp.add_parser("doctor").set_defaults(f=cmd_doctor)
    sp.add_parser("stop").set_defaults(f=cmd_stop)
    sp.add_parser("list").set_defaults(f=cmd_list)
    p = sp.add_parser("import-legacy"); p.add_argument("file"); p.add_argument("map"); p.add_argument("name"); p.add_argument("--suite"); p.set_defaults(f=cmd_import)
    p = sp.add_parser("pack"); p.add_argument("--source-repo", required=True); p.add_argument("--tokenizer", required=True); p.set_defaults(f=cmd_pack)
    a = ap.parse_args(); os.makedirs(RUNS, exist_ok=True); a.f(a)


if __name__ == "__main__":
    main()
