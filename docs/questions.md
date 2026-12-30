# Questions waiting for a decision

Some things found while working on gwRL can only be settled by the project's
owner: a printed rule that can be read two ways, a choice between two designs,
a problem that was found and left alone on purpose. Each is written here as a
question, in full, so that it can be answered from this page without reading
code.

## How this page is kept

- **A question is written here in the commit of the work that found it.** A
  chat reply, a commit message or a file outside the repository is not enough.
- **Each entry says** what the program does now, with a real case; why it
  matters; the choices and what each would change; and a recommendation, marked
  as one.
- **An answer is carried out and then recorded where it belongs:** in the page
  that describes the thing it changes, and, for a ruling on a printed rule, as
  a numbered entry in the
  [rule clarifications](../game_content/rules/clarifications.md). The entry
  here then shrinks to one line under [Answered](#answered).
- **A number is never used twice,** so that a reply, a commit or a comment in
  the code can name a question.
- **Every statement names its source:** a printed rule by its section and
  page, the engine by its function and file, a scenario choice by the page that
  records it, and a number by the dated record in the
  [archive](archive/README.md) that says how it was measured.

See [questions for the developers](#questions-for-the-developers) for unsent
cases and [Open elsewhere](#open-elsewhere) for existing discussions.

## Open questions

Q-027, Q-028 and Q-034 through Q-037 describe the China training campaign.
For human games, see the [world defaults](../game_content/scenarios/world_1936/README.md#table-choices)
and [host settings](../game_content/scenarios/world_1936/rulings.json).

### Q-026: Should `5-opponent-pool` keep focusing on neural playing strength as-is, or also inject off-policy aggressive training opponents for scripted robustness?

**What the program does now.** After [Q-024](#answered), `4-opponent-pool` and
`5-opponent-pool` trained from update 55's weights through **634 opponent-pool
network updates** (12,680 games, 2.70 billion evaluations across 136.47 wall
hours) with ~30% mixed games against frozen historical self-play checkpoints
(`OpponentPool` in `studies/campaign/opponent_pool.py`) and a 150,000-sample
replay buffer while keeping the scripted balanced policy strictly unseen.
Fresh-game optimization tightened steadily throughout: fresh policy KL fell
from 0.328 nats (updates 46 to 93) to 0.282 (`pool-285`) to 0.246 (`pool-573`)
to **0.235 nats** (updates 574 to 634), and explained variance reached
**+0.451**. Five matched 24-seed evaluations on 1–5 December show both the
steady neural progress and a milestone breakthrough at `pool-634`:

1. **Against the unseen scripted `balanced` policy at `pool-189`**
   (`evaluations-2026-12-01`,
   [pool-189 record](archive/records/training_256x16_pool_189_2026_12_01.md)):
   `pool-189` hit a **new project-wide high as Axis (+24.3, +31.0 ± 5.4 above
   scripted, 21/24)**, but scored far below `update-55` as Allies (−63.8,
   −28.7 ± 7.8 below update 55) and Comintern (−95.8, −13.8 ± 2.7 below
   update 55), with +17.5 and +17.0 points of first-search value overoptimism.
2. **Head-to-head against `update-55` across all 8 seatings `{pool-189, update-55}³`**
   (`head-to-head-2026-12-01`, 192/192 terminal games at the exact same 64-sim /
   depth-16 / zero-noise settings,
   [head-to-head record](archive/records/head_to_head_pool_189_vs_update_55_2026_12_01.md)):
   **`pool-189` beats `update-55` in ALL THREE seats** — **Axis +3.8 ± 1.2**
   (18/24 seeds), **Allies +7.4 ± 1.6** (20/24; +8.0 ± 2.8 directly vs
   `update-55` and +12.3 ± 2.8 in `BAA − BBA`), and **Comintern +2.1 ± 1.3**
   (15/24; +7.5 ± 2.7 directly vs `update-55`), making
   `(pool-189, pool-189, pool-189)` the **unique strict pure-strategy Nash
   equilibrium**. In neural play, `pool-189` increased Allies land battles 38×
   (0.5 → 19.0), Comintern land battles 3.2× (1.8 → 5.8), and Axis air flights
   8.4× (2.7 → 22.8).
3. **Against the unseen scripted `balanced` policy at `pool-285`**
   (`evaluations-2026-12-02`,
   [pool-285 record](archive/records/training_256x16_pool_285_2026_12_02.md)):
   Allies broke out with a **+16.2 ± 5.2 surge over `pool-189`** (18/24 seeds,
   to **−47.6**, closing more than half the gap to update 55, restoring
   artillery pairing to 7.8/game, holding 11.4 KMT zones, keeping single war
   declarations on 23/24 seeds, and cutting value error from +17.5 to +3.6),
   while Axis held **+23.3** (SE 1.7, positive on all 24/24 seeds, +30.0 ± 5.5
   above scripted) and Comintern stayed at −98.0 (0.62 land zones, +19.2 value
   error).
4. **Against the unseen scripted `balanced` policy at `pool-573`**
   (`evaluations-2026-12-04`,
   [pool-573 record](archive/records/training_256x16_pool_573_2026_12_04.md)):
   Comintern broke out with a **+15.5 ± 3.0 surge over `pool-285`** (19/24
   seeds, to **−82.5**, matching update 55 at −0.5 ± 3.1, beating scripted by
   **+8.5 ± 3.4** on 16/24 seeds, setting project-wide records of **1.92 CCP
   land zones** and **2.6 income**, holding 28.1 IPP in units, and cutting value
   error from +19.2 to +5.3), Axis stayed strong at **+20.1** (+26.8 ± 5.5 above
   scripted, 23/24 positive, 45.1 air flights/game), and Allies swung back down
   **−14.5 ± 5.0** to **−62.1** (2 war declarations on all 24 seeds, 18.21
   `pass_interrupt` calls/game).
5. **Against the unseen scripted `balanced` policy at `pool-634`**
   (`evaluations-2026-12-05`,
   [pool-634 record](archive/records/training_256x16_pool_634_2026_12_05.md)):
   **All three seats clicked together for the first time**, lifting the 3-seat
   mean sum to a new opponent-pool high of **−109.5** (+12.8 above `pool-285`
   and +15.1 above `pool-573`) and sweeping `untrained`, `update 138`, `update
   230`, `pool-93`, `pool-189`, and `256×8 update 595` in **all three seats
   simultaneously**. **Axis shattered the project record at +27.2 (SE 2.4)** —
   **+33.9 ± 5.1 above scripted** (23/24 seeds) and **+5.8 ± 2.4 above update
   55** (18/24 seeds), with record 63.2 wealth, 408 IPP units, 47.7 air
   flights/game, and Dadao land in 13/24 games; **Allies rebounded +9.9 ± 5.1
   to −52.3** (17/24 seeds, back to 23/24 single war declarations,
   `pass_interrupt` down to 0.54, record 9.58 artillery pairings/game, 10.4 KMT
   zones); and **Comintern held its breakout at −84.4 (SE 2.0)** (+13.6 ± 1.9
   over `pool-285`, +6.6 ± 3.5 above scripted on 19/24 seeds, 28.7 IPP units).

This **definitively rules out minority-seat forgetting or broken optimization**:
longer opponent-pool training without ever seeing the scripted policy has now
lifted all three seats simultaneously on the unseen scripted `balanced`
benchmark, while still showing some checkpoint-to-checkpoint sensitivity on
off-policy Allies triggers against scripted Japan's reckless (−6.7) turn-1
~48-battle land blitz.

**Why it matters.** `5-opponent-pool` continues tightening its policy and value
fit cleanly within hardware limits (5.5–7.4 cores, median 6.4 cores, 10.73 GB
median / 12.81 GB max physical footprint overnight, zero failed games across
11,853 episodes). The open design choice is whether to keep `5-opponent-pool`
running as-is (evaluating neural strength via checkpoint head-to-head ladders),
or also stabilize out-of-distribution scripted play via learning-rate decay /
checkpoint weight averaging or a training-only aggressive opponent on the next
part.

**Choices.**

- **Choice A (keep `5-opponent-pool` running as-is + evaluate via neural
  head-to-head ladders — recommended):** Let `5-opponent-pool` continue
  uninterrupted, measuring real neural progress with a matched GPU head-to-head
  (such as `pool-634` vs `pool-285` and `pool-189`) while keeping scripted
  `balanced` as a secondary out-of-distribution check rather than the primary
  stopping criterion.
- **Choice B (add a training-only aggressive opponent into `OpponentPool` and/or
  stabilize checkpoints with learning-rate decay or weight averaging):** On the
  next part (which can also fold in any engine rule rulings from Q-027/Q-028),
  mix a small share (e.g. 10%) of games against a training-only aggressive
  scripted opponent (keeping `balanced` strictly unseen for held-out testing)
  and/or add learning-rate decay or exponential weight averaging to further
  close the remaining −17.2-point scripted Allies gap to update 55 and damp
  checkpoint-to-checkpoint trigger variance.

**Recommendation.** **Choice A** for now — `pool-634` is still early in
training (12,680 opponent-pool games on a $10^{914}$-tree game), its fresh
policy KL (0.235 nats) is still falling cleanly, and it just set an all-time
Axis record while firing on all three seats simultaneously against the unseen
scripted bot. Run a matched neural head-to-head (`pool-634` vs `pool-285` or
`pool-189`) before changing training settings, and consider Choice B's
learning-rate decay, weight averaging, or aggressive opponent mix when starting
the next part.

### Q-027: Is the Chinese Truce offered when both Chinese factions declared war on Japan first?

**What the program does now.** Rule 6.6 (page 42), repeated in rule 14.3
(page 101), lets the CCP and the KMT agree to the Chinese Truce "when a foreign
Major Power declares war on China", at the end of the attacker's Combat Phase.
Rule 4.9 (page 30) counts an attack by a foreign nation on land printed with a
warlord's, the CCP's or the KMT's roundel as a "declaration of war on all of
China". The engine offers the Truce only when such an attack starts a new war
with the KMT or the CCP (`recordLandAttack` in `src/politics.cpp`,
`beginCombatPoliticalResolution` in `src/politics_warlords.cpp`;
[politics page, section 3](engine/politics.md#3-the-chinese-truce)). Both
factions may declare war on Japan from the start, because Japan holds Formosa
and the Manchukuo zones, which are in the Chinese Home Country (KMT sheet and
CCP sheet, pages 1 and 2). When both have done so, Japan's first attack on
original Chinese land starts no new war with either: the warlords still pick
sides at the end of that Combat Phase, but the Truce is not offered, then or
later.

The real case
([record](archive/records/truce_after_declarations_2026_12_03.md)): in seed 0,
the KMT and the CCP declared war on Japan in the CCP's first Player Turn, and
in Japan's first Combat Movement Phase Japan's Tactical Bomber in Tokyo
attacked Shantung, a zone of the KMT. With the Beiping–Hopeh warlord's die at
3, that warlord and Tsinghai's joined the CCP and the other six the KMT. Both
factions were still minor powers, the KMT at 11 IPP and the CCP at 5, and no
Truce was offered. The same game with only the KMT's declaration offered the
Truce to the CCP at that moment.

**Why it matters.** The networks of the 256×16 training run declare war on
Japan with both factions in the first Player Turn of the game: in all 20 games
whose move logs the part `5-opponent-pool` kept on 3 December 2026, and in the
owner's game against its model export `generation-000288.pt`
([record](archive/records/truce_after_declarations_2026_12_03.md)). So in
self-play the Truce, a printed rule, never comes up, and no network has met
it. Were it offered, it would often be open. At Japan's first invasion from
the start position, if the attack takes no land, the KMT becomes a major
power, which rules the Truce out, only when the Beiping–Hopeh warlord joins
it, on a roll of 7 to 12; half the time both factions stay minor powers, as
the Truce requires.

**Choices.**

- **A, keep the engine's reading.** A foreign major power declares war on
  China only by starting a war with the KMT or the CCP. When both declared war
  first, Japan never does, and the Truce never comes. Nothing changes.
- **B, offer it at the first invasion.** Japan's first attack on original
  Chinese land, the one that makes the warlords pick sides, is the declaration
  of war on all of China that rule 6.6 means, whoever declared war first. It
  also puts Japan newly at war with every warlord, which rule 4.9 counts as
  part of the KMT to outside nations. The Truce would be offered at the end of
  that Combat Phase whenever both factions are still minor powers. The engine
  would mark the invader at its first invasion and ask for the mark instead of
  a new war. The rules fingerprint changes, so the running part would meet the
  Truce only after a restart with the new engine.
- **C, offer it at every invasion.** Every attack by a foreign major power on
  original Chinese land counts, since rule 4.9 makes no exception, so the
  factions could agree at the end of each such Combat Phase of Japan's until
  they sign the Truce or it ends for good. Rule 6.6 says the Truce "must be
  decided immediately", which reads as one decision for each declaration, and
  the engine's test `truceConsentAndTiming`
  (`tests/politics_warlords_tests.cpp`) refuses a second offer during a war.

**Recommendation.** B. Rules 4.9 and 6.6 tie the warlords and the Truce to the
same moment, the end of the attacker's Combat Phase, and rule 4.9 calls the
attack a declaration of war on all of China without asking who declared war
first. Under A, a second declaration of war on Japan, which each faction may
make from the start, takes the Truce away for the rest of the game, an effect
that no rule names.

### Q-028: Should a research attempt pass on a high roll, as the technology chart prints?

**What the program does now.** Rule 8.2 (page 45) says that the technology
chart "lists the technologies that can be developed and the die roll needed to
pass each stage of development", and the chart on that page prints, for every
stage of a technology, a number with a plus sign: "7+" for eight technologies,
"8+" for six and "9+" for two. The engine passes a stage when the twelve-sided
die shows at most that number (`applyEconomyChance` in `src/economy.cpp`;
[economy page, section 6](engine/economy.md#6-research)): a 7+ technology
passes on a roll of 1 to 7, and fails on 8 to 12. The project's own reading of
the chart is the other way round: its check of the chart records the numbers
as the lowest roll that succeeds (`research_chart` in
`game_content/scenarios/japan_china_1936/catalog_source_checks.json`), and row
R045 of the [core rules ledger](rules/core_rules_ledger.md) calls them
"successful high-roll thresholds, not generic combat hit-under tests".

The real case
([record](archive/records/research_roll_2026_12_03.md)): in the owner's game
as the Axis against the model export `generation-000288.pt`, started on
2 December 2026, Japan researched Long-range Aircraft, an 8+ technology, at
Tokyo's Major Factory in its first two Production Phases. In game round 1 the
die showed 6 and the engine passed Stage I; in game round 2 the die showed 12
and the engine did not pass Stage II. By the chart's "8+" the 6 fails and the
12 passes.

**Why it matters.** Every attempt is likelier to pass than the chart makes it,
and the order of difficulty is turned round
([record](archive/records/research_roll_2026_12_03.md), which tried every face
of the die on each technology):

| The chart prints | Technologies | Faces that pass in the engine | Faces the chart asks for | Attempts to complete all four stages, on average: engine | By the chart |
| --- | --- | --- | --- | --- | --- |
| 7+ | 8, among them Radar and Improved Factories | 1 to 7: 7 of 12 | 7 to 12: 6 of 12 | 6.9 | 8 |
| 8+ | 6, among them Long-range Aircraft and Jet Fighters | 1 to 8: 8 of 12 | 8 to 12: 5 of 12 | 6 | 9.6 |
| 9+ | Heavy Strategic Bombers and Strategic Rockets | 1 to 9: 9 of 12 | 9 to 12: 4 of 12 | 5.3 | 12 |

Japan, the only major power at the start, has one research attempt a game
round, from Tokyo's Major Factory, until it holds a second Major Factory.
Three whole games of eleven game rounds played through the play page held 5,
11 and 10 attempts, all Japan's, and completed no technology; two of them
reached Stage III of an 8+ technology. Every network of the training runs has
learned research at the engine's chances. The
[play page](../web/campaign_viewer/play.md) writes on each research choice
which rolls pass, as the engine has it.

**Choices.**

- **A, follow the chart.** A stage passes when the die shows the chart's number
  or more. The change is one comparison in `applyEconomyChance`, with the
  engine's test `research` (`tests/economy_tests.cpp`), which passes a stage
  with a die of 1, the sentence of the economy page and the sentence on the
  play page. The rules fingerprint changes: the running part of the training
  run would research at the chart's chances only after a restart with the new
  engine, and a game in play on the play page, the owner's included, is rebuilt
  from its seed and its move log (`PlayGame.resume` in
  `studies/campaign/play.py`), so it can be finished only with the engine it
  was started with.
- **B, keep the engine's chances as a choice of this scenario.** Research
  stays easier than printed. Row R045 of the ledger and the source check would
  then say that the scenario departs from the chart, and why.

**Recommendation.** A. The plus sign, the sentence of rule 8.2 and the
project's own ledger all read the number as the roll needed or more, and
nothing found in the rules pages or the clarifications says that the engine's
comparison was chosen: it is the rule of combat rolls, where a die at or under
a unit's value hits. If [Q-027](#q-027-is-the-chinese-truce-offered-when-both-chinese-factions-declared-war-on-japan-first)
is answered with a change to the engine too, both can go in before one
restart. The engine was left as it is because the work that found this, the
play page, was told not to change the rules engine.

### Q-032: Should the training be made cheaper, and measured on the campaign, before a computer is bought for the whole game?

**What the program does now.** A self-play game of the campaign asks for about
202,000 network evaluations, about 135 a decision
([record of 6 December](archive/records/whole_game_size_2026_12_06.md)). At
that cost the whole game, every nation on the world map, would take 1.9 to 5.3
years on a Mac Studio with the M5 Ultra if it needs as many decisions in all as
the campaign, and 13 to 91 years if as many games
([record of 7 December](archive/records/whole_game_m5_ultra_2026_12_07.md));
on a computer with 16 CPU cores and a matched GPU, 1.2 to 6.3 and 9 to 107
years. Both assume KataGo's learning from each game, which needed training
targets this program lacks, worth up to about 2.7 times the training, and Go's
number of games to superhuman play
([section 11 of the design document](design/README.md#how-big-should-the-network-and-the-search-be)).

**Why it matters.** As the program trains now, no computer brings this under a
year. Changes of method have done more: KataGo reached the strength of ELF
OpenGo, an AlphaZero-style Go program, with about a 50th of its computation
([Wu 2019](https://arxiv.org/abs/1902.10565), sections 1 and 5.1).

**Choices.**

- **A, buy now** the largest computer affordable, and train the whole game as
  the program trains now once an engine plays it.
- **B, make the training cheaper first, measured on the campaign with the Mac,
  then choose the computer.** In this order:
  1. **Gumbel search**
     ([how it works](design/README.md#should-the-search-be-gumbel-search)):
     16 to 32 simulations a decision, 4 to 8 times fewer network evaluations
     (inferred), compared with the present search in two training runs of
     equal wall-clock time from the same network, on the 24 held-out seeds.
  2. **KataGo's other training targets:** who holds each zone at the game's
     end, and the action played next.
  3. **The whole game's engine designed, before it is written, for few
     decisions a game and for engine work that grows with the nation acting:**
     the estimates take 7 to 17 times the campaign's decisions and 5 to 15
     times its CPU time for a network evaluation.
  4. **Strength against people:** the owner and experienced players play the
     networks on the [play page](../web/campaign_viewer/play.md).
  5. **Then a computer or a rental,** chosen from the measured cost.
- **C, rent** computers by the hour once an engine plays the whole game: about
  0.3 to 0.5 million CPU-core hours if it needs as many decisions as the
  campaign, 2 to 8 million if as many games, with GPUs to match (inferred).

**Recommendation.** B. Its measurements decide whether the whole game takes
months, years or decades; a computer bought now would only run them 3 to 5
times as fast as the Mac's 8 cores (inferred). Gumbel search is the largest
change and the quickest to measure, once Q-038 has given the training something
new to learn; its two runs need the Mac's allowance for a
few days each, in place of the nightly training of `6-air-landing-fix`, the
current part of the training run at 256×16
([`tools/nightly_campaign_training.sh`](../tools/nightly_campaign_training.sh)).

### Q-034: May a Japanese destroyer take a Marine aboard after moving farther than it may move with one?

**What the program does now.** A Japanese Destroyer may carry one Marine,
which may make an amphibious assault from it, and has 1 less movement while
it carries one (Japan sheet, page 4, "Destroyer Transports"). Ships may pick
up units "before or during their combat movement" (rulebook 9.4.3, page 58).
The engine takes the 1 off only when the Destroyer sails with the Marine
already aboard (`allowance` in `src/naval_movement.cpp`); taking the Marine
aboard (`canLoad`, same file) and declaring the assault
(`naval_declare_assault` in `src/naval_operations.cpp`) ask nothing about the
movement used. The real case, checked on 15 December 2026 in seed 0 at
Japan's first Combat Movement Phase, with a Destroyer added in sea zone P16
and a Marine in Korea: the Destroyer sailed P16, P15, P33, P32, P14, the 4
zones it has empty (3, and 1 for starting next to a friendly port), took the
Marine aboard from Korea and was offered an assault on Shantung or Nanking.
With the Marine aboard, its movement is 3.

**Why it matters.** Moving first and loading last avoids the penalty whenever
the Marine waits next to the sea zone where the Destroyer ends. A player
[asked exactly this](https://discord.com/channels/876158750870863964/1409991574292795392/1582521822249881685) in the game's v4.3 Discord channel on 15 December 2026, and
the next day The Warden, who holds the channel's Developer role, [answered "No"](https://discord.com/channels/876158750870863964/1409991574292795392/1582892297425657937)
([RCL-058](../game_content/rules/clarifications.md#rcl-058-a-japanese-destroyer-that-takes-a-marine-aboard)). That is choice B.

**Choices.**

- **A, keep it.** No rule ties taking a Marine aboard, or the assault, to the
  movement left, so the Destroyer may do both after any move.
- **B, count the movement already used.** The Destroyer may take a Marine
  aboard only if the sea zones it has moved this turn are no more than its
  movement minus 1, with the same bonuses for a port, for supply and for
  Japan's Surprise Attack. In the case above, after at most 3. One test in
  `canLoad`, with an engine test.

**Recommendation.** B, the developer's answer. The sheet takes the 1 off "while
transporting Marines", and a Destroyer that lands a Marine in its Combat
Movement has transported it in that Combat Movement; under A a player can always
avoid the penalty.
[Q-037](#q-037-which-of-the-developers-rulings-should-the-engine-follow-now)
asks whether to build it with the other rulings.

### Q-035: Does the Dadao Government align with Japan at once, or at the end of Japan's Combat Phase?

**What the program does now.** Dadao, the Minor Power that Japan controls in
China, gives its land and units to Japan at the end of the Combat Phase of
Japan's turn, if Japan is then at war with a Chinese nation and with a Major
Power (`considerDadaoAlignment` in `src/politics_warlords.cpp`). Rulebook 4.7,
page 29, prints that time: "at the end of the Japanese Combat Phase". In this
campaign the Major Power can only be the KMT or the CCP, once its land is worth
13 IPP. The real case, replayed on 22 December 2026 from the move log of
self-play game 7365 (seed 7407298788252397603): at the end of Japan's Combat
Phase in game round 4 a warlord joined the KMT, which made the KMT a Major
Power, and Dadao's five land zones and 16 units became Japan's in the next step.

**Why it matters.** On 10 October 2025 The Warden, who holds the Developer role
in the game's Discord channel, [told a player](https://discord.com/channels/876158750870863964/1409991574292795392/1426319461035544760): "Once at war with both China and a
Major Power, Dadao aligns immediately as Japanese" ([RCL-114](../game_content/rules/clarifications.md#rcl-114-when-the-dadao-government-aligns-with-japan)). A Japanese unit's
move could declare the war, and Dadao's units, then Japanese,
["can also move in to attack the very same zone"](https://discord.com/channels/876158750870863964/1409991574292795392/1426320634161532959). The answer names no rule, and
the table of rulebook 4.7 uses "immediately" where it means it: Mongolia aligns
"immediately" if the USSR is at war with a Major Power. The Japanese sheet, page
4, gives no time. A player [put that sheet and the table to the editor of v4.3](https://discord.com/channels/876158750870863964/1409991574292795392/1436825854150971663) on
8 November 2025; no developer answered. In game 7365 both readings give the same
result. They differ when the second war begins earlier, for example when the KMT
becomes a Major Power in its own turn: aligned at once, Dadao's units would
fight Japan's next Combat Phase as Japan's, together with Japan's units, which
they may not do as a nation of their own ([RCL-024](../game_content/rules/clarifications.md#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller)).

**Choices.**

- **A, keep the printed time,** the end of Japan's Combat Phase.
- **B, align at once,** in whoever's turn the second of the two wars begins. One
  change where the engine declares wars and makes Major Powers, with an engine
  test.

**Recommendation.** A. The rulebook gives the time, and a chat answer that names
no rule does not change it. Asking The Warden about the two passages of rulebook
4.7 would settle it.

### Q-036: May ships sail in Combat Movement when neither a fight nor a declaration of war can follow?

**What the program does now.** Yes. In seed 0, at Japan's first Combat Movement
Phase, checked on 22 December 2026, the Fleet Carrier in sea zone P15 is offered
13 routes, to P14, P16, P32, P33 and P41, although no other nation has a ship at
sea. v4.3 allows it: rulebook 9.1, page 54, says when ships must move in Combat
Movement, not when they may. A land unit must start a combat with such a move
(`MovementRules::apply` in `src/movement.cpp`).

**Why it matters.** On 24 March 2026 Global War '36 Enthusiast, the editor of
v4.3, announced an ["Important change to GW36 game mechanics!"](https://discord.com/channels/876158750870863964/1409991574292795392/1485995592319766598), which Morten, the
author of the rules, [wants](https://discord.com/channels/876158750870863964/1409991574292795392/1485996503867855132):
["Combat movement is used to either perform combat or when a DoW is possible"](https://discord.com/channels/876158750870863964/1409991574292795392/1485995599349420104), a
DoW being a declaration of war. On 28 October The Warden
[said the same for units of every kind](https://discord.com/channels/876158750870863964/1409991574292795392/1565185568231661578) ([RCL-115](../game_content/rules/clarifications.md#rcl-115-moves-in-the-combat-movement-phase-that-lead-to-no-combat)). Japan's fleet would then sail
in Combat Movement for little but landings and their support, and otherwise in
Noncombat Movement. That would spare the search many choices: in the network's
own game of 8 December, 1,038 of Japan's 1,398 actions were fleet orders
([record](archive/records/owner_game_axis_2026_12_08.md)). The two days of discussion after the announcement left the exceptions
open: carriers that move so that aircraft can land, aircraft that leave a
carrier to make room, and transports that pass submarines.

**Choices.**

- **A, wait for v4.4.** The engine keeps to v4.3 until the new text is printed.
- **B, build it now,** with an exception for carriers that give aircraft a place
  to land. It may have to change again when v4.4 prints its exceptions.

**Recommendation.** A.

### Q-037: Which of the developers' rulings should the engine follow now?

**What the program does now.** The rule clarifications hold twenty-four answers
of the game's developers that the engine does not follow, and two errors of the
engine found while checking them. Each entry gives the rule, links the
developer's words and names the engine's function.

| Entry | The ruling | The engine now |
| --- | --- | --- |
| **How v4.3 is meant** | | |
| [RCL-032](../game_content/rules/clarifications.md#rcl-032-ships-leaving-a-damaged-port-and-the-aircraft-attacking-it) | Aircraft waiting for a port attack fight the ships that leave the damaged port only if the attacker chooses so | They always fight them |
| [RCL-035](../game_content/rules/clarifications.md#rcl-035-where-a-lend-lease-delivery-starts) | A lent unit built at a factory starts its delivery at that factory | It starts in any Home Country land zone |
| [RCL-040](../game_content/rules/clarifications.md#rcl-040-strategic-bombing-of-chinese-land) | Strategic bombing of Chinese land is a declaration of war on all of China | It brings no one into the war |
| [RCL-047](../game_content/rules/clarifications.md#rcl-047-a-land-zone-captured-before-its-declared-bombing) | A declared bombing is called off if the attacker captures the land zone first | The attacker bombs its own new zone |
| [RCL-055](../game_content/rules/clarifications.md#rcl-055-what-a-defending-submarine-can-hit) | A submarine attacked by patrol aircraft may hit any of the attacker's ships in its sea zone | It may hit only the ships that attack it |
| [RCL-056](../game_content/rules/clarifications.md#rcl-056-who-receives-ships-captured-in-port) | Ships captured in port go to the nation that holds the land zone when they are rolled for | They go to the nation that took the zone |
| [RCL-057](../game_content/rules/clarifications.md#rcl-057-the-sea-zone-of-shore-bombardment) | Ships may bombard from any sea zone that borders the assaulted land zone | Only from the sea zone of the assault |
| [RCL-058](../game_content/rules/clarifications.md#rcl-058-a-japanese-destroyer-that-takes-a-marine-aboard) | A Destroyer that takes a Marine aboard after its full move may not land it that turn ([Q-034](#q-034-may-a-japanese-destroyer-take-a-marine-aboard-after-moving-farther-than-it-may-move-with-one)) | It may |
| [RCL-060](../game_content/rules/clarifications.md#rcl-060-a-fleet-attacked-by-a-nation-at-peace-as-it-enters-a-sea-zone) | When a nation at peace declares war on a fleet that enters its sea zone, all the ships fight and stay there | The fleet may leave a screening force and sail on |
| [RCL-061](../game_content/rules/clarifications.md#rcl-061-surprise-attack-and-a-transport-that-lands-in-two-zones) | A transport that uses the +1 movement of Japan's Surprise Attack must land a unit in the zone of that attack | It may land its units in other zones only |
| [RCL-065](../game_content/rules/clarifications.md#rcl-065-an-airborne-assault-that-starts-a-war-with-a-minor-power) | An airborne assault may start a war with a Minor Power | It is offered only against nations already at war |
| [RCL-066](../game_content/rules/clarifications.md#rcl-066-strategic-naval-movement-without-naval-supply) | Transports out of Naval Supply may use Strategic Naval Movement, up to 3 sea zones | The whole route must be in supply |
| [RCL-074](../game_content/rules/clarifications.md#rcl-074-target-selection-in-an-amphibious-assault) | Target Selection may pick any land unit of its class in an assault that comes from sea and land | It must pick the units landed from the sea first |
| [RCL-076](../game_content/rules/clarifications.md#rcl-076-the-terrain-of-a-bombed-railroad) | The terrain of the bombed side decides how much damage a railroad takes. This completes your ruling [RCL-019](../game_content/rules/clarifications.md#rcl-019-one-railroad-per-border-damaged-and-repaired-by-side), which names no side | The other side's terrain decides; on the starting map the two sides differ on four railroads |
| [RCL-105](../game_content/rules/clarifications.md#rcl-105-a-strategic-rocket-alone-in-an-enemy-land-zone) | A Strategic Rocket alone captures no land zone | It captures an empty one |
| [RCL-106](../game_content/rules/clarifications.md#rcl-106-heavy-strategic-bombers-and-a-citys-anti-aircraft-artillery) | A city's Anti-aircraft Artillery hits Heavy Strategic Bombers at 3, as a city is no facility | It hits them at 2 |
| **Changes announced for a later version** | | |
| [RCL-012](../game_content/rules/clarifications.md#rcl-012-chinese-truce-combat-and-retreat) | After the Chinese Truce ends, the faction that still has land units in a shared land zone takes it, a victorious defender too | Only a victorious attacker takes it |
| [RCL-031](../game_content/rules/clarifications.md#rcl-031-where-aircraft-must-reach-for-a-port-attack) | For a port attack, aircraft may reach the facility's land zone instead of a sea zone next to it | They must reach the sea zone |
| [RCL-051](../game_content/rules/clarifications.md#rcl-051-a-lent-militia-upgrade-when-sender-and-receiver-share-a-turn) | A lent Militia upgrade may be used at once when sender and receiver share a turn, as Japan and Dadao do | It waits for their next turn |
| [RCL-052](../game_content/rules/clarifications.md#rcl-052-ships-in-port-that-provide-militia) | The defender may decline the Militia that ships in port provide | Every such ship provides one |
| [RCL-072](../game_content/rules/clarifications.md#rcl-072-lend-lease-for-a-nation-that-no-longer-exists) | Lend-lease for a nation that no longer exists goes back to the nation that built it | It waits in the giver's queue for good |
| [RCL-073](../game_content/rules/clarifications.md#rcl-073-repairing-a-bombed-city) | Repairing a bombed city brings its IPP value back | The IPP value is lost for good |
| [RCL-099](../game_content/rules/clarifications.md#rcl-099-a-naval-facility-blockaded-from-one-of-its-two-sea-zones) | A blockade of one of the two sea zones of a Naval Facility stops the Lend-lease of a nation at peace with the blockader too | It passes through the blockaded sea zone |
| [RCL-113](../game_content/rules/clarifications.md#rcl-113-which-cities-take-60-damage-before-they-are-destroyed) | The ten Victory Cities, such as Nanking, take 60 damage before they are destroyed, all others 45 | The Capitals of Major Powers take 60 |
| **Errors of the engine** | | |
| [RCL-030](../game_content/rules/clarifications.md#rcl-030-airborne-infantry-attack-in-the-first-round-of-an-airborne-assault) | Elite Airborne Infantry have no higher attack in the first round of an assault (rulebook 8.2.1, page 47) | They attack at 4 instead of 3 |
| [RCL-061](../game_content/rules/clarifications.md#rcl-061-surprise-attack-and-a-transport-that-lands-in-two-zones) | Aircraft on Carriers gain the +1 movement of the Surprise Attack too (Japanese sheet, page 4) | Only ships gain it |

**Why it matters.** The network learns the game that the engine plays. Three of the
rulings are likely to show in play, though how much has not been measured: under
RCL-040 one bombing raid brings the warlords into the war, under RCL-057 more
ships can support a landing, and under RCL-065 Airborne Infantry can open a war
behind the border.

**Choices.**

- **A, build the sixteen rulings on v4.3 and correct the two errors,** each with
  an engine test, and leave the eight changes for the printed text.
- **B, build all twenty-six.**
- **C, build none now.**

**Recommendation.** A. The engine plays v4.3, and the sixteen say how v4.3 is
meant. The training part `6-air-landing-fix` runs from its own copy of the code,
so a change reaches training only when a new part starts.

### Q-038: Which changes should training get before it goes on?

**What the program does now.** The training run at 256×16, paused since 19
December, no longer improves its agents measurably, and its self-play keeps
Japan at 13 to 14 land zones, where the owner's Japan took all 31. Since 25
December an attack on a land zone is one order, the zone first and then how many
units go ([Q-039](#answered)). No network has trained with it: played with it as
it is, the newest network's Japan attacked zones in China over land in 14 of 24
games instead of 7, still with at most 3 units
([record](archive/records/land_zone_first_2026_12_25.md)). Two obstacles are
left:

- **The army is not at the border, and the network sees no use in one there.** 3
  or 4 of Japan's 15 to 20 land units could attack a zone in China; in the
  owner's game round 4 it was 19 of 22. A start with 20 more Infantry at the
  border looks to the network like any other: it predicts +25.0 for the Axis
  instead of +25.2, while the games it plays from there end at +35.6 ± 1.9
  instead of +25.0 ± 2.3. So no move toward the border looks better than
  another, and the search has nothing to follow
  ([record](archive/records/attacks_on_china_2026_12_25.md)). One order for the
  whole gathering, as for an attack, would not help yet: with all of Japan's
  other land units set down at the border the network predicts 0.6 points less.
- **Japan's first attack on Chinese land costs points at once and pays only
  later.** Every unaligned warlord then picks a side: in 144 self-play positions
  with five or more of their zones left, Japan's best attack lowered the board's
  score every time, by 14.0 points on average (same record). Only the values can
  tell the search that the conquest pays back later, and they cannot read a
  conquest: in the owner's game round 4 they fell from +23.7 before the first
  attack to +13.4 after the five battles it won
  ([record](archive/records/several_units_2026_12_24.md)), and at the owner's
  last Player Turn, with the board at +111, they said +38
  ([record](archive/records/training_plateau_2026_12_23.md)).

**Why it matters.** Self-play without a conquest teaches none, so more of the
same training, or a cheaper search (Q-032), may meet the same wall. The owner
ruled out training on their own game (Q-033, [answered](#answered)): self-play
has to find the conquest.

**Choices.**

- **A, no other change:** training goes on with the new orders.
- **B, some self-play games start with a larger army at the border:** in a share
  of the games Japan begins with a random number of extra Infantry, up to 20, in
  Rehe, next to Beiping. The final scores of these games teach the values what
  an army at the border is worth. Once they know it, each unit that moves there
  in a normal game should raise the predicted score by itself. OpenAI Five did
  this with a monster that its agents had learned never to approach: it drew the
  monster's health at random between zero and full, so that attacking it
  sometimes succeeded ([OpenAI 2019](https://arxiv.org/abs/1912.06680), Appendix
  O.2, which does not measure the effect). KataGo gives Black up to three extra
  moves in 5% of its games ([Wu 2019](https://arxiv.org/abs/1902.10565),
  Appendix D).
- **C, attacks tried on purpose, in place of B:** in a small share of the games
  the program gathers the army and attacks several zones by a plan of its own,
  the network plays on, and only the decisions after the attacks become training
  samples. In Diplomacy, where the winning orders of one position had a chance
  of one in a million to be drawn, DORA drew new orders for the units around one
  random place of the map: 1,023 ± 13 Elo against 927 ± 13 without ([Bakhtin et
  al. 2021](https://arxiv.org/abs/2110.02924), Figure 1, section 3.2, Table 3).
  Here it needs a script that plans a war, and self-play would see the wars of
  that script.
- **D, values that count the board, with B or C:** a state's value becomes the
  score the board gives there, which the engine computes in about 24 µs against
  1.2 ms of CPU time for a network evaluation, plus the network's output,
  trained toward the final score less that score. The values still stand for the
  final score. The value output is first trained on the run's saved samples,
  since with the board's score alone Japan hardly attacked and ended with 11
  land zones.

**Recommendation.** A now, because every other change needs networks that know
the new orders, and B next, after a test by training: a practice problem over
several Player Turns in which Japan has to gather its army and then strike, with
and without the larger starting armies, both judged from the normal start. D
follows if the values still misread a won conquest. After each night of
training, the tests are the attacks on China in games from the opening; the
owner's position in game round 4, before Japan's first attack, from which the
newest network's Japan ends with 13.8 land zones on average; and the 24 held-out
seeds.

### Q-040: Should the search compare whole plans for a phase?

**What the program does now.** The search looks ahead one action at a time. On
23 December no simulation reached a battle, neither before nor after the first
infantry into Beiping, so the network's values decided
([record](archive/records/training_plateau_2026_12_23.md)).

**Why it matters.** What an attack is worth shows only after its battles.

**Choices.**

- **A, as now.**
- **B, whole plans:** the network draws complete Combat Movement plans, each is
  played to the end of its battles, and the values there decide. For Diplomacy,
  where all units move at once, DORA compares up to 50 complete sets of orders
  for each player by the values of the positions after the turn
  ([Bakhtin et al. 2021](https://arxiv.org/abs/2110.02924), section 3.1 and
  Table 10).

**Recommendation.** Decide after training with attacks as one choice
([Q-039](#answered)): the same choices would draw the plans.

### Q-041: How should the search rate an action it has not tried yet?

**What the program does now.** As good as the best result so far
([design, section 4.3](design/README.md#43-the-puct-score-of-an-action)), so the
search tries every legal action once before any of them twice, as long as its
simulations last.

**Why it matters.** Where there are many legal actions, most simulations go to
these first tries, and the visit shares the network learns from say little more
than which actions were tried
([design](design/README.md#are-the-simulations-enough-when-there-are-many-legal-actions)).

**Choices.**

- **A, as now.**
- **B, as the average of the decision's simulations so far:** KataGo's rule
  without its reduction ([Wu 2019](https://arxiv.org/abs/1902.10565), section 2).
  The search returns to the better actions sooner, and tries an action to which
  the network gives a low prior late or not at all.

**Recommendation.** B, but training need not wait for it. On the practice
problem of [Q-039](#answered) it added 1.0 ± 0.3 and 1.2 ± 0.1 points to attacks
ordered by numbers of identical units, but only 0.8 ± 0.5 and 0.2 ± 0.4 to attacks
ordered as they are now, the land zone first
([record](archive/records/attack_designs_2026_12_24.md)).

## Questions for the developers

**Unsent drafts.** Each link opens a position, the applicable text and the question.
The [offline reader](../game_content/rules/html/index.html#developer-questions)
shows one at a time. Earlier discussions and project rulings have their
own groups. [Table choices](../game_content/scenarios/world_1936/README.md#table-choices)
keep games moving while the rules are open.

### Starting map

- [Q-042 / RCL-116](../game_content/rules/clarifications.md#rcl-116-starting-possession-of-six-pacific-islands) — Who starts with the six Pacific islands?
- [Q-043 / RCL-117](../game_content/rules/clarifications.md#rcl-117-strategic-rail-movement-in-australia) — Does a rail move in India use up Australia's allowance too?

### Ships and ports

- [Q-047 / RCL-118](../game_content/rules/clarifications.md#rcl-118-german-and-soviet-transports-in-the-danish-straits) — May German and Soviet naval transports cross the Danish Straits while Denmark is neutral?
- [Q-048 / RCL-119](../game_content/rules/clarifications.md#rcl-119-landing-on-a-carrier-already-in-port) — Can aircraft land on a carrier that entered port empty and stayed there?
- [Q-049 / RCL-120](../game_content/rules/clarifications.md#rcl-120-raiding-the-soviet-arctic-line) — Can a raid on the Soviet Arctic Line take IPP in addition to denying the Soviet bonus?
- [Q-050 / RCL-121](../game_content/rules/clarifications.md#rcl-121-a-second-battle-against-ships-leaving-a-damaged-port) — Must a ship that already fought fight again when ships leave a damaged port?
- [Q-051 / RCL-122](../game_content/rules/clarifications.md#rcl-122-attacking-ships-in-a-chinese-port) — Does attacking only the ships in a Chinese port bring all of China into the war?
- [Q-052 / RCL-123](../game_content/rules/clarifications.md#rcl-123-enemy-ships-in-a-third-country-at-peace) — Can Britain attack German ships in an Italian port while at peace with Italy?
- [Q-053 / RCL-124](../game_content/rules/clarifications.md#rcl-124-interdiction-by-an-attacked-raiding-battlecruiser) — Can a raiding battlecruiser interdict after an enemy fleet declares an attack on it?

### Routes and supply

- [Q-054 / RCL-125](../game_content/rules/clarifications.md#rcl-125-changing-rivers-within-a-land-zone) — Can strategic movement or supply switch between disconnected rivers in the same zone?
- [Q-055 / RCL-126](../game_content/rules/clarifications.md#rcl-126-a-railway-built-into-panama) — Does a new railway between Central America and Panama use South America’s allowance too?
- [Q-056 / RCL-127](../game_content/rules/clarifications.md#rcl-127-new-railways-on-islands-without-a-region-label) — Which strategic rail allowance covers new track on Borneo, New Guinea, Timor or Hispaniola?
- [Q-057 / RCL-128](../game_content/rules/clarifications.md#rcl-128-who-stops-lending-after-interdiction) — After attempted interdiction, who must stop sending aid to the interdictor?

### War and treaties

- [Q-058 / RCL-129](../game_content/rules/clarifications.md#rcl-129-the-pact-and-a-border-clash-in-bavaria) — Can France and Germany clash on their border if Germany attacked Poland without signing the Molotov–Ribbentrop Pact?
- [Q-059 / RCL-130](../game_content/rules/clarifications.md#rcl-130-breaking-the-moscow-peace-treaty) — Does paying 5 IPP to break the Moscow Peace Treaty immediately restart the Winter War?
- [Q-060 / RCL-131](../game_content/rules/clarifications.md#rcl-131-chinese-truce-after-both-factions-declare-war-first) — Can the CCP and KMT agree to a truce if both declared war on Japan first?

### Surrender and succession

- [Q-061 / RCL-132](../game_content/rules/clarifications.md#rcl-132-recruiting-on-the-turn-vichy-forms) — Can Vichy place recruits on its creation turn?
- [Q-062 / RCL-133](../game_content/rules/clarifications.md#rcl-133-france-falls-outside-the-german-turn) — If Italy takes Paris on its turn, which French forces and territories pass to Free France?
- [Q-063 / RCL-134](../game_content/rules/clarifications.md#rcl-134-choosing-a-new-controller-after-surrender) — Who chooses the next controller of a surrendered power’s controlled minor?
- [Q-064 / RCL-135](../game_content/rules/clarifications.md#rcl-135-ships-under-construction-after-a-joint-conquest) — Who gets an unfinished ship when several attackers trigger one surrender?

### Diplomacy and production

- [Q-065 / RCL-136](../game_content/rules/clarifications.md#rcl-136-conditions-for-an-anti-diplomacy-roll) — Does anti-diplomacy require a war and a Supply Path?
- [Q-066 / RCL-137](../game_content/rules/clarifications.md#rcl-137-discounts-on-unfinished-construction) — Does gaining or losing a discount change the unpaid stages of an existing project?
- [Q-067 / RCL-138](../game_content/rules/clarifications.md#rcl-138-for-the-motherland-and-multi-turn-ships) — Which ship payments get the Soviet first-war discount?
- [Q-068 / RCL-139](../game_content/rules/clarifications.md#rcl-139-soviet-income-after-retaking-home-territory) — Does recapturing Soviet home territory restore lost income before Full Production?

### Objectives

- [Q-069 / RCL-140](../game_content/rules/clarifications.md#rcl-140-losing-pacific-expansion) — When does the USSR lose the Pacific Expansion point and movement bonuses?
- [Q-070 / RCL-141](../game_content/rules/clarifications.md#rcl-141-dividing-the-italian-east-africa-award) — Can Italy split the two Militia awarded for Africa Orientale Italiana?

### Unsent follow-ups

These questions concern a part of an earlier discussion that remains open.
The linked RCL records what was answered.

- [Q-071 · RCL-024](../game_content/rules/clarifications.md#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller) — Screening for a controlled minor

  Germany controls Vichy. Both are at war with Free France (RB §§4.11.3–4
  p34). A German fleet attacks a Free French destroyer in sea zone M2.
  May a Vichy transport from sea zone M1 wait for Germany to clear the
  way, then land its troops in Free French Tunisia that same turn?
  No Vichy unit fights at sea and no German unit lands. Is that attacking
  together under §7.1 p43, or are the two battles separate under
  §§9.4.2 p58 and 10.8.1 p70?

- [Q-072 · RCL-028](../game_content/rules/clarifications.md#rcl-028-call-to-arms-winter-war-and-the-july-1939-limit-on-stage-iii) — An advance blocked until July 1939

  Call to Arms lets Britain advance two different technologies by one
  stage each (RB §15.5 p106). In January 1939 two of the three are at
  Stage II. Britain advances the third. Since §8.2 p45 bars Stage III
  until July, is the unused advance lost or saved until July? Does the
  same apply to the USSR’s Winter War reward for taking Helsinki (§3.3 p23)?

- [Q-073 · RCL-072](../game_content/rules/clarifications.md#rcl-072-lend-lease-for-a-nation-that-no-longer-exists) — An upgrade already delivered

  Italy delivered a Militia upgrade to the Spanish Nationalists. It is
  already in their Place Units box. Before they use it, they win the civil
  war and later align with Germany. Does the upgrade pass to Germany or
  lapse? What if the Nationalists lose instead? RB §12.4 p80 puts a
  delivered upgrade on the recipient’s queue. Sections 4.6–7 pp28–29
  transfer units and land, and §14.1 p100 removes the losing faction’s
  units. Does an unused upgrade count as a unit here?

- [Q-074 · RCL-080](../game_content/rules/clarifications.md#rcl-080-screening-a-sea-zone-that-holds-both-ships-and-fighters) — A fighter and a ship in one sea zone

  In the A23 example (RB §9.4.2 p58), German bombers may fly on to London
  after the British fighter is eliminated, even though a destroyer survives.
  Now add a German transport waiting behind the same screen to land troops
  in Southern England. The transport must retreat (§§9.4.2 and 10.8.1 p70).
  Can the bombers still fly on, or does the failed naval screen now force
  both groups to turn back?

- [Q-075 · RCL-100](../game_content/rules/clarifications.md#rcl-100-scrambled-units-whose-base-or-port-is-bombed-before-they-return) — When a scrambled fighter returns

  A British fighter scrambles from London to defend A23 and survives.
  Germany then attacks London in the same Combat Phase. Is the fighter
  already back in London under the general landing rule (RB §10.10 p73),
  or does it stay in A23 until the phase ends under §10.4 p63? If it
  returns early, how is it treated when London falls, given the limit of
  one battle per turn (§10.1 p61)?

- [Q-076 · RCL-115](../game_content/rules/clarifications.md#rcl-115-moves-in-the-combat-movement-phase-that-lead-to-no-combat) — A carrier sailing only to recover aircraft

  A fighter launches from a carrier in A42 and flies three spaces to attack
  in A33. Its last movement point can reach A35, but no friendly land or
  other carrier (RB p87). The carrier can sail via A43 to A35 without any
  chance of combat or a declaration of war. Under the proposed restriction
  on quiet moves (§9.1 p54), may it still sail in Combat Movement to provide
  the landing spot required by §9.3 p55? Must the fighter commit first?

### Project answer only

These rulings stand for this project. Each link opens a question for
confirmation separately from the choice already made.

- [Japan’s border with Soviet-held Mongolia](../game_content/rules/html/index.html#RCL-009)
- [Dadao aid without a Home Country](../game_content/rules/html/index.html#RCL-010)
- [Neutral units with nowhere to go](../game_content/rules/html/index.html#RCL-015)
- [Attacking a patrol that let ships pass](../game_content/rules/html/index.html#RCL-017)
- [An amphibious assault that cannot land](../game_content/rules/html/index.html#RCL-018)
- [When the patrol decides to fight](../game_content/rules/html/index.html#RCL-020)
- [A battle where neither side can fire or retreat](../game_content/rules/html/index.html#RCL-023)

### Confirm part of an earlier answer

These do not reopen the developer’s original ruling.

- [RCL-019](../game_content/rules/html/index.html#RCL-019) — Does damage by side imply one railroad per border?
- [RCL-055](../game_content/rules/html/index.html#RCL-055) — Will v4.4 let a continuing force avoid a submarine’s fire?
- [RCL-059](../game_content/rules/html/index.html#RCL-059) — Did the rules author confirm that recalling a diplomat resets progress?

## Open elsewhere

- [Already raised in Discord](../game_content/rules/html/index.html#RCL-049)
  separates open cases from [answers by players](../game_content/rules/html/index.html#RCL-080).
  Each entry links to the original discussion.
- **What is not built or not measured yet:**
  [open work](plans/japan_china_full_rules_plan.md#5-open-work) on the campaign
  and [known gaps](design/README.md#known-gaps) of the learning system.
- **Design choices that need an experiment, not a ruling:** the
  [open design questions](design/README.md#open-design-questions), such as
  whether the final wealth gap is the right goal.
- [World map source checks](map_audits/full_world/uncertain.md) distinguish
  missing evidence from the decisions above.

## Answered

- **Q-045.** On 30 December 2026 the owner chose [national silhouettes with stack counts](../web/world/README.md#pieces) on traced tiles.
- **Q-046.** On 30 December 2026 the owner chose [shared placement](../web/world/README.md#pieces). Players can arrange their own forces at any time. The host can reset the layout.
- **Q-044.** [River transfers](../game_content/scenarios/world_1936/README.md#table-choices) are configurable in the world game. The training campaign keeps its existing movement.

An answered question is listed here with its number, the answer, the date and
the page that now states it.

- **Q-001**, Mongolia at war with the CCP. Answered on 22 November 2026 by the
  game's developers, as the owner reported: Mongolia may attack land that was
  originally a warlord's, the CCP's or the KMT's, and the attack puts it at war
  with every Chinese nation outside its own alliance, so never with the CCP; a
  nation of the Allies that attacks such land in the full game is never put at
  war with the KMT. It replaces the owner's answer of 19 November 2026, to
  follow the printed rules for now, under which Mongolia could never make the
  attack. Stated in
  [rule clarification RCL-022](../game_content/rules/clarifications.md#rcl-022-an-attack-on-land-that-was-chinese-at-the-start)
  and [the politics page](engine/politics.md#invading-china).
- **Q-002**, Chinese land that Japan holds. Answered on 19 November 2026, and
  kept by the developers' answer of 22 November: the printed owner decides, so
  an attack on such land is an attack on China whoever holds it. Stated in the
  same two places.
- **Q-003**, one list of marks for each kind of thing. Answered on 18 November
  2026: yes, with the four bombing-reduction marks added. The engine's mark
  table now says which kinds of thing the rules put each mark on, and the input
  asks about a mark only there. Stated in
  [the network's input, section 8](design/network_input.md#8-features-removed-as-impossible)
  and [names held as numbers](engine/names.md#what-a-mark-is).
- **Q-004**, features whose value never changes. Answered on 18 November 2026:
  remove them, and the `player` family with them; the encoder reports a
  position that breaks one. Stated in
  [what the global features ask about a nation](design/network_input.md#what-the-global-features-ask-about-a-nation).

- **Q-006**, the KMT after the CCP comes back. Answered on 21 November 2026:
  the printed words decide, so once the CCP has been eliminated the KMT may
  attack warlords and Mongolia for the rest of the game, even after the CCP
  has units again. Stated in [the politics page](engine/politics.md#1-war)
  and [the archived source checks](../game_content/rules/source_answered_questions.md).
- **Q-007**, self-play stopping at each training iteration's end. Answered on
  17 November 2026: self-play never stops; network updates run beside the games.
  Stated in [the training loop](design/README.md#91-the-training-loop) and
  [running training on the Mac](design/README.md#92-running-training-on-the-mac).
- **Q-008**, when self-play takes up new networks. Answered on 17 November 2026:
  every game at once, between two inference batches. Stated in
  [the training loop](design/README.md#91-the-training-loop).
- **Q-009**, one network for the three alliances. Answered on 17 November 2026:
  build it as a mode and compare it with three networks in matched runs, then
  keep it if it learns at least as well. Stated in
  [one training step](design/README.md#84-one-training-step-and-one-network-update);
  the runs are in the
  [record of the comparison](archive/records/one_network_comparison_2026_11_17.md).
- **Q-010**, one network for the three alliances by default. Answered on 18
  November 2026: yes, although its action probabilities fit its searches
  slightly less well; `--networks three` keeps a network for each alliance.
  Stated in
  [one training step](design/README.md#84-one-training-step-and-one-network-update)
  and [known gaps](design/README.md#known-gaps).
- **Q-011**, the memory the rest of the Mac uses. Answered on 20 November
  2026: on macOS the supervisor also asks a run to stop safely when the Mac's
  memory pressure stays critical for 10 seconds or the swap in use grows by
  4 GB after the training process starts, and it keeps the run's own limit of
  30 GB. Stated in
  [long unattended runs](../studies/campaign/README.md#long-unattended-runs)
  and [running training on the Mac](design/README.md#92-running-training-on-the-mac).
- **Q-012, first part**, a game process that crashes. Answered on 20 November
  2026: training loses only the games that process had not finished and goes
  on, with a new game process in its game slots; whether to pause training to
  look for the defect stays open as Q-012. Stated in
  [running training on the Mac](design/README.md#92-running-training-on-the-mac)
  and [long unattended runs](../studies/campaign/README.md#long-unattended-runs).
- **Q-012, keeping a failed position**. Answered on 20 November 2026: a move
  that the engine accepted and then failed on, in the game or in the search,
  keeps the position before it and the move, which the game process writes at
  once, and `tools/replay_failed_move.py` replays it. Stated in
  [running training on the Mac](design/README.md#92-running-training-on-the-mac).
- **Q-012**, looking for the defect behind the game process crashes. Answered on
  21 November 2026: yes. Training stopped from 07:40 that day; the five crash
  reports, the code and about 29,000 decisions under ThreadSanitizer and
  AddressSanitizer found no defect
  ([record](archive/records/crash_diagnosis_2026_11_21.md)). The training build
  now keeps two checks that stop an out-of-bounds index or a stale SlotMap
  iterator where it happens, and a run keeps each game's move log, the crash
  report and the allocator's message for the next crash. Stated in
  [running training on the Mac](design/README.md#92-running-training-on-the-mac)
  and [known gaps](design/README.md#known-gaps).
- **Q-013**, how many games a network update learns from. Answered on 20
  November 2026: choice B, so training keeps 1% of each game's decisions as training samples and 25,000 in its replay buffer, those of about 1,700 games,
  instead of 5% and 8,000, those of about 110
  ([record](archive/records/replay_buffer_fit_2026_11_20.md)). Stated in
  [how often a training sample is drawn](design/README.md#87-how-often-a-training-sample-is-drawn)
  and [training on the Mac](../studies/campaign/README.md#training-on-the-mac).
- **Q-014**, a land battle that no unit can end. Answered on 22 November
  2026: when no unit of either side could roll a die in the next combat round,
  the attacker retreats as its only action, and its units with nowhere to go,
  those that came from the sea or by air drop and land units with no Friendly
  zone to go back to, are eliminated; a retreat by choice that leaves only such
  units eliminates them at once. In the case that raised it, Japan's
  Anti-aircraft Artillery landed from the sea is eliminated when Japan's
  Self-propelled Artillery retreats, and the KMT keeps Manchuria-Rehe
  ([record](archive/records/land_battle_without_end_2026_11_20.md)). Stated in
  [rule clarification RCL-023](../game_content/rules/clarifications.md#rcl-023-a-land-battle-that-no-unit-can-end)
  and [the land combat page](engine/land_combat.md#2-a-battle-one-combat-round-at-a-time).
- **Q-015**, the weight of the value loss. Answered on 21 November 2026: test it
  first on the training samples saved by the training run of 19 to 21 November. Trained from generation 3 on
  1,324 saved games at weights 1, 10, 50 and 200, no weight above 1 predicted 330
  held-out games better; every copy did best after drawing each training sample
  once or twice and then fit its training games instead
  ([record](archive/records/value_loss_weights_2026_11_21.md)). So the loss stays
  as it is. Stated in [the loss](design/README.md#81-the-loss).
- **Q-016**, how self-play spends its searches and plays its moves. Answered on
  22 November 2026: choice D. Whether a decision is kept as a training sample is
  drawn before its search; a kept decision is searched with 256 simulations and
  exploration noise, any other with 16 and none; self-play draws its move from
  the visit shares in game round 1 and plays the most visited action after it;
  and held-out evaluation plays 24 seeds instead of 6. In the training run of 19 to 21 November, which drew every move, 63% of the searched decisions played an action other than
  the most visited one, and 99 of every 100 searches kept no training sample
  ([record](archive/records/long_run_samples_2026_11_21.md)). Stated in
  [the move played](design/README.md#45-after-the-simulations-visit-shares-and-the-move-played),
  [which decisions are kept](design/README.md#71-a-training-iterations-games),
  [measuring strength](design/README.md#10-measuring-strength) and
  [training on the Mac](../studies/campaign/README.md#training-on-the-mac).
- **Q-017**, which network the training run started on 22 November 2026 begins
  from. Raised and withdrawn on 22 November 2026, before an answer. The run's
  first 80 games, from a fresh network playing as choice D of Q-016 says, were
  narrow: a median of 502 decisions a game against 1,048 in the first games of
  the training run of 19 to 21 November, 39% of the actions ending a phase
  against 18%, and 7.8 land battles a game against 44.2; starting the run
  instead from the newest network of the training run of 19 to 21 November was
  recommended. By its network updates 56 to 69 the run's games had widened by
  themselves: a median of 694 decisions, 28% of the actions ending a phase, and 201 moves of a land unit a game against 54 at first, though still about 10 land
  battles a game ([record](archive/records/fresh_network_games_2026_11_22.md)).
  So the run goes on from the fresh network, as the owner chose.
- **Q-021**, where to run training at AlphaZero's and KataGo's scale. Answered
  on 24 November 2026: on the Mac (choice A), after "a few more rounds of
  optimization of the runs so that things are going as fast as it gets with
  limited compute we have here". Stated in the design document's
  [open question on sizes](design/README.md#how-big-should-the-network-and-the-search-be).
- **Q-020**, what to change in training first. Answered on 24 November 2026:
  none of the proposed checks. The owner holds that "coordinated attacks
  against china with no consequence is obvious going to get japan more reward",
  and that the small networks and searches of the runs so far could never learn
  them: training is to be sized to AlphaZero's and KataGo's scale, from a
  comparison of this game with theirs, and judged by steady gains over
  continuous training rather than by speed. Stated in the design document's
  [open questions](design/README.md#how-big-should-the-network-and-the-search-be);
  where to run it is Q-021, above.
- **Q-018**, how to go on looking for the game process crash. Answered on 24
  November 2026: stop looking, and train at full speed, crashes and all
  (choice C). The memory-checked part of the training run under the
  land-weighted score stopped at 10:40 after 637 network updates and 38.4 hours
  with no memory-checker report, where at the crash rate of the training run of
  19 to 21 November a report had a chance of 0.82 by its 595th network update
  ([record](archive/records/training_land_weighted_update_595_2026_11_24.md#the-memory-check)). The full-speed part, started at 10:42, was
  stopped at 11:01 at the owner's word, before its first network update, for
  the training itself to be looked at first (Q-020). Stated in the
  [known gaps](design/README.md#known-gaps) of the design document and the
  [list of runs](archive/runs.md).
- **Q-019**, two attacks on one land zone by Japan and Dadao. Answered on 24
  November 2026: no. Of the nations that share a Player Turn, a controlled
  minor power and the major power that controls it, only the first to attack
  a land zone may attack it in that turn, in any way, and an aircraft supports
  only a battle of its own nation. In the case that raised it, game 5967 of
  the training run under the land-weighted score, once Japan had declared its
  assault on Manchuria-Rehe, Dadao could no longer attack Rehe that turn
  ([record](archive/records/japan_dadao_one_zone_2026_11_23.md)). Stated in
  [rule clarification RCL-024](../game_content/rules/clarifications.md#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller)
  and [the politics page](engine/politics.md#one-attacker-for-each-land-zone).
- **Q-022**, whether self-play's search chooses the paths of 8 simulations
  before it asks the inference server about the states where they stopped, all
  in one inference request. Answered on 25 November 2026: yes, 8 (choice B),
  AlphaGo Zero's size. With inference batches overlapped on the GPU and 30
  concurrent games, it took self-play at 256×16 with KataGo's search from 2,761
  to about 7,600 network evaluations a second between network updates
  ([record](archive/records/self_play_speed_256x16_2026_11_24.md)). Stated in
  [section 4.7 of the design document](design/README.md#47-more-detail-on-the-search);
  training runs take `--simulations-per-request 8`.
- **Q-023**, whether a fast search, at a decision not kept as a training
  sample, counts the visits its root holds from the reused tree toward its 150
  simulations. Answered on 25 November 2026: yes, the fast searches only
  (choice C); a full search, whose visit shares are the training target, still
  runs its 800 new simulations. Along two games with a stand-in network the fast
  searches then asked for 82 network evaluations on average instead of 150, and
  the searches together for about 14% fewer
  ([record](archive/records/reused_visits_counted_2026_11_25.md)). Stated in
  [section 4.7 of the design document](design/README.md#47-more-detail-on-the-search).
- **Q-005**, the supervisor's count of cores. Answered on 25 November 2026:
  choice D, measure and warn. While a run plays, the supervisor measures the CPU
  cores its processes use in each minute, keeps the median of the last ten
  minutes in its status file and warns when that median reaches 9 cores, the
  allowance of 8 since 21 November and the bit over it the owner accepts ("a bit
  over 8 is fine, as along as it doesn't go to 9", 25 November), without
  stopping the run; a layout that goes over is changed by hand. Before a run
  starts it still counts a core for each game process, the inference server,
  the network updates and itself. Raised on 15
  November, when six game processes of four games, which counted 9 cores, kept
  about 9 busy and seven about 10
  ([record](archive/records/nine_core_layouts_2026_11_15.md)); on 25 November
  six of five games at 256×16 kept a median of 8.3 busy under the allowance of 8
  ([list of runs](archive/runs.md), `training-256x16-2026-11-25`). Stated in
  the campaign learning guide's
  [long unattended runs](../studies/campaign/README.md#long-unattended-runs)
  and in [section 9.2 of the design document](design/README.md#92-running-training-on-the-mac).
- **Q-025**, waiting continuing ships moving before a naval screening battle is
  fought. Answered on 27 November 2026: fix on `main` (choice A) while leaving
  the active frozen `3-four-games` run untouched. `waitingOnScreening` in
  `src/naval_movement.cpp` now locks continuing ships out of movement, fleet
  joins, loading and amphibious assaults until their screening battle resolves,
  covered by `waitingContinuingShipsWaitForScreeningBattle` in
  `tests/naval_movement_tests.cpp`. Stated in
  [naval operations](engine/naval.md#3-meeting-the-enemy-on-the-way).
- **Q-024**, what to do with the 256×16 training run after pure self-play
  failed to recover by network update 230. Answered on 29 November 2026:
  implement historical opponent diversity (`OpponentPool`, past checkpoints
  only so the scripted balanced policy stays strictly unseen for held-out
  evaluation) and a wider replay window on `main` (choice A), and start part
  `4-opponent-pool` from update 55's export (`generation-000036.pt`, the
  strongest balanced checkpoint in all three seats) seeded with diverse
  historical exports (updates 19, 55, 91, 163 and 230) on the fixed engine
  ([update-230 record](archive/records/training_256x16_update_230_2026_11_28.md)).
  Stated in [section 11 of the design document](design/README.md#search-guided-self-play-or-direct-policy-learning-and-which-opponents)
  and [the campaign learning guide](../studies/campaign/README.md#training-on-the-mac).
- **Q-029**, aircraft shut out of a zone where their nation had declared an
  amphibious assault. Answered on 6 December 2026: fix the engine (choice A).
  `AirRules::actions` in `src/air.cpp` no longer counts a declared landing as a
  battle already in the zone, so aircraft may attack the zone before or after
  the landing is declared, and the landing joins their land battle as it comes
  ashore; covered by `aircraftJoinALandingDeclaredBeforeThem` in
  `tests/naval_operations_tests.cpp`. Stated in
  [air missions](engine/air.md#2-missions) and
  [landings](engine/naval.md#6-transports-and-landings).
- **Q-030**, the run folders filling the Mac's disk: 203.5 GB, with 14.9 GB
  left. Answered on 6 December 2026: choice A. The checkpoints, backups,
  starting copies and most network exports of finished runs were deleted,
  1,442 files and 167.3 GB, keeping the running part, every export of the
  training run at 256×16 and the files that records and the owner's game name
  ([record](archive/records/disk_use_2026_12_06.md)). The training program now
  exports after every 24th network update by default and whenever a run stops
  (`RunConfig.model_export_every` and `train` in `studies/campaign/run.py`), and
  a run that has ended for good loses its checkpoints. Stated in
  [runs](archive/runs.md#files-deleted-on-6-december-2026), AGENTS.md and
  [training runs and resume](../studies/campaign/README.md#training-runs-and-resume).
- **Q-031**, whether the training program should keep less in memory: the last
  training step's gradients holding GPU memory between network updates, training
  samples kept uncompressed, and PyTorch loaded by the game processes. Answered
  on 7 December 2026: not now (choice C), since memory is not yet a constraint.
  The run held 12.2 GB of its 20 GB on 6 December
  ([record](archive/records/run_memory_2026_12_06.md)); the three cuts stay
  measured and unbuilt. Stated in
  [section 9.3 of the design document](design/README.md#93-what-a-larger-network-and-a-longer-search-cost),
  under *When memory would limit*.
- **Q-033**, whether self-play should start some of its games from the positions
  of the owner's games, or train toward the owner's actions. Answered by the
  owner on 24 December 2026: no. Self-play is to find its own strategies, as
  AlphaGo Zero did, and not lean on a person's; what it needs is a way to try
  coordinated attacks (Q-038 and Q-039). The owner's games stay tests. Stated in
  [section 10 of the design document](design/README.md#games-against-a-person).
- **Q-039**, what one choice in an attack is. Answered by the owner on 25
  December 2026: the land zone first (choice C, the owner's design of 24
  December). "Japan attacks Beiping" is one action, and the next ones say how
  many of each group of identical units go. Networks learned the practice problem
  best with it: +6.7 to +7.5 points in four conditions, against +6.0 to +7.3 with
  numbers of identical units in the list of all actions and +3.3 to +4.4 with one
  action for each unit ([record](archive/records/attack_designs_2026_12_24.md)).
  Stated in [the rules engine, section 3](engine/README.md#3-states-and-actions)
  and [section 2.3 of the design document](design/README.md#23-legal-actions-and-the-running-example).
