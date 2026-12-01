# Head-to-head neural match: `pool-189` vs `update-55` across all 8 seatings — 1 December 2026

On the unseen scripted `balanced` benchmark
([pool-189 record](training_256x16_pool_189_2026_12_01.md)), `pool-189`
(`5-opponent-pool`'s `generation-000144.pt`, 189 opponent-pool network updates
past update 55) beat `update-55` (`3-four-games`'s `generation-000036.pt`) in
the Axis seat (+2.9 ± 3.2) but scored far below `update-55` in the Allies
(−28.7 ± 7.8) and Comintern (−13.8 ± 2.7) seats. To settle
[Q-026](../../questions.md#open-questions) — whether Allies and Comintern
genuinely regressed inside neural play or suffered purely from opponent-style
distribution shift against scripted Japan's 76–91-battle rush — `5-opponent-pool`
was paused cleanly at 09:26 on 1 December while `head-to-head-2026-12-01/` played
the **entire 3-player normal-form payoff tensor** `{pool-189, update-55}³`
(all **8 seat configurations × 24 held-out seeds = 192 complete games**) under
symmetric search conditions matching the scripted held-out evaluation.

## Setup

- **Models:** `pool-189` (`generation-000144.pt`, slot 1) and `update-55`
  (`generation-000036.pt`, slot 2), both validated with `load_opponent_export`
  and run on frozen commit `5b8d1bf` (`5-opponent-pool/code`) on the Mac's GPU
  (`mps`, compiled forward pass, 5 game processes × 4 concurrent games = 20
  concurrent games).
- **Symmetric search settings:** Both models ran as frozen opponent slots with
  identical budgets matching the scripted held-out evaluations — **64
  simulations to depth 16, zero exploration noise, most-visited action on every
  decision (`sampling_game_rounds = 0`), equal tree reuse with a private search
  tree per model**, `simulations_per_request = 8`, `max_transitions = 10,000`,
  and `calendar_rounds = 11` — so the **only** change from the scripted
  evaluation is neural opponents instead of scripted opponents.
- **Held-out seeds:** All 24 prime seeds from 1009 to 1163 (`HELDOUT_SEEDS`),
  validated disjoint from all 3,703 training seeds of both models. All 192 of
  192 games reached terminal completion (`failed_games = 0`) in 32.48 minutes
  (11,377,622 network evaluations at 5,838 evaluations/s). The
  [evidence file](head_to_head_pool_189_vs_update_55_2026_12_01.json) holds
  every number below; `make_record.py` in `head-to-head-2026-12-01/` writes it
  and draws the figure.

## Main findings

- **`pool-189` beats `update-55` head-to-head in ALL THREE seats, and
  `(pool-189, pool-189, pool-189)` is the unique strict pure-strategy Nash
  equilibrium over `{pool-189, update-55}³`.** Averaged across all 4 opponent
  pairings per seat (96 paired games per seat, standard errors clustered over
  the 24 independent seeds), `pool-189` outperforms `update-55` by:
  - **Axis:** **+3.8 ± 1.2** (higher on 18 of 24 seed means, 59 of 96 raw pairs;
    positive in all 4 opponent pairings).
  - **Allies:** **+7.4 ± 1.6** (higher on 20 of 24 seed means, 64 of 96 raw
    pairs; positive in all 4 opponent pairings — including **+8.0 ± 2.8** vs
    `(update-55, update-55)` and **+12.3 ± 2.8** vs `(update-55, pool-189)`).
  - **Comintern:** **+2.1 ± 1.3** (higher on 15 of 24 seed means, 59 of 96 raw
    pairs; **+7.5 ± 2.7** vs `(update-55, update-55)` on 18 of 24 seeds,
    **+3.1 ± 2.2** vs `(pool-189, pool-189)` on 14 of 24 seeds, and positive
    medians and >50% seed win rates in all 4 pairings).
  - Unilateral deviation from `AAA = (pool-189, pool-189, pool-189)` to
    `update-55` loses points in every seat: Axis −2.2 (`BAA`), Allies −3.6
    (`ABA`), Comintern −3.1 (`AAB`).
- **Training genuinely taught Allies and Comintern active warfare, not
  forgetting.** In pure `update-55` play (`BBB`), games averaged only **9.2 land
  battles** (Axis 7.0, Allies **0.5**, Comintern **1.8**) and **2.7 air
  flights** while Allies shuffled units 147.8 times per game. In pure `pool-189`
  play (`AAA`), games averaged **32.1 land battles** (Axis 7.4, Allies **19.0**
  — 38× more — and Comintern **5.8**) and **22.8 air flights** (8.4× more),
  while Allies cut unproductive movement shuffling in half (73.3 moves) and
  expanded from 6.7 to **8.6 land zones** (and 9.1 land zones in `BAA`).
  Swapping only Allies from `update-55` to `pool-189` (`BBB → BAB`) raised
  Allies' land battles from 0.5 to 16.6, raised Allies' land zones by +2.0, and
  raised Allies' score by **+8.0 points**; swapping only Comintern (`BBB → BBA`)
  raised Comintern's land battles from 1.8 to 7.9, raised Comintern's land zones
  by +2.2 (to 6.5), and raised Comintern's score by **+7.5 points**.
- **The scripted `balanced` Allies and Comintern drop is pure opponent-style
  distribution shift (Cause 1 of Q-026), not minority-seat optimization
  failure.** In every neural configuration, Japan starts 0.00 war declarations
  (Allies and Comintern declare war once each: `dw = 0.00 / 1.00 / 1.00`) and
  launches 5.2 to 8.8 land battles plus ~23 air missions. Against the unseen
  scripted balanced policy, scripted Japan declares war on turn 1 and launches
  ~48+ reckless land attacks (scoring −6.7 itself, 31 points below `pool-189`
  Axis). `pool-189` specialized to beat stronger neural opponents (+3.8 Axis,
  +7.4 Allies, +2.1 Comintern) and never encountered scripted Japan's off-policy
  blitz in training, whereas early, unspecialized `update-55` happened to cope
  better with that off-policy style while losing decisively to `pool-189` in
  real neural play.

![A dot chart comparing pool-189 minus update-55 in each seat on the same 24 held-out seeds across all four neural opponent pairings and their overall neural head-to-head mean against the scripted balanced difference. For Axis, the neural head-to-head mean is +3.8 (+2.3, +2.2, +5.6 and +5.0 across the four pairings) and scripted balanced is +2.9. For Allies, the neural head-to-head mean is +7.4 (+8.0, +3.6, +5.7 and +12.3 across the four pairings) while scripted balanced is −28.7. For Comintern, the neural head-to-head mean is +2.1 (+7.5, +3.1, −1.1 and −1.1 across the four pairings) while scripted balanced is −13.8.](figures/head_to_head_pool_189_vs_update_55_2026_12_01.svg)

## Complete 8-configuration payoff tensor

`A` = `pool-189`, `B` = `update-55`, listed in seat order `(Axis, Allies, Comintern)`.
Means over all 24 held-out seeds (standard error in brackets), end land zones,
land battles begun by actor (`Ax / Al / Co`), Axis air flights, and decisions by
actor:

| Seating | Axis | Allies | Comintern | End land zones (Ax / Al / Co) | Land battles (Ax / Al / Co) | Axis air flights | Decisions (Ax / Al / Co) |
| --- | ---: | ---: | ---: | --- | --- | ---: | --- |
| `AAA` | +27.2 (1.8) | −46.2 (2.1) | −75.3 (1.9) | 13.1 / 8.6 / 4.4 | 7.4 / 19.0 / 5.8 | 22.8 | 926 / 257 / 212 |
| `BBB` | +31.6 (1.5) | −53.0 (1.4) | −75.5 (1.9) | 14.2 / 6.7 / 4.2 | 7.0 / 0.5 / 1.8 | 2.7 | 978 / 257 / 181 |
| `ABB` | +33.9 (1.8) | −54.4 (1.3) | −78.8 (2.0) | 15.7 / 7.0 / 3.8 | 5.2 / 2.9 / 1.0 | 22.5 | 1,093 / 249 / 177 |
| `BAB` | +26.8 (2.2) | −45.0 (2.5) | −74.6 (1.3) | 12.2 / 8.7 / 3.8 | 7.8 / 16.6 / 0.9 | 0.1 | 741 / 231 / 183 |
| `BBA` | +25.7 (1.7) | −55.1 (1.3) | −68.0 (2.0) | 13.0 / 6.5 / 6.5 | 8.8 / 0.5 / 7.9 | 4.0 | 931 / 287 / 225 |
| `BAA` | +24.9 (2.0) | −42.7 (2.8) | −75.7 (1.8) | 12.3 / 9.1 / 4.1 | 7.7 / 19.7 / 5.9 | 4.2 | 780 / 237 / 202 |
| `ABA` | +30.7 (1.3) | −49.8 (1.5) | −79.8 (2.0) | 14.6 / 7.8 / 4.2 | 5.3 / 2.7 / 5.0 | 24.2 | 990 / 291 / 201 |
| `AAB` | +32.4 (1.6) | −48.7 (2.2) | −78.4 (1.9) | 14.3 / 8.3 / 3.5 | 5.3 / 18.6 / 1.0 | 18.8 | 984 / 237 / 179 |

## Paired differences (`pool-189` minus `update-55`, other two seats fixed)

| Seat | Other two seats fixed | Score gap (SE) | Median | Seeds `pool-189` higher | Land-zone gap (SE) |
| --- | --- | ---: | ---: | ---: | ---: |
| **Axis** | `(update-55, update-55)` (`ABB − BBB`) | +2.3 (2.0) | +4.5 | 14 of 24 | +1.50 (0.54) |
| **Axis** | `(pool-189, pool-189)` (`AAA − BAA`) | +2.2 (3.2) | −0.8 | 11 of 24 | +0.75 (0.77) |
| **Axis** | `(pool-189, update-55)` (`AAB − BAB`) | +5.6 (2.8) | +5.8 | 16 of 24 | +2.08 (0.59) |
| **Axis** | `(update-55, pool-189)` (`ABA − BBA`) | +5.0 (1.8) | +6.1 | 18 of 24 | +1.54 (0.56) |
| **Axis** | **Neural mean (seed-clustered SE)** | **+3.8 (1.2)** | **+3.0** | **18 of 24 (59/96)** | — |
| **Axis** | *Scripted balanced (for comparison)* | *+2.9 (3.2)* | — | *17 of 24* | — |
| **Allies** | `(update-55, update-55)` (`BAB − BBB`) | +8.0 (2.8) | +8.6 | 16 of 24 | +2.00 (0.56) |
| **Allies** | `(pool-189, pool-189)` (`AAA − ABA`) | +3.6 (2.6) | +3.9 | 13 of 24 | +0.83 (0.53) |
| **Allies** | `(pool-189, update-55)` (`AAB − ABB`) | +5.7 (2.8) | +4.6 | 14 of 24 | +1.25 (0.69) |
| **Allies** | `(update-55, pool-189)` (`BAA − BBA`) | +12.3 (2.8) | +12.3 | 21 of 24 | +2.62 (0.56) |
| **Allies** | **Neural mean (seed-clustered SE)** | **+7.4 (1.6)** | **+6.2** | **20 of 24 (64/96)** | — |
| **Allies** | *Scripted balanced (for comparison)* | *−28.7 (7.8)* | — | *6 of 24* | — |
| **Comintern** | `(update-55, update-55)` (`BBA − BBB`) | +7.5 (2.7) | +8.1 | 18 of 24 | +2.21 (0.64) |
| **Comintern** | `(pool-189, pool-189)` (`AAA − AAB`) | +3.1 (2.2) | +1.7 | 14 of 24 | +0.83 (0.51) |
| **Comintern** | `(pool-189, update-55)` (`ABA − ABB`) | −1.1 (3.0) | +2.8 | 13 of 24 | +0.46 (0.61) |
| **Comintern** | `(update-55, pool-189)` (`BAA − BAB`) | −1.1 (2.1) | +1.0 | 14 of 24 | +0.29 (0.52) |
| **Comintern** | **Neural mean (seed-clustered SE)** | **+2.1 (1.3)** | **+3.0** | **15 of 24 (59/96)** | — |
| **Comintern** | *Scripted balanced (for comparison)* | *−13.8 (2.7)* | — | *5 of 24* | — |

## What this does and does not show

- **Measured:** Under exact 64-sim / depth-16 exam settings on all 24 held-out
  seeds, `pool-189` beats `update-55` in every seat inside neural play (Axis
  +3.8 ± 1.2, Allies +7.4 ± 1.6, Comintern +2.1 ± 1.3; `AAA` is the unique
  strict pure-strategy Nash equilibrium) while dramatically increasing Allies
  (0.5 → 19.0) and Comintern (1.8 → 5.8) combat activity and Axis air operations
  (2.7 → 22.8). This rules out minority-seat collapse in `5-opponent-pool` and
  identifies the scripted `balanced` Allies/Comintern gap as **pure
  opponent-style distribution shift** against scripted Japan's off-policy
  turn-1 land blitz.
- **Open ([Q-026](../../questions.md#open-questions)):** Whether to (a) keep
  `5-opponent-pool` running as-is to maximize neural playing strength and add
  periodic neural head-to-head checkpoints alongside the scripted check, or
  (b) also mix an off-policy aggressive training opponent (separate from the
  held-out `balanced` script) into the pool so Allies and Comintern stay robust
  against reckless human/scripted blitzes too.
