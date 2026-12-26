# What keeps Japan from conquering China — 25 December 2026

Since 25 December an attack by many units is one order
([Q-039](../../questions.md#answered)). Three measurements look for what else
keeps self-play's Japan from conquering China: what the best attack changes at
once, what the newest network makes of an army at the border, and how its games
go from a start that has one. Scripts and data are in the folders
`army-at-the-border` and `other-starts` of
`studies/campaign/runs/land-zone-first-2026-12-25`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](attacks_on_china_2026_12_25.json) holds every position and game.

## The first attack on Chinese land costs points at once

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

| Zones of unaligned warlords | The best plan is an attack by | Phases | Mean change | Phases in which it gains more than 0.5 |
| --- | --- | ---: | ---: | ---: |
| 5 or more | Japan | 144 | −14.0 | 0 |
| 5 or more | the Dadao Government alone | 13 | +1.6 | 9 |
| 1 to 4 | Japan | 9 | −3.4 | 1 |
| 1 to 4 | the Dadao Government alone | 3 | +1.3 | 3 |
| none | Japan | 42 | +5.3 | 37 |

- **Why it costs.** Japan's first attack on Chinese land counts as war on all of
  China, and at the end of the Combat Phase every unaligned warlord joins the
  KMT, the CCP or the Dadao Government (rulebook 4.9, page 30). With five or more
  of their zones left, Japan's best attack costs 21.1 points on average in game
  round 1 and still 11.3 in game round 4. In one game four land units attacked
  Beiping in game round 2 and lost, nine warlord zones went to the KMT and the
  CCP, and the Axis's board score fell from 26.8 to 6.3 (`price.py`). An attack
  by the Dadao Government sends only the warlord it attacks to the KMT (same
  page).
- **The owner paid it too.** The best attack in the owner's game would have
  changed the score by −23.3, −15.4, −12.8 and −6.2 in game rounds 1 to 4; the
  owner struck in game round 4. From then on no warlord was unaligned, and the
  best attacks of game rounds 5 to 9 gained 14.7, 11.9, 5.6, 11.0 and 2.2.
- **Self-play began its wars at the worst moment.** The Axis's first attack on
  Chinese land came in game round 1 in 8 of the 37 games, and in only 4 of the
  126 later turns of Japan that no such attack had preceded (`wars.py`). Self-play
  draws the action from the visit shares in game round 1 only and plays the most
  visited one from then on
  ([design, section 4.5](../../design/README.md#45-after-the-simulations-visit-shares-and-the-move-played)).

## The army is not at the border, and the network sees no use in one there

In the same 216 phases on average 3.2 land units could attack any one Chinese
zone, and never more than 9; in the owner's game 3, 13, 17 and 19 in game rounds
1 to 4. The size of the army is not the difference: Japan had 15 land units on
average, the owner's Japan 16 to 22. Gathering takes more than one phase: when
all who could had first moved to one zone, the best attack by land units had 5.1
of them instead of 2.9, and it gained in 47 of 196 phases instead of 34
(`reference.py`).

In 139 states of the newest network's 24 games with the new orders
([record](land_zone_first_2026_12_25.md)), the start of Japan's Combat Movement in
game rounds 1 to 6, units were set down in Rehe, Japan's zone next to Beiping, and
the network was asked again for the Axis's final score (`worth_of_a_unit.py`):

| Set down in Rehe | Change of the predicted final score |
| --- | ---: |
| one of Japan's land units from elsewhere | +0.08 ± 0.03 |
| all of them, 6.5 on average | −0.64 ± 0.09 |
| 1 new Infantry | +0.30 ± 0.03 |
| 20 new Infantry | +0.74 ± 0.07 |

Twenty Infantry cost 60 IPP and so count 3 points in the final score by
themselves ([design, section 2.4](../../design/README.md#24-the-final-score)). The
network gives them less than that, and nothing for what they could conquer. So no
move toward the border looks better than another, and the search has nothing to
follow.

## Games that start with a larger army at the border

The newest network played all three seats in 32 games from the campaign's start
with 10 or 20 more Japanese Infantry in Rehe, with the new orders and the settings
of the 24 held-out games, which are the first row (`play_from.py`, `predicted.py`):

| More Infantry | Games | The Axis's final score, predicted at the start | The Axis's final score | Its land zones | Most land units in one attack on China |
| --- | ---: | ---: | ---: | ---: | ---: |
| none | 24 | +25.2 | +25.0 ± 2.3 | 13.6 ± 0.4 | 3 |
| 10 | 16 | +25.0 | +30.4 ± 3.1 | 13.9 ± 0.5 | 7 |
| 20 | 16 | +25.0 | +35.6 ± 1.9 | 15.8 ± 0.5 | 22 |

- **The network does not see the larger army.** It predicts the same final score
  with 20 more Infantry as without, and the games end 10.6 ± 3.0 points better.
- **With the army there, it can send it.** In 4 of the 16 games with 20 more
  Infantry Japan attacked Suiyuan with 16 to 22 land units in game round 1.
- **It does not win such a war yet.** A war on China begun in game round 1 ended
  at +11.7 ± 3.0 without the additional Infantry (7 games) and at +33.9 ± 2.3 with
  20 (7 games); games without an attack on China ended at +30.3 ± 1.9 (10 games)
  and +40.4 ± 2.2 (4 games).

**From the owner's positions the new orders change nothing measurable.** Eight
games each went on from the start of game rounds 4, 5, 6 and 8 of the owner's
game, with the same dice as on [23 December](training_plateau_2026_12_23.md), when
each unit's order was an action. They ended with 13.8, 16.1, 17.5 and 24.0 land
zones, against 13.9, 16.8, 18.6 and 23.9 then; the owner's Japan ended with 31. The
network predicted +28.5, +17.1, +23.2 and +32.6 for the Axis at these four starts,
and the games ended at +26.0, +39.8, +53.7 and +87.1.

**What this means for training.** Only games with an army at the border can teach
the values what one is worth. Self-play holds hardly any, because the values see no
use in gathering one. A share of games that start with a larger army there would
break that circle ([Q-038](../../questions.md#open-questions)).

**What it does not show.** The attack plans of the first section are a script's, not
the best there are, and the enemies' answer in their own turns is not counted. The
network of the games had learned from hardly any conquest.
