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

## Is the network's setup the cause?

The owner asked how we know that the network is not set up wrongly. So copies
of the newest network trained on the GPU (Adam, learning rate 0.0003, 128
samples a training step) and were rated on states they had not trained on
(`setup_games.py`, `setup_train.py`, logs `setup_*.log`). They trained on 74
new games of that network at 16 simulations a decision, 29,423 samples: 24 from
the opening and 10 from the owner's position at each of game rounds 4 to 8.

| Rated on | Before | After | Real |
| --- | ---: | ---: | ---: |
| 12 games from the owner's game rounds 9 to 11: mean predicted score of the Axis | +43.7 | +96.5 | +105.4 |
| the same: root mean square miss | 62.1 | 12.2 | |
| 6 games from the opening: root mean square miss | 6.3 | 8.3 | |
| the owner's own game, last Player Turn | +38 | +88 | +110.95 |
| the 15 attacks on Beiping, total prior, trained also on the owner's 690 decisions, 200 training steps | 0.017 | 0.93 | |
| the same, without the owner's 106 decisions of game round 4 | 0.017 | 0.002 | |

The first four rows are after 800 training steps; 50 already gave +85.2 and a
miss of 22.2. Each copy was trained once.

- **The network as built can learn both things it misses.** What it lacked is
  games that hold them. In the 20,560 games since 29 November the Axis's final
  score was at most +88.8, and at most +49.3 in 99% of them, and Japan ended
  with at most 25 land zones.
- **Not excluded: that the setup costs accuracy.** At the owner's last Player
  Turn the trained copy still misses by 23 points, and with 8 of the 12 late
  games in its training by 26.
- **One game teaches its own positions, not the plan.** The owner's 584
  decisions of the other game rounds did not make the attack on Beiping
  likelier. In 7 of them, in game rounds 1 to 3, the attack was legal and the
  owner waited, but they are not the reason. A repeat with 24 new games and two
  random orders of the samples (`few_games.py`, `few_train.py`) gave the 15
  attacks 0.002 and 0.007 without those 7, 0.002 and 0.003 with them, and 0.004
  twice without any decision of the owner. Only sending a second infantry after
  the first became likelier, from 0.23 to between 0.36 and 0.64.

## One action for each unit

The owner asked whether an attack's units, sent infantry first or fighter
first, should be one choice. Measured with the newest network, without any
training (`one_action_per_unit.txt`, `merged_*.log`, `attacks.jsonl`).

- **The search stores each order as its own state.** After the owner's five
  infantry and then a fighter into Beiping, or the fighter first, the network's
  prediction (+7.78) and the legal actions are the same, but the planning key is
  not: a battle lists its attackers in the order they joined.
- **Most states of a search can be copies.** The search after the first infantry
  held 874 states, 344 of them different for the game. Units that differ only in
  their names make most of the copies: merging orders alone leaves 859. The
  search before it held 880, 704 of them different.
- **One infantry alone looks worse than none, the group better:**

| Infantry sent into Beiping | 0 | 1 | 2 | 3 | 4 | 5 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Predicted final score of the Axis | +4.60 | +4.18 | +6.51 | +7.61 | +8.12 | +8.50 |

- **With an action that sends several infantry, the search attacks.** `merged.py`
  writes the search out in Python. One action for each unit gave Beiping 15 of
  800 simulations. Offering "send 1, 2, ... of them" in place of the copies gave
  it 673 in each of three random orders, and the search chose to send 9 infantry
  (4 of the 13 carry a mark left by an old sea voyage and formed a second group).
  Merging the copies without a number gave it 4. At this state the owner had
  already ordered the landings that begin the war; before the first of them the
  search with numbers does not attack China
  ([24 December](several_units_2026_12_24.md)).
- **It acts only where the network already rates the group higher.** At the start
  of each of the owner's 19 land attacks, the search with numbers chose that
  attack 3 times (Beiping and Suiyuan in game round 4, Ulyassutai in 10), the
  present one never. In 10 of the other 16 the network rates the owner's whole
  group below no attack at all.

- **Self-play almost never attacks China.** In the 24 games of the newest network
  against itself on the held-out seeds, Japan made 83 attacks over land with 1 to
  5 units, 77 of them outside China proper, most in Mongolia, where one unit can
  be enough. The 6 into China had at most 3 units; the owner made 13 such attacks
  in one game, with up to 10. The network's priors for five units sent into
  Beiping one after the other, 0.017, 0.235, 0.091, 0.062 and 0.041, multiply to
  9 in 10 million.

In whole games, played on 24 December, the attacks were bigger but Japan ended
with no more land ([record](several_units_2026_12_24.md)). The question is
[Q-039](../../questions.md#open-questions).
