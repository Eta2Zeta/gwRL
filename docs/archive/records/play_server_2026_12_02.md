# Three whole games through the play page — 2 December 2026

On 2 December 2026 the owner asked whether they could play a trained network in
a real game interface. The play server (`studies/campaign/play.py`) and its page
([Play a network](../../../web/campaign_viewer/play.md)) were built that day.
This record is the check made before a person played: three whole eleven-round
games through the page in a browser, one as each alliance, against the newest
model export of the training run at 256×16
([list of runs](../runs.md#training-runs)), `generation-000264.pt` of its part
`5-opponent-pool`, with the server's settings as they are without options: 150
simulations a decision, no exploration noise, the most visited action, the
network on one CPU thread. No person played: the first decisions of each game
were chosen by the agent that built the page, the rest by a script. The
[evidence file](play_server_2026_12_02.json) holds every number below;
`summarize.py` in `studies/campaign/runs/play-page-check-2026-12-02` computes
them from the saved games, and `forward_pass_times.py` beside it measures the
forward pass alone.

- **All three games reached the final scores of game round 11, and each saved
  move log rebuilds its game.** The server rebuilt each game from its move log
  before it wrote the replay (`PlayGame._finish`), and
  `tools/replay_game_moves.py`, playing each log's moves from its seed, reached
  the final state and the final scores the log's last line records.
- **A searched decision of the network took about a second:** 0.98 s on
  average over 823 searched decisions of one game, 0.97 s at the median, 1.19 s
  at the 90th percentile and 2.09 s at most, beside the training run.
- **The longest wait for the network was 4.1 minutes**, for its 246 actions of
  one game round. The network's actions of a whole game round took 22 to 249
  seconds in game rounds 3 to 11, and all its searched decisions of a game
  about 14 minutes when the person's alliance was the Allies or the Comintern
  (inferred from the search times and the counts below).
- **Without the standing pass a person would be asked hundreds of times whether
  to declare war:** the server passed 791 declaration offers for the Comintern
  and 281 for the Allies in one game each.

## The games

| The person's alliance | Seed | Events | Dice rolls | Actions chosen through the page | Actions the server played for the person | The network's actions | Of them searched | Final scores: Axis, Allies, Comintern |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Comintern | 1293006003 | 2,036 | 100 | 92 | 911 | 933 | 856 | +19.25, −29.75, −89.15 |
| Axis | 19361941 | 1,266 | 159 | 628 | 78 | 401 | 233 | +16.65, −33.85, −86.15 |
| Allies | 424242 | 1,666 | 129 | 156 | 341 | 1,040 | 895 | +43.85, −55.65, −80.65 |

An event is one action or one dice roll. A searched action is one the network
chose among two or more legal actions; the others were its only legal action.
The actions the server played for the person were passes on declaration offers,
791 for the Comintern and 281 for the Allies, and the person's only legal
action, 120, 78 and 60 times (`PlayGame._automatic`). The Axis was offered no
declaration, in this game or in the 192 games of the head-to-head match named
below.

The actions chosen through the page were of 39 kinds, listed in the evidence
file: 12 as the Comintern, 35 as the Axis and 8 as the Allies. The engine has
more: 240 random games met 93 kinds on 14 November
([record](move_census_2026_11_14.md)).

## How long the network takes

The search times are those of the Comintern game from its 140th event, in game
round 2, to its end; the server did not record them before.

| Searched decisions of the network | Count | Mean | Median | 90th percentile | Longest |
| --- | ---: | ---: | ---: | ---: | ---: |
| All | 823 | 0.98 s | 0.97 s | 1.19 s | 2.09 s |
| With a new search tree | 56 | 1.05 s | 1.02 s | 1.25 s | 1.56 s |
| With the reused tree, after an action of the network | 271 | 0.95 s | 0.94 s | 1.22 s | 1.70 s |
| With the reused tree, after an action of the person | 487 | 0.99 s | 0.97 s | 1.16 s | 2.09 s |
| With the reused tree, after a dice roll | 9 | 0.98 s | 1.01 s | 1.03 s | 1.11 s |

A search with a new tree runs its whole budget of 150 simulations, each with one
network evaluation at most, so a network evaluation with the search's own work
took about 7 ms (inferred from the 56 searches).
The reused tree saved about a tenth of a search's time after the network's own
action and less after the person's, which here was nearly always a pass the
server played for the person. How many visits a root held from the reused tree
was not recorded.

The network's actions took 21.9, 23.9, 26.5, 248.9, 35.5, 160.5, 94.5, 74.3 and
103.9 seconds in game rounds 3 to 11, and 18.7 seconds in what was timed of game
round 2. Between two of the person's own choices the network acted 15 times,
for 24 seconds at the median; the five longest waits were 249, 161, 102, 87 and
74 seconds, with 246, 161, 115, 99 and 92 actions of the network. All 823
searches together took 808 seconds, so the game's 856 searched decisions took
about 14 minutes (inferred).

The Allies game took 849 seconds from its start to its end with 895 searched
decisions of the network, and the Axis game 737 seconds with 233. Those times
include the choices made through the page, 628 in the Axis game, which the
browser pane slowed while it was hidden, so they bound the network's time from
above and do not measure it. At the Comintern game's mean, 233 searched
decisions take about 4 minutes (inferred).

## The forward pass alone

The search asks the server's network about one state at a time
(`PythonSearchEvaluator::evaluate` in `src/python_bindings.cpp`). After the
games, `forward_pass_times.py` timed the same network (`load_network` in
`studies/campaign/play.py`) on 48 states of one random game, with 44 legal
actions on average, beside the training run:

| States in one forward pass | Milliseconds a state, one CPU thread | Milliseconds a state, two CPU threads |
| ---: | ---: | ---: |
| 1 | 6.2 | 8.8 |
| 2 | 4.6 | 6.3 |
| 4 | 3.5 | 4.6 |
| 8 | 3.1 | 3.4 |
| 16 | 3.6 | 3.1 |

One state at a time, as the server evaluates, a second thread made the forward
pass slower, not faster. Eight states in one forward pass took half the time a
state. So more threads would not shorten the network's turns, and a search that
handed the network several states at once could at most halve them (inferred:
no such search was run).

## Declaration offers and how much there is to choose

The adapter offers a declaration of war, before every action of the nation whose
turn it is, to each alliance that could declare
([the rules engine, section 6](../../engine/README.md#6-actions-taken-out-of-turn)).

- **The person's offers.** The script never declared war, so the Comintern was
  offered a declaration 791 times and the Allies 281 times, each passed by the
  server.
- **The network's offers.** The network answers an offer with a search like any
  other decision. As the Allies it passed 21 offers and then declared war on
  Japan in the Comintern game, and passed 25 in the Axis game, where Japan's
  attack began the war. As the Comintern it declared war on Japan at its first
  offer in both of its games. In the 192 games of the head-to-head match of
  1 December between two earlier networks of the same run
  ([record](head_to_head_pool_189_vs_update_55_2026_12_01.md)) the Allies passed
  12.9 offers a game on average, 14.5 at the median and 94 at most, and the
  Comintern 0.24 on average and 4 at most.
- **How much there is to choose.** The network chose among two or more legal
  actions 726 and 818 times a game as the Axis, 130 and 135 times as the Allies
  and 98 and 77 times as the Comintern. The start page's notes on the three
  alliances give these as about 750, 130 and 90 choices a game. With every
  decision counted, also those with one legal action, the networks of the
  head-to-head match made 928, 256 and 195 decisions a game on average.

## How it was played

The server ran from the repository root, with the code as it stood on top of
commit `3a70d50`, as `./.venv/bin/python -m studies.campaign.play --port 8770`
with `--games-dir` naming a scratch folder; the three games were moved from
there into the run folder's `games` when they had ended. The page was open in
the built-in browser of the Claude desktop app. The Mac
(M4 Max) was running the training run's part `5-opponent-pool` on the GPU and on
6.5 to 6.9 CPU cores, by two readings of `ps` at 16:22.

- **By hand.** The agent chose the first decisions of each game with clicks on
  the list and on the map. As the Comintern, its first 19 choices, in game
  rounds 1 and 2: an answer to a
  declaration offer, the standing pass, Production, a land move made by choosing
  a stack and then a marked zone, taking a move back, a land battle with a
  casualty and a retreat, and the recruitment and influence rolls. As the Axis,
  31 of its 628 choices: research, purchases found with the list's filter, a
  fleet order with its ships added two at a time and its route chosen on the
  map, loading units aboard transports, an attack that starts wars and its
  question, which named nine nations, an assault from the sea chosen on the map,
  air support, a land battle with casualties, landing aircraft on a carrier by a
  click on the map, shore bombardment and placing units on the map. As the
  Allies: the question before a declaration of war, answered no, the standing
  pass and Production.
- **By the script** (`stand-in.js` in the run folder), pasted into the page. At
  each of the person's decisions it took one row of the page's list at random
  and played it with the page's own function, the one a click on the row calls,
  or ended the phase: when nothing else was listed, one time in five when the
  phase could end, and after 30 choices in one phase. It answered none of the
  questions the page asks before an action that cannot be put right, and it
  never used the map.
- **Closing and resuming.** The page was still being changed, so the server was
  stopped and started again during two of the games, and each then went on from
  its saved moves (`PlayGame.resume`): the Comintern game before its 7th, 30th
  and 140th events, and the Axis game before its 40th, 53rd and 102nd. The move
  logs show it, because a resumed game's first search starts with an empty
  tree. The Comintern game's last resume was by the version of the server that
  records the search times. The Allies game was played without a break.

## What it shows and does not show

It shows that a whole game can be played to its final scores through the page as
each alliance, that every decision which came up could be answered from the
list, that a game closed and resumed three times is still rebuilt by its move
log, and how long the network takes with these settings beside a training run.

It does not show how the network fares against a person: the script's choices
were random, and its final scores say nothing about a person's. It does not show
whether a person finds the page clear or quick enough, since none has played. The
map was used only in the decisions made by hand. Kinds of action that did not
come up were never played through the page. The times are for one network size
and a Mac that was also training; no game was played with more threads or with
more or fewer simulations, and nothing was timed on an idle machine.
