# The owner's first game as the Axis, against a network — 2 to 8 December 2026

From 2 December 2026 at 17:29 to 8 December at 17:49 the owner played a whole
eleven-round game of the campaign as the Axis, Japan, on the play page
([Play a network](../../../web/campaign_viewer/play.md)), on seed 1162807568.
The network of the model export `generation-000288.pt` of the training run at
256×16, written after the 288th network update of its part `5-opponent-pool`,
333 opponent-pool network updates past update 55
([list of runs](../runs.md#training-runs)), played the Allies and the Comintern
with the play server's settings: 150 simulations a decision, no exploration
noise, the most visited action, one CPU thread
([section 9.5 of the design document](../../design/README.md#95-playing-a-network-yourself)).
On 8 December the owner asked for an analysis of the game: "I think you should
get an idea of how a japan is supposed to play here". The game is saved in
`studies/campaign/runs/human-games/2026-12-02-172900-axis-seed-1162807568`;
the scripts that read it, and a game the same network played against itself on
the same seed, are in `studies/campaign/runs/owner-game-analysis-2026-12-08`
([list of runs](../runs.md#measurements-and-checks)). The
[evidence file](owner_game_axis_2026_12_08.json) holds every number below;
`make_record.py` in that folder writes it and draws the figures.

- **The owner took every land zone on the map.** The final scores were +110.95
  for the Axis, −111.15 for the Allies and −110.95 for the Comintern. Japan
  ended with all 31 land zones, an income of 39 IPP and a wealth of 111.05; the
  KMT held no land after Japan's Player Turn of game round 9, and Mongolia none
  after game round 11. The wealth at the start gives the Axis +29.1
  ([section 2.4](../../design/README.md#24-the-final-score)). In the 960
  self-play games of the 48 network updates up to the one that wrote the
  owner's opponent, the network's Axis scored +25.7 on average and ended with
  13.5 land zones ([record](training_256x16_pool_573_2026_12_04.md)), and
  networks of the same run scored +23.3 and +27.2 as the Axis against the
  scripted balanced policy after 285 and 634 opponent-pool network updates
  ([after 285](training_256x16_pool_285_2026_12_02.md),
  [after 634](training_256x16_pool_634_2026_12_05.md)).
- **Three game rounds of preparation, then attacks in every game round.** In
  game rounds 1 to 3 Japan attacked nothing. It spent all its income, 15 IPP a
  game round, on 2 Marines, 1 Infantry and 2 upgrades of Militia to Infantry,
  gathered 19 land units in Rehe on the borders of Beiping and Suiyuan, and
  brought its fleet, both its carriers and its transports to the sea zones off
  China's coast. In game round 4 it began five land battles in one Player
  Turn, two from Rehe and three landings from the sea, two of them after shore
  bombardment, with carrier and land-based aircraft, and won all five. After
  that it attacked in every game round until no enemy land was left.
- **Japan won every battle it began, at little cost.** It began 23 land battles
  and took the zone in all 23, 20 of them with aircraft. In all the battles it
  fought it lost 19 units (14 Infantry, 4 Marines, 1 Cavalry) and its enemies
  67.
- **The network did not defend China.** The KMT bought nothing but Cavalry in
  game rounds 1 to 4, moved its Infantry back and forth between its zones, began
  no battle before game round 5, and took back only two zones, both of which
  Japan had left empty. While Japan invaded, the CCP attacked the KMT twice.
- **The first invasion left the KMT weak.** When Japan first attacked original
  Chinese land, in game round 4, the CCP had already won over the warlords of
  Beiping, Hopeh and Suiyuan, and Japan took the Guangxi Clique's Kwangtung and
  Hainan in the same Combat Phase, so only the five western warlords joined the
  KMT. Its land stayed worth 5 IPP, below the 13 that make it a major power, and
  it stayed a minor power to the end.
- **The network does not play Japan this way.** Played from the same seed by
  the same network in all three seats, Japan bought one Naval Transport in game
  round 1 and nothing more, and ended with 207 IPP unspent; 1,038 of its 1,398
  actions were fleet orders; it won 8 of the 15 land battles it began, most of
  them in Mongolia; its first attacks on Chinese land, in game round 3, brought
  nine warlord zones to the KMT, which became a major power at once; and the
  Axis ended at +29.25, about the +29.1 it started with. In the two games of
  2 December in which an earlier network of the same part played Japan with the
  same settings, its Japan began no land battle in eleven game rounds in one,
  and in the other took two zones of Mongolia, took back one of its own and
  left 170 IPP unspent
  ([record](play_server_2026_12_02.md)). At the owner's 690 decisions with two
  or more legal actions, the network, asked as the Axis, gave the owner's
  action its highest probability at 109 (16%), and a probability of 0.11 on
  average, against 0.08 for a choice made at random. To 14 of the owner's 15
  attacks from Rehe in game round 4 it gave less than a choice made at random.
- **The network's values never read the game.** At the start of the last
  Player Turn, the KMT's in game round 11, the wealth gave the Axis +111.0 and
  the network's values, from one forward pass, +45.1. Through the whole game
  its prediction for the Axis stayed between +20 and +45, while the score the
  wealth gave rose from +29 to +111.

## The game, game round by game round

Japan's land zones and the Axis's wealth are counted at the end of Japan's
Player Turn; the IPP are what Japan spent in that game round's Production
Phase.

| Game round | Japan took | Japan's land zones | Axis wealth | IPP spent |
| ---: | --- | ---: | ---: | ---: |
| Start | | 11 | 51.5 | |
| 1 | nothing | 11 | 52.1 | 15 |
| 2 | nothing | 11 | 52.8 | 15 |
| 3 | nothing | 11 | 53.5 | 15 |
| 4 | Kwangtung and Hainan from the Guangxi Clique, Hunan from the KMT, Beiping and Suiyuan from the CCP | 16 | 71.0 | 14 |
| 5 | Shantung and Nanking from the KMT, Shensi and Hopeh from the CCP | 20 | 87.0 | 27 |
| 6 | Hunan and Szechwan from the KMT, Suiyuan from the CCP | 21 | 89.2 | 35 |
| 7 | Kweichow from the KMT, Tsinghai from the CCP | 23 | 92.6 | 36 |
| 8 | Yunnan, Sikang and Kwangtung from the KMT | 25 | 97.3 | 37 |
| 9 | Sinkiang and Tibet, the KMT's last land | 27 | 101.2 | 34 |
| 10 | Central Mongolia, Kerulen and Ulyassutai from Mongolia | 30 | 108.1 | 0 |
| 11 | Kobdo, Mongolia's last land | 31 | 111.0 | 0 |

Japan lost three zones in the others' Player Turns and took each back in its
next one: Hunan to the KMT in game round 5, Suiyuan to the CCP in game round 6
and Kwangtung to the KMT in game round 7, each left without a defender.

![A line chart of the land zones Japan held after each of its Player Turns, game rounds 0 to 11. The owner's Japan holds 11 until game round 3, then 16, 20, 21, 23, 25, 27, 30 and 31 in game rounds 4 to 11. With network generation 288 in all three seats on the same seed, Japan held 11, 12, 14, 16 and 18 after game rounds 1 to 5, 18 after game round 6, 16 after game rounds 7 to 10 and 18 after game round 11. In the games of 2 December in which network generation 264 played Japan, it held 11 in every game round against the network's KMT (seed 1293006003), and against a KMT that chose at random (seed 424242) 12 after game round 4 and 13 from game round 5 on.](figures/owner_game_axis_2026_12_08_land.svg)

## How the owner played Japan

### Game rounds 1 to 3: everything in place, no attack

In each of game rounds 1 to 3 Japan bought 2 Marines, which it placed in
Kyushu, 1 Infantry, placed in Rehe, and 2 upgrades of Militia to Infantry:
15 IPP, its whole income. It moved the land units of Manchuria, Korea and the
home islands to Rehe, by rail and by sea, and moved its fleet from the sea zone
P15 to P14, which borders Beiping, Hopeh, Shantung and Nanking. Each game round
it also researched Long-range Aircraft at Tokyo's Major Factory and took the
free roll to win over the Zhili Clique, the warlord of Beiping and Hopeh; the
roll failed three times. Before Japan's Player Turn of game round 4 its forces
stood so:

| Where | Japan's units |
| --- | --- |
| Rehe | 14 Infantry, 2 Marines, 1 Motorized Infantry, 1 Cavalry, 1 Mountain Infantry |
| Sea zone P14 | 2 Battleships, the Battlecruiser, 2 Heavy Cruisers, a Light Cruiser, 2 Destroyers, a Coastal Submarine, the Fleet Carrier and the Light Carrier with a Fighter and 2 Tactical Bombers, 2 Naval Transports |
| Sea zones P15, P16 and P32 | 3 Naval Transports, one with 2 Marines aboard and one with an Infantry, a Heavy Cruiser, a Light Cruiser, a Destroyer, 2 Torpedo Boat Destroyers, 2 Submarines and a Coastal Submarine |
| Korea | 3 Fighters, a Tactical Bomber |
| Kyushu | 2 Marines bought in game round 3 |
| Formosa | an Infantry, a Seaplane |

Against them stood the KMT's 16 units, in Szechwan (6), Nanking (4), Hunan (4),
Kweichow (2) and Shantung (2 Cavalry), and the CCP's 17, in Suiyuan (7),
Shensi (6), Beiping (3) and Hopeh (1). The CCP had won over Mengjiang, the
warlord of Suiyuan, in game round 3 and the Zhili Clique in game round 4, with
their land.

### Game round 4: five battles in one Player Turn

| Zone, taken from | Japan came | Japan's units | Defenders | Japan lost |
| --- | --- | --- | --- | --- |
| Kwangtung, the Guangxi Clique | from the sea zone P41; 2 Battleships and the Battlecruiser bombarded the shore | 3 Marines, a Mountain Infantry, 2 Tactical Bombers, a Fighter | 2 Infantry, 4 Militia | nothing |
| Hainan, the Guangxi Clique | from the sea zone P41 | a Marine | none | nothing |
| Hunan, the KMT | from the sea zone P32; 2 Heavy Cruisers bombarded the shore | 3 Infantry, 2 Marines, a Fighter, a Tactical Bomber | 2 Infantry, a Militia, a Cavalry | nothing |
| Beiping, the CCP | from Rehe | 5 Infantry, a Fighter | 3 Infantry | 2 Infantry |
| Suiyuan, the CCP | from Rehe | 8 Infantry, a Cavalry, a Motorized Infantry, a Fighter | 4 Militia, 2 Infantry, a Cavalry | 4 Infantry |

The attack on Kwangtung was Japan's first on original Chinese land, so at the
end of that Combat Phase every warlord not yet aligned picked a side
([politics, section 2](../../engine/politics.md#2-the-warlords)): the warlords
of Sikang, Sinkiang, Tibet, Tsinghai and Yunnan all joined the KMT, whose land
went from 5 zones to 9 and its units from 16 to 31. The other warlords were
already gone: the CCP had won over the Zhili Clique and Mengjiang, and Japan had
just taken the Guangxi Clique's two zones. So the KMT's land, without Hunan and
with the five western zones, was worth 5 IPP, and the KMT stayed a minor power,
with its Low Morale: a KMT whose land is worth 13 IPP becomes a major power at
once ([politics, section 4](../../engine/politics.md#4-becoming-a-major-power)).
The Allies' wealth rose from 14.8 to 19.6, but the Axis's rose from 53.5 to
71.0, and Japan's income from 15 IPP to 26.

### Game rounds 5 to 11: attacks every game round

Japan attacked one to four zones in every later game round, each time with
more units than the defenders had, and with aircraft in all but three of its 23
battles: its aircraft grew from 8 at the start to 19, with the 9 Fighters and 2
Tactical Bombers it bought, and none was lost. With Nanking, Shantung and
Hopeh, taken in game round 5, Japan held all six Chinese zones that give it a
bonus IPP each, Beiping, Hopeh, Shantung, Nanking, Hunan and Kwangtung
([section 2.4](../../design/README.md#24-the-final-score)): its income was 36
IPP, against 15 at the start, and the KMT's 3 IPP at most from then on. In game
rounds 7 to 9 Japan took the five zones the warlords had brought the KMT,
Tsinghai after the CCP had taken it from the KMT, and the KMT surrendered when
it held no land ([politics, section 6](../../engine/politics.md#6-surrender)).
Mongolia, which never attacked, came last.

What Japan bought:

| Game round | Bought | IPP |
| ---: | --- | ---: |
| 1 to 3, each | 2 Marines, 1 Infantry, 2 upgrades of Militia to Infantry | 15 |
| 4 | 1 Fighter, 1 Artillery | 14 |
| 5 | 2 Artillery, 1 Infantry, 1 Fighter, the upgrade of Kyushu's Medium Factory to a Major Factory | 27 |
| 6 | 5 Infantry, 1 Tactical Bomber, 1 Fighter | 35 |
| 7 | 2 Infantry, 1 Tactical Bomber, 2 Fighters | 36 |
| 8 | 1 Artillery, 1 Infantry, 3 Fighters | 37 |
| 9 | 3 Advanced Artillery, 4 Infantry, 1 Fighter | 34 |
| 10 and 11 | nothing | 0 |

In all, 228 IPP: 16 Infantry, 6 Marines, 6 upgrades of Militia to Infantry,
9 Fighters, 2 Tactical Bombers, 4 Artillery, 3 Advanced Artillery and one
factory upgrade. Japan ended with 118 IPP unspent, which the final score counts
as it counts units, a twentieth of their worth
([section 2.4](../../design/README.md#24-the-final-score)).

## How the network played the Allies and the Comintern

- **The KMT** began with an income of 6 IPP. It bought 2 Cavalry in each of
  game rounds 1 to 4, a Cavalry and an upgrade in game round 5, an upgrade in
  game round 6 and 2 Militia in game round 8. In its Noncombat Movement of
  game rounds 1 to 5 it moved Infantry between Nanking, Hunan, Szechwan and
  Kweichow in both directions. It began no battle before game round 5; from
  then on it began 8, with 1 to 5 units each, and took back only Hunan and
  Kwangtung, both empty. When Japan attacked Nanking in game round 5, a single
  Cavalry held it.
- **The CCP** won Suiyuan, Beiping and Hopeh from two warlords with influence
  rolls before Japan attacked, and lost them all to Japan in game rounds 4 and
  5. In game rounds 5 and 6, while Japan invaded, it attacked the KMT in
  Tsinghai, which it took, and in Sinkiang, which it did not.
- **Mongolia** moved a Cavalry between its zones and never attacked.

## How the network plays Japan

### In its own games

`network_game.py` played the owner's seed from its start with network
generation 288 in all three seats and the play server's settings, through the
play server's own code. The dice fell as that game's own events called them.

| | The owner as Japan | Generation 288 as Japan |
| --- | ---: | ---: |
| Axis final score | +110.95 | +29.25 |
| Axis land zones at the end | 31 | 17 |
| Japan's income at the end | 39 IPP | 19 IPP |
| IPP Japan spent | 228 | 7 |
| IPP left unspent at the end | 118 | 207 |
| Land battles Japan began | 23 | 15 |
| Of them won | 23 | 8 |
| Japan's actions | 766 | 1,398 |
| Of them fleet orders: a ship starts an order, ships join it, the fleet sails | 129 | 1,038 |
| Raider marks set on the Battlecruiser and taken off again | 0 | 79 |

The network's Japan sailed nearly all its 25 ships in every one of its Player
Turns, with 15 to 66 fleet orders a Player Turn; 51 times a ship that had sailed
ended the Player Turn in the sea zone where it began it. Only 5 of its units
attacked from the sea in the whole game, against 17 of the owner's. Its first
attacks were on Mongolia, in game round 2, and on Nanking and Shantung in game
round 3, with one Infantry and one Tactical Bomber, both of which failed. These
were its first attacks on original Chinese land, and the Zhili and Guangxi
Cliques were still unaligned, so all nine warlord zones still unaligned joined
the KMT; its land was then worth 13 IPP, it became a major power at once, and
from game round 3 it bought Artillery, Self-propelled Artillery, Anti-aircraft
Artillery and Medium Armor. Japan lost two of its gains to the KMT in game round 6, and in
game rounds 8 to 10 its two Fighters attacked Central Mongolia alone, held by
the KMT without a defender, and did not take it.

In the games of 2 December's check of the play page
([record](play_server_2026_12_02.md)), network generation 264 of the same part
played Japan with the same settings:

| Game | Japan's land battles begun | Zones Japan took | Japan's land zones at the end | IPP Japan spent | What it bought most | Axis final score |
| --- | ---: | ---: | ---: | ---: | --- | ---: |
| Seed 1293006003: the network's KMT, a Comintern that chose at random | 0 | 0 | 11 | 99 | 17 Cavalry, 8 upgrades of Infantry to Motorized Infantry | +19.25 |
| Seed 424242: a KMT that chose at random, the network's Comintern | 4 | 3: Kerulen and Central Mongolia from Mongolia, and Western Manchuria back from Mongolia, which had taken it | 13 | 13 | a Marine and a Battlecruiser, in game round 1 | +43.85 |

In the second game Japan ended with 170 IPP unspent.

The same habits show in the network's self-play. The Axis ended games with
13.2 to 14.2 land zones on average in every block of 24 or 48 network updates
from the 166th to the 573rd opponent-pool network update, and with 13.5 in the
block that ends with the owner's opponent
([after 285](training_256x16_pool_285_2026_12_02.md),
[after 573](training_256x16_pool_573_2026_12_04.md)). In the 24 games of
1 December's head-to-head match in which network `pool-189` held all three
seats, 64 simulations a decision
([record](head_to_head_pool_189_vs_update_55_2026_12_01.md)), the Axis made 926
actions a game, 572 of them fleet orders (59%) and 21 raider marks set or taken
off, and began 7.4 land battles.

### What its probabilities say of the owner's actions

`network_reads_owner_game.py` played the owner's game again from its move log
and, at each of the owner's 690 decisions with two or more legal actions, asked
the network for its probabilities over the legal actions as the Axis, from one
forward pass and no search:

| Phase | Decisions | The owner's action the most probable | The owner's action's probability, mean | A choice at random |
| --- | ---: | ---: | ---: | ---: |
| Production | 70 | 11 (16%) | 0.071 | 0.037 |
| Combat Movement | 257 | 22 (9%) | 0.037 | 0.018 |
| Combat | 154 | 44 (29%) | 0.285 | 0.239 |
| Noncombat Movement | 162 | 18 (11%) | 0.042 | 0.014 |
| Place Units | 47 | 14 (30%) | 0.201 | 0.183 |
| All | 690 | 109 (16%) | 0.108 | 0.080 |

The last column is the mean of one over the number of legal actions. The
network gave the owner's actions about twice what a choice at random would in
the movement phases and Production, but ranked them first at only 9% to 16%
of those decisions.

Many of a turn's actions may be taken in any order, such as which of several
Infantry moves first, so no two players would agree at every decision; the
numbers show how far the owner's play lies from what the network expects of
the Axis, not which actions were better. At the owner's 15 attacks from Rehe in
game round 4, with 36 to 75 legal actions, the network gave the 13 Infantry's
and the Cavalry's attacks on Beiping and Suiyuan 0.006 to 0.015 each, less than
a choice at random would, 0.013 to 0.020, and the Motorized Infantry's 0.038.
Its most probable actions there, at 0.07 to 0.11, were a fleet order for a
Coastal Submarine, a Seaplane's patrol over the sea zone P33 and Fighters'
support for the battles already declared.

### What its values made of the game

At the first decision of each Player Turn the network was asked for its values,
the final scores it predicts, from one forward pass:

![A line chart over game rounds 1 to 11, each in four Player Turns. The score the Axis's wealth gave at the start of each Player Turn stays near +29 until game round 4, then rises in steps to +40, +70, +75, +81, +90, +97, +107 and +111.0. The network's predicted final score for the Axis stays between +20 and +45 the whole game and ends at +45.1. The final score, +110.95, is drawn as a dashed line.](figures/owner_game_axis_2026_12_08_values.svg)

Until Japan's first attacks, in game round 4, the two agree within 5 points.
From then on they part: at the start of the KMT's Player Turn of game round 5 the wealth
gave the Axis +70.2 and the network predicted +40.6, and at the start of the
last Player Turn, the KMT's in game round 11, +111.0 against +45.1, when all
that was left was the KMT's Player Turn with no land and no units. The
network's search, which played the Allies and the Comintern, stood on the same
values: at its searched decisions during Japan's attacks of game round 4 it
rated the Axis at +14 to +24, against +23 to +27 in the Player Turns of game
round 4 before them.

## What it shows and does not show

It shows that under the land-weighted score a prepared invasion pays against
these Allies and Comintern: the Axis's score rose with every game round of
attacks; the warlords who joined the KMT at the first attack added 4.8 points
to the Allies' wealth, while Japan's wealth gained 17.5 in the same Player
Turn, and Japan took their land by game round 9. The network's passive Japan is
therefore not what the score asks for; it is what the network has learned. It
shows too that the network's Allies, Comintern and values have learned from
games in which Japan does not invade: the Allies did not defend against an
invasion, and the values did not read the positions it made.

It does not show:

- **How a network fares against people in general.** It is one game, on one
  seed, against one network, by a player who could take back moves on the page
  since the last roll of the dice.
- **Whether the plan beats stronger Allies.** The scripted balanced policy, as
  the Allies, kept 20.2 KMT land zones on average against the network's Japan
  ([record](training_256x16_pool_285_2026_12_02.md)); no one has played the
  owner's plan against it.
- **How lucky the dice were.** The chance of each battle was not computed.
- **Why the owner waited three game rounds,** or what else the owner weighed:
  the record holds what was played, not why.
