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

## Japan–China campaign

Both retained crossings allow a bypass at the same movement cost.

- [Hainan–Kwangtung](evidence/hainan_kwangtung_crossing.png) leaves water
  open west and south of Hainan within P41, including access to the port.
- [Honshu–Hokkaido](evidence/honshu_hokkaido_crossing.png) lies in P16.
  [South of Honshu](../map_audits/full_world/evidence/ap_naval_japan.png)
  another border connects P15 and P16. Both P16 facilities lie south of the line.

The [campaign profile](../../game_content/rules/gw36_naval_v43.json)
therefore has an empty `mandatory_coastal_passages` list. The world
records supply geography only. The campaign handles [amphibious assault
fire](../engine/naval.md) separately.
