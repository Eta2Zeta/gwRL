# Which rolls pass a research attempt — 3 December 2026

Two checks of the engine as of commit `67038bf`: which faces of the
twelve-sided die pass a research attempt, for each of the sixteen technologies;
and how many research attempts a game holds, counted in four games saved by the
[play server](../../../web/campaign_viewer/play.md). The scripts and their
outputs are in `studies/campaign/runs/research-roll-check-2026-12-03/`; the
[evidence file](research_roll_2026_12_03.json) holds both outputs and the
SHA-256 of each game's `steps.jsonl` as it was read.

## What the rulebook prints

Rule 8.2 (rulebook page 45) says that the technology chart "lists the
technologies that can be developed and the die roll needed to pass each stage
of development". The chart on that page prints one number with a plus sign in
each of a technology's four columns, Stage I, Stage II, Stage III and Complete:
"7+" for eight technologies, "8+" for six and "9+" for two. The project's check
of that chart (`research_chart` in
`game_content/scenarios/japan_china_1936/catalog_source_checks.json`) reads the
numbers as the lowest roll that succeeds, and the
[core rules ledger](../../rules/core_rules_ledger.md), row R045, says the same:
the chart's numbers are "successful high-roll thresholds, not generic combat
hit-under tests". The catalog holds each technology's four numbers as
`thresholds` (`game_content/catalog/gw36_v43/technologies.json`).

## Every face of the die, on each technology

`faces.py` played seed 0 of the full game to Japan's first Production Phase,
every earlier choice ending a phase or declining. There, for each of the
sixteen technologies and each face from 1 to 12, a copy of the game made the
research attempt at Tokyo's Major Factory, the only place the engine offered
research at, with that face as the die (`apply_chance_outcome` of the game
interface), and the script read whether the technology had reached stage 1.

| The chart prints | Technologies | Faces that passed in the engine | Faces the chart's number asks for |
| --- | --- | --- | --- |
| 7+ | Advanced Mechanized Infantry, Advanced Artillery, Radar, Anti-Submarine Warfare, Improved Factories, Improved Construction, Airborne Doctrine, Amphibious Doctrine | 1 to 7: 7 of 12 | 7 to 12: 6 of 12 |
| 8+ | Heavy Armor, Jet Fighters, Long-range Aircraft, Advanced Submarines, Large Ship Construction, Improved Logistics | 1 to 8: 8 of 12 | 8 to 12: 5 of 12 |
| 9+ | Heavy Strategic Bombers, Strategic Rockets | 1 to 9: 9 of 12 | 9 to 12: 4 of 12 |

The engine passes a stage when the die shows at most the technology's number
(`applyEconomyChance` in `src/economy.cpp`), and its own test of research
passes a stage with a die of 1 (`research` in `tests/economy_tests.cpp`).

A technology has four stages. At one attempt a game round on the same
technology, the average number of attempts that completes it, four divided by
the chance of one attempt, is 6.9 in the engine and 8 by the chart for a 7+
technology, 6 and 9.6 for an 8+ technology, and 5.3 and 12 for a 9+
technology. These averages are worked out from the chances, not measured.

## Research attempts in four saved games

`count_research.py` read every research attempt, with its die, from the saved
events of three whole games of eleven game rounds played through the play page
on 2 December 2026 against the model export `generation-000264.pt` of the
training run's part `training-256x16-2026-11-25/5-opponent-pool`
([record](play_server_2026_12_02.md)), and of the owner's game against
`generation-000288.pt`, started on 2 December 2026 at 17:29, as it stood at its
148th event in game round 2. In all four only Japan researched. In the game as
the Axis of 2 December, a script chose Japan's research at random from the
page's list; in the other two whole games the network chose it.

| Game | Who chose Japan's research | Attempts | Stages passed in the game | Passes expected at the engine's chances | Passes expected at the chart's chances | Furthest stage reached |
| --- | --- | --- | --- | --- | --- | --- |
| As the Comintern, seed 1293006003 | The network | 5 | 4 | 3.3 | 2.2 | Long-range Aircraft, stage 3 of 4 |
| As the Axis, seed 19361941 | A script, at random | 11 | 6 | 6.5 | 5.4 | Advanced Mechanized Infantry and Amphibious Doctrine, stage 2 |
| As the Allies, seed 424242 | The network | 10 | 6 | 6.5 | 4.3 | Large Ship Construction, stage 3 |
| The owner's game as the Axis, seed 1162807568, two game rounds | The owner | 2 | 1 | 1.3 | 0.8 | Long-range Aircraft, stage 1 |

In the owner's game, both attempts were for Long-range Aircraft, an 8+
technology, at Tokyo's Major Factory. In game round 1 the die showed 6 and the
engine passed Stage I; the chart's "8+" asks for 8 or more. In game round 2
the die showed 12 and the engine did not pass Stage II; by the chart a 12
passes.

## What this shows and does not show

It shows that the engine passes a research stage on a low roll, at or under the
chart's number, where the chart's plus sign and the project's own reading of it
ask for a high roll, that number or more. Each attempt is then more likely to
pass than the chart makes it, by 1 chance in 12 for a 7+ technology, 3 in 12
for an 8+ technology and 5 in 12 for a 9+ technology, and the two technologies
the chart makes hardest are the easiest. Whether to change the engine is
[Q-028](../../questions.md#q-028-should-a-research-attempt-pass-on-a-high-roll-as-the-technology-chart-prints).

It does not show what the difference does to play. No technology was completed
in the three whole games, whose eleven game rounds leave Japan about one
attempt a round, and three games say nothing about how often one is completed.
It does not show how the networks would choose their research at the chart's
chances.
