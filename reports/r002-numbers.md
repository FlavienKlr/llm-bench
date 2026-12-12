# R-002 numbers (pooled, exclusions applied)

Runs: 2026-12-09_overnight-import, 2026-12-10_qcode-v2-import, 2026-12-11_0046_night-2026-12-11, 2026-12-12_0355_night2-2026-12-12_0052, 2026-12-12_0550_night3-warm-2026-12-12_0550

## Single stream, tok/s (code / prose), 768 tokens, thinking off

| scenario | code 0 | code 64K | code 126K | prose 0 | prose 64K | prose 126K | ttft code 126K (s) |
|:--|--:|--:|--:|--:|--:|--:|--:|
| llama_base.plain.ud.single | 198 (193-204, 3 runs) | 175 (172-178, 3 runs) | 162 (160-165, 3 runs) | 196 (192-199, 3 runs) | 170 (165-174, 3 runs) | 157 (152-162, 3 runs) | 17.2 (16.3-19.9, 3 runs) |
| llama.df3.ud.single | 318 (284-355, 3 runs) | 305 (287-320, 3 runs) | 256 (224-306, 3 runs) | 193 (181-205, 3 runs) | 188 (173-203, 3 runs) | 172 (152-189, 3 runs) | 12.0 (11.9-12.2, 3 runs) |
| seppia.plain.ud.single | 293 (258-302, 3 runs) | 266 (265-267, 3 runs) | 261 (260-262, 3 runs) | 299 (299-300, 3 runs) | 266 (265-267, 3 runs) | 260 (259-260, 3 runs) | 6.3 (6.2-6.6, 3 runs) |
| seppia.df2.ud.single | 801 (705-842, 3 runs) | 669 (542-762, 3 runs) | 680 (577-756, 3 runs) | 374 (353-396, 3 runs) | 349 (330-369, 3 runs) | 343 (337-349, 3 runs) | 6.4 (3 runs) |
| llama_base.plain.iq4xs.single | 207 (1 run) | 181 (1 run) | 168 (168-169, 1 run) | 207 (207-208, 1 run) | 182 (1 run) | 166 (166-167, 1 run) | 16.3 (16.2-16.4, 1 run) |
| llama.df3.iq4xs.single | 359 (352-368, 2 runs) | 297 (276-320, 2 runs) | 287 (264-310, 2 runs) | 214 (207-221, 2 runs) | 198 (191-206, 2 runs) | 178 (162-194, 2 runs) | 12.8 (11.9-15.1, 2 runs) |
| seppia.df2.iq4xs.single | 867 (725-935, 3 runs) | 730 (610-823, 3 runs) | 699 (650-760, 3 runs) | 383 (379-391, 3 runs) | 366 (333-386, 3 runs) | 356 (337-368, 3 runs) | 6.1 (6.0-6.2, 3 runs) |
| llama.df3.swift.single | 298 (267-326, 2 runs) | 309 (282-337, 2 runs) | 255 (240-274, 2 runs) | 186 (155-219, 2 runs) | 169 (151-188, 2 runs) | 167 (153-182, 2 runs) | 14.5 (12.1-21.5, 2 runs) |
| seppia.plain.swift.single | 298 (296-300, 2 runs) | 263 (262-265, 2 runs) | 259 (256-260, 2 runs) | 297 (295-300, 2 runs) | 264 (262-265, 2 runs) | 260 (2 runs) | 6.3 (6.2-6.3, 2 runs) |
| seppia.df2.swift.single | 668 (517-822, 2 runs) | 741 (733-749, 2 runs) | 661 (618-704, 2 runs) | 382 (376-389, 2 runs) | 335 (329-341, 2 runs) | 347 (322-373, 2 runs) | 6.4 (6.3-6.4, 2 runs) |
| seppia.df2-vision.ud.single | 695 (660-730, 2 runs) | n/a | n/a | 381 (371-392, 2 runs) | n/a | n/a | n/a |

## Short-prompt energy, J per generated token (power x request time / tokens; see docstring)

| scenario | code | prose |
|:--|--:|--:|
| llama_base.plain.ud.single | 1.40 (n=6) | 1.53 (n=6) |
| llama.df3.ud.single | 0.87 (n=6) | 1.58 (n=6) |
| seppia.plain.ud.single | 1.12 (n=7) | 1.22 (n=7) |
| seppia.df2.ud.single | 0.43 (n=10) | 1.10 (n=10) |

## Thinking on (effort high), 2048 tokens, tok/s

| scenario | code 0 | code 64K | prose 0 | prose 64K |
|:--|--:|--:|--:|--:|
| llama.df3.ud.think | 218 (201-235, 2 runs) | 230 (194-268, 2 runs) | 170 (152-186, 2 runs) | 158 (145-171, 2 runs) |
| seppia.df2.ud.think | 581 (503-672, 2 runs) | 506 (2 runs) | 402 (2 runs) | 354 (349-359, 2 runs) |
| llama.df3.swift.think | 317 (276-358, 2 runs) | 316 (300-332, 2 runs) | 222 (214-233, 2 runs) | 188 (180-198, 2 runs) |
| seppia.df2.swift.think | 818 (762-874, 2 runs) | 710 (686-734, 2 runs) | 402 (2 runs) | 347 (341-353, 2 runs) |

## Agents

| scenario | turns/min | s per turn | peak VRAM MiB |
|:--|--:|--:|--:|
| llama.df3.ud.agent1 | 29.3 (29.2-29.4, 2 runs) [per run: 29.4 / 29.2] | 2.00 (2 runs) | 30843 |
| seppia.df2.ud.agent1 | 61.7 (61.5-61.9, 3 runs) [per run: 61.9 / 61.6 / 61.5] | 0.94 (3 runs) | 26415 |
| llama.df3.ud.agent4 | 25.9 (2 runs) [per run: 26.0 / 25.9] | 8.52 (8.49-8.54, 2 runs) | 32146 |
| seppia.df2.ud.agent4 | 34.9 (20.9-62.7, 3 runs) [per run: 20.9 / 62.7 / 21.1] | 8.91 (3.76-11.56, 3 runs) | 26152 |
| seppia.df2-park8g.ud.agent4 | 62.6 (62.3-62.8, 3 runs) [per run: 62.8 / 62.3 / 62.7] | 3.77 (3.76-3.79, 3 runs) | 25416 |
| llama.df3.iq4xs.agent1 | 30.2 (1 run) [per run: 30.2] | 1.94 (1 run) | 25635 |
| llama.df3.iq4xs.agent4 | 32.2 (1 run) [per run: 32.2] | 6.92 (1 run) | 30613 |
| seppia.df2-park8g.iq4xs.agent4 | 67.0 (2 runs) [per run: 67.0 / 66.9] | 3.51 (2 runs) | 21357 |
| llama.df3.ud.agent1think | 6.6 (1 run) [per run: 6.6] | 8.88 (1 run) | 30378 |
| seppia.df2.ud.agent1think | 15.7 (2 runs) [per run: 15.7 / 15.7] | 3.84 (2 runs) | 26094 |

## Concurrent users (1K prompt, 512 tokens each)

| scenario | metric | x1 | x2 | x4 | x8 | x16 |
|:--|:--|--:|--:|--:|--:|--:|
| llama.plain-ub512.ud.lanes | agg tok/s | 172 (1 run) | 278 (1 run) | 399 (1 run) | 532 (1 run) | 624 (1 run) |
| llama.plain-ub512.ud.lanes | ttft max | 0.39 (1 run) | 0.39 (1 run) | 0.77 (1 run) | 1.65 (1 run) | 3.52 (1 run) |
| llama.plain-ub512.ud.lanes | J/tok | 1.405 (1 run) | 1.106 (1 run) | 0.809 (1 run) | 0.609 (1 run) | 0.471 (1 run) |
| llama.df3-ub512.ud.lanes | agg tok/s | n/a | n/a | n/a | n/a | n/a |
| llama.df3-ub512.ud.lanes | ttft max | n/a | n/a | n/a | n/a | n/a |
| llama.df3-ub512.ud.lanes | J/tok | n/a | n/a | n/a | n/a | n/a |
| seppia.df2.ud.lanes | agg tok/s | 609 (592-631, 3 runs) | 647 (606-670, 3 runs) | 676 (647-691, 3 runs) | 673 (667-677, 3 runs) | 668 (663-679, 3 runs) |
| seppia.df2.ud.lanes | ttft max | 0.10 (0.09-0.11, 3 runs) | 0.85 (0.77-0.89, 3 runs) | 2.32 (2.26-2.43, 3 runs) | 5.38 (5.32-5.42, 3 runs) | 11.47 (11.36-11.53, 3 runs) |
| seppia.df2.ud.lanes | J/tok | 0.232 (0.223-0.244, 3 runs) | 0.609 (0.582-0.639, 3 runs) | 0.622 (0.599-0.658, 3 runs) | 0.624 (0.612-0.640, 3 runs) | 0.626 (0.605-0.641, 3 runs) |

## Low VRAM (gaming), 32K-token prompt

| scenario | code tok/s @32K | prose tok/s @32K | ttft code @32K (s) | peak VRAM MiB |
|:--|--:|--:|--:|--:|
| llama.df3-cmoe8g.ud.single | 141 (136-147, 1 run) | 118 (114-121, 1 run) | 16.3 (16.2-16.5, 1 run) | 17575-17599 |
| llama.df3-cmoe8g.iq4xs.single | 179 (1 run) | 129 (126-131, 1 run) | 14.6 (14.5-14.7, 1 run) | 17301-17325 |
| seppia.df2-vram16g.ud.single | 431 (330-487, 3 runs) | 215 (174-300, 3 runs) | 3.9 (3.8-4.0, 3 runs) | 16787-18096 |
| seppia.df2-vram12g.ud.single | 314 (272-405, 3 runs) | 186 (153-248, 3 runs) | 7.8 (5.1-14.6, 3 runs) | 12723-13892 |
| seppia.df2-vram12g.iq4xs.single | 470 (439-500, 3 runs) | 302 (292-312, 3 runs) | 3.8 (3.8-3.9, 3 runs) | 12703-13508 |
| seppia.df2-vram10g.iq4xs.single | 409 (391-427, 3 runs) | 275 (264-285, 3 runs) | 4.5 (4.4-4.5, 3 runs) | 10623-11428 |

## Long context

| scenario | code tok/s 500K | code tok/s 1M | ttft 500K (s) | ttft 1M (s) | peak VRAM MiB |
|:--|--:|--:|--:|--:|--:|
| seppia.df2-seal3.ud.1m | 530 (480-592, 2 runs) | 580 (521-640, 2 runs) | 32.6 (31.6-34.5, 2 runs) | 86 (83-92, 2 runs) | 30351 |
| seppia.df2-seal3.iq4xs.1m | 521 (465-554, 2 runs) | 647 (611-674, 2 runs) | 30.6 (30.5-30.7, 2 runs) | 81 (2 runs) | 26078 |
| llama.df3-kvram.ud.1m | n/a | 55 (1 run) | n/a | 3073 (1 run) | 31500 |

| needle scenario | 32K | 131K | 250K | 500K | 1M |
|:--|--:|--:|--:|--:|--:|
| llama.plain.ud.needle262k | 10 (1 run) | 10 (1 run) | 10 (1 run) | n/a | n/a |
| llama.plain.iq4xs.needle262k | 10 (1 run) | 10 (1 run) | 10 (1 run) | n/a | n/a |
| llama.plain-kvram.ud.needle1m | n/a | n/a | n/a | 10 (1 run) | 9 (1 run) |
| seppia.df2-seal3.ud.needle | n/a | n/a | 10 (2 runs) | 10 (9-10, 2 runs) | 9 (2 runs) |
| seppia.df2-seal3.iq4xs.needle | n/a | n/a | 10 (2 runs) | 10 (1 run) | 9 (2 runs) |

## Compile-and-run (2 tasks; passes summed over prompts and runs)

| scenario | passed | of | tokens per answer | s per answer |
|:--|--:|--:|--:|--:|
| llama.df3.iq4xs.qcode | 24 | 80 | | |
| llama.df3.swift.qcode | 22 | 80 | | |
| llama.df3.swift.qthink | 6 | 40 | 5100 | 18.5 |
| llama.df3.ud.qcode | 33 | 120 | | |
| llama.df3.ud.qthink | 11 | 40 | 10084 | 42.5 |
| llama_base.plain.ud.qcode | 10 | 40 | | |
| seppia.df2-int8.ud.qcode | 11 | 40 | | |
| seppia.df2.iq4xs.qcode | 37 | 120 | | |
| seppia.df2.swift.qcode | 26 | 80 | | |
| seppia.df2.swift.qthink | 4 | 60 | 5134 | 7.4 |
| seppia.df2.ud.qcode | 35 | 120 | | |
| seppia.df2.ud.qthink | 14 | 60 | 12413 | 18.8 |

## Compile-and-run, thinking on at effort xhigh (follow-up, next to a game)

| scenario | runs | passed | of | per task | capped | tokens per answer |
|:--|--:|--:|--:|:--|--:|--:|
| seppia.df2.swift.qxhigh-gm | 4 | 20 | 80 | p0: 16/40, p1: 4/40 | 0 | 7230 |
| seppia.df2.ud.qxhigh-gm | 4 | 23 | 80 | p0: 12/40, p1: 11/40 | 0 | 17696 |

Fisher exact, base vs Swift at xhigh: p = 0.722
- task p0: p = 0.482
- task p1: p = 0.083
- seppia.df2.ud.qthink high 14/60 (23%) -> xhigh 23/80 (29%): p = 0.562
- seppia.df2.swift.qthink high 4/60 (7%) -> xhigh 20/80 (25%): p = 0.006

## Perplexity

- llama_ppl.iq4xs.ppl: 2.984 (1 run)
- llama_ppl.swift.ppl: 2.940 (1 run)
- llama_ppl.ud.ppl: 2.970 (1 run)
- seppia_ppl.iq4xs.ppl: 3.814 (1 run)
- seppia_ppl.ud.ppl: 3.797 (1 run)

## Exclusions applied

- llama.df3.ud.lanes in 2026-12-11_0046_night-2026-12-11 (decided after): VRAM overflow: -ub 2048 compute buffers x 16 slots + drafter peaked at 32151 MiB and spilled into shared memory (88 tok/s with one request). Scenario kept in the suite under the 'overflow' tag for the record.
- llama.df3-ub512.ud.lanes in 2026-12-11_0046_night-2026-12-11 (decided after): anomalous, cause unknown: DFlash2 came out slower than no drafter with 1 request (136 against 172 tok/s), against every other measurement of the two (210 against 156 in the 3-run data). Peak VRAM was 30.5 GB of 32.6 GB, so a spill is possible but not shown.
- llama.df3-cmoe8g.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3-cmoe8g.ud.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3-ub512.ud.lanes in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.agent1 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.agent4 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.qthink in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.think in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent1 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent1think in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent4 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.qthink in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.think in 2026-12-12_0355_night2-2026-12-12_0052, llama.plain-ub512.ud.lanes in 2026-12-12_0355_night2-2026-12-12_0052, llama_base.plain.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama_base.plain.ud.single in 2026-12-12_0355_night2-2026-12-12_0052 (decided after): cold OS file cache: llama.cpp reads its 20 GB engram table lazily, and after a night of other 20-50 GB files the same baseline ran 10-20 % slower (175 / 158 tok/s against 196-203 / 192-199 on every other night). A controlled rerun with the file read in first (night3-warm) restored the usual numbers. The cause applies to every llama-server run of that night, so all its llama.cpp speed metrics are out, including those that did not look slow; pass counts and token counts are kept (a cold cache cannot change answers).
