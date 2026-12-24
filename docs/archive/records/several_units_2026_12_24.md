# One action that sends several units, in whole games — 24 December 2026

The owner's idea of 23 December, that one action can send several identical
units ([Q-039](../../questions.md#open-questions)), had been tested at single
decisions only
([record](training_plateau_2026_12_23.md#one-action-for-each-unit)). On 24
December it was built into a copy of the program, and the newest network of the
training run at 256×16 (`generation-000336.pt` of `6-air-landing-fix`) played
whole games against itself with it, without any training. Scripts, games and the
change (`several_units.diff`, on top of the copy of 23 December) are in
`studies/campaign/runs/several-units-2026-12-24`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](several_units_2026_12_24.json) holds the numbers.

**The change.** In every search the m legal actions that move one of m identical
land units the same way became "send 1", "send 2", up to "send m", which shared
those actions' prior equally. The game played the chosen number as single moves,
each checked by the engine. With the change off, the search at the Beiping state
of 23 December gave the same output as before. With it on, that search gave
Beiping 664 of 800 simulations and 66 of 150, and chose to send 9 infantry; in
four games of random play the real game reached the state that the search had
stored at all 4,158 decisions that could be compared (`check_games.py`).

**It makes bigger attacks, not more land.** All three alliances with the change
or all without, 150 simulations a decision as in self-play's ordinary searches,
no exploration noise (`run_several.py`, `compare.py`):

| | Normal start, without | with | Owner's game round 4, without | with |
| --- | ---: | ---: | ---: | ---: |
| Games | 24 | 24 | 8 | 8 |
| Japan's attacks over land into China | 13 | 15 | 2 | 7 |
| Games with one | 6 | 11 | 1 | 4 |
| Most units in one | 3 | 6 | 3 | 11 |
| The Axis's land zones at the end | 13.5 | 13.4 | 13.9 | 13.8 |
| The Axis's final score | +28.0 | +28.2 | +31.5 | +27.3 |

Of the attacks into China, 9 of 22 had four units or more with the change and
none of 15 without it (Fisher's exact test, p = 0.005); that more games had one,
15 of 32 against 7, could still be chance (p = 0.06). Seed by seed the change
moved the Axis's final score by +0.2 ± 2.4 points from the normal start and by
−4.2 ± 2.2 from the owner's position. With only the Axis so set, 7 games from
the owner's position gave the same picture: an attack into China in 4 of them,
up to 6 units, 13.6 land zones and +26.3 ± 2.4.

**The network's values reject the war, even won.** One forward pass at each state
of Japan's Player Turn of game round 4 in the owner's game (`strike.py`):

| State | Board's score for the Axis | Network's value for the Axis |
| --- | ---: | ---: |
| before the first attack order | +20.8 | +23.7 |
| the landings ordered, before the first infantry into Beiping | +20.8 | +4.6 |
| all attacks ordered | +20.8 | +9.6 |
| all five battles won | +47.4 | +16.5 |
| the end of the Combat Phase, five warlord zones having joined the KMT | +39.2 | +13.4 |
| the start of Japan's next Player Turn | +40.2 | +17.1 |

Games of the same network from the start of that Player Turn ended at
+31.5 ± 1.2, and from the start of the next one at +42.4 ± 4.0
([23 December](training_plateau_2026_12_23.md)). So the strike is worth about 11
points even with the network playing on, and the network predicts that it costs
about 10. A search that saw all five victories would still prefer not to attack.
The Beiping state of 23 December is the second row, where the war had already
been ordered; before the first order, the search with the change chose no attack
on China (`round4.py`).

**The board's score alone is no substitute.** With every value of the Axis's
searches taken from the board (`run_board.py`), Japan attacked twice over land in
8 games from the owner's position and ended with 11.3 land zones and
+23.3 ± 1.0, and with the change as well with 11.4 and +23.6 ± 0.9. The board's
score changes only when a battle is won, and the simulations stop earlier.

**How many attacks there are** (`count_designs.py`, the owner's game). At Japan's
first Combat Movement decision of game round 4, 96 of the 190 legal actions each
sent one unit into one of 9 land zones; the 26 units that could attack Beiping,
in 10 groups of identical units, make up to 63,359 different attacks. Just
before the first infantry into Beiping it was 48 of 75 actions, 17 units and up
to 599 attacks.
Lists that offered the zone first would hold 103 and 36 actions.

**What this shows and does not.** The change does what it is for: self-play can
now choose, and so try, a coordinated attack. Whether the search chooses a good
one rests on the network's values, which learned from games without a successful
invasion. Not shown: what training with the change would do, and so whether this
design is the best one.
