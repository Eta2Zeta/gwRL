# Narrow crossings and naval passage

A ship in a sea touched by the dotted line can block a land crossing
(RB §1.9 p16). Coastal Artillery can fire at an enemy surface ship **passing
through the line**, including during a scramble or when entering port
(RB §13.2.7 p98). The two checks use different map fields.

The [crossing records](../../game_content/maps/authoring/geographic_features.json)
give each diamond’s position, unit capacity and `blocking_sea_ids`. A sea
can block a crossing even when it has no shore on one endpoint. For example,
the Java line enters P60 after leaving the island.

`naval_transit_paths` records physical intersections in either direction.
A `sea_border` links open water on either side of one sea border.
A `facility_access` links a printed symbol to open water in one of its seas.
Only unavoidable intersections count. The same move can meet two lines,
as on P7–P16 north and east of Hokkaido. London’s shipyard reaches A22
directly but crosses the line into A23 (RB p98).

Except for the rulebook examples, these paths are readings of the board.
The trace treats water between islands as open. It assumes no precise
position within a sea. A minor facility can be behind a line even though
it cannot take surface ships in port (RB §§11.5, 13.2.3–5).

## World game

[Passage](../../src/world/passage.cpp) checks each sea border, who
holds it, permission and the type of ship. Use **Request passage** in
Production. Permission lasts until revoked or the owner changes.
Submarines can use closed straits. Combat moves of surface ships can
force them with a separate defense roll at 3 per ship. A battery guarding
a narrow crossing also opens a declaration window for surface ships,
even if the next sea is empty (RB §9.1 p54). The defender then
chooses coastal targets. Each battery shares its three shots with shore
defense (RB §§1.8–1.9 pp14–16, 13.2.7 p98, RCL-093).

A newly taken canal carries supply immediately and ships next turn.
A strait allows both immediately (RCL-038). Each entrance to a partially
blockaded port is tested separately by default (RCL-099).

With Denmark neutral, Germany’s starting Torpedo Boat Destroyer can
sail directly from A12 to A10. Its Naval Transport cannot by default.
`mayPass` in [passage.cpp](../../src/world/passage.cpp) lets the host
permit German and Soviet transports too. This changes only passage.
A transport is a Surface Ship and the glossary excludes it from Warships
(RB pp7–8, 14, [RCL-118](../../game_content/rules/clarifications.md#rcl-118-german-and-soviet-transports-in-the-danish-straits)).

The Baltic–White Sea Canal and Northern Sea Route each allow one full
move per player turn (RB §§1.8 p15, 1.13
p17). The reef prevents assaults on Queensland from P64, P71 and P72
(RB §1.14 p17).

[The scenario](../../game_content/scenarios/world_1936/setup.json)
records the printed Monroe symbols. An Axis major power attacking
American land or ending surface movement in a marked sea brings the
USA into the war. US ships normally need 35 IPP to move and 63 to
use Panama. A defense against the Comintern under the Monroe Doctrine
can cross Panama earlier without declaring war (RB §5.5 pp37–38,
USA pp2,5, RCL-027).

## Japan–China campaign

Both retained crossings allow a bypass at the same movement cost.

- [Hainan–Kwangtung](evidence/hainan_kwangtung_crossing.png) leaves water
  open west and south of Hainan within P41, including access to the port.
- [Honshu–Hokkaido](evidence/honshu_hokkaido_crossing.png) lies in P16.
  [South of Honshu](../map_audits/full_world/evidence/ap_naval_japan.png)
  another border connects P15 and P16. Both P16 facilities lie south of the line.

The [campaign profile](../../game_content/rules/gw36_naval_v43.json)
therefore has an empty `mandatory_coastal_passages` list. The campaign handles [amphibious assault
fire](../engine/naval.md) separately.
