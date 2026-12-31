# Economy: income, purchases, construction and research

This module handles money: what a nation earns, what it may buy, how purchases
are paid for in stages and placed on the map, repairs, research and lend-lease.
It is one of the engine's six rules modules
([overview](README.md#7-the-rules-by-subject)).

Code: `include/game/economy.hpp`; `src/economy.cpp`,
`src/economy_lendlease.cpp`; prices and purchase rules come from the catalog
(`include/game/catalog.hpp`, `src/catalog.cpp`). Rules data:
`game_content/rules/gw36_economy_v43.json`.

## 1. Money

The game's money is the IPP. Three nations have a treasury: Japan, the KMT and
the CCP (`keepsAccount`). Mongolia, Dadao and the warlords have none and earn
nothing. No rule opens or closes a treasury during a game.

A nation's income is collected at the end of each of its turns
(`evaluateIncome`; rule 12.9, "Collect Income", rulebook page 82). Japan, an
Axis nation, collects its full income from the start and gets no income
increases (the same rule):

- **Land.** The IPP value of every zone it holds. Japan starts with 15: 2 each
  for Tokyo, Honshu, Kyushu, Korea and Formosa, 1 each for Hokkaido, Rehe and
  Northern, Western and Eastern Manchuria, and none for Okinawa (`ipp_value`
  in the scenario's `map.json`).
- **Japan's bonus.** One more IPP for each of Beiping, Hopeh, Shantung,
  Nanking, Hunan and Kwangtung that Japan holds, whether or not it is at war
  with a major power (Japan's national rule sheet, page 2, "Wartime Bonus
  Income").
- **No capital, no income.** A major power that does not hold its capital
  collects nothing.

Bombing a city lowers its zone's IPP value for good, by one for every 20 points
of damage. Repairing the city does not bring the IPP value back; in v4.4 it is to
([RCL-073](../../game_content/rules/clarifications.md#rcl-073-repairing-a-bombed-city),
[Q-037](../questions.md#q-037-which-of-the-developers-rulings-should-the-engine-follow-now)).

The other sources of income in the full game need nations or routes this
campaign leaves out (`closed_income` in `game_content/rules/gw36_economy_v43.json`):
Japan's U.S. Oil Trade, up to 3 IPP a turn in peacetime (Japan's national rule
sheet, page 2, "Peacetime Bonus Income"), needs the USA; the Burma Road and
the Soviet Home Country bonus need routes and nations outside the theatre.

**The stored income.** The state also stores each nation's income as things
stand, part by part (`income_components`), because the network reads it as
[global features](../design/network_input.md#5-the-global-features). Land
changes hands in battles, political events and surrenders, which are not
economy actions. So the module brings the stored income up to date after every
action and every dice roll, not only after its own (`EconomyRules::settle`).
The parts are stored even for a major power that has lost its capital and so
collects nothing. Collection and the final scores do not read the stored
income; they work it out again.

## 2. The Production Phase

In the [world game](../../web/world/README.md#playing), players can
interleave [research](#6-research) and spending (RB §7.3 p44). In the
Japan–China training campaign, the agent chooses a technology and factory
for each attempt and ends research with `economy_finish_research` before
spending (`economyActions` in [economy.cpp](../../src/economy.cpp)).

| Kind of action | What it does |
| --- | --- |
| `economy_purchase` | Starts a new unit, facility or upgrade and pays its first stage |
| `economy_advance` | Pays the next stage of something already started |
| `economy_repair` | Pays to repair a facility or a city, 1 IPP for each point of damage |
| `economy_request_rail` | Asks another nation's leave to build a railroad across the border into its land |
| `economy_lease_declare`, `economy_lease_upgrade` | Names a lend-lease gift ([section 7](#7-lend-lease)) |

## 3. Buying

**What a nation may buy** is one row of its build chart
([catalog](scenario.md#5-the-catalog)). Each row names what is bought, its
price in stages, and its conditions: the date, a technology, a limit per turn,
major or minor power status.

**Prices are paid in stages.** A purchase pays the first stage and puts a
*project* in the nation's construction queue. Each later turn the nation may
pay one more stage (`economy_advance`), at most one stage per project per
turn. When every stage is paid, the project is ready to place. Japan starts
with two projects already in its queue, a Heavy Cruiser and a Fleet Carrier,
with 5 IPP paid into each.

**Factories limit production.** What a nation can finish in a turn is capped by
its factories and, for ships, its shipyards. Militia and facilities need no
factory. The KMT and the CCP are a further exception while they are minor
powers: they buy infantry-class units and cavalry without factories.

**Improved Construction changes the price list.** With that technology, a ship
or a facility costs 1 IPP less per stage, or its first two stages can be paid
as one. The printed price is then no longer offered, since it would buy the
same thing for more.

**A facility is bought for a place.** The purchase names the zone, and for a
port, a base or a railroad the border or sea zone it serves. Rail construction
requires a passable land border. A dotted crossing such as Honshu–Hokkaido
allows certain units to cross the sea but cannot carry rail (RB §§1.9 p16,
13.2.8 p98, `siteLegal` in `src/economy.cpp`).

- **Inside one's own land** it is simply bought.
- **Across the border into another nation's land** the nation asks first
  (`economy_request_rail`), and the other nation approves or declines
  (`economy_approve_rail`, `economy_decline_rail`). Declining costs nothing.
- **One railroad per border** (RCL-019): where one stands or is being built,
  damaged or not, no second can be bought.

## 4. Placing

In the Place Units Phase the nation puts its ready projects on the map
(`economy_place`). The action names the project and where it goes.

- **Where.** In a zone the nation has held since the turn began and that is in
  [supply](movement.md#5-supply). Land and air units appear at a factory with
  capacity left, ships at a shipyard.
- **New things wait a turn.** A facility placed this turn produces nothing this
  turn, and neither does a factory captured this turn.
- **Upgrades replace a piece.** An upgrade is placed onto a unit or facility of
  the type it upgrades, chosen at placement. A unit placed this turn cannot be
  upgraded.
- **No upgrade at sea or into the wrong cargo.** A unit aboard a ship at sea is
  in no land zone, which RB §12.3 needs a Supply Path to, and a unit whose
  transport could not carry the upgraded type cannot take the upgrade
  (RB §13.1.5, §13.1.6). Neither is offered it, and the upgrade waits in the
  queue (RB §12.3;
  [RCL-021](../../game_content/rules/source_answered_questions.md#rcl-021-upgrading-a-unit-aboard-a-transport)).

## 5. Repairs

| What is damaged | Cost | Notes |
| --- | --- | --- |
| A facility | 1 IPP per point | |
| A city | 1 IPP per point | The lost IPP value does not return; a destroyed city cannot be repaired |
| A railroad | 1 IPP per point | Each side of the border is repaired by the nation holding it |
| A capital ship | free | It takes a repair place at a shipyard instead |

Bombing can also hit a project under construction. Every three points of
damage undo one paid stage, and the money is not refunded
(`damageConstruction`).

## 6. Research

Each undamaged Major Factory a major power possesses provides one free
roll. A technology can be attempted only once per Calendar Turn, even on a
miss. Stage III must wait until July 1939. A success advances one stage
and the fourth takes effect immediately (RB §8.2 p45).

In the world game, `economy_research` names only the technology. With
three eligible factories and two attempts, any one of the three can still
[move by rail](movement.md#4-railroads) if otherwise eligible. A second
move would leave too few factories to supply the two rolls. A factory
cannot move and develop technology in the same Player Turn (RB §8.2.1
p49, USSR p5). See `researchRolls` and `neededForResearch` in
[production.cpp](../../src/world/production.cpp) and the
[national exceptions](../../game_content/scenarios/world_1936/README.md#national-turns).

The world game defaults to the printed minimum. For example, 8+ succeeds
on 8 through 12. A host can choose the reverse comparison used by the
training campaign, where 1 through 8 succeed
(`applyEconomyChance` in [economy.cpp](../../src/economy.cpp),
[Q-028](../questions.md#q-028-should-a-research-attempt-pass-on-a-high-roll-as-the-technology-chart-prints)).
In the campaign, Japan starts as a major power. The KMT and CCP can
research after [becoming major powers](politics.md#4-becoming-a-major-power).

## 7. Lend-lease

A major power may give another nation a finished unit or base, or pay for a
militia upgrade or a facility repair there (`lendLeasePermitted`). The receiver
must be at war with a major power, and must not be at war with any nation of
the giver's alliance. Japan may also give to Dadao while it controls it; RCL-010
says where such a gift may be delivered.

| Kind of action | Phase | What it does |
| --- | --- | --- |
| `economy_lease_declare` | Production | Names a ready project in the giver's queue and the nation that will get it |
| `economy_lease_upgrade` | Production | Pays for a militia upgrade the receiver places later |
| `economy_lease_repair` | Production | Pays for the repair of one of the receiver's damaged facilities |
| `economy_lease_deliver` | Place Units | Delivers a declared gift, by a supplied route to the receiver |
| `economy_lease_place` | Place Units | The receiver places what it was given |

A giver names one gift per receiver per turn. A gift that cannot be delivered
waits in the queue. A militia upgrade that Japan lends to Dadao waits until their
next turn; in v4.4 it is to be usable at once
([RCL-051](../../game_content/rules/clarifications.md#rcl-051-a-lent-militia-upgrade-when-sender-and-receiver-share-a-turn),
[Q-037](../questions.md#q-037-which-of-the-developers-rulings-should-the-engine-follow-now)).

## 8. What the tests cover and what random play shows

Tests: `tests/economy_tests.cpp` and `tests/catalog_tests.cpp`. In 240 random
games every kind of economy action came up except `economy_lease_repair`
([record](../archive/records/move_census_2026_11_14.md)). The printed page
behind each rule is recorded beside the rule in the rules data, and the page
behind each price and each unit type's printed values beside them in the
catalog
([where the numbers come from](../rules/README.md#where-the-scenarios-numbers-come-from)).
