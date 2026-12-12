# Methodology

How llm-bench measures, which results count and how a number gets into a write-up. The numbers of any given
run age fast (these engines change weekly, sometimes faster), so they aren't really the point. This protocol is:
it's what should still hold when someone reruns on a newer engine, driver or machine and wants to know why the
numbers moved.

## 1. Environment, recorded for every run (`runs/<run>/meta.json`)

- Machine: OS, CPU, RAM, GPU name, driver, VRAM, power limit, PCIe link, compute capability, CUDA version of
  the driver and of the toolkit on the PATH.
- Engines: `--version` output, git commit and `describe` of the source checkout, a fingerprint of uncommitted
  changes and the changes themselves (`runs/<run>/patches/<engine>.diff`, untracked files included), plus an
  optional human list of applied PRs (`prs` in `machine.toml`). To rebuild an engine exactly:
  `git checkout <commit> && git apply runs/<run>/patches/<engine>.diff`.
- Models: path, size and a content fingerprint (sha256 of the first and last 16 MiB) of every file used.
  Hugging Face snapshot paths also carry the repository revision.
- Harness: `HARNESS_VERSION`, a fingerprint of `harness.py`, the llm-bench git commit, the suite file's and the
  prompt pack's fingerprints.

`python bench.py compare A B` lists every difference in these before any number.

## 2. Before each scenario

1. Idle guard. Median of 9 `nvidia-smi` samples: VRAM in use and utilisation must be under
   `idle_max_vram_mib` / `idle_max_util`, and free RAM over `idle_min_free_ram_gb`. Otherwise the run stops
   (resume later), or with `--allow-busy` every record is marked `busy`.
2. Warm file cache. Every model file the scenario uses (all parts of a split GGUF, every file of a drafter
   folder) is read once, so it sits in the OS file cache. Engines that map weights lazily otherwise depend on
   what else went through RAM before: on 2026-12-12 llama.cpp ran 10-20 % slower after a night of other large
   files, with nothing else changed. `--no-warm` turns this off; such runs are not pooled with warm ones.
3. Fresh server. The runner starts the engine itself with the scenario's exact flags (output in
   `logs/<scenario>.log`), waits for its health endpoint, sends one untimed 16-token request, then measures.
   It stops the server afterwards. One server launch per scenario per run.

## 3. What is measured

All timing is on the client, from the streamed response, identical for every engine. Each request starts with
a unique first line, so no engine can serve it from a cached prompt prefix (engines that ignore
`cache_prompt: false` included), except in `agent` mode where prefix reuse is the point.

| Metric | Definition |
|:--|:--|
| Time to first token (`ttft`) | request sent -> first content (or reasoning) chunk |
| Decode speed (`tg_tps`) | (completion tokens - 1) / (last chunk - first chunk). Excludes prefill. |
| Total throughput (`agg_tps`) | all completion tokens of a batch / wall clock of the batch (prefill and queueing included) |
| Turns per minute (`agent`) | turns completed by all lanes / wall clock x 60 |
| Energy, decode (`j_per_tok`, single) | GPU board energy between the first and last token / (tokens - 1) |
| Energy, request (`j_per_req`, single) | GPU board energy from request sent to last token (prefill included) |
| Energy, batch (`j_per_tok`, lanes) | GPU board energy over the batch / all generated tokens |
| Peak VRAM | maximum `memory.used` while the server ran (includes the desktop's share) |

GPU sampling: one `nvidia-smi` process streaming every 100 ms (`power.draw.instant`, memory, utilisation, SM
clock, temperature, clock-event reasons); energy is the time integral of those samples. Board power only:
not CPU, RAM or the rest of the machine. Harness v1-v2 recorded `j_per_tok` as average request power divided by
decode speed, with 0.5 s polling: reported under the separate name `J/tok legacy` and never compared with v3.

Sampling: the model's recommended settings (Qwen4: temperature 1.0, top-p 0.95, top-k 20, min-p 0), fixed seeds
(42 + repetition in `single`, 42 + request index in `lanes`, 1000 x lane + turn in `agent`). Needles and vision use
temperature 0. Speculative decoding is not bit-exact even with a fixed seed: verification batches round
differently from one-token steps.

Thinking is off unless a scenario sets `params.think` (a reasoning effort). With it on, reasoning chunks count
as generated tokens for `ttft` and `tg_tps`, and in `agent` mode only the answer goes back into the history.

## 4. Which records count

Decided before running, applied automatically:

- `busy`: the idle guard failed (`--allow-busy`). Dropped from pooled numbers. Exception: pass counts of
  `quality` runs, since a busy GPU changes how fast answers come, not which ones pass; they are reported
  separately and labelled (e.g. the `xhigh-gm` runs in `reports/r002.py`).
- `spill`: Windows' shared GPU memory counter grew by more than 256 MiB while the server ran: VRAM overflowed
  into system RAM, which WDDM does silently. Dropped. Peak VRAM within 512 MiB of the card's total is recorded
  as `vram_near_full`, a warning only. Without the counter (Linux), `vram_near_full` is the spill signal.
- throttle: records carry `temp_max`, `sm_clock_min` and `throttle_hw` (hardware or thermal slowdown, not the
  normal power cap). Reported; a run with `throttle_hw` is investigated before its numbers are used.

Everything else left out is listed in `exclusions.toml`, with the evidence and whether it was decided before or
after seeing the data. `pool.py` applies that file and prints every exclusion it applied under its table.

## 5. From records to a published number

1. Pool every valid run of the scenario: `python pool.py RUN [RUN ...] --out pool.md --json pool.json`.
2. Report the pooled mean of all samples of all valid runs, with the range (min-max) and the number of
   runs. Never the first run, the best run or a hand-picked subset.
3. A headline number needs at least 3 runs from at least 2 server launches (2 nights, or 2 passes).
   Anything thinner is marked with its run count in the text.
4. Differences inside the larger of +/-5 % and the spread of repeated samples are reported as ties.
5. Numbers in a write-up are copied from the pooled file by script (`reports/`), not by hand.
6. Results from older harness versions or outside the suite are labelled as such where they appear.

## 6. Traces (`runs/<run>/traces/<scenario>.jsonl`, v3+)

One line per request: mode and key (depth/task/rep, conc/i, lane/turn, ...), seed, prompt and completion token
counts, `ttft_ms`, `wall_ms`, `chunks` (for each streamed chunk: ms after the request was sent and characters in
it; a chunk can carry more than one token), the generated text, and with thinking on the reasoning text.
Quality traces also carry the compile-and-run outcome; the compiled sources and compiler logs are in
`runs/<run>/work/`. Traces show where time went inside a request (prefill wait, stalls, drafter bursts) and let
anyone re-score answers without rerunning the model.

## 7. Known limits

- Two speed tasks (a C++ code task and a prose essay) stand in for every workload. Speculative-decoding gains
  depend on how predictable the output is, so treat them as two points on a range, not as the gain.
- The compile-and-run quality test has 2 tasks; 20 samples per task and run give intervals of about +/-10 points.
  It catches a broken quant, not a 2-point regression.
- Perplexity tools differ between engines (llama-perplexity scores the second half of each window, seppia every
  token): compare an engine only with itself.
- The prompt pack (`data/prompt-pack.json`, llama.cpp sources tokenized with the Qwen4 tokenizer) is part of the
  benchmark; rebuilding it makes new runs incomparable with older ones (`compare` flags it).
- One machine per run. Different GPUs show in `compare`'s header; scenario ids still line up.
