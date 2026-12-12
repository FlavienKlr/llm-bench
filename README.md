# llm-bench

Repeatable benchmarks for local LLM servers (llama.cpp, seppia, or anything OpenAI-compatible). The point isn't
one good number, it's being able to compare runs across engines, machines and engine updates, and to explain the
difference when they don't match.

It started as the Qwen4-35B-A3B on RTX 5090 bench (2026-12-09/10). The timing code is that bench's `ebench.py`,
unchanged, so the overnight results imported in `runs/2026-12-09_overnight-import` compare directly with new runs.

[METHODOLOGY.md](METHODOLOGY.md) is the protocol: what gets recorded, how each metric is defined, which records
count and how a pooled number ends up in a write-up. Read it before quoting any result.

## Quick start

```
cp machine.example.toml machine.toml      # fill in your engines and model paths
python bench.py doctor                    # paths, versions, GPU idle, port free
python bench.py plan qwen4 -t quick       # what would run, ~10 min
python bench.py run qwen4 -t quick
python bench.py compare 2026-12-09_overnight-import quick      # any unique part of a run name works
```

Python 3.11+ (standard library only; `tokenizers` only to rebuild the prompt pack), `nvidia-smi` on the PATH.

## Several runs, one number

One run is one server launch per scenario, which isn't enough to quote (METHODOLOGY.md section 5 wants 3 runs from
2 launches). In practice: run the same tag on two nights, or twice in one night, then
`python pool.py RUN [RUN ...]` gives per scenario and metric the mean, the range, the spread and each run's own mean.
The R-002 numbers come from `reports/r002.py`, which does exactly that over the five runs it lists.

The suite already has vLLM and TensorFold scenarios (part II, WSL2). Their launch scripts aren't in this release
yet, and the scenarios are skipped as long as `[engines.vllm]` / `[engines.tensorfold]` stay disabled in
`machine.toml`.

## What is measured

| Mode | What | Key numbers |
|:--|:--|:--|
| `single` | one request at a time, code and prose tasks, prompt depth 0 / 64K / 126K (or as set) | decode tok/s, time to first token, J/token, peak VRAM |
| `agent` | N agents x 20 turns with a growing conversation (prefix reuse matters) | turns/min, seconds per turn, p95 |
| `lanes` | 1-16 independent users at once, 1K prompt each | total tok/s, slowest first token, J/token |
| `needle` | 10 access codes hidden at 5-95 % of a 32K-1M prompt, temperature 0 | codes found of 10 |
| `vision` | 3 questions on 2 images, answers checked against expected keywords | hits per question |
| `quality` | 2 C++ tasks x 20 samples, compiled and run (MSVC or g++) | programs that pass |
| `ppl` | perplexity on `data/ppl-corpus.txt` (offline tool, no server) | PPL; compare an engine only with itself |

Timing is client-side, streaming, identical for every engine. Each request starts with a unique line so no engine
can serve it from its prompt cache (except in `agent`, where reuse is the point).

## Suites, scenarios, tags

`suites/qwen4.toml` holds the scenarios. Each has a stable id (`engine.config.model.mode`, e.g.
`llama.df3.ud.single`): `compare` matches runs by id. Never reuse an id for a different setup: new flags, new id. Tags pick subsets:

| Tag | Content | Time on a 5090 |
|:--|:--|--:|
| `quick` | best llama.cpp vs best seppia: single + 1 agent | ~6 min |
| `core` | + baselines, IQ4_XS single, 4 agents, users | ~25 min |
| `multi`, `gaming`, `long`, `vision`, `quality`, `iq4xs`, `base` | by theme | |
| `think` | thinking on (reasoning effort high): single stream, 20-turn agent, compile-and-run with tokens and seconds per answer | ~45 min |
| `swift` | Swift-Qwen4 fine-tune vs the base model: drafter acceptance, perplexity, code, thinking tokens | ~50 min |
| `slow` | llama.cpp at 1M (KV in RAM), seppia perplexity: run only with `-t slow`, `-t all` or `-o` | ~70 min |
| `all` | everything | ~4.5 h |

Thinking is off in every mode unless a scenario sets `params.think` (an effort level): then reasoning tokens count
for TTFT and tok/s, and the agent sends only the answer back into the history.

`-o` picks ids or patterns: `-o "seppia.*.single,llama.df3.ud.agent1"`.

Paths never appear in a suite: it uses `{model.ud}`, `{engine.x}`, `{port}`, `{data}` and shared `{var.x}`
snippets, resolved from your `machine.toml`. Scenarios whose engine or model you don't have are skipped, so the
same suite runs on any machine.

## Comparable runs

Every run writes `runs/<date>_<name>/`:

- `meta.json`: machine, GPU, driver, OS, CPU, RAM; per engine the `--version` output, git commit, `describe`, and a
  fingerprint of uncommitted patches; per model the size and a content fingerprint; harness version and
  fingerprint; suite and prompt-pack fingerprints.
- `results.jsonl`: one record per measurement, keyed by `scenario`.
- `traces/<scenario>.jsonl` (v3+): one line per request, with the arrival time of every streamed chunk and the
  generated text (METHODOLOGY.md section 6).
- `patches/<engine>.diff`: the engine checkout's uncommitted changes, so the exact build can be recreated.
- `logs/<scenario>.log`: server output. `progress.txt`: timeline, failures.

`compare A B` prints what changed (engine commit, patch set, driver, model file, harness, prompts) and then every
shared metric with its change. A change is `~` (noise) when it stays within the larger of ±5 % (`--threshold`) and
the spread of repeated samples; otherwise it reads `better` or `WORSE` (lower is better for times, energy and PPL).

Typical uses:

- Engine update: rebuild, run `-t core`, `compare` with the previous run. The engine commit line shows what you tested.
- Driver update: same, the driver shows in "what changed".
- New machine (or someone else's): copy the repo, write `machine.toml`, `run -t all`, compare. Different GPUs
  show in the header; ids still line up.

## Guarding against bad numbers

- Idle guard: before each scenario the runner checks GPU memory and utilisation (`idle_max_vram_mib`,
  `idle_max_util` in `machine.toml`). If something else uses the GPU it stops and prints the resume command;
  results so far are kept. `--allow-busy` runs anyway and marks every record `busy` (shown as `(BUSY)` in reports).
  Desktop use matters more than it looks: on 2026-12-10, light daytime use (~2 GB more VRAM in use) pushed a llama.cpp
  4-agent run over 32 GB and made it 3x slower.
- RAM guard: the idle check also requires `idle_min_free_ram_gb` free (machine.toml). Low RAM skews results:
  on 2026-12-10 seppia's automatic KV parking couldn't pin RAM and silently turned off (3x slower with 4 agents).
- Idle check = median of 9 samples: a single nvidia-smi reading swings 5-40 % on an idle Windows desktop (yes, idle).
- Warm cache (v3): every model file is read into the OS file cache before each scenario (`--no-warm` to skip).
  On 2026-12-12 a cold cache made llama.cpp 10-20 % slower with nothing else changed.
- Spill flag (v3): Windows' shared GPU memory counter is watched while the server runs; growth over 256 MiB
  marks the records `spill` and they are left out of pooled numbers. Clocks, temperature and hardware-throttle
  flags are recorded too.
- Exclusions: anything else left out of pooled numbers is in `exclusions.toml`, with the reason and whether
  it was decided before or after seeing the data. `pool.py` applies it and lists what it applied.
- One bench at a time: a lock in `runs/.lock`; a second `run` refuses to start.
- Resume: `run qwen4 -t all --resume <run>` skips scenarios that already succeeded.
- Stop: `python bench.py stop` kills the runner's whole process tree and whatever listens on the bench port,
  then checks the GPU is idle again. (Stopping only the parent shell isn't enough on Windows: the server survives it.)
- Port: the runner launches its own server on `port` (default 8090) and refuses if something already listens there.

## Known limits

- `llama.df3.ud.agent4` peaks at ~32.1 GB on a 32 GB card, even idle: small changes in free VRAM swing it.
- `quality`: about ±10 % between identical runs (20 samples per task). Read it as "no big drop", not a ranking.
- `ppl`: llama-perplexity scores the second half of each window, seppia every token: never compare the two engines' values.
- seppia serves one request at a time: in `lanes` and `agent4` its numbers include queueing, which is the point.
- The prompt pack (`data/prompt-pack.json`, built from llama.cpp sources with the Qwen4 tokenizer) is part of the
  benchmark. Rebuilding it (`bench.py pack`) makes new runs incomparable with old ones; compare flags it.

## Files

| Path | What |
|:--|:--|
| `bench.py` | CLI: doctor, plan, run, report, compare, list, stop, import-legacy, pack |
| `harness.py` | measurement modes (client, timing, GPU sampling, traces); `HARNESS_VERSION` |
| `METHODOLOGY.md` | the protocol (definitions, rules for valid records, how numbers are reported) |
| `exclusions.toml` | results left out of pooled numbers, with reasons |
| `pool.py` | pool several runs: mean, range, per-run means, exclusions applied |
| `reports/` | scripts that turn pooled results into the numbers of a write-up |
| `suites/*.toml` | scenarios |
| `machine.example.toml` | template for `machine.toml` (yours, not shared: it holds local paths) |
| `data/` | prompt pack, perplexity corpus, vision images (both from the llama.cpp repo, MIT) |
| `legacy/*.toml` | label maps used to import older result files |
| `runs/` | results |
