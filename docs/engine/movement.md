# Movement and supply

This module moves land units and tells every other module what it needs to
know about the map: whether a nation may enter a zone, whether a railroad is
usable, whether a zone is in supply, whether a port is blockaded. Ships and
aircraft have their own movement rules ([naval](naval.md), [air](air.md)), but
rely on these checks. It is one of the engine's six rules modules
([overview](README.md#7-the-rules-by-subject)).

Code: `include/game/movement.hpp`, `src/movement.cpp`. Rules data:
`game_content/rules/gw36_movement_v43.json`.

## 1. A land unit's move

The action that moves a land unit (`movement_route`) names the unit, the path it
takes zone by zone, and the way it moves. The engine lists every legal path for
every unit that can still move, so a unit with several places to go appears in
several legal actions. In training the attacks of Combat Movement are not
listed unit by unit: an order names the zone and then how many units go, and
each of them makes this move
([overview, section 3](README.md#3-states-and-actions)).

| Detail | Meaning |
| --- | --- |
| `unit` | The unit that moves |
| `path` | The zones it passes, from where it stands to where it ends |
| `mode` | `ordinary`, `blitz`, `strategic_rail` or `narrow_crossing` |
| `combat` | Whether the move is an attack |
| `towed` | A second unit a Motorized Infantry pulls along, if any |

Each unit type has a movement allowance from the [catalog](scenario.md#5-the-catalog),
and a unit spends it as it goes (`validateRoute`):

- **Terrain can end a move.** Entering some terrain, or crossing some borders,
  uses up whatever movement the unit had left. Terrain belongs to a zone, and
  also to a border in one direction: crossing from A to B can differ from
  crossing from B to A.
- **Enemy land ends a move.** A unit that enters land held by a nation it is at
  war with stops there, and a battle is registered for the Combat Phase.

## 2. The ways to move

| Way | Phase | What it is |
| --- | --- | --- |
| Ordinary | Combat Movement, Noncombat Movement | The unit walks, spending its movement allowance |
| Narrow crossing | Combat Movement, Noncombat Movement | Across a strait between two land zones. It carries a limited number of units and can be closed by enemy ships in the sea it crosses. Only infantry-class units cross outside combat, and only Marines attack across one, which makes the battle an amphibious assault (rulebook 1.9, page 16). |
| Blitz | Combat | Armour that won its battle within two combat rounds moves on, with the companions paired to it ([land combat](land_combat.md)) |
| Strategic rail | Noncombat Movement | The unit follows usable railroads and rivers, then cannot move again (rulebook §11.2 pp74–75) |

`MovementRules::actions` lists mixed routes under `strategic_rail`.
`validateRoute` also accepts `strategic_river` for a river-only path.

## 3. Combat Movement and Noncombat Movement

**Combat Movement lists only attacks.** In Combat Movement a player declares
the combats and moves the units that take part in them; Noncombat Movement
moves the units that did not move in Combat Movement (rulebook 7.3, page 44,
and 9.1, page 54). So a land unit's move is offered in Combat Movement only if
it ends in land held by an enemy, or by a nation the mover may attack
(`landRouteAttacks`). Moves into one's own or friendly land wait for
Noncombat Movement, although a move to an attack may pass through such land on
its way. Attacking
land of a nation one is not yet at war with declares that war
([politics](politics.md)). Attacking land that was a warlord's, the CCP's or
the KMT's at the start declares war on all of China outside the mover's
alliance, whoever holds the land; Mongolia may make that attack too, where the
holder is already at war with it or nobody holds the land (`landAccess`;
[politics](politics.md#invading-china)).

**An attack registers a battle.** Units of one nation that enter the same enemy
zone join one battle (`registerLandBattle`). Japan and Dadao, which moves in
Japan's turn, never both attack one zone in a turn: once one of them has
attacked a zone, no move of the other into it is offered, a blitz included
([one attacker for each land zone](politics.md#one-attacker-for-each-land-zone),
RCL-024). The engine remembers, for each unit, the zone it came from. That zone
decides which border terrain and river crossing count against that unit, and
where it may retreat to ([land combat](land_combat.md)). An attack on an empty
zone also registers a battle.

**Noncombat Movement lists everything else**, for the units that did not move
in Combat Movement (rulebook 11.1, page 74; the one exception is
[land given away](#6-leaving-land-that-was-given-away)).
A unit may enter land its nation has held since the turn began, friendly land,
and land a warlord handed over this turn by joining. It may not enter land
captured this turn (rulebook 11.1).

**A rail move is offered only where walking does not reach.** Where an ordinary
move ends in the same zone, the rail move would only use up rail capacity, so it
is left off the list of legal actions.

**The KMT and the CCP stay in China** until they become major powers: they may
enter only the Chinese Home Country and the seas next to it
(`chineseMovementAllowed`).

## 4. Railroads

A border between two land zones holds at most one railroad (RCL-019), and the
state keeps the damage on each of its two sides separately. Bombing damages one
side, and the nation holding that side repairs it ([economy](economy.md)).

On the world map, the Pripet Marshes block ordinary movement between Southern
Belorussia and Western Ukraine. The printed railway permits Strategic Rail
Movement while intact. A destroyed line cannot be rebuilt there
([RCL-039](../../game_content/rules/clarifications.md#rcl-039-strategic-rail-movement-across-impassable-terrain),
`validateRoute` in `src/movement.cpp`, `passableLandBorder` in `src/politics.cpp`).

A strategic rail move needs, along its whole path:

- **A usable link at each step.** `validateSingleRoute` checks for an
  undamaged railroad or an available river. `riverRouteAvailable` checks
  each link's banks. The campaign allows changing rivers within a zone.
  In the [world game](../../game_content/scenarios/world_1936/README.md#table-choices)
  the host can require a continuous channel for both movement and supply.
- **Land held since the turn began**, one's own or a friend's. Through a
  friend’s land, get permission from the other player if there is one.
  See `world_grant_rail` in `src/world/diplomacy.cpp` and the campaign’s
  `movement_grant_rail` in `src/movement.cpp`.
- **Capacity.** Each region of the world carries a fixed number of units by
  rail per turn. The campaign uses only Asia, with capacity 1, plus 1
  with Improved Logistics. On the world map, `strategicOrders` in
  `src/movement.cpp` keeps routes that use different regional allowances
  or reach a different river channel (RB §11.2 pp74–75).

All 17 campaign railroads start with the same gauge. In both games,
`railGaugeChange` checks the original land on each side of new track
(RB §§11.2.1 p75, 13.2.8 p98). The world game uses the surviving track
for movement and supply, including after Scorched Earth.

**Factories by rail.** A nation with Improved Logistics may move a factory
along its railroads inside its Home Country (`movement_factory_rail`). The
factory keeps its damage and produces nothing that turn. Commonwealth
factories stay in their own Home Country and use the shared rail allowance
(RB p49, FEC and ANZAC p1).

## 5. Supply

A zone is *in supply* for a nation when a path joins it to that nation's Home
Country (`supplyRoute`, `inSupply`). Placing new units, some purchases and the
range of ships depend on it.

- **Where it starts.** In Home Country land the nation holds.
- **Over land.** Along undamaged railroads held since the turn began and
  rivers without enemy-held banks (`traceSupply`, rulebook §1.11 p16,
  [RCL-042](../../game_content/rules/clarifications.md#rcl-042-rivers-in-a-supply-path)).
- **Over sea.** From a port or other naval facility, 2 sea zones from a minor
  facility and 4 from a major one (`navalRange`), more with Improved Logistics. A facility
  reached on the way renews the range once.
- **Blockade.** Three enemy surface warships in a sea zone, with no surface
  warship of the facility's side there, blockade it (RCL-005). A facility is
  closed only when every sea zone it opens onto is blockaded. In v4.4 each of
  these sea zones is to be closed by itself, for a nation at peace with the
  blockader too
  ([RCL-099](../../game_content/rules/clarifications.md#rcl-099-a-naval-facility-blockaded-from-one-of-its-two-sea-zones),
  [Q-037](../questions.md#q-037-which-of-the-developers-rulings-should-the-engine-follow-now)).

Asking whether a zone is in supply moves nothing and uses up no capacity.

## 6. Leaving land that was given away

When Japan gives a captured zone of the Chinese Home Country to the KMT or the
CCP, which Japan is never aligned with
([politics](politics.md#who-gets-the-captured-zone)), Japan's land units in
that zone must leave it in the same turn's Noncombat Movement (rulebook
10.10.1, page 73). Rule 11.1 (page 74) lets them move then although they moved
in Combat Movement. The gift is offered only if every one of those units can
leave, on foot or aboard a transport (`withdrawalEligibleRecipients`). Until
they have left, the list of legal actions holds only their moves and aircraft
landings, and the phase cannot end.

## 7. The kinds of action

| Kind of action | Phase | Chosen by | What it does |
| --- | --- | --- | --- |
| `movement_route` | Combat Movement, Combat, Noncombat Movement | the alliance of the nation whose turn it is | Moves one land unit along a path |
| `movement_factory_rail` | Noncombat Movement | the same alliance | Moves a factory by rail |
| `movement_grant_rail` | Noncombat Movement, out of turn | a friendly nation's alliance | Lets the nation whose turn it is ride through its land |

In 240 random games of November, when training still listed attacks unit by
unit, `movement_route` was a legal action at 102,194 of 312,365 decisions, more
than any other kind of action except `end_phase`
([record](../archive/records/move_census_2026_11_14.md)). The other two never
came up in those games.

Tests: `tests/movement_tests.cpp`. The printed pages behind each rule are
recorded beside the rule in the rules data
([where the numbers come from](../rules/README.md#where-the-scenarios-numbers-come-from)).
