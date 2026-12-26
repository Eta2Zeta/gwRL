# Three designs of one choice in an attack, compared by training — 24 and 25 December 2026

[Q-039](../../questions.md#answered) asks what one choice in an attack
should be. Three designs were built into a copy of the program (commit c11d365
with the changes in `code/`), and 80 small networks learned a practice problem
with them by self-play. Scripts, positions and logs are in
`studies/campaign/runs/attack-designs-2026-12-24`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](attack_designs_2026_12_24.json) holds every test.

**The practice problem** is one Combat Movement Phase of Japan. Japan orders
attacks and ends the phase, a fixed rule fights the battles to the end of the
Combat Phase, and the result is the change of the Axis's board score. The 210
positions come from 42 scripted games in which Japan gathers an army at China's
border and attacks nobody, saved in game rounds 4 to 8 (`positions.py`); none
comes from the owner's game. 160 train the networks and 50, from other games,
are held out. Orders to ships are left out. A weak attack on China loses points,
since the first attack on original Chinese land makes the unaligned warlords pick
a side. On the held-out positions the best scripted plans (`reference.py`) gain
+8.7 on average, and never attacking China gains +2.7. In 8 of the 50, called
here the positions that need a large attack, every attack by one unit loses
points and a strong one gains at least 2 more than no attack on China.

**The designs.**

- *One unit,* today's: each unit's order is one action.
- *Numbers:* "send 1", "send 2", up to all of the identical units that can go
  the same way.
- *Zone first:* "Japan attacks Beiping" is one action. The next decisions ask,
  for one group of Japan's identical units after another, how many go, from none
  to all, land units before aircraft.

In six small checks, three of them with units of the Dadao Government as well,
every attack that one design can order the other two can order too
(`complete.py`, `complete2.py`).

**The trainings.** The networks were 64 wide with 2 message layers. Each spent
600,000 simulations, 160 new ones a decision, and so had as many training
samples and training steps as the others. There were four conditions. The
networks began fresh, or they first spent 200,000 simulations on the positions
where attacking China does not pay and so learned not to attack it, as the
training run's network has. And the search rated an action it had not tried yet
as the best result so far, as the program does
([design, section 4.3](../../design/README.md#43-the-puct-score-of-an-action)),
or as the average of the decision's simulations so far, KataGo's rule without its
reduction ([Wu 2019](https://arxiv.org/abs/1902.10565), section 2).

**With one unit an action the networks do not learn the large attack; with both
other designs they do, and best with the zone first.**

![Four line charts of the mean gain on 16 held-out positions against the simulations spent on training. In each condition the zone first ends highest, numbers of identical units 0.6 to 0.8 points lower, and one unit an action far below both.](figures/attack_designs_2026_12_24.svg)

After the training, on the held-out positions: points of the board score, ± the
standard error over the networks, whose number stands in brackets.

| Condition | One unit | Numbers | Zone first |
| --- | ---: | ---: | ---: |
| **All 50 positions** | | | |
| Fresh; untried rated as the best | 4.4 ± 0.2 (3) after 1.2 million | 6.0 ± 0.2 (3) | 6.7 ± 0.4 (6) |
| First held back; untried rated as the best | 3.3 ± 0.3 (3) | 6.0 ± 0.1 (6) | 7.2 ± 0.3 (6) |
| Fresh; untried rated as the average | 4.3 ± 0.4 (2) | 7.0 ± 0.1 (6) | 7.5 ± 0.3 (6) |
| First held back; untried rated as the average | not trained | 7.3 ± 0.1 (4) | 7.5 ± 0.3 (4) |
| **The 8 that need a large attack,** best scripted plans +10.3 | | | |
| Fresh; untried rated as the best | 3.6 ± 0.5 | 5.8 ± 0.4 | 8.0 ± 0.4 |
| First held back; untried rated as the best | 2.4 ± 0.2 | 5.6 ± 0.2 | 8.2 ± 0.4 |
| Fresh; untried rated as the average | 2.6 ± 0.2 | 6.0 ± 0.2 | 8.6 ± 0.5 |
| First held back; untried rated as the average | not trained | 6.2 ± 0.2 | 7.6 ± 0.2 |

- **Zone first against numbers,** over the four conditions: +0.7 ± 0.2 on all 50
  positions and +2.2 ± 0.2 on the 8. There its largest attack had 11.4 units on
  average, against 7.5, and it attacked 1.7 Chinese zones, against 1.1.
- **Part of that lead is search.** The zone first takes about 11 decisions a
  turn, numbers 3 to 4, each with the same simulations. With about as many
  simulations for the whole turn they are level on the 50 (+0.3 ± 0.2 with 480 a
  decision for numbers, −0.4 ± 0.3 with 56 for the zone first); on the 8 the zone
  first stays ahead (+1.8 ± 0.2 and +0.6 ± 0.4).
- **Where the Dadao Government can attack the same zone,** in 16 of the 50, they
  are level (0.0 ± 0.3). My first version of the zone first asked its units
  before Japan's, and since only one of the two may attack a zone in a turn
  ([RCL-024](../../../game_content/rules/clarifications.md#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller)),
  one of them sent shut Japan's army out. That version led numbers by only
  0.2 ± 0.3 on the 50 (parts 1 to 5); the table shows the corrected one (part 6).
- **Lists and cost.** At the first decision there are 34 legal actions with the
  zone first, 87 with numbers and 88 with one unit; a training took 54% to 92%
  of the CPU time of one with numbers.
- **Rating an untried action as the average** added +1.0 ± 0.3 and +1.2 ± 0.1 to
  numbers, and +0.8 ± 0.5 and +0.2 ± 0.4 to the zone first, on the 50.
- **A network trained with one unit an action can go on with the zone first.**
  Three such networks, at +4.0 on the 16 positions of the chart after 1.2 million
  simulations, played them at +5.6 at once with the zone first, and after 600,000
  simulations more gained +7.9 ± 0.1 on the 50, the best of all.

**Asking for one group after another, or offering every group at once.** The zone
first above asks how many of one group go, from none to all, and then of the
next. In another form each decision after the zone offers 1 up to all of every
group that can still go, or no more; it needs about half as many decisions.
Twelve more networks learned it (part 7), six fresh and six first held back, with
untried actions rated as the best. They ended at 6.4 ± 0.2 and 6.7 ± 0.3 on the
50 positions and at 6.2 ± 0.4 and 6.5 ± 0.7 on the 8. With as many simulations
for the whole turn as the form above, 280 a decision, it was level on the 50
(−0.2 ± 0.3 over both conditions) and 1.4 ± 0.5 behind on the 8, where its largest
attack had 7.6 units on average, against 12.5. So the program asks group by group.

**What it does not show.** The problem is one phase scored by the board, with
small networks and no ships, and its search saw how the battles ended, which a
search of the campaign seldom reaches. In the campaign the network's values reject a war
with China even after it is won
([24 December](several_units_2026_12_24.md)), so the design alone need not end
the plateau.
