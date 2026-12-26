# Archive

History, kept for looking things up. Nothing here is needed to understand the
program as it is now; for that, start at the [documentation guide](../README.md).
Every page describes the code, settings and paths of its own date, and its open
questions and next steps are those of that date.

| Part | What it holds |
| --- | --- |
| [Dated records](#dated-records) | One page per measurement, experiment or rule change since 24 October 2026, each with its data file. |
| [Runs](runs.md) | Every run folder in `studies/campaign/runs/`, oldest first: what each run was and the record that reports it, and where folders moved from. |
| [Milestone pages](#milestone-pages) | The delivery reports of the engine's twelve build stages, M0 to M11, from October 2026, and the source reviews made with them. |
| [Removed on 2 November 2026](#removed-on-2-november-2026) | What the earlier work found, for the files no longer in the tree, and where git keeps them. |

An earlier archive, made on 27 October 2026 on a branch that was retired four
days later, is kept under the git tag `archive/gpu-rules-port-2026-10-27`.

## Dated records

All are in [`records/`](records/). A record's data file has the same name ending
in `.json`. Until 14 November 2026 this folder was `docs/stage_a`, after Stage A,
the first learning stage.

### Learning and search

| Date | Record | What it found |
| --- | --- | --- |
| 31 Oct | [Decision, rules and training review](records/decision_review_2026_10_31.md) | The objective rewards a passive Japan; decisions that could be removed, search evaluations and flat targets. |
| 5 Nov | [One real training sample](records/training_sample_2026_11_05.md) | What a sample stores, shown with a real decision; a fresh network gives every position the same values. |
| 9 Nov | [How often the depth limit stops a simulation](records/depth_limit_2026_11_09.md) | 18 of 68,800 simulations reached the limit of 16 steps; without it no most-visited move changed. |
| 9 Nov | [What Adam did in one real update](records/adam_steps_2026_11_09.md) | Re-running the 5 November update gave generation 1 exactly; how the steps shrink. |
| 14 Nov | [Does self-play learn three-round games?](records/three_round_training_2026_11_14.md) | 792 games on the PC taught the value heads the average scores, but no alliance played clearly better than the scripted policy; the untrained Axis, which with the noise off does almost nothing, scored best. |
| 17 Nov | [One network for the three alliances, against three](records/one_network_comparison_2026_11_17.md) | Matched Mac runs of 3.7 hours: one network played 21.6% more decisions an hour; its value head explained about as much of the final scores' variance on each new game, 15.4% against 13.1%, but its action probabilities fit its searches less well, a KL divergence of 0.273 against 0.252; the two runs' held-out games scored alike, and both trained Axis networks about 33 points below the untrained, nearly passive one. |
| 18 Nov | [Decision 612's path to its values](records/value_path_2026_11_18.md) | The 5 November game replayed to decision 612: the numbers of every step from the Comintern network's feature values to its three values, 0.251, −0.424 and −1.024. |
| 21 Nov | [What the training samples of the training run of 19 to 21 November show about its values and search targets](records/long_run_samples_2026_11_21.md) | The 25,000 kept training samples of its fourth part, rated by the networks that played them: a linear model of the same input explained more of the Axis's and the Allies' final scores than the network's values in every game round, 83% against 68% for the Axis in the last; at 41% of the kept decisions the 64 simulations visited 31 to 69 legal actions, mostly once; the move played was not a most visited action at 63% of searched decisions; naval decisions were half of the searched ones; as the Allies against the scripted policy the network made half the scripted Allies' decisions and the KMT kept 8.5 land territories against 18.5. |
| 21 Nov | [Training on the saved samples of the training run of 19 to 21 November at four weights of the value loss](records/value_loss_weights_2026_11_21.md) | Copies of generation 3 trained on 1,324 of the 1,654 saved games at value-loss weights 1, 10, 50 and 200: no weight above 1 predicted the 330 held-out games better; every copy did best after drawing each training sample once or twice, held-out value loss 0.0122 to 0.0126 against the linear model's 0.0119 and the playing networks' 0.0136, and then fit its training games instead; in game round 11 the linear model still explained 80% of the Axis's variance against at most 71%. |
| 22 Nov | [The first games of a fresh network under choice D](records/fresh_network_games_2026_11_22.md) | 80 games of the training run started on 22 November from a fresh network, against the first 504 of the training run of 19 to 21 November: half as long (median 502 decisions against 1,048), 39% of actions ending a phase against 18%, a third of the land-unit moves and a sixth of the land battles (7.8 a game against 44.2), about the same final scores; with 16 simulations ties choose the move, and a fresh network's values and priors are the same in every game (inferred). By network updates 56 to 69 its games had widened: a median of 694 decisions, 28% of actions ending a phase, 201 land-unit moves a game, though about 10 land battles. |
| 22 Nov | [What the training run of 22 November learned in its first 141 network updates](records/training_progress_2026_11_22.md) | In self-play the Axis's mean final score rose from +39.6 to +49.9, the Comintern's from −103.6 to −97.0 and the Allies' fell from −60.1 to −66.3, as land battles went from 8 to 18 a game and the Allies spent the treasury they had kept; the network's values came to explain about half of the final scores' variance. Against the scripted balanced policy on six held-out seeds it played no alliance measurably better than its untrained network: as the Axis both scored well above the scripted policy, as the Allies both far below it. Played again with its moves logged, its Japan began 0.8 land battles a game against 48.5 for the scripted Japan, took no zone of China from the KMT, the CCP or a warlord, and lost 3 units a game against 47; in self-play it fought almost only in game round 1. |
| 23 Nov | [What the training run under the land-weighted score learned overnight](records/training_land_weighted_2026_11_23.md) | In 197 network updates and 3,152 self-play games the Axis's mean final score rose from +18.6 to +22.9 and land battles from 7.5 to 22.4 a game, most of them begun by the KMT and the CCP, while the Axis ended games holding about the 11 land zones it starts with. Against the scripted balanced policy on six held-out seeds the network played the Axis 17.5 ± 9.6 points better and 7.4 ± 5.8 better than its untrained network; its Japan began 4 land battles a game, all in game rounds 8 to 11, and ended 3 of 6 games holding zones of China taken in game rounds 9 to 11. One game failed on a defect of the rules, an aircraft's blitz into a zone its armour had taken, fixed in `f7b7c2d`; AddressSanitizer found nothing in 38.3 million network evaluations. |
| 23 Nov | [The training run under the land-weighted score at its 288th network update](records/training_land_weighted_update_288_2026_11_23.md) | By 13:38, after 4,608 self-play games, the Axis's self-play final score was still +21 to +24, the Allies' had fallen by about 3 points and the Comintern's risen by about 4, and the run played 190 games an hour instead of 325, its games longer by fleet moves and flights. Against the scripted balanced policy the network's Axis scored +19.0, 4.2 ± 3.7 above the network of the 197th network update, its Allies 22.3 ± 20.0 below; its Japan kept more of Manchuria and held as many zones of China at the end, one taken in game round 7. In 36 self-play games Japan began no land battle. No memory-checker report in 63.1 million network evaluations. |
| 23 Nov | [The training run under the land-weighted score at its 363rd network update](records/training_land_weighted_update_363_2026_11_23.md) | By 19:30, after 5,809 self-play games, the Axis's self-play final score had risen to +24.6 and the Allies' fallen to −50.1, and the run played 249 games an hour again, its games about a quarter shorter since about the 321st network update. Against the scripted balanced policy the network's Axis scored +8.8, 10.2 ± 5.6 below the network of the 288th network update and 1.4 ± 8.4 above the untrained one; its Japan took and kept no zone of China and lost 5 starting zones of Manchuria. In 66 self-play games Japan began land battles in 6, three of them invasions of China begun in game round 1. No memory-checker report in 82.9 million network evaluations. |
| 23 Nov | [The networks of the 288th and 363rd network updates on all 24 held-out seeds](records/training_land_weighted_24_seeds_2026_11_23.md) | On the other 18 held-out seeds, asked for by the owner after the first six showed a fall of 10.2 points, the two networks of the training run under the land-weighted score scored the same as the Axis on all 24, +15.7, 6.9 above the untrained network and 22.4 above the scripted Axis. The newer network's Japan made 451 decisions a game against 1,177 and kept 5 zones of China it had taken, in 3 games, against 14 in 9. |
| 24 Nov | [The training run under the land-weighted score at its 595th network update](records/training_land_weighted_update_595_2026_11_24.md) | By 07:39, after 9,520 self-play games, the self-play final scores had not moved since the 363rd network update while the games got shorter, and the memory checker had found nothing in 222 million network evaluations of training play, where it would have reported the defect with a chance of 0.82 at the crash rate of the training run of 19 to 21 November. On all 24 held-out seeds the network played the Axis as the networks after 288 and 363 network updates did, +14.3, 21.0 ± 5.2 above the scripted Axis and 5.4 ± 3.7 above the untrained network, and its Japan kept 1 zone of China it had taken, against 14 and 5; as the Allies it scored 72.0 ± 6.7 below the scripted Allies and 6.9 ± 3.0 below the untrained network. In self-play Japan's only conquests were in Mongolia. |
| 24 Nov | [How large a game of the campaign is](records/game_size_2026_11_24.md) | Replayed from 97 self-play games of the training run under the land-weighted score: 883 decisions a game, 693 of them with a choice, 92 dice events; a median of 17 legal actions at a choice and a mean of 65, in Japan's turns a median of 62 and a mean of 99; a Player Turn of 12 decisions at the median, Japan's of 42 on average; a tree of $10^{914}$ action sequences a game, against Allis's $10^{123}$ for chess and $10^{360}$ for Go. |
| 24 Nov | [Self-play speed at 256×16 with KataGo's search](records/self_play_speed_256x16_2026_11_24.md) | At the sizes taken from AlphaZero and KataGo, with 48 concurrent games, the program answered 2,761 network evaluations a second, limited by its inference server's inference batches of 24 states; 8 simulations in each inference request and inference batches overlapped on the GPU made it about 6,100, limited by the 9 CPU cores of the allowance, until the Mac's swap stopped the run. With lighter engine bookkeeping, which played the same, 24 concurrent games were as fast at a quarter of the memory, and 30 about an eighth faster, 7,600 a second, the GPU and the CPU cores both near their limits. A network update of 300 training steps grew the training process from 2.1 GB to 15.4 GB while the GPU's caches were held, and only to 6.4 GB once the inference server released them every 20 training steps. |
| 25 Nov | [Fast searches that count a reused tree's visits](records/reused_visits_counted_2026_11_25.md) | Along two games with a stand-in network, fast searches that count the visits their root holds from the reused tree (Q-023, choice C) asked for 82 network evaluations on average instead of 150, a fifth of them none; all the searches together for 13.8% fewer, 16.3% at a quarter of full searches, against the 17.7% inferred the day before. |
| 25 Nov | [The training run at 256×16 at its 19th network update](records/training_256x16_update_19_2026_11_25.md) | After 19 network updates and 496 games the run trained as built, at 7,234 network evaluations a second, but was stopped six times by memory, its CPU load reached the owner's limit of 9 cores and its games grew to about 2,100 decisions; its values predicted new games no better than their mean, and it had not yet played the scripted policy. With charts. |
| 26 Nov | [The training run at 256×16 against the scripted policy after 55 network updates](records/training_256x16_update_55_2026_11_26.md) | After 55 network updates and 1,195 self-play games, on all 24 held-out seeds against the scripted balanced policy in the other two seats, the network scored above its untrained network in every seat, by 11.3 ± 3.0 points as the Axis, 34.0 ± 6.9 as the Allies and 12.5 ± 2.5 as the Comintern; above the scripted policy as the Axis, by 28.2 ± 5.4, and as the Comintern, by 8.9 ± 3.6, and 32.9 ± 10.0 below it as the Allies; and in every seat above the network of the training run under the land-weighted score after 595 network updates, by 7.2, 39.1 and 7.7 points. In self-play the Axis's mean final score had risen from between +15 and +19 to between +25 and +33 from the 29th network update on. With a chart. |
| 27 Nov | [The training run at 256×16 against the scripted policy after 138 network updates](records/training_256x16_update_138_2026_11_27.md) | After 138 network updates, 2,855 self-play games and 1.10 billion network evaluations, fresh-game value prediction had improved to 7.6–9.9 points miss and +0.36 to +0.43 explained variance, while self-play warlord alignment had dropped to 25%–35% in updates 56 to 109 before rebounding to 45% in updates 128 to 138. On all 24 held-out seeds against the scripted balanced policy, the network regressed from update 55 by 33.2 ± 7.1 points as the Allies (to −68.2, indistinguishable from the untrained network's −69.1) and by 6.8 ± 3.3 as the Comintern (to −88.8, +2.2 ± 4.1 above scripted), while staying flat as the Axis (+20.7 vs +21.4, +27.4 ± 5.9 above scripted). Two failed games across parts 2 and 3 reproduced a naval screening retreat defect in `src/naval_movement.cpp`. With a chart. |
| 28 Nov | [The training run at 256×16 against the scripted policy after 230 network updates](records/training_256x16_update_230_2026_11_28.md) | After 230 network updates, 4,695 self-play games and 1.69 billion network evaluations, fresh-game explained variance rose to +0.50–+0.56 and Comintern climbed in self-play to −69.6 (7.1 land zones) while warlord alignment slid back to 26%–28% and air flights jumped to 25.0 a game. On all 24 held-out seeds against the scripted balanced policy, pure self-play did not recover: update 55 remained best in all three seats, with update 230 still −25.7 ± 6.7 below update 55 as the Allies (−60.8, −58.6 ± 6.4 below scripted), −9.9 ± 3.4 below update 55 as the Comintern (−92.0, −1.0 ± 4.2 below scripted, value head +25.6 points too optimistic), and flat as the Axis (+20.4, +27.1 ± 5.3 above scripted, invading China on 23 of 24 seeds). With a chart. |
| 30 Nov | [The training run at 256×16 against the scripted policy after 93 opponent-pool network updates](records/training_256x16_pool_93_2026_11_30.md) | After 93 opponent-pool network updates past update 55 (45 in `4-opponent-pool` + 48 in `5-opponent-pool`, ~30% mixed games against historical self-play checkpoints, 150,000-sample replay buffer, ~493 million evaluations), training games stayed in the same low-combat regime (~23 land battles and ~10 influence rolls a game against 76–91 battles and 1 influence roll for scripted opponents). On all 24 held-out seeds against the unseen scripted balanced policy, `pool-93` did not recover Allies (−57.3, −22.2 ± 8.0 below update 55, 2 war declarations on 24 of 24 seeds) or Comintern (−94.3, −12.3 ± 2.3 below update 55, back at untrained −94.6), while Axis stayed strong (+19.5, +26.3 ± 6.0 above scripted). Raises Q-026 on separating distribution shift from optimization regression. With a chart. |
| 1 Dec | [The training run at 256×16 against the scripted policy after 189 opponent-pool network updates](records/training_256x16_pool_189_2026_12_01.md) | After 189 opponent-pool network updates past update 55 (3,780 games, 855.1 million evaluations across 43.55 wall hours; 96 uninterrupted full-buffer updates past `pool-93` with 65%–67% Axis kept-sample share and 23–29 land battles a game), `pool-189` (`5-opponent-pool`'s `generation-000144.pt`) reached a new project-wide high as the Axis on all 24 held-out seeds against scripted balanced opponents (+24.3, +31.0 ± 5.4 above scripted, 21 of 24 seeds, +10.1 ± 2.4 above 256×8 update 595, 13.7 Axis land zones with 1.17 Dadao), yet Allies (−63.8, −28.7 ± 7.8 below update 55) and Comintern (−95.8, −13.8 ± 2.7 below update 55, 0.21 CCP land zones) still did not recover even after Allies dropped `pass_interrupt` (13.75 → 0.67) and played 8 single-war-declaration seeds (−60.1). Updates Q-026. With a chart. |
| 1 Dec | [Head-to-head neural match: `pool-189` vs `update-55` across all 8 seatings](records/head_to_head_pool_189_vs_update_55_2026_12_01.md) | Complete `{pool-189, update-55}³` 3-player payoff tensor across all 8 seat configurations and all 24 held-out seeds (192/192 terminal games in 32.5 minutes on MPS GPU, symmetric 64-sim / depth-16 / zero-noise search matching the scripted evaluation). `pool-189` beats `update-55` in all three seats — Axis +3.8 ± 1.2 (18/24 seeds), Allies +7.4 ± 1.6 (20/24; +8.0 ± 2.8 directly vs `update-55` and +12.3 ± 2.8 in `BAA − BBA`), Comintern +2.1 ± 1.3 (15/24; +7.5 ± 2.7 directly vs `update-55`) — making `(pool-189, pool-189, pool-189)` the unique strict pure-strategy Nash equilibrium. Allies land battles rose 38× (0.5 → 19.0), Comintern's rose 3.2× (1.8 → 5.8) and Axis air flights rose 8.4× (2.7 → 22.8), proving that opponent-pool training improved all three seats and that the scripted `balanced` gap is pure opponent-style distribution shift. With a chart. |
| 2 Dec | [The training run at 256×16 against the scripted policy after 285 opponent-pool network updates](records/training_256x16_pool_285_2026_12_02.md) | After 285 opponent-pool network updates past update 55 (5,700 games, 1.25 billion evaluations across 64.10 wall hours; fresh policy KL reached a new part-5 low of 0.278 nats and explained variance hit +0.411 in updates 262–285), `pool-285` (`5-opponent-pool`'s `generation-000240.pt`) broke out on the unseen scripted `balanced` benchmark in the Allies seat, jumping +16.2 ± 5.2 above `pool-189` (18/24 seeds, to −47.6, 11.4 KMT zones, artillery pairing restored to 7.8/game, single war declaration on 23/24 seeds, first-search value error down from +17.5 to +3.6) while Axis stayed at the top (+23.3, SE 1.7, positive on all 24 seeds, +30.0 ± 5.5 above scripted) and Comintern stayed at the floor (−98.0, 0.62 land zones). With a chart. |
| 4 Dec | [The training run at 256×16 against the scripted policy after 573 opponent-pool network updates](records/training_256x16_pool_573_2026_12_04.md) | After 573 opponent-pool network updates past update 55 (11,460 games, 2.42 billion evaluations across 123.25 wall hours; fresh policy KL reached a new part-5 low of 0.246 nats, fresh value miss fell to 6.59–6.75 points and explained variance reached +0.448 in updates 526–573), `pool-573` (`5-opponent-pool`'s `generation-000528.pt`) broke out on the unseen scripted `balanced` benchmark in the Comintern seat, jumping +15.5 ± 3.0 above `pool-285` (19/24 seeds, to −82.5, matching update 55 and beating scripted by +8.5 ± 3.4, with a record 1.92 CCP land zones, 1.83 Mongolia zones, 28.1 IPP units and value error down from +19.2 to +5.3) while Axis held +20.1 (+26.8 ± 5.5 above scripted, record 45.1 air flights/game) and Allies swung back down −14.5 ± 5.0 to −62.1 (retaining 7.4 artillery pairings/game but flipping back to 2 war declarations on all 24 seeds and 18.21 `pass_interrupt` calls/game). `pool-573` beat the land-weighted 256×8 update-595 checkpoint in all three seats (+5.8 / +12.0 / +7.2). With a chart. |
| 5 Dec | [The training run at 256×16 against the scripted policy after 634 opponent-pool network updates](records/training_256x16_pool_634_2026_12_05.md) | After 634 opponent-pool network updates past update 55 (12,680 games, 2.70 billion evaluations across 136.47 wall hours; fresh policy KL reached a new part-5 low of 0.235 nats and explained variance reached +0.451 in updates 605–634), `pool-634` (`generation-000589.pt`, exported from `5-opponent-pool`'s paused checkpoint) put all three seats together for the first time on the unseen scripted `balanced` benchmark (3-seat mean sum −109.5, +12.8 above `pool-285` and +15.1 above `pool-573`): Axis shattered the project record at +27.2 (+33.9 ± 5.1 above scripted on 23/24 seeds, +5.8 ± 2.4 above update 55 on 18/24 seeds, record 63.2 wealth and 47.7 air flights/game), Allies rebounded +9.9 ± 5.1 to −52.3 (back to 23/24 single war declarations, `pass_interrupt` 0.54, record 9.58 artillery pairings/game, 10.4 KMT zones), and Comintern held its breakout at −84.4 (+13.6 ± 1.9 above `pool-285`, +6.6 ± 3.5 above scripted on 19/24 seeds, 28.7 IPP units), sweeping `untrained`, `update 138`, `update 230`, `pool-93`, `pool-189`, and `256×8 update 595` in all three seats. With a chart. |
| 6 Dec | [How much larger the whole game is than the campaign, and what training it would cost](records/whole_game_size_2026_12_06.md) | The world map has 539 zones against the campaign's 37, eleven nations take turns against four, starting income is 89 IPP against 23 and a game lasts about 20 game rounds against 11; on one computer of 16 CPU cores the whole game would take about 1 to 6 years if it needs as many decisions in all as the campaign's superhuman yardstick, and about 9 to 107 years if it needs as many games (inferred). |
| 7 Dec | [What training the whole game would cost on one M5 Ultra](records/whole_game_m5_ultra_2026_12_07.md) | From published benchmarks, nothing run on one: the M5 Ultra's 36 CPU cores do about 2.6 times the work of the Mac's 14 and its 80-core GPU about 2.1 to 2.9 times the work of the Mac's 32-core one, so in the whole game its GPU, not its cores, would set the pace. At 256×16 the whole game would take about 2 to 5 years if it needs as many decisions in all as the campaign's superhuman yardstick and about 13 to 91 years if it needs as many games, about as long as on the computer with 16 CPU cores of 6 December, and it would need 256 GB of memory (inferred). |
| 8 Dec | [The owner's first game as the Axis, against a network](records/owner_game_axis_2026_12_08.md) | The owner played Japan on the play page from 2 to 8 December against the network after 333 opponent-pool network updates of the training run at 256×16. After three game rounds of preparation Japan invaded from game round 4, won all 23 land battles it began and took every land zone: Axis +110.95, where the network's Axis ends self-play games near +26 with 13.5 land zones. Played from the same seed by the same network in all three seats, Japan bought one Naval Transport, gave 1,038 of its 1,398 actions to fleet orders and the Axis ended at +29.25. The network gave 14 of the owner's 15 attacks from Rehe in game round 4 less probability than a choice at random, its values predicted +45.1 for the Axis at the last Player Turn where the wealth gave +111.0, and its KMT began no battle before game round 5. |
| 23 Dec | [Why the training run at 256×16 stopped improving](records/training_plateau_2026_12_23.md) | Japan ended its self-play games on 13 to 14 land zones in every block of network updates since the opponent pool began, and the newest networks no longer beat their predecessors measurably. The newest network reads the owner's winning position as +38 where the board gives +111; given the owner's army in game round 4 it takes 3 land zones where the owner took 20. At the owner's decision to attack Beiping its probabilities rate the attacks 1.7% together, its search visits each once and stops before the battle; KataGo's exploration noise gives an attack more visits but does not make it the best action. Half of every value taken from the board did not make it play better. A copy trained for minutes on games with conquests learned to read them, so the network's setup is not the main cause. The search never begins an attack partly because each unit is an action of its own: offered "send 9 infantry" as one action, it attacked. |
| 24 Dec | [One action that sends several units, in whole games](records/several_units_2026_12_24.md) | In a copy of the program where one action can send several identical land units, and before any training with it, the newest network's Japan attacked China over land with up to 11 units, against at most 3 without, in 15 of 32 games against 7, but ended with no more land and no better score. Its values reject the war even when it is won: after the owner's five won battles of game round 4 they put the Axis at +13.4, against +23.7 before the first attack order, though the network's own games from after them end 11 points higher. |
| 25 Dec | [Three designs of one choice in an attack, compared by training](records/attack_designs_2026_12_24.md) | On a practice problem of one Combat Movement Phase of Japan, where never attacking China gains +2.7 points and the best scripted plans +8.7, small networks reached +3.3 to +4.4 with one unit an action, +6.0 to +7.3 with numbers of identical units and +6.7 to +7.5 with the land zone first; where a large attack is needed the land zone first led numbers by 2.2 ± 0.2. Networks trained with one unit an action could go on with the land zone first. Rating an untried action as the average result so far, not the best, helped both. Offering every group of units at once after the zone, instead of one group after another, was no better and sent smaller attacks. |
| 25 Dec | [An attack on a land zone as one order, in whole games](records/land_zone_first_2026_12_25.md) | The newest network, carried over to the new program's input, gives the same values and action probabilities wherever no attack on a land zone can be ordered. On the 24 held-out seeds it attacked zones in China over land in 14 games instead of 7, with at most 3 units as before, and its Axis scored no better: on average 3.4 of Japan's 17.6 land units stood where they could attack China. The scripted balanced policy, whose aircraft now go with the army, ends its games against itself with the Axis at +20.5 instead of −6.7, so results against it from before and after cannot be compared. |
| 25 Dec | [What keeps Japan from conquering China](records/attacks_on_china_2026_12_25.md) | Japan's first attack on Chinese land makes every unaligned warlord pick a side: with five or more of their zones left, Japan's best attack lowered the board's score in all 144 such phases of 37 self-play games, by 14.0 points on average. The owner, who took all of China, paid that price in game round 4. In self-play 3 land units on average can attack a zone in China, against the owner's 19 in game round 4, and the newest network sees no use in an army there: with 20 more Infantry at the border it predicts the same final score, while its games from there end 10.6 ± 3.0 points better, four of them after an attack by 16 to 22 land units. |

### The network's input

| Date | Record | What it found |
| --- | --- | --- |
| 2 Nov | [A fixed zone encoding of campaign decisions](records/zone_encoding_2026_11_02.md) | 37 zones answer fixed questions; 49 to 64 times smaller and 5 to 6 times faster to build than the graph input it replaced. |
| 2 Nov | [The network reads the zone encoding](records/zone_network_2026_11_02.md) | A forward pass 7.4 times faster and a training step 43 times faster on the same positions. |
| 4 Nov | [Railroads named by their border, and repairs encoded](records/rail_repair_encoding_2026_11_04.md) | One railroad per border (RCL-019), so a railroad is named by its two zones. |
| 4 Nov | [Every name the engine writes gets a question](records/zone_names_2026_11_04.md) | The names missing from the input's lists, found and fixed. |
| 5 Nov | [The name check's early phase ends](records/zone_name_check_early_end_2026_11_05.md) | The check never ended a phase early; fixed, and the more varied games found upgrades aboard transports. |
| 15 Nov | [Which questions random games answer](records/answer_census_2026_11_15.md) | 480 random games answered 5,811 of the input's 59,235 questions and 290 of its 8,902 questions about marks; the engine writes 43 of the input's 119 marks on a nation, and four that the input does not list; Mongolia was recorded as the invader of China in 70 games and each time came to be at war with the CCP; once the CCP had units again, the KMT was not offered an attack on Mongolia in 43. |

### Speed

| Date | Record | What it found |
| --- | --- | --- |
| 4 Nov | [Where self-play time goes](records/search_replays_2026_11_04.md) | The coordinator was busy 92% of the time; a search played 75 to 133 moves again on copies. |
| 4 Nov | [The search keeps a copy of the game at every tree position](records/search_copies_2026_11_04.md) | Identical results with 59% fewer moves played; 184 games per hour instead of 152. |
| 4 Nov | [The coordinator's column lookups](records/coordinator_lookups_2026_11_04.md) | The lookups were 22% to 49% of the network's forward pass; a fused replacement measured. |
| 12 Nov | [The fused column lookup, in the code](records/coordinator_lookups_2026_11_12.md) | Identical outputs; decisions per hour rose 17.6% in matched batches. |
| 13 Nov | [Where the game processes' time goes](records/game_processes_2026_11_13.md) | Playing a move and listing the legal moves cost about a millisecond each, two thirds of the game threads' CPU. |
| 14 Nov | [Supply answers cached while a move is played](records/supply_cache_2026_11_14.md) | Identical play; playing a move costs 42% less CPU and a game process 16% less per decision, but decisions per hour rose only about 3%: the coordinator now limits self-play. |
| 14 Nov | [One network pass per coordinator round](records/coordinator_one_pass_2026_11_14.md) | A pass cost about 0.4 ms whatever its size; one pass for all three networks makes a round 32% cheaper with the same replies, and decisions per hour rose 13% in matched batches. |
| 14 Nov | [What a larger network and a longer search cost](records/network_and_search_cost_2026_11_14.md) | Networks from 64×2 to 512×16 on one core, four threads and the GPU, and searches of 64 to 1,024 simulations: the GPU pays only with many positions per pass, a simulation costs about the same CPU at any budget, and a tree holds about 0.17 to 0.25 MB per simulation. |
| 15 Nov | [Training within nine cores](records/nine_core_layouts_2026_11_15.md) | Seven game processes fit the supervisor's count of 9 cores but kept about 10 busy; six kept about 9 and played about 192,000 decisions an hour, a quarter fewer than eight under the 12-core allowance. |
| 16 Nov | [What limits self-play within nine cores](records/self_play_limits_2026_11_16.md) | The 9 cores are full and the game processes do 90% of the work, 80% of it in the engine, where comparing names, allocating and copying take 59%; the coordinator, busy 90%, caps what a faster engine alone can add at 12% to 40%; the Mac's other work pushed 27% to 29% of the game processes' time onto efficiency cores. |
| 16 Nov | [Playing a move without checking it twice](records/move_checks_2026_11_16.md) | Identical play in 300 random games; playing a move takes 29% fewer instructions, and game processes 10.6% fewer per decision in training batches, but with a quiet Mac the coordinator set the pace and decisions per hour did not rise. |
| 16 Nov | [The naval-route and landing checks](records/naval_route_checks_2026_11_16.md) | They spend most of their time on copies of the position, each working out supply and the carriers' reach again; the one exact saving, a ship's allowance worked out once for all destinations, cuts 1% of a searched game's instructions. |
| 16 Nov | [Zones held as numbers](records/zone_numbers_2026_11_16.md) | Identical play in 300 random games and 4 searched games; listing a position's moves takes 13.0% fewer instructions and a searched game 7.2% to 7.9% fewer. |
| 16 Nov | [Nations held as numbers](records/nation_numbers_2026_11_16.md) | Identical play again; after zones, listing the moves takes a further 6.6% fewer instructions and a searched game 3.9% to 4.7% fewer, 11.6% fewer than before either change. |
| 16 Nov | [Unit types held as numbers](records/unit_type_numbers_2026_11_16.md) | Identical play again; after nations, listing the moves takes a further 4.7% fewer instructions and a searched game 2.5% fewer, 13.8% fewer than before any of the three changes. |
| 16 Nov | [Marks held as numbers](records/mark_numbers_2026_11_16.md) | Identical play again (after fixing a bug the check caught); after unit types, listing the moves takes a further 9.0% fewer instructions and a searched game 4.9% fewer, 18.1% fewer than before any of the four changes. |
| 16 Nov | [Facility types and technologies held as numbers](records/facility_type_numbers_2026_11_16.md) | Identical play again; after marks, listing the moves takes a further 14.0% fewer instructions and a searched game 4.0% fewer, 21.4% fewer than before any of the five changes; the build menu's factory capacity check, which copied every mark by name, fell from 5.0% to 0.4% of a searched game's engine samples. |
| 16 Nov | [Units and facilities in slot maps](records/slot_maps_2026_11_16.md) | Identical play again, also in a build that throws when a map changes while iterated; listing the moves takes a further 5.6% fewer instructions and a searched game 3.2% fewer, 23.9% fewer than before the names work. A first version that searched names in name order made listing the moves 6.7% dearer. |
| 16 Nov | [A planning key from a binary writing of the position](records/planning_key_2026_11_16.md) | Identical play with positions compared by canonical key; playing a move takes 31% fewer instructions and rolling dice 39% fewer, a searched game 5.5% fewer and 27.8% fewer than before the names work; the key was 15.6% of the engine's samples. |
| 16 Nov | [The faster engine in training batches](records/engine_speed_in_training_2026_11_16.md) | Two matched pairs against the engine before the names work: decisions per hour while playing up 26% (239,000 to 301,000), game processes' CPU per decision down 43%; the coordinator, busy 96%, now limits and the training keeps only about 7 cores busy. |
| 17 Nov | [The PyTorch calls of a network pass](records/pass_calls_2026_11_17.md) | A pass of the 64×2 network is 146 calls on one core for one alliance's positions and 258 for all three's, 426 to 871 at 512×16; a message layer is 20 calls for one alliance's positions and 42 for all three's. A call starts in at most about 2 µs on one core; on the GPU the coordinator takes about 5.6 µs to make each, about two thirds of a 64×2 pass. |
| 17 Nov | [Where a coordinator round's time goes](records/coordinator_rounds_2026_11_17.md) | A profiled Mac batch: passes two thirds of the coordinator's time, laying positions out 13%, waiting 9%; 43% of its busy time arithmetic, 31% Python's and PyTorch's own work. The batch's longest game played alone for the last tenth of its playing time, about 9% of decisions an hour. 853 saved rounds replayed on one core and the GPU at three sizes: making the calls is about half of a GPU round as saved; half precision was 5% to 23% slower and the pass compiled as written never faster. |
| 17 Nov | [Self-play that never stops](records/self_play_never_stops_2026_11_17.md) | Two matched pairs of Mac runs of four network updates: 6.5% and 12.5% more decisions per wall-clock hour in steady play than alternating training iterations; inference batches of 10.5 states against 8.5; while a network update runs beside the games the inference server answers about 29% fewer evaluations a second. |
| 17 Nov | [One call per layer for the three networks, tried and removed](records/grouped_layers_2026_11_17.md) | A grouped matrix product (`torch._grouped_mm`) cut a three-alliance forward pass of 64×2 from 258 PyTorch calls to 176 with equal replies, but real inference batches on one core were no faster (1%), and on the Mac's GPU the grouped product is twice as slow as the split; a call overhead on one core is about 0.7 µs. |
| 17 Nov | [What evaluating three networks costs, and a padded product](records/network_split_2026_11_17.md) | The Axis decides at 66% of the states, so padding the three networks to one product would double the states; a stand-in for it was faster than today's forward pass only in small inference batches and up to 66% slower at 119 states. The same states through one network took 15% less time on one core and 15% to 38% less on the Mac's GPU. On the GPU the matrix products are 41% to 45% of a forward pass's time; at 512×16 the per-border message work is 28% to 32%. |
| 18 Nov | [Compiling one network's zone and position layers](records/compiled_forward_2026_11_18.md) | A layout keeping each state's zone vectors together gives the earlier outputs, exactly on one core, at about the earlier speed; those layers compiled for fixed numbers of states (`--compiled-forward`) took 6% to 9% less time than as written on the Mac's GPU at 256×8 and 512×16 with about 9 states and 21% to 24% with about 60, but were 9% slower on the GPU at 64×2; compiled code slowed the GPU's other work in the same process; compiling took 17 to 36 seconds on the GPU with PyTorch's cache empty. |
| 18 Nov | [Compiled zone and position layers in GPU training runs](records/gpu_training_compiled_2026_11_18.md) | Two matched pairs of training iterations at 256×8 on the Mac's GPU: 4.6% more decisions an hour with `--compiled-forward` on average, within the 5% to 6% between two runs of one setting, so no gain established; the inference server was busy 98% with about 24 states an inference batch; the 63 games' uneven ends cost 10% to 14% of the decisions an hour. |
| 18 Nov | [Concurrent games at 256×8 on the GPU](records/concurrent_games_gpu_2026_11_18.md) | One training iteration each with 63 and 126 concurrent games on the Mac's GPU: 126 played 33% more decisions an hour, through inference batches of 48 states instead of 25.5 that cost the inference server 26% less time a state; it stayed busy 98%, the game processes kept 6.2 CPU cores busy instead of 4.4 and waited for a core as long as they computed, and memory rose from 8.0 GB to 12.5 GB; the inference server's time by inference batch size. |
| 18 Nov | [What a training run holds in memory](records/memory_in_training_2026_11_18.md) | Two checkpoints measured: the learner keeps an event for every transition of every game, about 2.0 GB of memory and 626 MB of the checkpoint after the 997 games of the night of 17 November, and never drops one; the replay buffer's 8,000 training samples took 133 MB; a concurrent game took about 70 to 85 MB at 64 simulations; worked out, 30 GB hold about 330 concurrent games at 64 simulations but 105 at 800 and 60 at 1,600. |
| 18 Nov | [Compiled layers with 126 concurrent games at 256×8](records/compiled_layers_126_games_2026_11_18.md) | One training iteration with `--compiled-forward` between two with the layers as written, 126 concurrent games on the Mac's GPU: inference batches of 40 to 80 states took 8% to 12% less time, where the two runs as written differed by 4%, and the compiled run played 7.9% more decisions an hour while playing than their mean and 11.2% more while all the games played, against a 6% spread between them; the inference server stayed busy 98%, with the CPU cores about an eighth behind. |
| 18 Nov | [Self-play that never stops on the GPU](records/never_stops_gpu_2026_11_18.md) | Tests on the Mac's GPU with PyTorch 2.14: a training thread beside forward passes is safe as written, but a synchronize or cache release beside it aborts the process and compiled forward passes beside it deadlock it. With those held back during network updates, one run at 256×8 with 126 concurrent games in 6 processes of 21 answered 8.7% more network evaluations per wall-clock second than alternating training iterations at the same layout, which differed by 8% between themselves; its network updates took about 115 seconds beside self-play against 35 alone. |
| 18 Nov | [Where the inference server's time goes at 256×8 on the GPU](records/inference_server_profile_gpu_2026_11_18.md) | A profiled training iteration with 126 concurrent games and the compiled layers: an inference batch of 45 states took 11.2 ms, against 6.7 ms replayed alone; about 23% of the inference server's time went to the GPU's graph framework compiling graphs for shapes that follow each inference batch's legal actions, 71% to 79% of it for one `Tensor.repeat` in the policy readout and about a fifth for matrix products on the actions' vectors. |
| 18 Nov | [The policy readout without a repeat, in training at 256×8 on the GPU](records/readout_without_repeat_2026_11_18.md) | Replacing the repeat by one `index_add_` a level gave identical replies on one CPU core and replies within float rounding on the GPU; in profiled training iterations with 126 concurrent games an inference batch of steady play took about 23% less time, compiling fell from about 23% to 6% of the inference server's time, and the run played 29.4% more decisions an hour while playing, but the game processes then kept about 8 to 9 CPU cores busy and the run a median of 9.5, over the 9-core allowance. |
| 19 Nov | [Where the game processes' time goes at 256×8 on the GPU](records/game_processes_gpu_2026_11_19.md) | A profiled training iteration with 126 concurrent games on `673076c`: a network evaluation costs a game thread 1.71 ms of CPU, 0.89 ms in engine calls (listing legal actions 0.46 ms), 0.22 ms encoding the state and 0.59 ms in Python, through 27 engine calls, 12.5 of them for the planning key; a game thread computes about a tenth of its time and waits for Python's lock about 56%; inside the engine 30% is the rules' own code and 65% allocation, strings, memory copies and map lookups. |
| 19 Nov | [The search in C++ in training at 256×8 on the GPU](records/search_in_cpp_2026_11_19.md) | Two matched pairs with 126 concurrent games, before and after the C++ search: 12.5% and 16.8% more decisions an hour while playing, the game processes' CPU per network evaluation 0.97 ms instead of 1.62 ms, a median of 6.5 CPU cores busy instead of 9.3 to 9.5, and the inference server, busy 97%, setting the pace alone; a profiled run splits the search's CPU into listing legal actions 0.38 ms, encoding 0.17 ms, playing an action 0.17 ms and copying 0.10 ms, and its game threads no longer wait for Python's lock. |
| 19 Nov | [Concurrent games at 256×8 on the GPU with the C++ search](records/concurrent_games_cpp_search_2026_11_19.md) | 189 and 252 concurrent games against 126: 527,401 and 556,581 decisions an hour while all the games played against about 470,000, the inference server busy about 97% throughout with inference batches of 68 and 95 states, a median of 7.4 and 7.85 CPU cores busy and 12.2 and 13.5 GB; 378 games did not fit beside the Mac's other programs: one run filled the Mac's memory together with another program, and a second swapped and played about 10% slower than 252 (inferred), so 252 played the most. |
| 20 Nov | [A game process that crashed in the training run of 19 to 21 November](records/game_process_crash_2026_11_20.md) | After 5.13 hours of play, 252 concurrent games from `999c90c`, a game process aborted when macOS's allocator found that memory being freed had not been allocated, while freeing a game's kept search tree just after the game raised an error; the training process then exited, the supervisor did not retry, a shell loop restarted the run from the checkpoint of the last network update, and the next update came about 51 minutes late (inferred). |
| 20 Nov | [A second game process crash, survived by replacing the process](records/second_game_process_crash_2026_11_20.md) | After 3.86 hours of play in the second part of the training run of 19 to 21 November, from `7adac20`, whose engine and search are those of `999c90c`, a game process aborted with the same allocator message while the search freed nodes of a game's tree it did not keep, in a unit's state; two of that process's games had just failed the engine's state check with a zone number that names no zone; a new process took its game slots, the run lost 44 games, about 7 minutes of its play (inferred), and did not stop; two crashes in 16.6 hours of 252 games with the search in C++. |
| 20 Nov | [A third game process crash, survived by replacing the process](records/third_game_process_crash_2026_11_20.md) | After 7.56 hours of play in the same run, a second game process aborted with the same allocator message while the search freed nodes of a game's tree it did not keep, in a game state; no game of that process had failed; a new process took its game slots and the run lost 42 games, about 6 minutes of its play (inferred); three crashes in 18.4 hours of 252 games with the search in C++, about one every 6 hours. |
| 20 Nov | [The training process's memory in the training run of 19 to 21 November](records/training_process_memory_2026_11_20.md) | In self-play that never stops the training process grew by about 1.25 GB an hour, in Python objects that nothing read: the shared game loop kept every finished game's result, about 4 MB a game (inferred), for as long as the run played; the run's highest minute, during network updates, rose to 23.18 GB, and without the fix it would reach the supervisor's 29 GB stop at about 09:00 to 10:00 (inferred). |
| 20 Nov | [How the network of the training run of 19 to 21 November fits its replay buffer and new games](records/replay_buffer_fit_2026_11_20.md) | Over the 26 network updates of its first three parts, 6,552 games: the value loss on new games explained 3% to 30% of the final scores' variance in the first night and 17% to 30% since 05:00 on 20 November, with no trend; within each network update the network fit the latest 110 or so games in its replay buffer a median of 3.3 times better, by value loss, than the games it played next; each network update's 252 games kept about 18,300 training samples for a replay buffer of 8,000, so more than half were never drawn (inferred). |
| 20 Nov | [A land battle that no unit could end](records/land_battle_without_end_2026_11_20.md) | A search copy retreated Japan's Self-propelled Artillery from Manchuria-Rehe, leaving Japan's Anti-aircraft Artillery, landed from the sea, against the KMT's: neither can fire at land units and Japan's cannot retreat, so the engine stopped the game; replayed from the kept position the move fails the same way, a gap in the printed rules (Q-014); one game of 9,576. |
| 21 Nov | [A fourth game process crash, survived by replacing the process](records/fourth_game_process_crash_2026_11_21.md) | After 1.59 hours of play in the fourth part of the training run of 19 to 21 November, with 1% of decisions kept and a replay buffer of 25,000 (Q-013), whose engine and search are those of the earlier crashes, a game process aborted with the same allocator message while the search freed nodes of a game's tree it did not keep, in a game state's build projects; no game had failed; a new process took its game slots and the run lost 42 games, about 5 minutes of its play (inferred); four crashes in 28.1 hours of 252 games with the search in C++, about one every 7 hours. |
| 21 Nov | [A fifth game process crash, survived by replacing the process](records/fifth_game_process_crash_2026_11_21.md) | After 6.11 hours of play in the same run, a second game process aborted with the same allocator message while the search freed nodes of a game's tree it did not keep, in a unit's state; no game had failed the state check; a new process took its game slots and the run lost 42 games, about 4 minutes of its play (inferred); five crashes in 32.6 hours of 252 games with the search in C++, about one every 6.5 hours. |
| 21 Nov | [Looking for the defect behind the game process crashes](records/crash_diagnosis_2026_11_21.md) | The five crash reports, the code and about 8,000 decisions under ThreadSanitizer and 21,000 under AddressSanitizer, with every position encoded and with the network choosing moves, found no data race and no memory error; macOS's allocator keeps its message only with MallocDebugReport=stderr; libc++'s fast hardening and the SlotMap check cost 2.2% of a game thread's time and changed no move. |
| 21 Nov | [What the training run of 19 to 21 November learned in 38 network updates](records/long_run_progress_2026_11_21.md) | 9,576 games in four parts: the value loss on new games explained 17% to 30% of the final scores' variance for about a day and 36% in the four network updates after choice B's replay buffer filled, its fit to the buffer then about 1.3 times better than to new games instead of 3.3; against the scripted balanced opponents on six seeds the network played no alliance better than the scripted policy in the same seat: the Allies 36.6 points worse, the Axis 6.8 worse and 36.5 below the passive untrained network, the Comintern the same. |
| 21 Nov | [A sixth game process crash, the first with the new diagnostics](records/sixth_game_process_crash_2026_11_21.md) | 3.6 minutes into the fifth part of the training run of 19 to 21 November, started at 08:39 with the checking build, a game process aborted freeing a unit's state in Searcher::retain; the allocator's message, the Python stacks, the crash report and the 42 games' move logs survived; neither check fired; no game had finished, so the run stopped, the keeper's third stop in 25 minutes after two swap stops; the 42 games replayed with their last searches under AddressSanitizer gave no report. |
| 21–22 Nov | [A training run with memory-checked game processes](records/memory_check_2026_11_21.md) | 21.2 hours of training play, 1,276,928 decisions and 866 games, with the game processes on an engine built with AddressSanitizer and UndefinedBehaviorSanitizer: no report. The training run of 19 to 21 November crashed once in about 2.37 million decisions; a defect as frequent per decision would have shown here with probability 0.42. One process of 14 games instead of six of 42, on a much slower engine. |
| 22 Nov | [The memory-checked first part of the training run of 22 November](records/memory_check_2026_11_22.md) | 5.6 hours of training play under choice D, 1,513,584 decisions and 2,144 games, with the game process on an engine built with AddressSanitizer at `-O2`: no report. A decision needed 13.7 network evaluations against 54.0 in the training run of 19 to 21 November, which crashed once in about 128 million; counted that way, the two memory-checked runs would together have reported a defect as frequent with probability 0.49, and 0.75 after 24 more hours of play. |
| 23 Nov | [Two attacks on one land zone by Japan and Dadao](records/japan_dadao_one_zone_2026_11_23.md) | A search copy of game 5967 of the training run under the land-weighted score fought Dadao's attack on Manchuria-Rehe first and won it; Rehe went back to Japan, and Japan's assault from the sea on Rehe then registered a battle of Japan against Japan, which stopped the game; replayed from the kept position, with the run's code and with today's, the move fails the same way. Played from the same game round in four other orders, the engine left Japanese and Dadao units together in the zone and let the second battle take the zone from the nation that won the first (Q-019). In 118 kept self-play games of the run, Japan and Dadao never attacked one zone in a Player Turn. |
| 2 Dec | [Three whole games through the play page](records/play_server_2026_12_02.md) | One game as each alliance through the page of the play server, against the model export `generation-000264.pt` of the 256×16 training run's part `5-opponent-pool`, written after that part's 264th network update, 150 simulations a decision on one CPU thread; the person's choices were made by hand at first and then by a script that took rows of the page's list at random. All three reached the final scores of game round 11 and each move log rebuilds its game. A searched decision of the network took 0.98 s on average beside the training run, and the longest wait for the network was 4.1 minutes; a second CPU thread made the forward pass for one state slower, 8.8 ms against 6.2 ms. The server passed 791 and 281 declaration offers for the Comintern and the Allies. No person played. |
| 5 Dec | [What the replay buffer and the manifest take, and how training samples compress](records/replay_memory_2026_12_05.md) | In the training run at 256×16 of 25 November, a training sample took about 15.5 KB as saved, 150,000 in 2.3 GB; a chunk of 2,000 shrank 14 times with zlib and 35 times with LZMA, pieces one training sample long about 9 times; the manifest grew about 5.7 KB a game, 68 MB after 11,891 games, and is written out whole after every network update. |
| 6 Dec | [What the checkout takes on the Mac's disk, and what a clean-up of finished runs would free](records/disk_use_2026_12_06.md) | The run folders took 203.5 GB with 14.9 GB left on the disk, mostly written from 17 to 24 November: network exports, 83.2 GB, two training runs having exported after every network update; checkpoints, 49.9 GB; their backups, 38.4 GB; and starting copies, 17.6 GB. Keeping what anything still uses would free 167.3 GB (Q-030). |
| 6 Dec | [What the training run's memory holds, and what could be given back](records/run_memory_2026_12_06.md) | With its replay buffer full, the training run at 256×16 held 12.2 GB by its processes' physical footprints: 4.75 GB of GPU memory, 3.60 GB of replay buffer at about 24 KB a training sample, and 2.95 GB in five game processes; the Mac's memory, not the allowance of 20 GB, was short. In separate processes, the last training step's gradients kept the GPU's memory at 2.5 to 3.6 GB between network updates, against 1.4 GB without them; a training sample's network input compressed alone took 1.9 to 2.7 KB; PyTorch added 144 MB to a game process; and 58% of the nodes of an 800-simulation search tree saved a copy of the game that no later simulation copied again. |

### The engine

| Date | Record | What it found |
| --- | --- | --- |
| 14 Nov | [Where each kind of move is offered](records/move_census_2026_11_14.md) | 240 random games met 93 of the engine's 141 kinds of move, each in the phase the engine pages name; the Chinese Truce never came up. |
| 3 Dec | [The Chinese Truce after declarations of war on Japan](records/truce_after_declarations_2026_12_03.md) | After the KMT's declaration of war on Japan, Japan's air attack on Shantung made every warlord pick a side; the Truce was offered when only the KMT had declared war and both factions were still minor powers, and not when the CCP had declared too. In all 20 self-play games whose move logs the 256×16 run kept, and in the owner's game, both factions declared war on Japan before Japan's first Player Turn (Q-027). |
| 3 Dec | [Which rolls pass a research attempt](records/research_roll_2026_12_03.md) | Tried with every face of the twelve-sided die on each of the sixteen technologies, the engine passes a research stage on a roll at or under the technology chart's number (7 of 12 faces for a 7+ technology, 8 for 8+, 9 for 9+), where the chart asks for that number or more (6, 5 and 4 faces). Three whole games held 5, 11 and 10 research attempts, all Japan's, and completed no technology. |

### Rule changes

| Date | Record | What changed |
| --- | --- | --- |
| 24 Oct | [Bounded AI orders](records/action_interface_2026_10_24.md) | Forward-only naval orders and bounded configuration and permission choices. |
| 31 Oct | [Finished battles clear themselves](records/battle_clearing_2026_10_31.md) | 5.2% fewer decisions in the same games. |
| 1 Nov | [Aircraft move once per turn](records/aircraft_single_move_2026_11_01.md) | A plane that flew in Combat Movement no longer flies again in Noncombat Movement. |
| 1 Nov | [Combat Movement lists only moves that start a combat](records/combat_movement_combats_only_2026_11_01.md) | Combat Movement lists fell to about a third of their size. |
| 4 Nov | [A patrol plane's second chance](records/patrol_second_chance_2026_11_04.md) | Ships a patrol plane let pass may attack it anew (RCL-017). |
| 4 Nov | [A patrol plane's own choice in a sea battle](records/patrol_choice_2026_11_04.md) | It chooses by the patrol rule, before any scramble (RCL-020). |
| 4 Nov | [A patrol fighter bars the way on](records/patrol_fighter_screen_2026_11_04.md) | Ships need a screening force to sail on past a patrol Fighter (RB 9.3.1). |
| 5 Nov | [Choices that are never better](records/never_better_choices_2026_11_05.md) | Cargo may stay aboard; an upgrade may not leave a transport with cargo it cannot carry. |
| 6 Nov | [Upgrades wait while their unit is at sea](records/upgrades_at_sea_2026_11_06.md) | A unit aboard a ship at sea is not offered an upgrade (RCL-021). |

## Milestone pages

The engine was built in twelve stages in October 2026. Each page is that
stage's delivery report: what it added, its exit checks and what it left for
later stages. The [engine documentation](../engine/README.md) describes the
same modules as they are now.

| Stage | Subject | Date on the page |
| --- | --- | --- |
| [M0](milestones/m0/README.md) | The approved campaign: scope, setup and scoring decisions | 21 Oct |
| [M1](milestones/m1/README.md) | The theatre map cut from the world map, and faction identities | 21 Oct |
| [M2](milestones/m2/README.md) | Engine state and execution foundation | 21 Oct |
| [M3](milestones/m3/README.md) | Unit, facility and technology catalog | 21 Oct |
| [M4](milestones/m4/README.md) | Politics, warlords and national turns | 21 Oct |
| [M5](milestones/m5/README.md) | Movement and shared logistics | none |
| [M6](milestones/m6/README.md) | Economy, production, construction and research | 22 Oct |
| [M7](milestones/m7/README.md) | Land combat | 22 Oct |
| [M8](milestones/m8/README.md) | Air operations, bombing and defensive reactions | 22 Oct |
| [M9](milestones/m9/README.md) | Naval, carrier and amphibious operations | 23 Oct |
| [M10](milestones/m10/README.md) | The complete campaign, integrated | 23 Oct |
| [M11](milestones/m11/README.md) | The environment for agents, and the search | 23 Oct |

Some stages left reviews of the printed sources beside their report. They are
dated like the reports and are kept with them:

| Review | What it checked |
| --- | --- |
| [Japan setup audit](milestones/m0/japan_setup_audit.md) | Japan's starting pieces, read from its national sheet |
| [China and minor setup audit](milestones/m0/china_minor_setup_audit.md) | The starting pieces of the KMT, the CCP, the warlords and Mongolia |
| [Asset price audit](milestones/m0/asset_price_audit.md) | Purchase and repair prices of every type |
| [Source reconciliation](milestones/m0/source_reconciliation.md) | The payments on Japan's starting ship queues and the research chart |
| [Convoy audit](milestones/m0/convoy_audit.md) | The printed convoy lines in the six sea zones, which the campaign leaves out |
| Source coverage of the [catalog](milestones/m3/source_coverage.md), [politics](milestones/m4/source_coverage.md), [movement](milestones/m5/source_coverage.md) and the [economy](milestones/m6/source_coverage.md) | Which printed pages stand behind each module's rules |
| [Frozen baseline](milestones/m0/frozen_baseline.json) | The hashes of the campaign's files when its specification was frozen on 21 October 2026 |

The data these reviews checked is current and is described in
[Rules and data](../rules/README.md), as are the rules ledger and its evidence
index.

## Removed on 2 November 2026

What the earlier work found, for the pieces removed from the working tree on
2 November 2026. Every removed file is kept in commit `037cb60`, the last commit
before that cleanup. Read one with `git show 037cb60:PATH`, or restore a folder
with `git checkout 037cb60 -- PATH`. Paths in this part are those of that commit.

### The prototype engine and two early studies

The first engine (`src/game_state.cpp`, `src/simulator.cpp`, the state and action
encoders and the `gw_simplified` program in `src/main.cpp`) played a simplified
six-zone China scenario (`game_content/scenarios/china_simplified_setup.json`).
Two small studies trained on it, and were later moved onto the campaign engine
through adapters (`src/campaign_benchmarks.cpp`, `JapanTrainingEnv`,
`CompositionBattleEnv`):

- **Composition** (`studies/composition`): an attacker and a defender chose army
  compositions within budgets of 50 and 30, then fought one battle. After 1,000
  episodes at 1,000 simulations per decision, the attacker's final reward was 2.40;
  the best were 3.09 for the attacker (episode 300) and −0.97 for the defender
  (episode 40). The run saved no network weights.
- **Mini Japan, two turns** (`studies/mini_japan_two_turn`): Japan alone learned
  on the six-zone scenario. After 500 episodes at 500 simulations, it scored 9.0,
  first reached in evaluation at episode 55.

Both runs predate later combat-rule corrections, so neither score says anything
about today's engine. The prototype's board page (`web/initial_board.html`),
manual battle (`game_content/scenarios/manual_battles/`) and `output/` notes went
with it.

### Milestone evidence, M1 to M12

Each milestone saved machine-readable records next to its page: source and
artifact hashes, test counts and checks, dated corrections and checkpoints
(`game_content/scenarios/japan_china_1936/m1` to `m11`, `docs/m9/evidence`,
`docs/m11/search_verification.json`, `docs/m12/*.json`, `docs/m2/benchmark.json`).
They certified each milestone at the time and went stale as the engine changed.
The milestone pages remain, trimmed to what is still true.

M10 also saved two complete campaigns from the approved July 1936 setup through
July 1941, all 44 national turns each: seed 1936 (1,558 transitions) and seed 1941
(1,289 transitions), with offline viewers, the exporter `tools/campaign_trace.cpp`
and the checkers `tools/verify_campaign_trace.py` and
`tools/verify_campaign_trace_viewer.mjs`. The current engine refuses their
checkpoints because the rules changed since. The M10 integration report went
with them.

The M12 records verified the first campaign network, which read a graph of the
position. The [zone encoding](records/zone_encoding_2026_11_02.md) and its
[network](records/zone_network_2026_11_02.md) replaced it on 2 November 2026.

### Stage A: learning and speed on the old pipeline

Stage A ran the first learning experiments and the performance work, mostly on
the graph input that is now gone. One line per record, all under `docs/stage_a`:

- **23 Oct, first pilots** (`training`, `performance`, `comparison`,
  `evaluation_*`, `preflight`, `position_profile`): eight one-round games trained
  in 346.6 s, then 118.7 s after reusing parsed inputs, with identical games.
  The trained Axis model finished both held-out games where the initial one
  looped; Allies and Comintern scores did not improve.
- **23 Oct, scaling** (`scaling`): thirteen bounded cases; one small-budget
  eleven-round game completed; stronger search needed speed work first.
- **24 Oct, decision reuse** (`decision_reuse`): one full game fell from 198.4 s
  to 112.7 s with the same 560 choices and results.
- **24 Oct, native graph input** (`neural_input`): the eleven-round game fell
  from 113.3 s to 104.6 s.
- **25 Oct, numeric training input** (`numeric_input_plan`,
  `numeric_training_input`): graph inputs compiled into numeric buffers in C++;
  four three-round games plus a learning update took 322 s instead of 542 s.
- **25 Oct, native concurrency** (`native_concurrency`): independent games run
  C++ work at once; four three-round games took 8 m 46 s instead of 11 m 38 s.
- **25 Oct, checkpoint pilot** (`checkpoint_pilot`): small model exports apart
  from full recovery saves, which run every thirty minutes. Checkpoint work had
  taken 60% of the three-round experiment's training time; in the pilot it took
  1.5%.
- **24–25 Oct, three-round experiment** (`three_round_*`): 60 complete games and
  15 learning batches within a ten-hour budget. In held-out games Japan took no
  Chinese Home Country territory; trained search kept more units and wealth than
  the initial search; the network alone showed no clear gain. A continuation
  (`sixty_more_*`) played 60 more games, 120 in all; Japan still took no new
  Chinese territory in held-out games.
  The experiment runner, its evaluator and its deadline guardian were removed
  with the records.
- **28 Oct, CPU profile and scheduling** (`cpu_profile`, `cpu_scheduling`):
  idle cores and legal-move generation were the costs; scheduling changes and
  shared menus raised self-play from 47.4 to 65.4 three-round games per hour,
  at 16 simulations with a small network.
- **28 Oct, game processes** (`cpu_processes`, `training_workers`,
  `worker_queue`): games split across processes reached 282 three-round games
  per hour at those settings; training with worker processes went from 53.3 to
  218.7 completed three-round games per hour. At the production settings below,
  ten workers and a game queue went from 32.0 to 34.9 three-round games per hour.
- **28 Oct, production benchmark** (`production_benchmark`): 64 simulations and
  a 64-wide network, the settings used since.
- **28 Oct, move generation** (`move_generation`): move lists 7.3 times faster,
  self-play 1.39 times, identical games.
- **28 Oct, dead ends** (`dead_ends`): random play found three engine defects
  that left a game with no legal action; fixed. Eleven-round self-play ran at
  12.6 to 14.6 games per hour.
- **29 Oct, landing plans and shared GPU** (`landing_plan_shared_gpu`): landing
  plans that can always be completed; one GPU process evaluating for many games,
  23.2 to 24.2 games per hour.
- **29 Oct, game-process profile** (`game_process_cpu_profile`): rules 50%,
  network inputs 36%, search 7% of a game process's CPU.
- **30 Oct, games per hour** (`games_per_hour`): eleven-round games at the
  production settings, 32.6 all-CPU and 48.3 with the GPU while playing; with
  learning, the 31 October training measured 20.2 and 31.0.

### GPU and batched-rules work

On 26 October the network on the Apple GPU (MPS) was 36% slower than on the CPU:
each call carried 1.7 positions on average. The batched-rules backend in
`studies/campaign/backends` gave games a bulk interface for a GPU rules engine;
only its CPU reference was written, and nothing adopted it. A separate port of
the rules to Metal was abandoned and its branch deleted on 31 October. The shared
GPU evaluator, which batches many games' positions, is what training uses.

### One-off measurements

Each answered one question, and the answer is in the code:

- `tools/benchmark_campaign_native_concurrency.py`: the native-concurrency
  comparison above.
- `studies/campaign/scaling_benchmark.py`: bounded CPU search cases, the scaling
  record above.
- `tools/benchmark_campaign_device_updates.py`: CPU against GPU for one learning
  update.
- `tools/benchmark_campaign_indexed_geography.cpp`: aircraft menus with and
  without a derived geometry view.
- `tools/benchmark_campaign_state_costs.cpp`: single-thread timings of engine
  primitives.
- `tools/profile_campaign_position.py`: one Japan Combat Movement search, step
  by step.
- `tools/profile_shared_coordinator.py`: each stage of the shared GPU
  evaluator's network call.
- `tools/verify_campaign_continuation.py`: proof that an old checkpoint could be
  carried over; old checkpoints are no longer kept.

### Full-world map audit

From 5 to 7 October 2026 every stored node and border of the world map was
checked against the printed map: 407 nodes (303 land, 104 sea) and 1,612
directed edges. Approved findings were applied to the map, which is built from
`game_content/maps/authoring`. The registers, data and scripts were removed;
they describe the map before the corrections, as of commit `eeb5e90`.
[Implementation status](../map_audits/full_world/implementation.md), the
[source method](../map_audits/full_world/source_method.md) and the
[open items](../map_audits/full_world/uncertain.md) remain.
