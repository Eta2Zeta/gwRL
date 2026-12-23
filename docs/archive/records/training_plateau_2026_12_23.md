# Why the training run at 256×16 stopped improving — 23 December 2026

The owner paused the training run at 256×16 on 19 December, after 1,028
opponent-pool network updates and 20,560 games ([list of runs](../runs.md),
part `6-air-landing-fix`), because it no longer improved the agents, and asked
on 23 December what was going on. This record reads the run's logs, asks its
newest exported network (`generation-000336.pt`, 1,010 opponent-pool network
updates) about the
[owner's game of 2 to 8 December](owner_game_axis_2026_12_08.md), and plays
games of that network, on the Mac's GPU, from the owner's positions and with
part of each value taken from the board. Scripts, results and the diagnostic
changes to the code (`code.diff` against commit `e09d6d9`) are in
`studies/campaign/runs/training-plateau-2026-12-23`
([list of runs](../runs.md#measurements-and-checks)); the
[evidence file](training_plateau_2026_12_23.json) holds the numbers.

- **The self-play has kept to one regime.** In every block of about 48 network
  updates since the opponent pool began, Japan ended the self-play games with
  13.2 to 14.2 land zones on average, against 11 at the start. In mixed games
  of the last 120 network updates, the live network scored between −2.3 ± 1.6
  and +2.9 ± 1.6 points against frozen networks from the 477th opponent-pool
  network update on, in the same seat: no measurable gain. A gain at the pace
  of the earlier ones, one to two points over these games (inferred from the
  [head-to-head of 1 December](head_to_head_pool_189_vs_update_55_2026_12_01.md)),
  could hide in those errors.
- **The network's values cannot read a conquest.** At the last Player Turn of
  the owner's game, when Japan held all 31 land zones, the board gave the Axis
  +111; the network the owner played predicted +45, the newest one +38.

![A line chart of the Axis's score at the start of each Player Turn of the owner's game, game rounds 1 to 11. The board gives +29 at the start, +21 at the start of Japan's Player Turn of game round 4, and rises to +111 at the last Player Turn. The network the owner played stays between +20 and +45 and ends at +45; the newest network stays between +17 and +47 and ends at +38.](figures/training_plateau_2026_12_23_values.svg)

- **Given the owner's army, the network keeps it and takes little.** From the
  start of Japan's Player Turn in the owner's game, with new dice, all three
  alliances the newest network, 150 simulations a decision, eight games from
  each start:

| Japan's Player Turn of | Land zones there | Board's score for the Axis there | The Axis's final score | Land zones at the end |
| --- | ---: | ---: | ---: | ---: |
| game round 4, before the first attack | 11 | +20.8 | +31.5 ± 1.2 | 13.9 |
| game round 5 | 16 | +40.2 | +42.4 ± 4.0 | 16.8 |
| game round 6 | 18 | +59.0 | +58.4 ± 4.5 | 18.6 |
| game round 8 | 22 | +74.0 | +84.4 ± 3.9 | 23.9 |
| the owner, from game round 4 | 11 | +20.8 | +110.95 | 31 |

  In the last three game rounds of these games the final score moved by 1.03
  points for each point the board's score moved, and the search's own values
  by 0.25: with the board at +54.5 on average and the games ending at +55.7,
  the searches put the Axis at +34.7.
- **At the owner's position the network never takes the first step.** Just
  before the owner's first move into Beiping in game round 4, the network gave
  the 15 possible attacks on Beiping 0.017 of its probability in all; its
  800-simulation search visited each once, stopped right after the move,
  before any battle, rated it +4.2 against +7.4 for its best action, and never
  came back. A second search, from the state with one infantry already sent,
  gave the other Beiping attacks 450 of its 800 visits and rated the position
  higher, +7.1 against +6.3 (`looks.txt`): their priors were higher there,
  0.235 in all, and so were the network's values, +4.2 with one infantry in
  Beiping and +5.9 to +6.5 with a second unit. No visit of either search
  reached a battle; all stopped in the same Combat Movement Phase, after at
  most 8 actions (`two_searches.txt`). Random rollouts of the Combat Phase, no side
  retreating, took Beiping with that one infantry in 18 of 60 and with the
  owner's five in 54 of 60.
- **The noise that should push the search past that first look does not.** With
  the run's exploration noise (Dirichlet, alpha 0.3), one Beiping attack got
  more than one visit in 1 of 6 searches; with KataGo's rule, alpha 10.83
  divided by the number of legal actions
  ([Wu 2019](https://arxiv.org/abs/1902.10565), section 2), 0.144 there, in 5
  of 6, 8 to 12 visits on one attack. That does not make the attack the best
  action either: its average result was then +5.50 to +5.65, against +7.35 to
  +7.37 for the best, and again no visit reached a battle.
- **In the network's usual games its values follow land, but late in a game
  they are worse than the board.** On 24 held-out seeds, all seats the newest
  network, 64 simulations a decision, the board's score explained 96% of the
  variance of the Axis's final score at the decisions of game round 11, and
  the search's values 76%; in game rounds 9 to 11, 81% and 62%.
- **Counting the board in the values is not enough by itself.** With half of
  every value taken from the board's score, on the same 24 seeds, the Axis
  scored −0.3 ± 1.0 points when only Japan's values were so and −3.1 ± 2.1 when
  all three alliances' were, against the newest network everywhere, with no
  more land attacks. From the owner's positions of game rounds 4 and 6, same
  dice, it scored −7.0 ± 3.9 and −1.5 ± 8.0. At the Beiping decision each attack
  still got one visit.

**What this shows and does not.** The self-play holds no invasion, the
network's policy is against attacking, and its search and values confirm it:
more of the same training adds nothing about invasions. Not shown: which fix
works. The three that act on the three links are exploration that gives an
attack more visits, which alone left it below the best action here, the owner's
game as a teacher of the policy, and values that count the board ([Q-033 and Q-038](../../questions.md#open-questions)).
