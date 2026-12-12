# pooled: 2026-12-09_overnight-import, 2026-12-11_0046_night-2026-12-11, 2026-12-12_0355_night2-2026-12-12_0052, 2026-12-12_0550_night3-warm-2026-12-12_0550

| scenario | metric | mean | n | min-max | spread | per-run means |
|:--|:--|--:|--:|:--|--:|:--|
| llama_base.plain.ud.single | tg code@0 | 198 | 6 | 193-204 | 5% | 203 / 196 / 195 |
| llama_base.plain.ud.single | ttft code@0 | 0.225 | 6 | 0.12-0.34 | 98% | 0.21 / 0.215 / 0.25 |
| llama_base.plain.ud.single | tg prose@0 | 196 | 6 | 192-199 | 3% | 199 / 196 / 192 |
| llama_base.plain.ud.single | ttft prose@0 | 0.125 | 6 | 0.1-0.14 | 32% | 0.13 / 0.115 / 0.13 |
| llama_base.plain.ud.single | tg code@65K | 175 | 6 | 172-178 | 3% | 178 / 173 / 174 |
| llama_base.plain.ud.single | ttft code@65K | 8.4 | 6 | 8.03-9.58 | 18% | 8.05 / 8.29 / 8.88 |
| llama_base.plain.ud.single | tg prose@65K | 170 | 6 | 165-174 | 5% | 174 / 170 / 166 |
| llama_base.plain.ud.single | ttft prose@65K | 8.22 | 6 | 8.03-8.45 | 5% | 8.05 / 8.4 / 8.21 |
| llama_base.plain.ud.single | tg code@126K | 162 | 6 | 160-165 | 3% | 164 / 160 / 161 |
| llama_base.plain.ud.single | ttft code@126K | 17.2 | 6 | 16.3-19.9 | 21% | 16.3 / 16.9 / 18.2 |
| llama_base.plain.ud.single | tg prose@126K | 157 | 6 | 152-162 | 7% | 161 / 159 / 152 |
| llama_base.plain.ud.single | ttft prose@126K | 16.7 | 6 | 16.3-16.9 | 4% | 16.4 / 16.9 / 16.7 |
| llama_base.plain.ud.single | J/tok legacy code@0 | 1.32 | 4 | 1.19-1.45 | 20% | 1.31 / 1.33 |
| llama_base.plain.ud.single | J/tok legacy prose@0 | 1.46 | 4 | 1.43-1.48 | 3% | 1.44 / 1.47 |
| llama_base.plain.ud.single | J/tok legacy code@65K | 2.25 | 4 | 2.09-2.33 | 11% | 2.28 / 2.21 |
| llama_base.plain.ud.single | J/tok legacy prose@65K | 2.4 | 4 | 2.33-2.5 | 7% | 2.35 / 2.46 |
| llama_base.plain.ud.single | J/tok legacy code@126K | 2.62 | 4 | 2.4-2.71 | 12% | 2.68 / 2.56 |
| llama_base.plain.ud.single | J/tok legacy prose@126K | 2.81 | 4 | 2.75-2.89 | 5% | 2.75 / 2.87 |
| llama_base.plain.ud.single | peak VRAM MiB | 27120 | | 26085-27120 | | |
| llama.df3.ud.single | tg code@0 | 318 | 6 | 284-355 | 22% | 310 / 327 / 317 |
| llama.df3.ud.single | ttft code@0 | 0.205 | 6 | 0.12-0.29 | 83% | 0.22 / 0.2 / 0.195 |
| llama.df3.ud.single | tg prose@0 | 193 | 6 | 181-205 | 12% | 195 / 204 / 181 |
| llama.df3.ud.single | ttft prose@0 | 0.143 | 6 | 0.13-0.16 | 21% | 0.16 / 0.14 / 0.13 |
| llama.df3.ud.single | tg code@65K | 305 | 6 | 287-320 | 11% | 309 / 308 / 298 |
| llama.df3.ud.single | ttft code@65K | 5.97 | 6 | 5.91-6.04 | 2% | 5.97 / 6.03 / 5.91 |
| llama.df3.ud.single | tg prose@65K | 188 | 6 | 173-203 | 16% | 193 / 196 / 177 |
| llama.df3.ud.single | ttft prose@65K | 6.01 | 6 | 5.9-6.19 | 5% | 6.01 / 6.04 / 5.97 |
| llama.df3.ud.single | tg code@126K | 256 | 6 | 224-306 | 32% | 283 / 252 / 234 |
| llama.df3.ud.single | ttft code@126K | 12.0 | 6 | 11.9-12.2 | 2% | 12.1 / 12.0 / 12.0 |
| llama.df3.ud.single | tg prose@126K | 172 | 6 | 152-189 | 21% | 184 / 176 / 157 |
| llama.df3.ud.single | ttft prose@126K | 12.2 | 6 | 12.1-12.4 | 3% | 12.4 / 12.1 / 12.1 |
| llama.df3.ud.single | J/tok legacy code@0 | 0.807 | 4 | 0.603-1.01 | 50% | 0.8 / 0.815 |
| llama.df3.ud.single | J/tok legacy prose@0 | 1.51 | 4 | 1.46-1.55 | 6% | 1.47 / 1.54 |
| llama.df3.ud.single | J/tok legacy code@65K | 1.46 | 4 | 1.41-1.54 | 8% | 1.45 / 1.48 |
| llama.df3.ud.single | J/tok legacy prose@65K | 2.26 | 4 | 2.15-2.34 | 9% | 2.18 / 2.34 |
| llama.df3.ud.single | J/tok legacy code@126K | 1.92 | 4 | 1.83-2.06 | 12% | 1.87 / 1.97 |
| llama.df3.ud.single | J/tok legacy prose@126K | 2.73 | 4 | 2.55-2.91 | 13% | 2.61 / 2.85 |
| llama.df3.ud.single | peak VRAM MiB | 30787 | | 29789-30787 | | |
| seppia.df2.ud.lanes | agg tok/s x1 | 609 | 3 | 592-631 | 6% | 592 / 631 / 603 |
| seppia.df2.ud.lanes | ttft max x1 | 0.1 | 3 | 0.09-0.11 | 20% | 0.09 / 0.11 / 0.1 |
| seppia.df2.ud.lanes | J/tok x1 | 0.232 | 3 | 0.223-0.244 | 9% | 0.23 / 0.223 / 0.244 |
| seppia.df2.ud.lanes | agg tok/s x2 | 647 | 3 | 606-670 | 10% | 606 / 666 / 670 |
| seppia.df2.ud.lanes | ttft max x2 | 0.85 | 3 | 0.77-0.89 | 14% | 0.89 / 0.77 / 0.89 |
| seppia.df2.ud.lanes | J/tok x2 | 0.609 | 3 | 0.582-0.639 | 9% | 0.639 / 0.606 / 0.582 |
| seppia.df2.ud.lanes | agg tok/s x4 | 676 | 3 | 647-691 | 6% | 647 / 690 / 691 |
| seppia.df2.ud.lanes | ttft max x4 | 2.32 | 3 | 2.26-2.43 | 7% | 2.43 / 2.26 / 2.26 |
| seppia.df2.ud.lanes | J/tok x4 | 0.622 | 3 | 0.599-0.658 | 9% | 0.658 / 0.599 / 0.608 |
| seppia.df2.ud.lanes | agg tok/s x8 | 673 | 3 | 667-677 | 1% | 667 / 677 / 676 |
| seppia.df2.ud.lanes | ttft max x8 | 5.38 | 3 | 5.32-5.42 | 2% | 5.32 / 5.41 / 5.42 |
| seppia.df2.ud.lanes | J/tok x8 | 0.624 | 3 | 0.612-0.64 | 4% | 0.64 / 0.612 / 0.62 |
| seppia.df2.ud.lanes | agg tok/s x16 | 668 | 3 | 663-679 | 2% | 679 / 663 / 663 |
| seppia.df2.ud.lanes | ttft max x16 | 11.5 | 3 | 11.4-11.5 | 1% | 11.4 / 11.5 / 11.5 |
| seppia.df2.ud.lanes | J/tok x16 | 0.626 | 3 | 0.605-0.641 | 6% | 0.605 / 0.632 / 0.641 |
| seppia.df2.ud.lanes | peak VRAM MiB | 25829 | | 24753-25829 | | |
| seppia.df2.ud.agent1 | turns/min | 61.7 | 3 | 61.5-61.9 | 1% | 61.9 / 61.6 / 61.5 |
| seppia.df2.ud.agent1 | turn s | 0.94 | 3 | 0.94-0.94 | 0% | 0.94 / 0.94 / 0.94 |
| seppia.df2.ud.agent1 | turn p95 s | 1.05 | 3 | 1.05-1.06 | 1% | 1.05 / 1.06 / 1.05 |
| seppia.df2.ud.agent1 | peak VRAM MiB | 26415 | | 26012-26415 | | |
| llama.df3.ud.agent1 | turns/min | 29.3 | 2 | 29.2-29.4 | 1% | 29.4 / 29.2 |
| llama.df3.ud.agent1 | turn s | 2 | 2 | 2-2.01 | 0% | 2 / 2.01 |
| llama.df3.ud.agent1 | turn p95 s | 2.15 | 2 | 2.12-2.17 | 2% | 2.12 / 2.17 |
| llama.df3.ud.agent1 | peak VRAM MiB | 30843 | | 30376-30843 | | |
| seppia.plain.ud.single | tg code@0 | 293 | 7 | 258-302 | 15% | 300 / 299 / 278 |
| seppia.plain.ud.single | ttft code@0 | 0.07 | 7 | 0.05-0.14 | 129% | 0.0633 / 0.055 / 0.095 |
| seppia.plain.ud.single | tg prose@0 | 299 | 7 | 299-300 | 1% | 299 / 300 / 299 |
| seppia.plain.ud.single | ttft prose@0 | 0.0457 | 7 | 0.03-0.05 | 44% | 0.05 / 0.045 / 0.04 |
| seppia.plain.ud.single | tg code@65K | 266 | 7 | 265-267 | 1% | 267 / 266 / 265 |
| seppia.plain.ud.single | ttft code@65K | 3.2 | 7 | 3.18-3.22 | 1% | 3.19 / 3.21 / 3.19 |
| seppia.plain.ud.single | tg prose@65K | 266 | 7 | 265-267 | 1% | 267 / 266 / 265 |
| seppia.plain.ud.single | ttft prose@65K | 3.19 | 7 | 3.18-3.2 | 1% | 3.19 / 3.2 / 3.19 |
| seppia.plain.ud.single | tg code@126K | 261 | 7 | 260-262 | 1% | 261 / 261 / 260 |
| seppia.plain.ud.single | ttft code@126K | 6.29 | 7 | 6.22-6.57 | 6% | 6.34 / 6.26 / 6.25 |
| seppia.plain.ud.single | tg prose@126K | 260 | 7 | 259-260 | 1% | 260 / 260 / 259 |
| seppia.plain.ud.single | ttft prose@126K | 6.28 | 7 | 6.23-6.4 | 3% | 6.3 / 6.27 / 6.25 |
| seppia.plain.ud.single | J/tok legacy code@0 | 1.09 | 4 | 0.989-1.19 | 18% | 1.09 / 1.09 |
| seppia.plain.ud.single | J/tok legacy prose@0 | 1.2 | 4 | 1.2-1.21 | 1% | 1.2 / 1.21 |
| seppia.plain.ud.single | J/tok legacy code@65K | 1.7 | 4 | 1.69-1.73 | 2% | 1.69 / 1.71 |
| seppia.plain.ud.single | J/tok legacy prose@65K | 1.69 | 4 | 1.67-1.71 | 2% | 1.69 / 1.69 |
| seppia.plain.ud.single | J/tok legacy code@126K | 1.86 | 4 | 1.84-1.87 | 2% | 1.84 / 1.87 |
| seppia.plain.ud.single | J/tok legacy prose@126K | 1.87 | 4 | 1.86-1.88 | 1% | 1.87 / 1.87 |
| seppia.plain.ud.single | peak VRAM MiB | 26281 | | 25814-26281 | | |
| seppia.df2.ud.single | tg code@0 | 801 | 10 | 705-842 | 17% | 781 / 831 / 832 |
| seppia.df2.ud.single | ttft code@0 | 0.055 | 10 | 0.03-0.07 | 73% | 0.0583 / 0.045 / 0.055 |
| seppia.df2.ud.single | tg prose@0 | 374 | 10 | 353-396 | 11% | 374 / 374 / 375 |
| seppia.df2.ud.single | ttft prose@0 | 0.052 | 10 | 0.05-0.06 | 19% | 0.0533 / 0.05 / 0.05 |
| seppia.df2.ud.single | tg code@65K | 669 | 10 | 542-762 | 33% | 655 / 690 / 691 |
| seppia.df2.ud.single | ttft code@65K | 3.29 | 10 | 3.25-3.33 | 2% | 3.3 / 3.27 / 3.25 |
| seppia.df2.ud.single | tg prose@65K | 349 | 10 | 330-369 | 11% | 350 / 348 / 348 |
| seppia.df2.ud.single | ttft prose@65K | 3.29 | 10 | 3.24-3.36 | 4% | 3.31 / 3.26 / 3.25 |
| seppia.df2.ud.single | tg code@126K | 680 | 7 | 577-756 | 26% | 699 / 667 / 666 |
| seppia.df2.ud.single | ttft code@126K | 6.36 | 7 | 6.35-6.38 | 0% | 6.36 / 6.38 / 6.36 |
| seppia.df2.ud.single | tg prose@126K | 343 | 7 | 337-349 | 4% | 347 / 340 / 341 |
| seppia.df2.ud.single | ttft prose@126K | 6.36 | 7 | 6.35-6.39 | 1% | 6.36 / 6.38 / 6.36 |
| seppia.df2.ud.single | J/tok legacy code@0 | 0.319 | 4 | 0.136-0.469 | 104% | 0.336 / 0.302 |
| seppia.df2.ud.single | J/tok legacy prose@0 | 1.07 | 4 | 1.01-1.12 | 10% | 1.07 / 1.07 |
| seppia.df2.ud.single | J/tok legacy code@65K | 0.722 | 4 | 0.675-0.773 | 14% | 0.726 / 0.719 |
| seppia.df2.ud.single | J/tok legacy prose@65K | 1.38 | 4 | 1.35-1.44 | 6% | 1.37 / 1.39 |
| seppia.df2.ud.single | J/tok legacy code@126K | 0.793 | 4 | 0.688-0.898 | 26% | 0.793 / 0.793 |
| seppia.df2.ud.single | J/tok legacy prose@126K | 1.49 | 4 | 1.48-1.51 | 2% | 1.49 / 1.49 |
| seppia.df2.ud.single | peak VRAM MiB | 27055 | | 26586-27055 | | |
| seppia.df2-seal3.ud.needle | needles@250K | 10.0 | 2 | 10.0-10.0 | 0% | 10.0 / 10.0 |
| seppia.df2-seal3.ud.needle | needles@500K | 9.5 | 2 | 9-10.0 | 11% | 10.0 / 9 |
| seppia.df2-seal3.ud.needle | needles@1000K | 9 | 2 | 9-9 | 0% | 9 / 9 |
| seppia.df2-seal3.ud.needle | peak VRAM MiB | 30407 | | 30082-30407 | | |
| seppia.df2-seal3.ud.1m | tg code@500K | 530 | 3 | 480-592 | 21% | 592 / 500 |
| seppia.df2-seal3.ud.1m | ttft code@500K | 32.6 | 3 | 31.6-34.5 | 9% | 34.5 / 31.6 |
| seppia.df2-seal3.ud.1m | tg prose@500K | 298 | 3 | 287-306 | 6% | 287 / 304 |
| seppia.df2-seal3.ud.1m | ttft prose@500K | 31.8 | 3 | 31.8-31.9 | 0% | 31.9 / 31.8 |
| seppia.df2-seal3.ud.1m | tg code@1000K | 580 | 3 | 521-640 | 21% | 521 / 610 |
| seppia.df2-seal3.ud.1m | ttft code@1000K | 86.0 | 3 | 83.0-91.8 | 10% | 91.8 / 83.1 |
| seppia.df2-seal3.ud.1m | tg prose@1000K | 279 | 3 | 260-308 | 17% | 260 / 288 |
| seppia.df2-seal3.ud.1m | ttft prose@1000K | 83.2 | 3 | 83.0-83.2 | 0% | 83.2 / 83.1 |
| seppia.df2-seal3.ud.1m | J/tok legacy code@500K | 1.01 | 2 | 0.994-1.03 | 4% | 1.01 |
| seppia.df2-seal3.ud.1m | J/tok legacy prose@500K | 1.7 | 2 | 1.68-1.71 | 2% | 1.7 |
| seppia.df2-seal3.ud.1m | J/tok legacy code@1000K | 0.773 | 2 | 0.733-0.813 | 10% | 0.773 |
| seppia.df2-seal3.ud.1m | J/tok legacy prose@1000K | 1.64 | 2 | 1.52-1.75 | 14% | 1.64 |
| seppia.df2-seal3.ud.1m | peak VRAM MiB | 30351 | | 30084-30351 | | |
| seppia.df2-vram16g.ud.single | tg code@0 | 405 | 6 | 304-521 | 53% | 468 / 385 / 361 |
| seppia.df2-vram16g.ud.single | ttft code@0 | 0.13 | 6 | 0.11-0.15 | 31% | 0.14 / 0.125 / 0.125 |
| seppia.df2-vram16g.ud.single | tg prose@0 | 228 | 6 | 178-322 | 63% | 306 / 191 / 188 |
| seppia.df2-vram16g.ud.single | ttft prose@0 | 0.108 | 6 | 0.09-0.12 | 28% | 0.105 / 0.11 / 0.11 |
| seppia.df2-vram16g.ud.single | tg code@32K | 431 | 6 | 330-487 | 37% | 481 / 416 / 395 |
| seppia.df2-vram16g.ud.single | ttft code@32K | 3.92 | 6 | 3.82-4.04 | 6% | 4.03 / 3.87 / 3.87 |
| seppia.df2-vram16g.ud.single | tg prose@32K | 215 | 6 | 174-300 | 59% | 287 / 181 / 178 |
| seppia.df2-vram16g.ud.single | ttft prose@32K | 3.93 | 6 | 3.8-4.12 | 8% | 4.12 / 3.83 / 3.83 |
| seppia.df2-vram16g.ud.single | J/tok legacy code@0 | 0.626 | 4 | 0.415-0.805 | 62% | 0.61 / 0.641 |
| seppia.df2-vram16g.ud.single | J/tok legacy prose@0 | 1.26 | 4 | 1.2-1.33 | 11% | 1.26 / 1.26 |
| seppia.df2-vram16g.ud.single | J/tok legacy code@32K | 0.703 | 4 | 0.594-0.815 | 31% | 0.693 / 0.714 |
| seppia.df2-vram16g.ud.single | J/tok legacy prose@32K | 1.5 | 4 | 1.46-1.53 | 5% | 1.49 / 1.5 |
| seppia.df2-vram16g.ud.single | peak VRAM MiB | 18096 | | 16787-18096 | | |
| seppia.df2-vram12g.ud.single | tg code@0 | 322 | 6 | 246-371 | 39% | 356 / 333 / 276 |
| seppia.df2-vram12g.ud.single | ttft code@0 | 0.19 | 6 | 0.15-0.28 | 68% | 0.17 / 0.18 / 0.22 |
| seppia.df2-vram12g.ud.single | tg prose@0 | 191 | 6 | 146-272 | 66% | 266 / 154 / 152 |
| seppia.df2-vram12g.ud.single | ttft prose@0 | 0.177 | 6 | 0.14-0.23 | 51% | 0.155 / 0.19 / 0.185 |
| seppia.df2-vram12g.ud.single | tg code@32K | 314 | 6 | 272-405 | 42% | 358 / 305 / 280 |
| seppia.df2-vram12g.ud.single | ttft code@32K | 7.81 | 6 | 5.06-14.6 | 123% | 5.3 / 8.28 / 9.85 |
| seppia.df2-vram12g.ud.single | tg prose@32K | 186 | 6 | 153-248 | 51% | 248 / 157 / 155 |
| seppia.df2-vram12g.ud.single | ttft prose@32K | 5.17 | 6 | 5.1-5.26 | 3% | 5.25 / 5.14 / 5.13 |
| seppia.df2-vram12g.ud.single | J/tok legacy code@0 | 0.644 | 4 | 0.607-0.663 | 9% | 0.631 / 0.656 |
| seppia.df2-vram12g.ud.single | J/tok legacy prose@0 | 1.38 | 4 | 1.34-1.41 | 6% | 1.38 / 1.37 |
| seppia.df2-vram12g.ud.single | J/tok legacy code@32K | 0.7 | 4 | 0.545-0.878 | 48% | 0.689 / 0.712 |
| seppia.df2-vram12g.ud.single | J/tok legacy prose@32K | 1.52 | 4 | 1.5-1.54 | 3% | 1.51 / 1.52 |
| seppia.df2-vram12g.ud.single | peak VRAM MiB | 13892 | | 12723-13892 | | |
| seppia.df2.iq4xs.single | tg code@0 | 867 | 7 | 725-935 | 24% | 795 / 919 / 924 |
| seppia.df2.iq4xs.single | ttft code@0 | 0.0529 | 7 | 0.04-0.07 | 57% | 0.06 / 0.045 / 0.05 |
| seppia.df2.iq4xs.single | tg prose@0 | 383 | 7 | 379-391 | 3% | 385 / 381 / 382 |
| seppia.df2.iq4xs.single | ttft prose@0 | 0.0529 | 7 | 0.04-0.06 | 38% | 0.0533 / 0.055 / 0.05 |
| seppia.df2.iq4xs.single | tg code@65K | 730 | 7 | 610-823 | 29% | 658 / 784 / 785 |
| seppia.df2.iq4xs.single | ttft code@65K | 3.14 | 7 | 3.11-3.17 | 2% | 3.16 / 3.12 / 3.12 |
| seppia.df2.iq4xs.single | tg prose@65K | 366 | 7 | 333-386 | 14% | 357 / 373 / 373 |
| seppia.df2.iq4xs.single | ttft prose@65K | 3.13 | 7 | 3.1-3.16 | 2% | 3.14 / 3.11 / 3.12 |
| seppia.df2.iq4xs.single | tg code@126K | 699 | 7 | 650-760 | 16% | 692 / 706 / 705 |
| seppia.df2.iq4xs.single | ttft code@126K | 6.11 | 7 | 6.05-6.17 | 2% | 6.16 / 6.06 / 6.07 |
| seppia.df2.iq4xs.single | tg prose@126K | 356 | 7 | 337-368 | 9% | 348 / 361 / 362 |
| seppia.df2.iq4xs.single | ttft prose@126K | 6.12 | 7 | 6.08-6.18 | 2% | 6.17 / 6.08 / 6.08 |
| seppia.df2.iq4xs.single | J/tok legacy code@0 | 0.312 | 4 | 0.168-0.419 | 80% | 0.331 / 0.293 |
| seppia.df2.iq4xs.single | J/tok legacy prose@0 | 1.04 | 4 | 1.03-1.05 | 2% | 1.05 / 1.04 |
| seppia.df2.iq4xs.single | J/tok legacy code@65K | 0.636 | 4 | 0.601-0.67 | 11% | 0.639 / 0.633 |
| seppia.df2.iq4xs.single | J/tok legacy prose@65K | 1.29 | 4 | 1.24-1.35 | 9% | 1.3 / 1.28 |
| seppia.df2.iq4xs.single | J/tok legacy code@126K | 0.74 | 4 | 0.674-0.801 | 17% | 0.738 / 0.743 |
| seppia.df2.iq4xs.single | J/tok legacy prose@126K | 1.4 | 4 | 1.38-1.44 | 4% | 1.39 / 1.41 |
| seppia.df2.iq4xs.single | peak VRAM MiB | 22839 | | 22578-22839 | | |
| seppia.df2.ud.agent4 | turns/min | 21.0 | 2 | 20.9-21.1 | 1% | 20.9 / 21.1 |
| seppia.df2.ud.agent4 | turn s | 11.5 | 2 | 11.4-11.6 | 1% | 11.6 / 11.4 |
| seppia.df2.ud.agent4 | turn p95 s | 16.5 | 2 | 16.5-16.5 | 0% | 16.5 / 16.5 |
| seppia.df2.ud.agent4 | peak VRAM MiB | 26152 | | 25162-26152 | | |
| llama.df3.ud.agent4 | turns/min | 25.9 | 2 | 25.9-26.0 | 0% | 26.0 / 25.9 |
| llama.df3.ud.agent4 | turn s | 8.52 | 2 | 8.49-8.54 | 1% | 8.54 / 8.49 |
| llama.df3.ud.agent4 | turn p95 s | 11.6 | 2 | 11.2-12.0 | 7% | 12.0 / 11.2 |
| llama.df3.ud.agent4 | peak VRAM MiB | 32146 | | 32118-32146 | | |
| seppia.df2-vram12g.iq4xs.single | tg code@0 | 465 | 6 | 335-560 | 48% | 494 / 436 / 465 |
| seppia.df2-vram12g.iq4xs.single | ttft code@0 | 0.152 | 6 | 0.12-0.21 | 59% | 0.13 / 0.165 / 0.16 |
| seppia.df2-vram12g.iq4xs.single | tg prose@0 | 334 | 6 | 324-342 | 6% | 334 / 333 / 334 |
| seppia.df2-vram12g.iq4xs.single | ttft prose@0 | 0.108 | 6 | 0.09-0.12 | 28% | 0.105 / 0.115 / 0.105 |
| seppia.df2-vram12g.iq4xs.single | tg code@32K | 470 | 6 | 439-500 | 13% | 469 / 470 / 470 |
| seppia.df2-vram12g.iq4xs.single | ttft code@32K | 3.83 | 6 | 3.79-3.87 | 2% | 3.83 / 3.83 / 3.83 |
| seppia.df2-vram12g.iq4xs.single | tg prose@32K | 302 | 6 | 292-312 | 7% | 311 / 297 / 298 |
| seppia.df2-vram12g.iq4xs.single | ttft prose@32K | 3.83 | 6 | 3.78-3.86 | 2% | 3.8 / 3.84 / 3.84 |
| seppia.df2-vram12g.iq4xs.single | J/tok legacy code@0 | 0.459 | 4 | 0.436-0.489 | 12% | 0.472 / 0.447 |
| seppia.df2-vram12g.iq4xs.single | J/tok legacy prose@0 | 0.987 | 4 | 0.967-1 | 4% | 0.988 / 0.986 |
| seppia.df2-vram12g.iq4xs.single | J/tok legacy code@32K | 0.611 | 4 | 0.587-0.634 | 8% | 0.608 / 0.614 |
| seppia.df2-vram12g.iq4xs.single | J/tok legacy prose@32K | 1.02 | 4 | 0.979-1.06 | 8% | 1.02 / 1.02 |
| seppia.df2-vram12g.iq4xs.single | peak VRAM MiB | 13508 | | 12703-13508 | | |
| seppia.df2-vram10g.iq4xs.single | tg code@0 | 431 | 6 | 387-459 | 17% | 416 / 455 / 423 |
| seppia.df2-vram10g.iq4xs.single | ttft code@0 | 0.198 | 6 | 0.14-0.45 | 156% | 0.15 / 0.15 / 0.295 |
| seppia.df2-vram10g.iq4xs.single | tg prose@0 | 295 | 6 | 290-299 | 3% | 296 / 295 / 294 |
| seppia.df2-vram10g.iq4xs.single | ttft prose@0 | 0.135 | 6 | 0.13-0.15 | 15% | 0.135 / 0.13 / 0.14 |
| seppia.df2-vram10g.iq4xs.single | tg code@32K | 409 | 6 | 391-427 | 9% | 401 / 413 / 412 |
| seppia.df2-vram10g.iq4xs.single | ttft code@32K | 4.46 | 6 | 4.38-4.52 | 3% | 4.47 / 4.46 / 4.45 |
| seppia.df2-vram10g.iq4xs.single | tg prose@32K | 275 | 6 | 264-285 | 8% | 268 / 279 / 278 |
| seppia.df2-vram10g.iq4xs.single | ttft prose@32K | 4.44 | 6 | 4.41-4.47 | 1% | 4.44 / 4.44 / 4.44 |
| seppia.df2-vram10g.iq4xs.single | J/tok legacy code@0 | 0.461 | 4 | 0.367-0.526 | 34% | 0.477 / 0.445 |
| seppia.df2-vram10g.iq4xs.single | J/tok legacy prose@0 | 1.02 | 4 | 0.97-1.05 | 8% | 1.02 / 1.01 |
| seppia.df2-vram10g.iq4xs.single | J/tok legacy code@32K | 0.636 | 4 | 0.613-0.66 | 7% | 0.636 / 0.637 |
| seppia.df2-vram10g.iq4xs.single | J/tok legacy prose@32K | 1 | 4 | 0.962-1.04 | 8% | 1 / 1 |
| seppia.df2-vram10g.iq4xs.single | peak VRAM MiB | 11428 | | 10623-11428 | | |
| seppia.df2-seal3.iq4xs.1m | tg code@500K | 521 | 3 | 465-554 | 17% | 545 / 509 |
| seppia.df2-seal3.iq4xs.1m | ttft code@500K | 30.6 | 3 | 30.5-30.7 | 1% | 30.5 / 30.6 |
| seppia.df2-seal3.iq4xs.1m | tg prose@500K | 302 | 3 | 292-309 | 6% | 292 / 307 |
| seppia.df2-seal3.iq4xs.1m | ttft prose@500K | 30.7 | 3 | 30.6-30.7 | 0% | 30.6 / 30.7 |
| seppia.df2-seal3.iq4xs.1m | tg code@1000K | 647 | 3 | 611-674 | 10% | 611 / 664 |
| seppia.df2-seal3.iq4xs.1m | ttft code@1000K | 80.8 | 3 | 80.6-80.9 | 0% | 80.6 / 80.9 |
| seppia.df2-seal3.iq4xs.1m | tg prose@1000K | 272 | 3 | 268-276 | 3% | 276 / 270 |
| seppia.df2-seal3.iq4xs.1m | ttft prose@1000K | 80.7 | 3 | 80.6-80.8 | 0% | 80.6 / 80.8 |
| seppia.df2-seal3.iq4xs.1m | J/tok legacy code@500K | 1.01 | 2 | 0.938-1.08 | 14% | 1.01 |
| seppia.df2-seal3.iq4xs.1m | J/tok legacy prose@500K | 1.68 | 2 | 1.66-1.69 | 2% | 1.68 |
| seppia.df2-seal3.iq4xs.1m | J/tok legacy code@1000K | 0.704 | 2 | 0.695-0.713 | 3% | 0.704 |
| seppia.df2-seal3.iq4xs.1m | J/tok legacy prose@1000K | 1.73 | 2 | 1.71-1.74 | 1% | 1.73 |
| seppia.df2-seal3.iq4xs.1m | peak VRAM MiB | 26078 | | 25295-26078 | | |
| seppia.df2-seal3.iq4xs.needle | needles@250K | 10.0 | 2 | 10.0-10.0 | 0% | 10.0 / 10.0 |
| seppia.df2-seal3.iq4xs.needle | needles@1000K | 9 | 2 | 9-9 | 0% | 9 / 9 |
| seppia.df2-seal3.iq4xs.needle | needles@500K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| seppia.df2-seal3.iq4xs.needle | peak VRAM MiB | 26038 | | 25293-26038 | | |
| seppia.df2-park8g.ud.agent4 | turns/min | 62.6 | 3 | 62.3-62.8 | 1% | 62.8 / 62.3 / 62.7 |
| seppia.df2-park8g.ud.agent4 | turn s | 3.77 | 3 | 3.76-3.79 | 1% | 3.76 / 3.79 / 3.76 |
| seppia.df2-park8g.ud.agent4 | turn p95 s | 3.97 | 3 | 3.96-4 | 1% | 3.96 / 4 / 3.96 |
| seppia.df2-park8g.ud.agent4 | peak VRAM MiB | 25416 | | 25160-25416 | | |
| llama_base.plain.iq4xs.single | tg code@0 | 207 | 2 | 207-207 | 0% | 207 |
| llama_base.plain.iq4xs.single | ttft code@0 | 0.22 | 2 | 0.14-0.3 | 73% | 0.22 |
| llama_base.plain.iq4xs.single | J/tok legacy code@0 | 1.32 | 2 | 1.21-1.43 | 17% | 1.32 |
| llama_base.plain.iq4xs.single | tg prose@0 | 207 | 2 | 207-208 | 1% | 207 |
| llama_base.plain.iq4xs.single | ttft prose@0 | 0.135 | 2 | 0.13-0.14 | 7% | 0.135 |
| llama_base.plain.iq4xs.single | J/tok legacy prose@0 | 1.44 | 2 | 1.43-1.45 | 1% | 1.44 |
| llama_base.plain.iq4xs.single | tg code@65K | 181 | 2 | 181-181 | 0% | 181 |
| llama_base.plain.iq4xs.single | ttft code@65K | 8 | 2 | 7.94-8.06 | 2% | 8 |
| llama_base.plain.iq4xs.single | J/tok legacy code@65K | 2.31 | 2 | 2.29-2.33 | 2% | 2.31 |
| llama_base.plain.iq4xs.single | tg prose@65K | 182 | 2 | 182-182 | 0% | 182 |
| llama_base.plain.iq4xs.single | ttft prose@65K | 8.09 | 2 | 8.09-8.09 | 0% | 8.09 |
| llama_base.plain.iq4xs.single | J/tok legacy prose@65K | 2.3 | 2 | 2.29-2.31 | 1% | 2.3 |
| llama_base.plain.iq4xs.single | tg code@126K | 168 | 2 | 168-169 | 1% | 168 |
| llama_base.plain.iq4xs.single | ttft code@126K | 16.3 | 2 | 16.2-16.4 | 1% | 16.3 |
| llama_base.plain.iq4xs.single | J/tok legacy code@126K | 2.63 | 2 | 2.63-2.63 | 0% | 2.63 |
| llama_base.plain.iq4xs.single | tg prose@126K | 166 | 2 | 166-167 | 1% | 166 |
| llama_base.plain.iq4xs.single | ttft prose@126K | 16.5 | 2 | 16.5-16.5 | 0% | 16.5 |
| llama_base.plain.iq4xs.single | J/tok legacy prose@126K | 2.65 | 2 | 2.65-2.65 | 0% | 2.65 |
| llama_base.plain.iq4xs.single | peak VRAM MiB | 22864 | | 22606-22864 | | |
| llama.df3.iq4xs.single | tg code@0 | 359 | 4 | 352-368 | 4% | 362 / 356 |
| llama.df3.iq4xs.single | ttft code@0 | 0.225 | 4 | 0.13-0.33 | 89% | 0.21 / 0.24 |
| llama.df3.iq4xs.single | J/tok legacy code@0 | 0.678 | 4 | 0.582-0.775 | 28% | 0.679 / 0.677 |
| llama.df3.iq4xs.single | tg prose@0 | 214 | 4 | 207-221 | 7% | 216 / 212 |
| llama.df3.iq4xs.single | ttft prose@0 | 0.138 | 4 | 0.13-0.15 | 15% | 0.13 / 0.145 |
| llama.df3.iq4xs.single | J/tok legacy prose@0 | 1.35 | 4 | 1.32-1.39 | 5% | 1.36 / 1.34 |
| llama.df3.iq4xs.single | tg code@65K | 297 | 4 | 276-320 | 15% | 301 / 293 |
| llama.df3.iq4xs.single | ttft code@65K | 5.96 | 4 | 5.88-6.16 | 5% | 5.88 / 6.04 |
| llama.df3.iq4xs.single | J/tok legacy code@65K | 1.47 | 4 | 1.4-1.55 | 10% | 1.47 / 1.46 |
| llama.df3.iq4xs.single | tg prose@65K | 198 | 4 | 191-206 | 8% | 206 / 191 |
| llama.df3.iq4xs.single | ttft prose@65K | 5.98 | 4 | 5.87-6.18 | 5% | 6.03 / 5.94 |
| llama.df3.iq4xs.single | J/tok legacy prose@65K | 2.12 | 4 | 2.04-2.21 | 8% | 2.07 / 2.17 |
| llama.df3.iq4xs.single | tg code@126K | 287 | 4 | 264-310 | 16% | 295 / 280 |
| llama.df3.iq4xs.single | ttft code@126K | 12.8 | 4 | 11.9-15.1 | 25% | 12.0 / 13.6 |
| llama.df3.iq4xs.single | J/tok legacy code@126K | 1.57 | 4 | 1.51-1.67 | 10% | 1.6 / 1.53 |
| llama.df3.iq4xs.single | tg prose@126K | 178 | 4 | 162-194 | 18% | 189 / 168 |
| llama.df3.iq4xs.single | ttft prose@126K | 12.1 | 4 | 12.0-12.2 | 1% | 12.1 / 12.2 |
| llama.df3.iq4xs.single | J/tok legacy prose@126K | 2.54 | 4 | 2.38-2.75 | 14% | 2.45 / 2.64 |
| llama.df3.iq4xs.single | peak VRAM MiB | 26570 | | 25719-26570 | | |
| llama.df3.iq4xs.agent1 | turns/min | 30.2 | 1 | 30.2-30.2 | 0% | 30.2 |
| llama.df3.iq4xs.agent1 | turn s | 1.94 | 1 | 1.94-1.94 | 0% | 1.94 |
| llama.df3.iq4xs.agent1 | turn p95 s | 2.08 | 1 | 2.08-2.08 | 0% | 2.08 |
| llama.df3.iq4xs.agent1 | peak VRAM MiB | 25635 | | 25456-25635 | | |
| llama.df3.iq4xs.agent4 | turns/min | 32.2 | 1 | 32.2-32.2 | 0% | 32.2 |
| llama.df3.iq4xs.agent4 | turn s | 6.92 | 1 | 6.92-6.92 | 0% | 6.92 |
| llama.df3.iq4xs.agent4 | turn p95 s | 16.6 | 1 | 16.6-16.6 | 0% | 16.6 |
| llama.df3.iq4xs.agent4 | peak VRAM MiB | 30613 | | 30589-30613 | | |
| seppia.df2-park8g.iq4xs.agent4 | turns/min | 67.0 | 2 | 66.9-67.0 | 0% | 67.0 / 66.9 |
| seppia.df2-park8g.iq4xs.agent4 | turn s | 3.51 | 2 | 3.51-3.51 | 0% | 3.51 / 3.51 |
| seppia.df2-park8g.iq4xs.agent4 | turn p95 s | 3.79 | 2 | 3.77-3.81 | 1% | 3.81 / 3.77 |
| seppia.df2-park8g.iq4xs.agent4 | peak VRAM MiB | 21357 | | 21333-21357 | | |
| llama.df3-cmoe8g.ud.single | tg code@0 | 136 | 2 | 119-152 | 25% | 136 |
| llama.df3-cmoe8g.ud.single | ttft code@0 | 1.21 | 2 | 0.68-1.74 | 88% | 1.21 |
| llama.df3-cmoe8g.ud.single | J/tok legacy code@0 | 1.21 | 2 | 1.19-1.23 | 3% | 1.21 |
| llama.df3-cmoe8g.ud.single | tg prose@0 | 120 | 2 | 113-127 | 12% | 120 |
| llama.df3-cmoe8g.ud.single | ttft prose@0 | 0.68 | 2 | 0.61-0.75 | 21% | 0.68 |
| llama.df3-cmoe8g.ud.single | J/tok legacy prose@0 | 1.78 | 2 | 1.74-1.82 | 4% | 1.78 |
| llama.df3-cmoe8g.ud.single | tg code@32K | 141 | 2 | 136-147 | 7% | 141 |
| llama.df3-cmoe8g.ud.single | ttft code@32K | 16.3 | 2 | 16.2-16.5 | 2% | 16.3 |
| llama.df3-cmoe8g.ud.single | J/tok legacy code@32K | 1.32 | 2 | 1.28-1.36 | 6% | 1.32 |
| llama.df3-cmoe8g.ud.single | tg prose@32K | 118 | 2 | 114-121 | 6% | 118 |
| llama.df3-cmoe8g.ud.single | ttft prose@32K | 16.3 | 2 | 16.2-16.3 | 0% | 16.3 |
| llama.df3-cmoe8g.ud.single | J/tok legacy prose@32K | 1.66 | 2 | 1.62-1.69 | 4% | 1.66 |
| llama.df3-cmoe8g.ud.single | peak VRAM MiB | 17599 | | 17575-17599 | | |
| llama.df3-cmoe8g.iq4xs.single | tg code@0 | 168 | 2 | 156-181 | 15% | 168 |
| llama.df3-cmoe8g.iq4xs.single | ttft code@0 | 1.05 | 2 | 0.6-1.5 | 86% | 1.05 |
| llama.df3-cmoe8g.iq4xs.single | J/tok legacy code@0 | 1 | 2 | 0.958-1.04 | 8% | 1 |
| llama.df3-cmoe8g.iq4xs.single | tg prose@0 | 136 | 2 | 132-139 | 5% | 136 |
| llama.df3-cmoe8g.iq4xs.single | ttft prose@0 | 0.59 | 2 | 0.54-0.64 | 17% | 0.59 |
| llama.df3-cmoe8g.iq4xs.single | J/tok legacy prose@0 | 1.56 | 2 | 1.54-1.57 | 2% | 1.56 |
| llama.df3-cmoe8g.iq4xs.single | tg code@32K | 179 | 2 | 178-179 | 0% | 179 |
| llama.df3-cmoe8g.iq4xs.single | ttft code@32K | 14.6 | 2 | 14.5-14.7 | 1% | 14.6 |
| llama.df3-cmoe8g.iq4xs.single | J/tok legacy code@32K | 1.07 | 2 | 1.07-1.08 | 1% | 1.07 |
| llama.df3-cmoe8g.iq4xs.single | tg prose@32K | 129 | 2 | 126-131 | 4% | 129 |
| llama.df3-cmoe8g.iq4xs.single | ttft prose@32K | 14.5 | 2 | 14.5-14.6 | 0% | 14.5 |
| llama.df3-cmoe8g.iq4xs.single | J/tok legacy prose@32K | 1.56 | 2 | 1.51-1.61 | 6% | 1.56 |
| llama.df3-cmoe8g.iq4xs.single | peak VRAM MiB | 17325 | | 17301-17325 | | |
| llama.plain-ub512.ud.lanes | agg tok/s x1 | 172 | 1 | 172-172 | 0% | 172 |
| llama.plain-ub512.ud.lanes | ttft max x1 | 0.39 | 1 | 0.39-0.39 | 0% | 0.39 |
| llama.plain-ub512.ud.lanes | J/tok x1 | 1.41 | 1 | 1.41-1.41 | 0% | 1.41 |
| llama.plain-ub512.ud.lanes | agg tok/s x2 | 278 | 1 | 278-278 | 0% | 278 |
| llama.plain-ub512.ud.lanes | ttft max x2 | 0.39 | 1 | 0.39-0.39 | 0% | 0.39 |
| llama.plain-ub512.ud.lanes | J/tok x2 | 1.11 | 1 | 1.11-1.11 | 0% | 1.11 |
| llama.plain-ub512.ud.lanes | agg tok/s x4 | 399 | 1 | 399-399 | 0% | 399 |
| llama.plain-ub512.ud.lanes | ttft max x4 | 0.77 | 1 | 0.77-0.77 | 0% | 0.77 |
| llama.plain-ub512.ud.lanes | J/tok x4 | 0.809 | 1 | 0.809-0.809 | 0% | 0.809 |
| llama.plain-ub512.ud.lanes | agg tok/s x8 | 532 | 1 | 532-532 | 0% | 532 |
| llama.plain-ub512.ud.lanes | ttft max x8 | 1.65 | 1 | 1.65-1.65 | 0% | 1.65 |
| llama.plain-ub512.ud.lanes | J/tok x8 | 0.609 | 1 | 0.609-0.609 | 0% | 0.609 |
| llama.plain-ub512.ud.lanes | agg tok/s x16 | 624 | 1 | 624-624 | 0% | 624 |
| llama.plain-ub512.ud.lanes | ttft max x16 | 3.52 | 1 | 3.52-3.52 | 0% | 3.52 |
| llama.plain-ub512.ud.lanes | J/tok x16 | 0.471 | 1 | 0.471-0.471 | 0% | 0.471 |
| llama.plain-ub512.ud.lanes | peak VRAM MiB | 29096 | | 28291-29096 | | |
| llama.plain.ud.needle262k | needles@32K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.ud.needle262k | needles@131K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.ud.needle262k | needles@250K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.ud.needle262k | peak VRAM MiB | 30674 | | 30674-30674 | | |
| llama.plain.iq4xs.needle262k | needles@32K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.iq4xs.needle262k | needles@131K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.iq4xs.needle262k | needles@250K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain.iq4xs.needle262k | peak VRAM MiB | 26606 | | 26606-26606 | | |
| llama.df3-kvram.ud.1m | tg code@1000K | 55.1 | 1 | 55.1-55.1 | 0% | 55.1 |
| llama.df3-kvram.ud.1m | ttft code@1000K | 3073 | 1 | 3073-3073 | 0% | 3073 |
| llama.df3-kvram.ud.1m | J/tok legacy code@1000K | 2.48 | 1 | 2.48-2.48 | 0% | 2.48 |
| llama.df3-kvram.ud.1m | peak VRAM MiB | 31500 | | 31500-31500 | | |
| llama.df3.ud.vision | vision hits per question | 2.33 | 3 | 2-3 | 43% | 2.33 |
| llama.df3.ud.vision | peak VRAM MiB | 30232 | | 30232-30232 | | |
| seppia.df2.ud.vision | vision hits per question | 2.33 | 3 | 2-3 | 43% | 2.33 |
| seppia.df2.ud.vision | peak VRAM MiB | 25436 | | 25436-25436 | | |
| seppia.df2-vision.ud.single | tg code@0 | 695 | 4 | 660-730 | 10% | 697 / 694 |
| seppia.df2-vision.ud.single | ttft code@0 | 0.05 | 4 | 0.03-0.07 | 80% | 0.05 / 0.05 |
| seppia.df2-vision.ud.single | J/tok legacy code@0 | 0.397 | 4 | 0.244-0.528 | 71% | 0.408 / 0.386 |
| seppia.df2-vision.ud.single | tg prose@0 | 381 | 4 | 371-392 | 5% | 381 / 380 |
| seppia.df2-vision.ud.single | ttft prose@0 | 0.0475 | 4 | 0.04-0.05 | 21% | 0.05 / 0.045 |
| seppia.df2-vision.ud.single | J/tok legacy prose@0 | 1.01 | 4 | 0.973-1.04 | 7% | 0.993 / 1.02 |
| seppia.df2-vision.ud.single | tg code@32K | 671 | 4 | 608-736 | 19% | 672 / 671 |
| seppia.df2-vision.ud.single | ttft code@32K | 1.62 | 4 | 1.61-1.63 | 1% | 1.63 / 1.62 |
| seppia.df2-vision.ud.single | J/tok legacy code@32K | 0.685 | 4 | 0.625-0.752 | 19% | 0.681 / 0.689 |
| seppia.df2-vision.ud.single | tg prose@32K | 339 | 4 | 333-345 | 4% | 339 / 339 |
| seppia.df2-vision.ud.single | ttft prose@32K | 1.62 | 4 | 1.61-1.64 | 2% | 1.61 / 1.62 |
| seppia.df2-vision.ud.single | J/tok legacy prose@32K | 1.29 | 4 | 1.24-1.34 | 8% | 1.27 / 1.31 |
| seppia.df2-vision.ud.single | peak VRAM MiB | 25684 | | 25035-25684 | | |
| llama_ppl.ud.ppl | ppl | 2.97 | 1 | 2.97-2.97 | 0% | 2.97 |
| llama_ppl.iq4xs.ppl | ppl | 2.98 | 1 | 2.98-2.98 | 0% | 2.98 |
| seppia_ppl.ud.ppl | ppl | 3.8 | 1 | 3.8-3.8 | 0% | 3.8 |
| seppia_ppl.iq4xs.ppl | ppl | 3.81 | 1 | 3.81-3.81 | 0% | 3.81 |
| llama.df3.ud.qcode | code passes of 20 (prompt 0) | 9 | 2 | 8-10.0 | 22% | 8 / 10.0 |
| llama.df3.ud.qcode | code passes of 20 (prompt 1) | 2 | 2 | 2-2 | 0% | 2 / 2 |
| seppia.df2.ud.qcode | code passes of 20 (prompt 0) | 8 | 2 | 8-8 | 0% | 8 / 8 |
| seppia.df2.ud.qcode | code passes of 20 (prompt 1) | 4.5 | 2 | 4-5 | 22% | 4 / 5 |
| seppia.df2.iq4xs.qcode | code passes of 20 (prompt 0) | 9.5 | 2 | 8-11.0 | 32% | 11.0 / 8 |
| seppia.df2.iq4xs.qcode | code passes of 20 (prompt 1) | 2.5 | 2 | 2-3 | 40% | 2 / 3 |
| llama.df3.iq4xs.qcode | code passes of 20 (prompt 0) | 8 | 2 | 7-9 | 25% | 7 / 9 |
| llama.df3.iq4xs.qcode | code passes of 20 (prompt 1) | 4 | 2 | 2-6 | 100% | 2 / 6 |
| llama.df3.ud.think | tg code@0 | 218 | 4 | 201-235 | 16% | 202 / 234 |
| llama.df3.ud.think | ttft code@0 | 0.235 | 4 | 0.14-0.37 | 98% | 0.26 / 0.21 |
| llama.df3.ud.think | J/tok legacy code@0 | 1.19 | 4 | 1.12-1.26 | 12% | 1.22 / 1.17 |
| llama.df3.ud.think | tg prose@0 | 170 | 4 | 152-186 | 20% | 156 / 184 |
| llama.df3.ud.think | ttft prose@0 | 0.158 | 4 | 0.14-0.2 | 38% | 0.175 / 0.14 |
| llama.df3.ud.think | J/tok legacy prose@0 | 1.58 | 4 | 1.54-1.63 | 6% | 1.61 / 1.55 |
| llama.df3.ud.think | tg code@65K | 230 | 4 | 194-268 | 32% | 220 / 241 |
| llama.df3.ud.think | ttft code@65K | 10.1 | 4 | 5.92-22.7 | 166% | 14.4 / 5.92 |
| llama.df3.ud.think | J/tok legacy code@65K | 1.46 | 4 | 1.14-1.75 | 42% | 1.32 / 1.61 |
| llama.df3.ud.think | tg prose@65K | 158 | 4 | 145-171 | 17% | 148 / 167 |
| llama.df3.ud.think | ttft prose@65K | 5.96 | 4 | 5.92-6.01 | 2% | 6 / 5.92 |
| llama.df3.ud.think | J/tok legacy prose@65K | 2.24 | 4 | 2.16-2.34 | 8% | 2.29 / 2.18 |
| llama.df3.ud.think | peak VRAM MiB | 30378 | | 29729-30378 | | |
| seppia.df2.ud.think | tg code@0 | 581 | 4 | 503-672 | 29% | 575 / 587 |
| seppia.df2.ud.think | ttft code@0 | 0.113 | 4 | 0.03-0.19 | 142% | 0.12 / 0.105 |
| seppia.df2.ud.think | J/tok legacy code@0 | 0.592 | 4 | 0.383-0.795 | 70% | 0.595 / 0.589 |
| seppia.df2.ud.think | tg prose@0 | 402 | 4 | 401-402 | 0% | 402 / 401 |
| seppia.df2.ud.think | ttft prose@0 | 0.04 | 4 | 0.03-0.05 | 50% | 0.04 / 0.04 |
| seppia.df2.ud.think | J/tok legacy prose@0 | 0.985 | 4 | 0.982-0.988 | 1% | 0.985 / 0.984 |
| seppia.df2.ud.think | tg code@65K | 506 | 4 | 506-506 | 0% | 506 / 506 |
| seppia.df2.ud.think | ttft code@65K | 3.25 | 4 | 3.25-3.26 | 0% | 3.25 / 3.25 |
| seppia.df2.ud.think | J/tok legacy code@65K | 0.897 | 4 | 0.889-0.909 | 2% | 0.896 / 0.899 |
| seppia.df2.ud.think | tg prose@65K | 354 | 4 | 349-359 | 3% | 354 / 354 |
| seppia.df2.ud.think | ttft prose@65K | 3.25 | 4 | 3.25-3.26 | 0% | 3.25 / 3.25 |
| seppia.df2.ud.think | J/tok legacy prose@65K | 1.25 | 4 | 1.24-1.27 | 2% | 1.25 / 1.25 |
| seppia.df2.ud.think | peak VRAM MiB | 26026 | | 25377-26026 | | |
| llama.df3.ud.agent1think | turns/min | 6.6 | 1 | 6.6-6.6 | 0% | 6.6 |
| llama.df3.ud.agent1think | turn s | 8.88 | 1 | 8.88-8.88 | 0% | 8.88 |
| llama.df3.ud.agent1think | turn p95 s | 10.5 | 1 | 10.5-10.5 | 0% | 10.5 |
| llama.df3.ud.agent1think | peak VRAM MiB | 30378 | | 29729-30378 | | |
| seppia.df2.ud.agent1think | turns/min | 15.7 | 2 | 15.7-15.7 | 0% | 15.7 / 15.7 |
| seppia.df2.ud.agent1think | turn s | 3.84 | 2 | 3.84-3.84 | 0% | 3.84 / 3.84 |
| seppia.df2.ud.agent1think | turn p95 s | 4.81 | 2 | 4.8-4.82 | 0% | 4.8 / 4.82 |
| seppia.df2.ud.agent1think | peak VRAM MiB | 26094 | | 25445-26094 | | |
| llama.df3.ud.qthink | code passes of 10 (prompt 0) | 3.5 | 2 | 3-4 | 29% | 4 / 3 |
| llama.df3.ud.qthink | tokens per answer (prompt 0) | 9014 | 2 | 7629-10399 | 31% | 10399 / 7629 |
| llama.df3.ud.qthink | s per answer (prompt 0) | 34.9 | 1 | 34.9-34.9 | 0% | 34.9 |
| llama.df3.ud.qthink | code passes of 10 (prompt 1) | 2 | 2 | 2-2 | 0% | 2 / 2 |
| llama.df3.ud.qthink | tokens per answer (prompt 1) | 11154 | 2 | 8378-13930 | 50% | 13930 / 8378 |
| llama.df3.ud.qthink | s per answer (prompt 1) | 50.0 | 1 | 50.0-50.0 | 0% | 50.0 |
| seppia.df2.ud.qthink | code passes of 10 (prompt 0) | 3 | 3 | 1-4 | 100% | 4 / 1 / 4 |
| seppia.df2.ud.qthink | tokens per answer (prompt 0) | 11163 | 3 | 8292-14681 | 57% | 14681 / 10517 / 8292 |
| seppia.df2.ud.qthink | s per answer (prompt 0) | 16.3 | 3 | 11.7-21.8 | 62% | 21.8 / 15.3 / 11.7 |
| seppia.df2.ud.qthink | code passes of 10 (prompt 1) | 1.67 | 3 | 0-3 | 180% | 3 / 0 / 2 |
| seppia.df2.ud.qthink | tokens per answer (prompt 1) | 13663 | 3 | 11241-15326 | 30% | 14421 / 11241 / 15326 |
| seppia.df2.ud.qthink | s per answer (prompt 1) | 21.4 | 3 | 17.5-24.2 | 31% | 22.5 / 17.5 / 24.2 |
| llama.df3.swift.single | tg code@0 | 298 | 4 | 267-326 | 20% | 274 / 323 |
| llama.df3.swift.single | ttft code@0 | 0.247 | 4 | 0.15-0.36 | 85% | 0.255 / 0.24 |
| llama.df3.swift.single | J/tok legacy code@0 | 0.81 | 4 | 0.616-0.973 | 44% | 0.859 / 0.761 |
| llama.df3.swift.single | tg prose@0 | 186 | 4 | 155-219 | 34% | 162 / 210 |
| llama.df3.swift.single | ttft prose@0 | 0.155 | 4 | 0.14-0.18 | 26% | 0.165 / 0.145 |
| llama.df3.swift.single | J/tok legacy prose@0 | 1.53 | 4 | 1.37-1.69 | 21% | 1.61 / 1.45 |
| llama.df3.swift.single | tg code@65K | 309 | 4 | 282-337 | 18% | 296 / 322 |
| llama.df3.swift.single | ttft code@65K | 8.74 | 4 | 5.92-17.0 | 127% | 11.5 / 5.96 |
| llama.df3.swift.single | J/tok legacy code@65K | 1.26 | 4 | 0.864-1.44 | 46% | 1.13 / 1.39 |
| llama.df3.swift.single | tg prose@65K | 169 | 4 | 151-188 | 21% | 152 / 186 |
| llama.df3.swift.single | ttft prose@65K | 6.01 | 4 | 6-6.03 | 0% | 6.03 / 6 |
| llama.df3.swift.single | J/tok legacy prose@65K | 2.47 | 4 | 2.25-2.67 | 17% | 2.67 / 2.28 |
| llama.df3.swift.single | tg code@126K | 255 | 4 | 240-274 | 13% | 243 / 268 |
| llama.df3.swift.single | ttft code@126K | 14.5 | 4 | 12.1-21.5 | 65% | 16.8 / 12.1 |
| llama.df3.swift.single | J/tok legacy code@126K | 1.69 | 4 | 1.32-1.93 | 36% | 1.63 / 1.76 |
| llama.df3.swift.single | tg prose@126K | 167 | 4 | 153-182 | 18% | 155 / 179 |
| llama.df3.swift.single | ttft prose@126K | 12.3 | 4 | 12.3-12.4 | 1% | 12.4 / 12.3 |
| llama.df3.swift.single | J/tok legacy prose@126K | 2.68 | 4 | 2.48-2.84 | 13% | 2.82 / 2.54 |
| llama.df3.swift.single | peak VRAM MiB | 30378 | | 29729-30378 | | |
| seppia.df2.swift.single | tg code@0 | 668 | 4 | 517-822 | 46% | 667 / 670 |
| seppia.df2.swift.single | ttft code@0 | 0.07 | 4 | 0.05-0.09 | 57% | 0.07 / 0.07 |
| seppia.df2.swift.single | J/tok legacy code@0 | 0.389 | 4 | 0.345-0.426 | 21% | 0.385 / 0.393 |
| seppia.df2.swift.single | tg prose@0 | 382 | 4 | 376-389 | 3% | 382 / 382 |
| seppia.df2.swift.single | ttft prose@0 | 0.0575 | 4 | 0.05-0.07 | 35% | 0.06 / 0.055 |
| seppia.df2.swift.single | J/tok legacy prose@0 | 1.03 | 4 | 1.02-1.05 | 3% | 1.03 / 1.03 |
| seppia.df2.swift.single | tg code@65K | 741 | 4 | 733-749 | 2% | 741 / 741 |
| seppia.df2.swift.single | ttft code@65K | 3.27 | 4 | 3.24-3.29 | 2% | 3.28 / 3.25 |
| seppia.df2.swift.single | J/tok legacy code@65K | 0.674 | 4 | 0.66-0.693 | 5% | 0.671 / 0.676 |
| seppia.df2.swift.single | tg prose@65K | 335 | 4 | 329-341 | 4% | 335 / 334 |
| seppia.df2.swift.single | ttft prose@65K | 3.24 | 4 | 3.23-3.25 | 1% | 3.25 / 3.24 |
| seppia.df2.swift.single | J/tok legacy prose@65K | 1.43 | 4 | 1.43-1.44 | 0% | 1.43 / 1.43 |
| seppia.df2.swift.single | tg code@126K | 661 | 4 | 618-704 | 13% | 661 / 661 |
| seppia.df2.swift.single | ttft code@126K | 6.35 | 4 | 6.33-6.37 | 1% | 6.37 / 6.34 |
| seppia.df2.swift.single | J/tok legacy code@126K | 0.794 | 4 | 0.748-0.844 | 12% | 0.792 / 0.796 |
| seppia.df2.swift.single | tg prose@126K | 347 | 4 | 322-373 | 15% | 348 / 347 |
| seppia.df2.swift.single | ttft prose@126K | 6.35 | 4 | 6.33-6.36 | 0% | 6.36 / 6.33 |
| seppia.df2.swift.single | J/tok legacy prose@126K | 1.48 | 4 | 1.37-1.59 | 15% | 1.48 / 1.49 |
| seppia.df2.swift.single | peak VRAM MiB | 26586 | | 25937-26586 | | |
| seppia.plain.swift.single | tg code@0 | 298 | 4 | 296-300 | 1% | 300 / 296 |
| seppia.plain.swift.single | ttft code@0 | 0.0525 | 4 | 0.04-0.06 | 38% | 0.05 / 0.055 |
| seppia.plain.swift.single | J/tok legacy code@0 | 1.12 | 4 | 1.03-1.2 | 15% | 1.12 / 1.12 |
| seppia.plain.swift.single | tg prose@0 | 297 | 4 | 295-300 | 2% | 299 / 295 |
| seppia.plain.swift.single | ttft prose@0 | 0.045 | 4 | 0.04-0.05 | 22% | 0.045 / 0.045 |
| seppia.plain.swift.single | J/tok legacy prose@0 | 1.22 | 4 | 1.21-1.22 | 1% | 1.21 / 1.22 |
| seppia.plain.swift.single | tg code@65K | 263 | 4 | 262-265 | 1% | 265 / 262 |
| seppia.plain.swift.single | ttft code@65K | 3.22 | 4 | 3.2-3.24 | 1% | 3.2 / 3.24 |
| seppia.plain.swift.single | J/tok legacy code@65K | 1.71 | 4 | 1.69-1.73 | 2% | 1.7 / 1.71 |
| seppia.plain.swift.single | tg prose@65K | 264 | 4 | 262-265 | 1% | 265 / 262 |
| seppia.plain.swift.single | ttft prose@65K | 3.21 | 4 | 3.18-3.25 | 2% | 3.18 / 3.25 |
| seppia.plain.swift.single | J/tok legacy prose@65K | 1.71 | 4 | 1.69-1.73 | 2% | 1.71 / 1.72 |
| seppia.plain.swift.single | tg code@126K | 259 | 4 | 256-260 | 2% | 259 / 258 |
| seppia.plain.swift.single | ttft code@126K | 6.28 | 4 | 6.24-6.33 | 1% | 6.25 / 6.32 |
| seppia.plain.swift.single | J/tok legacy code@126K | 1.86 | 4 | 1.83-1.88 | 3% | 1.85 / 1.86 |
| seppia.plain.swift.single | tg prose@126K | 260 | 4 | 260-260 | 0% | 260 / 260 |
| seppia.plain.swift.single | ttft prose@126K | 6.23 | 4 | 6.23-6.23 | 0% | 6.23 / 6.23 |
| seppia.plain.swift.single | J/tok legacy prose@126K | 1.88 | 4 | 1.86-1.9 | 2% | 1.88 / 1.88 |
| seppia.plain.swift.single | peak VRAM MiB | 25814 | | 25165-25814 | | |
| llama_ppl.swift.ppl | ppl | 2.94 | 1 | 2.94-2.94 | 0% | 2.94 |
| llama.df3.swift.qcode | code passes of 20 (prompt 0) | 8 | 2 | 8-8 | 0% | 8 / 8 |
| llama.df3.swift.qcode | code passes of 20 (prompt 1) | 3 | 2 | 2-4 | 67% | 2 / 4 |
| seppia.df2.swift.qcode | code passes of 20 (prompt 0) | 8.5 | 2 | 8-9 | 12% | 8 / 9 |
| seppia.df2.swift.qcode | code passes of 20 (prompt 1) | 4.5 | 2 | 4-5 | 22% | 5 / 4 |
| llama.df3.swift.think | tg code@0 | 317 | 4 | 276-358 | 26% | 321 / 314 |
| llama.df3.swift.think | ttft code@0 | 0.2 | 4 | 0.13-0.27 | 70% | 0.2 / 0.2 |
| llama.df3.swift.think | J/tok legacy code@0 | 0.935 | 4 | 0.76-1.11 | 38% | 0.928 / 0.943 |
| llama.df3.swift.think | tg prose@0 | 222 | 4 | 214-233 | 9% | 223 / 221 |
| llama.df3.swift.think | ttft prose@0 | 0.138 | 4 | 0.12-0.16 | 29% | 0.145 / 0.13 |
| llama.df3.swift.think | J/tok legacy prose@0 | 1.41 | 4 | 1.35-1.46 | 8% | 1.4 / 1.41 |
| llama.df3.swift.think | tg code@65K | 316 | 4 | 300-332 | 10% | 320 / 312 |
| llama.df3.swift.think | ttft code@65K | 5.95 | 4 | 5.92-6.03 | 2% | 5.92 / 5.98 |
| llama.df3.swift.think | J/tok legacy code@65K | 1.29 | 4 | 1.25-1.34 | 7% | 1.29 / 1.29 |
| llama.df3.swift.think | tg prose@65K | 188 | 4 | 180-198 | 10% | 191 / 186 |
| llama.df3.swift.think | ttft prose@65K | 5.92 | 4 | 5.91-5.94 | 1% | 5.93 / 5.92 |
| llama.df3.swift.think | J/tok legacy prose@65K | 2.05 | 4 | 1.97-2.15 | 9% | 2.03 / 2.08 |
| llama.df3.swift.think | peak VRAM MiB | 30378 | | 29729-30378 | | |
| seppia.df2.swift.think | tg code@0 | 818 | 4 | 762-874 | 14% | 818 / 818 |
| seppia.df2.swift.think | ttft code@0 | 0.055 | 4 | 0.05-0.06 | 18% | 0.055 / 0.055 |
| seppia.df2.swift.think | J/tok legacy code@0 | 0.445 | 4 | 0.319-0.541 | 50% | 0.426 / 0.464 |
| seppia.df2.swift.think | tg prose@0 | 402 | 4 | 402-402 | 0% | 402 / 402 |
| seppia.df2.swift.think | ttft prose@0 | 0.0425 | 4 | 0.03-0.05 | 47% | 0.04 / 0.045 |
| seppia.df2.swift.think | J/tok legacy prose@0 | 0.996 | 4 | 0.992-1 | 1% | 0.996 / 0.996 |
| seppia.df2.swift.think | tg code@65K | 710 | 4 | 686-734 | 7% | 710 / 709 |
| seppia.df2.swift.think | ttft code@65K | 3.27 | 4 | 3.26-3.28 | 1% | 3.26 / 3.27 |
| seppia.df2.swift.think | J/tok legacy code@65K | 0.666 | 4 | 0.638-0.695 | 9% | 0.661 / 0.671 |
| seppia.df2.swift.think | tg prose@65K | 347 | 4 | 341-353 | 3% | 347 / 346 |
| seppia.df2.swift.think | ttft prose@65K | 3.24 | 4 | 3.24-3.25 | 0% | 3.25 / 3.24 |
| seppia.df2.swift.think | J/tok legacy prose@65K | 1.29 | 4 | 1.26-1.31 | 4% | 1.29 / 1.29 |
| seppia.df2.swift.think | peak VRAM MiB | 26026 | | 25377-26026 | | |
| llama.df3.swift.qthink | code passes of 10 (prompt 0) | 2.5 | 2 | 2-3 | 40% | 2 / 3 |
| llama.df3.swift.qthink | tokens per answer (prompt 0) | 5584 | 2 | 4868-6300 | 26% | 6300 / 4868 |
| llama.df3.swift.qthink | s per answer (prompt 0) | 20.0 | 1 | 20.0-20.0 | 0% | 20.0 |
| llama.df3.swift.qthink | code passes of 10 (prompt 1) | 0.5 | 2 | 0-1 | 200% | 1 / 0 |
| llama.df3.swift.qthink | tokens per answer (prompt 1) | 4616 | 2 | 4279-4952 | 15% | 4952 / 4279 |
| llama.df3.swift.qthink | s per answer (prompt 1) | 17.0 | 1 | 17.0-17.0 | 0% | 17.0 |
| seppia.df2.swift.qthink | code passes of 10 (prompt 0) | 1 | 3 | 0-2 | 200% | 0 / 1 / 2 |
| seppia.df2.swift.qthink | tokens per answer (prompt 0) | 4595 | 3 | 4202-5122 | 20% | 4462 / 4202 / 5122 |
| seppia.df2.swift.qthink | s per answer (prompt 0) | 6.4 | 3 | 5.8-7.3 | 23% | 6.1 / 5.8 / 7.3 |
| seppia.df2.swift.qthink | code passes of 10 (prompt 1) | 0.333 | 3 | 0-1 | 300% | 1 / 0 / 0 |
| seppia.df2.swift.qthink | tokens per answer (prompt 1) | 5673 | 3 | 4913-7125 | 39% | 4913 / 4981 / 7125 |
| seppia.df2.swift.qthink | s per answer (prompt 1) | 8.47 | 3 | 7.3-10.8 | 41% | 7.3 / 7.3 / 10.8 |
| llama.plain-kvram.ud.needle1m | needles@500K | 10.0 | 1 | 10.0-10.0 | 0% | 10.0 |
| llama.plain-kvram.ud.needle1m | needles@1000K | 9 | 1 | 9-9 | 0% | 9 |
| llama.plain-kvram.ud.needle1m | peak VRAM MiB | 32127 | | 32127-32127 | | |

## Exclusions applied (exclusions.toml)

- **seppia.df2.ud.agent4 in 2026-12-11_0046_night-2026-12-11** (decided after seeing the data)
  a different configuration, not a bad measurement: seppia could not pin RAM for its automatic KV parking and turned it off (logged 'auto host KV parking disabled'). Reported on its own (20.9 turns/min), never averaged with runs where parking was on.

- **llama.df3.ud.lanes in 2026-12-11_0046_night-2026-12-11** (decided after seeing the data)
  VRAM overflow: -ub 2048 compute buffers x 16 slots + drafter peaked at 32151 MiB and spilled into shared memory (88 tok/s with one request). Scenario kept in the suite under the 'overflow' tag for the record.

- **llama.df3-ub512.ud.lanes in 2026-12-11_0046_night-2026-12-11** (decided after seeing the data)
  anomalous, cause unknown: DFlash2 came out slower than no drafter with 1 request (136 against 172 tok/s), against every other measurement of the two (210 against 156 in the 3-run data). Peak VRAM was 30.5 GB of 32.6 GB, so a spill is possible but not shown.

- **llama.df3-cmoe8g.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3-cmoe8g.ud.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3-ub512.ud.lanes in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.agent1 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.agent4 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.qthink in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.swift.think in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent1 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent1think in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.agent4 in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.qthink in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.single in 2026-12-12_0355_night2-2026-12-12_0052, llama.df3.ud.think in 2026-12-12_0355_night2-2026-12-12_0052, llama.plain-ub512.ud.lanes in 2026-12-12_0355_night2-2026-12-12_0052, llama_base.plain.iq4xs.single in 2026-12-12_0355_night2-2026-12-12_0052, llama_base.plain.ud.single in 2026-12-12_0355_night2-2026-12-12_0052** (decided after seeing the data)
  cold OS file cache: llama.cpp reads its 20 GB engram table lazily, and after a night of other 20-50 GB files the same baseline ran 10-20 % slower (175 / 158 tok/s against 196-203 / 192-199 on every other night). A controlled rerun with the file read in first (night3-warm) restored the usual numbers. The cause applies to every llama-server run of that night, so all its llama.cpp speed metrics are out, including those that did not look slow; pass counts and token counts are kept (a cold cache cannot change answers).
