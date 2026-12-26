# Play a network

A page in the browser on which a person plays a whole game of the 1936–1941
China campaign against a trained network. The person takes one alliance; the
network plays the other two. The page is the
[Campaign Observatory](README.md)'s board and panels with a panel for the
person's decision, and a local server holds the game, plays the network's
decisions and saves everything. Nothing here trains a network: games are only
saved.

## Start a game

From the repository root:

```sh
./.venv/bin/python -m studies.campaign.play
```

Open the printed address, `http://127.0.0.1:8770/`. The start page asks for:

- **Your alliance.** The Axis plays Japan, the Allies the KMT and the warlords
  that join it, the Comintern the CCP and Mongolia.
- **The network**, as a model export. The list holds the newest exports under
  `studies/campaign/runs/`, newest first, or the files and folders given with
  `--models`. An export can be played when its network reads the network input
  this engine writes, whatever code wrote the export
  (`load_network` in `studies/campaign/play.py`, which checks it as
  `load_opponent_export` in `studies/campaign/model_export.py` does); the list
  says of each other export why it cannot be played.
- **The seed** of the game's dice. The same seed and the same actions give the
  same game.
- **Simulations a decision**: how long the network's search is at each of its
  decisions, 150 unless changed (`--simulations` sets what the page proposes).

The network's search is the C++ search of self-play
([how gwRL learns, section 4](../../docs/design/README.md#4-choosing-an-action-search)),
set as a fast search of training is
([section 7.1](../../docs/design/README.md#71-a-training-iterations-games)): no
exploration noise, no depth limit, and a budget that counts the visits its
reused tree already holds. It plays the most visited action. The network runs
on the CPU and never on the GPU, so a game can be played beside a training run.

**How long the network takes.** With 150 simulations a searched decision of the
256×16 network took about a second on one CPU thread of the Mac beside a
training run, 0.98 s on average in one game. All the network's decisions of a
game then take about 14 minutes when the person plays the Allies or the
Comintern and about 4 when the person plays the Axis (inferred from the counts
of its decisions), and its longest turn kept the person waiting 4 minutes.
Fewer simulations shorten its turns, because most of a search's time is its
network evaluations, one for each simulation at most. More threads
(`--threads`) did not help when two were tried: the search asks the network
about one state at a time, and that forward pass took 8.8 ms with two threads
against 6.2 ms with one
([record](../../docs/archive/records/play_server_2026_12_02.md)).

Ctrl-C stops the server. The game is saved after every action, so nothing is
lost: start the server again and choose **Resume** on the start page, or give
the game's folder name with `--resume`.

## Your decision

At each of your decisions the panel **Your decision** lists every legal action,
the same list the network chooses from at its decisions
(`CampaignAdapter.legal_actions` in `studies/shared/campaign_adapter.py`), but
for an attack on a land zone, which the network orders in parts and a person at
once. The page knows no rule: a button or a marked zone always stands for an
action of that list, and every action of the list can be reached from the panel.

- **Groups and stacks.** The actions are grouped by what acts: land units,
  aircraft, ships, units aboard transports, battles, purchases and so on. Units
  a person cannot tell apart, of one type and one state in one zone, are one
  stack, such as "Infantry ×3 · Nanking", and the stack's choices say what it
  can do. Choices that read the same but for the zone they go to make one
  sentence with a blank and a button for each zone: "Land in …" followed by
  Korea, Rehe, Tokyo. Other choices stand as rows. A stack of several units
  has a switch, **A click acts with one unit · all 3**: with all chosen, a
  button or a row plays the action for each unit that can, one after another.
  Where one thing can be done in several ways, such as an aircraft's routes to
  one zone or the empty transport a unit boards, the button plays the first,
  shortest way; **Every way, one by one** under the stack lists every action of
  the stack as a row, each way and each unit apart.
- **Colours.** One colour means one thing, in the list and on the map, as the
  key above the list says. Green marks your units that can act: their stacks
  in the list, and their zones on the map; grey, those that cannot act now.
  What a choice does gives its row or
  button its colour (`TONES` in `studies/campaign/action_text.py`): yellow, a
  unit or a piece goes to a zone and stays there, a move, boarding, going
  ashore, a landing, a placement; red, an attack, which starts or joins a
  battle or a war; blue, an aircraft stays in the air; brown, a unit is lost;
  violet, a die decides, as in research; teal, it costs IPP. A choice of none
  of these, such as starting a fleet order, has no colour.
- **The map.** Zones where you can act are outlined in green: where your units
  can act, and in Production where a factory or a shipyard of yours stands.
  Choose a zone to list what stands in it, its units' actions first, then what
  can come to it from elsewhere. Choose a stack, in the list or by being the
  only one in the zone, and the zones it can go to are marked in the colour of
  what a click there does: yellow where it goes, red where it attacks, blue
  where it could only fly over without landing. Choose a yellow or red zone and
  the move is played. A fleet under orders, a retreating unit and a landing
  aircraft are marked the same way at once, and so are the battles to fight in
  Combat and the zones that can take a finished unit in Place Units. Moving the
  pointer over a row, a zone button or a marked zone draws the route and
  outlines the zones in dark dashes. Esc drops the choice.
- **Attacks on land.** In Combat Movement the zones you can attack are outlined
  in red. Choose one, and a form lists the stacks that can go there, land units
  before aircraft, each with a number to set; **Attack with 5 units** orders the
  attack, and asks first if it starts a war. Or choose a stack and then the red
  zone. Aircraft that cannot start the war themselves go only with a land unit,
  and the form says so. An attack of this turn takes more units in the same way:
  the server orders it again with them, in its place, and asks first if a later
  move of yours no longer fits (`PlayGame.attack` in
  `studies/campaign/play.py`). In **What you have done this turn** an attack is
  one line, "Attack Beiping with a Cavalry from Eastern Manchuria and 2 Infantry
  from Rehe", with **change**, which opens the form with these numbers, and
  **take back**. Should another alliance have to decide something once your first
  unit is there, the form comes back for the units that have not gone yet. The
  network chooses the zone first and then the number of one stack after another
  ([the rules engine, section 3](../../docs/engine/README.md#3-states-and-actions)).
- **Buying and placing units.** A unit is bought for no place. The engine asks
  where it goes only in Place Units: at a factory, or for a ship at a shipyard,
  that has capacity left
  ([economy, sections 3 and 4](../../docs/engine/economy.md#3-buying)). So in
  Production, choosing a zone with a factory or a shipyard of yours lists first
  the units to build, those you can buy and the ships whose next stage you can
  pay, and then what is bought for the zone itself, such as a base or a
  fortification. The units on offer stand in a table, with each one's price,
  attack, defence and movement as printed, and what it carries; a click on a
  line buys one. A ship built in stages shows its first payment and what all of
  them come to. A line above them names what stands in the zone and how many
  units it can turn out this turn, the capacity the engine noted when the turn
  began (`ActionText.production` in `studies/campaign/action_text.py`). Which
  zones list a unit comes from the unit's row of the build chart, which says
  whether it is placed at a factory or a shipyard
  (`ActionText.production_sites`). Militia and upgrades need neither and stay
  in the full list. Under a zone's list a line says how many choices belong to
  no zone, with **Show everything**. In Place Units an upgrade is no new piece
  to place: it reads **Upgrade: Militia to Infantry**, and its rows name each
  unit or facility it can replace, such as "the Militia in Rehe".
- **Research.** Production begins with research, for a major power: one
  attempt for each Major Factory, then **Finish research and go on to
  purchases**. Each choice names the technology, the stage it has reached and
  the rolls of the twelve-sided die that pass the next stage, as the engine
  has them: "passes the stage on a roll of 1 to 8: 8 chances in 12" for
  Long-range Aircraft (`ActionText._economy_research`, from the technology's
  number for that stage and `applyEconomyChance` in `src/economy.cpp`), and
  under it what the technology gives, as the catalog describes it. The
  rulebook's technology chart prints that number as "8+", the roll needed or
  more; whether the engine should follow it is
  [Q-028](../../docs/questions.md#q-028-should-a-research-attempt-pass-on-a-high-roll-as-the-technology-chart-prints).
- **Money.** In Production and Place Units the head of the panel gives the
  nation's treasury and the income it collects as its turn ends, and where
  that income comes from: "15 from the 11 zones Japan holds; 0 from Chinese
  land: +1 for each of Beiping, Hopeh, Shantung, Nanking, Hunan and Kwangtung
  it holds" (`ActionText.income` in `studies/campaign/action_text.py`;
  [economy, section 1](../../docs/engine/economy.md#1-money)).
- **What you have bought and done.** In a phase of your own nation the head of
  the panel keeps two blocks. **What you have bought** lists what the nation
  bought or paid a stage of this turn, each with its price and when it is
  placed; what waits from earlier turns, with what is still to pay; and how
  many units and ships its factories and shipyards can place this turn
  (`ActionText.queue` in `studies/campaign/action_text.py`, read from the
  construction queue of the game's state). It stands open in Production, once
  research is chosen, and in Place Units, and is one line in the other phases.
  **What you have done this turn** lists, phase by phase, your own moves in
  order, each sentence once with the number of times you made it, and under
  each what followed from it, as the saved events record it: after a roll, the
  face the die showed and what the roll did, "rolled 7, the research
  succeeded: stage 1 of 4 reached" (`PlayGame._roll_outcome` in
  `studies/campaign/play.py`); the units each side lost (`PlayGame._losses`);
  the land that changed hands. Each battle has a line of its own, "Land battle
  in Suiyuan", with each side's rolls, "Japan rolled 3 dice: 1 hit", and its
  losses. Closed, the block still shows the last line.
- **What a zone holds.** Zoomed in, the map's labels list each zone's units by
  type with their numbers ([the Observatory's guide](README.md) says when);
  units aboard a ship that are declared into an amphibious assault read
  "landing", in red. With a zone chosen, a line under the decision says who
  holds it and which units stand in it, in the same words; the location
  inspector below has the rest. Pointing at a row that goes to a zone, such as
  an attack, says the same of that zone.
- **Units that cannot act.** In Combat Movement and Noncombat Movement, your
  units that no legal action moves are listed too, in grey, each with why, as
  the game's state records it (`ActionText.held` in
  `studies/campaign/action_text.py`). They stand in a chosen zone's list under
  their heading, after the stacks that can act, so that a zone where only such
  units stand can be chosen as well; the whole list ends with all of them,
  folded, one type held for one reason in several zones as one entry; and the
  filter finds them by the words typed. "Naval Transport ×3 · sea zone P32:
  Each is landing its cargo in Hunan, and a ship that unloads moves no further
  this turn (rulebook 9.4.3, page 58)." The reasons follow the engine's own
  tests, the most telling first: cargo declared into a landing; a ship that
  has unloaded; a unit in a battle; a skeleton crew or a damaged port; in
  Noncombat Movement a unit that moved in Combat Movement; a unit that came
  ashore; an attrition attack; a unit placed or repaired this turn; a strategic
  move; movement used up. A unit with none of these is told what the phase
  offers: in Combat Movement a land unit can only attack or board a transport,
  and a Militia only in its Home Country. Before a landing the heading of the
  units aboard says what it costs: once a unit lands or goes ashore from a
  ship, that ship moves no further this turn, so it should be sailed where it
  is to end the turn first (`ActionText.group_notes`;
  [naval operations, section 6](../../docs/engine/naval.md#6-transports-and-landings)).
  Once landings are declared in Combat Movement, the heading of the ships says
  how shore bombardment comes: it is chosen in the Combat phase as each landing
  begins, up to one ship for each unit landing, from the ships that can bombard
  in the landing's sea zone then (rulebook 10.8.2, page 70), so the note names
  each landing, its sea zone and the ships there that can bombard now, and that
  more must sail there before Combat Movement ends
  (`ActionText.bombardment_note`).
- **Moves into your own land.** Combat Movement offers a land unit only
  attacks and boarding a transport, so a zone of yours next to the unit is not
  among its choices. With a zone chosen, the heading of its land units names
  those zones: "Beiping, Shantung and Shensi, next to Hopeh, are your own land.
  A move into your own land is no attack, so Combat Movement does not offer it:
  it is made in Noncombat Movement, by units that did not move in Combat
  Movement (rulebook 7.3, page 44, and 11.1, page 74)." Land across a narrow
  crossing, such as Hainan from Kwangtung, is named as such, since outside
  combat only infantry-class units cross (rulebook 1.9, page 16)
  (`ActionText.zone_notes`;
  [movement, section 3](../../docs/engine/movement.md#3-combat-movement-and-noncombat-movement)).
- **Units that cannot take a hit.** When you choose a casualty in a land
  battle, the heading of the casualties names your units in the battle that
  the choice leaves out, and the rule that does: "Your 3 Infantry, which
  attacked from Hunan, cannot take this hit while your 2 Marines from the sea
  are still fighting: in an amphibious assault, the land units landing from the
  sea are taken as casualties before the other land units, those attacking
  overland or dropped from the air, in every combat round (rulebook 10.8.3,
  page 70)." The limits, and their order, are the engine's
  ([land combat, section 2](../../docs/engine/land_combat.md#2-a-battle-one-combat-round-at-a-time));
  the page reads them from the hit being chosen and the units' marks
  (`ActionText.casualty_limits` and `casualty_note`). The battle box above
  lists who fights with what.
- **Ending a phase.** The green button at the foot of the panel, when the rules
  allow the phase to end. It asks first, as does every action that cannot be
  put right later: a declaration of war, an attack that starts one, giving a
  captured zone away, giving up an aircraft. For an attack on a nation you are
  not at war with, the question names every nation the attack would put you at
  war with, and says how many unaligned warlords would join a side at the end of
  the Combat Phase; the server finds both by trying the attack on a copy of the
  game (`PlayGame._new_wars`, `_warlords_choosing`). When the rules do not let the phase end, a line
  stands where the button would, and says why as far as the game's state
  shows it (`ActionText.blocked` in `studies/campaign/action_text.py`): which
  aircraft are still in the air in Noncombat Movement; in Combat Movement,
  which aircraft sent on a mission may have nowhere to land afterwards, with
  the moves each has left, since the engine ends that phase only once every
  aircraft in the air can land as the airfields and carriers stand
  (`AirRules::phaseComplete` in `src/air.cpp`); that research is not finished;
  that battles remain to be fought; or that something paid for can still be
  placed, which Place Units asks for before it ends
  (`EconomyRules::phaseComplete` in `src/economy.cpp`).
- **Aircraft.** In Noncombat Movement an aircraft's flight must end on the
  ground before the phase can end
  ([air operations, section 1](../../docs/engine/air.md#1-one-flight-per-turn-and-it-must-end-on-the-ground);
  `AirRules::phaseComplete` in `src/air.cpp`). **Land in** a zone, or on a
  carrier, flies the aircraft there and lands it, and so does a click on a
  marked zone. **Fly to** a zone **without landing** moves it and leaves it in
  the air, to fly on or to land later; its stack then reads "in the air". Where
  a stack can land, its flights that do not land wait folded under their
  sentence, "Fly to … without landing: 19 zones". Blue stands for the air
  throughout. A landing is yellow, like any place a unit goes, and a flight
  that stays in the air is blue; the stack of an aircraft in the air is blue
  with a ✈ mark. On the map the label of a zone with an aircraft in the air is
  tinted blue and carries the same mark; with an aircraft chosen, the zones it
  can land in are marked in yellow, and those it could only fly over in blue.
  A click on such a blue zone lists the flight instead of playing it, so that
  an aircraft is left in the air only on purpose.
- **Take back.** Every move you made since the dice were last rolled or the
  network last acted (its passes on declaration offers do not count) can be
  taken back: each line of **What you have done this turn** has a **take back**
  button. The server first says what goes with it: the rest of its order (a fleet
  order's start, ships and route are one order, and so is an attack with all its
  units) and every later move of yours
  that no longer fits without it, such as the landings of the units aboard a
  transport whose fleet order is taken back; the units stay aboard. Your other
  later moves are made again as you made them. On your word the server plays
  the game again from that roll or move, without those moves
  (`PlayGame.take_back` in `studies/campaign/play.py`); a later move fits when
  the engine still lists it, the same fleet order counting as the same though
  the engine numbers it anew. Should the game come to a roll of the dice or a
  decision of the network's before a later move, that move is taken back too,
  and the question says so. The button at the foot of the panel takes back
  only your last action, such as the route just given to a fleet order, which
  then waits for another. Once dice were rolled or the network has acted, what
  came before stands.
- **Fleet orders.** A fleet's move is built in parts, as in training
  ([naval operations, section 2](../../docs/engine/naval.md#2-moving-a-fleet-an-order-in-parts)):
  start an order with one ship, add ships from the same sea zone, then choose
  where the fleet sails, on the map or in the list. The panel says which ships
  the order holds so far. An order cannot be cancelled; it can be taken back,
  whole, from the turn's list, and its last part from the foot of the panel.
- **Battles.** A decision that belongs to a battle, such as a casualty or
  whether to fight on, names the battle at the head of the panel: "Land
  battle in Beiping · combat round 2", each side's units as they stand, and
  each side's latest roll, "last roll: 2 hits from 4 dice". A casualty's row
  gives the unit's printed values, so that the cheapest loss can be chosen. The
  panel **Combat & dice** below shows the latest dice in full, each with the
  unit that fired it and whether it hit.

Under **How the game asks you**:

- **Pass declaration offers for me.** Whenever you may declare war on a major
  power, the game offers it before every action of the nation whose turn it is
  ([the rules engine, section 6](../../docs/engine/README.md#6-actions-taken-out-of-turn)).
  With this ticked the server passes those offers for you; untick it when you
  want to declare war, and you are asked at the next opportunity.
- **Play my move for me when it is my only legal action**, ticked at the start.
  A phase in which you can do nothing, or a casualty with one unit to choose
  from, then passes without a question.
- **The pace** at which the network's moves and the dice are shown.

## What the network does

While the network chooses, the panel says for which alliance and at which kind
of decision. Its moves and the dice appear on the board one after another.
The panel **The network** shows:

- its latest searched decision: the final scores its search expected for the
  three alliances, and the actions it visited most, with their visits and the
  network's prior probability;
- every event since your last own move, an attack with all its units as one
  line. Choosing one shows the board after it.

The timeline under the board looks back through the whole game; you choose your
moves at the present. **Inside the network's decision** then shows the search
behind the selected event in full, as the Observatory does. The strip at the
top shows whose turn and which phase it is, whose decision, each alliance's
score as things stand, its own wealth minus the other two alliances' wealth,
and every treasury.

After each of your actions the network's alliances may answer a declaration
offer of their own, which their search decides like any other decision; while
one of them can still declare war, that takes about a second after each action.
In the three games of 2 December 2026 the network's CCP declared war on Japan
at its first offer, and its KMT passed 21 and 25 offers before its war with
Japan began
([record](../../docs/archive/records/play_server_2026_12_02.md#declaration-offers-and-how-much-there-is-to-choose)).

## What is saved

Each game has a folder under `studies/campaign/runs/human-games/`, or under
`--games-dir`, named by when it started, the alliance played and the seed, such
as `2026-12-02-153352-axis-seed-19361941`:

| File | Holds |
| --- | --- |
| `game.json` | The game's settings: seed, the alliance the person plays, the model export and its version, the search's settings, the code's commit; at the end the final scores |
| `moves.jsonl` | The move log: the seed and every action and dice roll in order, in the form training writes for its games (`write_move` in `studies/campaign/learning.py`) |
| `steps.jsonl` | The events as the Observatory draws them, one a line as they happen, which a resumed game reads back |
| `replay.json` | Written when the game ends: the whole game as a replay |

**The move log** is what later work can use. Its first line names the seed, the
alliance the person played (`human`), the model export, the search's settings
and the engine's fingerprints. Each `action` line names the action, the
alliance that chose it (`player`) and who chose for it (`by`: `human` or
`network`); `automatic` marks an action the server played for the person, a
pass they asked for or their only legal action. The network's decisions have a
`search` line before them, as in training. A finished game ends with a `result`
line: the three final scores, each alliance's wealth and the final state's
planning key. `tools/replay_game_moves.py` rebuilds the game from the log and
compares the state it reaches with that line; the server does the same before
it writes the replay, and marks the replay as verified only if they agree
(`PlayGame._finish`). The owner's first game was read from its replay and its
move log so, after it ended on 8 December 2026: what Japan did each game round,
and what the network's action probabilities and values made of it
([record](../../docs/archive/records/owner_game_axis_2026_12_08.md)).

**The replay** opens in the Observatory. On the play server itself, **Watch in
the Observatory** shows the open game, also while it is being played, and the
start page lists every saved game; or give the file to the viewer:

```sh
./.venv/bin/python -m studies.campaign.viewer \
  --replay studies/campaign/runs/human-games/YOUR_GAME/replay.json
```

A replay of a game against a person records the search only for the network's
decisions, and of each search the actions it visited; an event also says which
units it removed from the game and whether a roll outside a battle succeeded.

**Resuming.** A game is rebuilt from its seed and its move log
(`PlayGame.resume`), so it needs the engine to play the same rules as when it
was saved, and its model export to be still in place. The network's search
tree is not saved; its first searches after a resume start anew.

## How it is built

`studies/campaign/play.py` is the server. It holds one game (`PlayGame`), rolls
the dice and searches the network's decisions in a thread of its own, and
answers the page:

| Request | What it does |
| --- | --- |
| `GET /api/play/options` | The alliances, the model exports and the saved games |
| `POST /api/play/new`, `/api/play/resume` | Start a game, or open a saved one |
| `GET /api/play/state` | The game's status, the events since a given number and, when it is the person's decision, every legal action and the units that can attack each zone; it can wait for news. `history` counts how often earlier events were written anew: a page that has seen fewer gets the events from the first that changed |
| `POST /api/play/act` | Play one legal action of the open decision |
| `POST /api/play/attack` | Attack a land zone with a number of units of each stack; where that would undo later moves, only say so, unless the person is `sure` |
| `POST /api/play/undo` | Take the last action back |
| `POST /api/play/take-back` | Take back moves of the person's by their event numbers, with what no longer fits without them; with `check`, only say what that would take back |
| `POST /api/play/settings` | Passes and forced moves played for the person |

`studies/campaign/action_text.py` puts each legal action in words and in map
terms: its sentence, its group, the stack that acts, the zone it starts from
and the zone it aims at, and for a unit bought for no place the zones whose
factory or shipyard can take it; it also says why a phase cannot be ended. The
replay builder uses the same sentences for the
event journal. In the browser, `play-model.js` arranges a decision's actions
into the list, with every action in exactly one row or attack, and `play.js`
draws the panels and the map's marks on the Observatory's `app.js`.

The server listens on `127.0.0.1` only, answers only pages of this machine,
serves fixed files and its own games, and plays only actions the engine lists.

## Checks

```sh
./.venv/bin/python -m unittest tests.test_campaign_play
node tools/verify_campaign_play.mjs
```

The first plays whole games over the server's endpoints with a scripted
stand-in for the person against a tiny untrained network, and checks the saved
replay and move log, resuming, attacks that grow, are taken back or are
interrupted, taking back and the server's refusals. The
second checks the list and the page against a minimal DOM and scripted answers.

Neither shows how the page looks. To look at it as Chrome renders it, start a
second server for checks, on another port with a games folder of its own so
that no person's game is touched, play it to the moment wanted, and take
screenshots:

```sh
./.venv/bin/python -m studies.campaign.play --port 8771 --simulations 8 --games-dir /tmp/play-check
node tools/screenshot_page.mjs plan.json
```

The plan names the page, the viewport and each shot: a script to run in the
page first, such as `CAMPAIGN_PLAY.zoneChosen('sea_p14')` to choose a zone,
and the element to take, such as `.decision-panel`
(`tools/screenshot_page.mjs` says the whole form).
