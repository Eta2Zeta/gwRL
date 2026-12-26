# What Japan's best attack on China changes at once — 25 December 2026

Since 25 December an attack by many units is one order
([Q-039](../../questions.md#answered)). Would such an attack raise the board's
score in the turn it is made, in the positions that self-play reaches? Scripts
and data are in
`studies/campaign/runs/land-zone-first-2026-12-25/army-at-the-border`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](attacks_on_china_2026_12_25.json) holds every phase.

**The positions** are Japan's 216 Combat Movement Phases in 37 unfinished
self-play games of the training run at 256×16: 17 of its newest networks, from
19 December, and 20 from 3 December. In 211 an attack on China was in reach. The
owner's game of 2 to 8 December is set beside them.

**The attacks.** In each phase a script tried, for every Chinese zone, all land
units of Japan or of the Dadao Government that could go there, with and without
the aircraft, and then two zones at a time. Ships stayed out. A fixed rule fought
the battles to the end of the Combat Phase, 24 times for each plan and 48 times
more for the best one (`cm_positions.py`). The table gives the change of the
Axis's board score by the best plan; without an attack it is 0.

| Free warlord zones | The best plan is an attack by | Phases | Mean change | Phases in which it gains more than 0.5 |
| --- | --- | ---: | ---: | ---: |
| 5 or more | Japan | 144 | −14.0 | 0 |
| 5 or more | the Dadao Government alone | 13 | +1.6 | 9 |
| 1 to 4 | Japan | 9 | −3.4 | 1 |
| 1 to 4 | the Dadao Government alone | 3 | +1.3 | 3 |
| none | Japan | 42 | +5.3 | 37 |

- **Japan's first attack on Chinese land has a price.** It counts as war on all
  of China, and at the end of the Combat Phase every free warlord joins the KMT,
  the CCP or the Dadao Government (rulebook 4.9, page 30). With five or more
  warlord zones free, Japan's best attack costs 21.1 points on average in game
  round 1 and still 11.3 in game round 4. In one game four land units attacked
  Beiping in game round 2 and lost, nine warlord zones went to the KMT and the
  CCP, and the Axis's board score fell from 26.8 to 6.3 (`price.py`). An attack
  by the Dadao Government sends only the warlord it attacks to the KMT (same
  page).
- **The owner paid it too.** The best attack in the owner's game would have
  changed the score by −23.3, −15.4, −12.8 and −6.2 in game rounds 1 to 4; the
  owner struck in game round 4. From then on no warlord was free, and the best
  attacks of game rounds 5 to 9 gained 14.7, 11.9, 5.6, 11.0 and 2.2.
- **Self-play begins its wars at the worst moment.** The Axis's first attack on
  Chinese land came in game round 1 in 8 of the 37 games, and in only 4 of the
  126 later turns of Japan that no such attack had preceded (`wars.py`). Self-play
  draws the action from the visit shares in game round 1 only and plays the most
  visited one from then on
  ([design, section 4.5](../../design/README.md#45-after-the-simulations-visit-shares-and-the-move-played)).
- **The army is seldom at the border.** On average 3.2 land units could attack
  any one Chinese zone, and never more than 9; in the owner's game 3, 13, 17 and
  19 in game rounds 1 to 4. One phase of gathering changes little: when all who
  could had first moved to one zone, the best attack by land units had 5.1 of them
  instead of 2.9, and it gained in 47 of 196 phases instead of 34
  (`reference.py`).
- **Most gains were left.** In the 50 phases with something to gain, self-play
  attacked China over land in 9, with at most 4 units against one zone. Every
  unit's order was an action of its own then.

**What this means for training.** The war that opens China pays only over the
following game rounds, so the network's values have to foresee it, and self-play
has to hold such wars, begun when the army is ready
([Q-038](../../questions.md#open-questions)).

**What it does not show.** The plans are a script's, not the best there are; the
enemies' answer in their own turns is not counted.
