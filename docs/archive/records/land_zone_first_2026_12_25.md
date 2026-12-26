# An attack on a land zone as one order, in whole games — 25 December 2026

In training an attack on a land zone is one order in parts since 25 December: the
zone first, then how many units of each group go
([Q-039](../../questions.md#answered)). This record compares the program with
that order (commit `b432758`, *new* below) with the one before it (commit
`1652984`, *old*), in which every unit's attack was an action of its own. The
games are whole games, and nothing was trained. Scripts, games and the converted
network are in `studies/campaign/runs/land-zone-first-2026-12-25`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](land_zone_first_2026_12_25.json) holds the numbers.

**The newest network carries over unchanged.** `convert_network.py` gave the
newest export of the training run at 256×16 (`generation-000336.pt` of
`6-air-landing-fix`) the new program's input: every feature that both programs
have keeps its embedding, and the 64 new ones start at zero. On 644 states of 12
games the three values were the same to the last digit, and so were the action
probabilities at the 558 states with the same legal actions in both programs
(`same_outputs.py`). At the other 86 an attack on a land zone could be ordered.
One input had to be left out of the comparison: the new program no longer keeps
the mark `amphibious_transport`, which no rule read. It had moved a value by 0.6
points on average and by 6.9 at most.

**Against itself, the network attacks China in more games, with no more units.**
It played all three alliances on the 24 held-out seeds, with 150 simulations a
decision as in self-play's ordinary searches and no exploration noise
(`games.py`, `count.py`):

| | Old | New |
| --- | ---: | ---: |
| Games finished | 24 of 24 | 24 of 24 |
| Attacks by Japan or the Dadao Government on any land zone, a game | 5.0 ± 0.5 | 10.6 ± 0.9 |
| Their attacks over land on zones in China, all games | 15 | 32 |
| Games with one | 7 | 14 |
| Land units in one, mean and most | 1.8, 3 | 1.9, 3 |
| The Axis's land zones at the end | 13.7 ± 0.3 | 13.6 ± 0.4 |
| The Axis's final score | +27.4 ± 2.1 | +25.0 ± 2.3 |
| The Allies' final score | −48.1 ± 2.0 | −38.0 ± 2.6 |
| The Comintern's final score | −77.8 ± 2.4 | −86.1 ± 2.2 |

That more games had an attack on China could still be chance (Fisher's exact
test, p = 0.08). Seed by seed the Axis's score did not move measurably
(−2.4 ± 3.2), the Allies gained 10.1 ± 3.6 points and the Comintern lost
8.3 ± 3.4.

**Few of Japan's land units stand where they can attack China.** The table counts
the land units of Japan and the Dadao Government at the start of Japan's Combat
Movement in the new program's games, 24 Player Turns in each game round, and
those of them that could attack at least one zone held by the KMT, the CCP or a
warlord:

| Game round | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Land units | 16.0 | 15.4 | 16.8 | 17.6 | 17.5 | 17.6 | 17.8 | 18.0 | 18.5 | 19.1 | 19.7 |
| Able to attack | 3.0 | 1.7 | 3.3 | 3.2 | 4.0 | 3.9 | 3.7 | 3.7 | 3.5 | 3.5 | 3.6 |
| Most in one turn | 3 | 5 | 10 | 8 | 8 | 8 | 9 | 9 | 10 | 10 | 8 |

In the owner's game 19 of Japan's 22 land units, and 7 aircraft, could attack
Beiping in game round 4 (`army-at-the-border/army_owner.json`). The network's 38
orders on zones in China that asked about land units asked about 2.8 on average
and sent 1.6. So the next obstacle is to gather the army at the border, which
Noncombat Movement does in single moves.

**What an attack costs in decisions.** All nations together attacked 22.0 ± 1.0
land zones a game in the old program, with one decision for each of the 53 units
sent, and 29.7 ± 1.5 in the new one, with 30 choices of a zone and 88 numbers for
62 units; 41 of the numbers were none. The decisions with more than one legal
action, the ones that are searched, rose from 1,144 to 1,207 a game (seed by seed
+63 ± 79), from 26.0 to 27.4 a Player Turn. The speed of self-play was not
measured, because other programs were using the computer: the first night of
training will show it.

**The scripted policies are other opponents now.** Their version
`campaign-active-baseline-v3` orders attacks by zone and number, so aircraft that
used to attack alone now go with the army: 11.1 attacks a game had both, and none
had before. The balanced policy in all three seats on the same 24 seeds
(`scripted.py`):

| | Old | New | New less old, seed by seed |
| --- | ---: | ---: | ---: |
| The Axis's final score | −6.7 ± 4.7 | +20.5 ± 6.5 | +27.2 ± 8.1 |
| The Allies' final score | −2.2 ± 6.1 | −24.6 ± 7.0 | −22.4 ± 9.1 |
| The Comintern's final score | −91.0 ± 3.0 | −97.0 ± 1.7 | −6.0 ± 2.5 |
| The Axis's land zones at the end | 8.9 ± 0.7 | 12.8 ± 1.0 | +3.9 ± 1.3 |
| Japan's attacks on a land zone a game | 31.9 ± 1.6 | 22.5 ± 0.9 | |
| Land battles begun a game, all nations | 90.6 ± 2.9 | 76.8 ± 2.5 | |

So results against the scripted policies from before and after this change cannot
be compared. Attacking no longer loses to doing nothing either: an Axis that ends
every phase at once scored +11.5 ± 1.5 against the other two scripted alliances
in the old program, 18.2 ± 4.6 more than the attacking scripted Axis, and
+10.3 ± 2.6 in the new one, 10.2 ± 7.5 less.

**What this shows and does not.** Whole games end with the new order, and a
network trained with single orders plays on with it. It attacks more often, but
not with more units: few stand at the border, and its values still reject a war
with China ([24 December](several_units_2026_12_24.md)). Not shown is what
training with the new order does.
