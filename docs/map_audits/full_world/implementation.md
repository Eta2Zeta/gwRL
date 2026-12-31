# World map

The [world graph](../../../game_content/maps/gw36_manual_map.json) has 381 land
zones, 158 sea zones and 1,441 reciprocal connections. These comprise 652
land pairs, 428 coasts and 361 sea pairs. The land pairs include 274 rail
links and 89 [river links](../../../game_content/maps/authoring/river_routes.json).
The [approach table](../../../game_content/maps/authoring/approaches.json)
records terrain and combat river crossings in each direction of entry
(Terrain Glossary pp2–12, RB §1.7.6 p12).
The [Pripet railway](../../engine/movement.md#4-railroads) crosses impassable
terrain only while intact.

The [land inventory](../../../game_content/maps/authoring/land_marks.json)
locates the income labels, airfields and 35 circular or semicircular city zones.
[Gibraltar counts](https://discord.com/channels/876158750870863964/1409991574292795392/1429807292542615672).
A settlement dot alone has no city effect (RB §1.7.7 p13). The 10 victory
cities follow RB §3.2 p20. `is_capital` refers to the initial capitals named
on national sheets p1. `current_owner` starts from the original nation.
A scenario supplies actual possession and relocated capitals.

The [naval inventory](../../../game_content/maps/authoring/naval_facilities.json)
locates 209 symbols. A facility can serve several coasts. The graph also
records 18 convoy lines, 25 [narrow crossings](../../rules/naval_geography.md),
eight passages, four exceptional routes and the Queensland landing restrictions. The
[Japan–China campaign](../../../game_content/scenarios/japan_china_1936/README.md)
uses a closed selection of these zones and connections.

## Tile outlines

[Outlines](../../../game_content/maps/gw36_outlines.json) use the same zone IDs and
upper-left pixel origin as the [focus points](../../../game_content/scenarios/world_1936/positions.json).
Each zone has one or more closed rings of alternating x and y coordinates. The
last vertex connects back to the first. Use even-odd fill for island groups,
city cutouts and separated waters like A24. The file identifies the local
9900 × 4888 board by its SHA-256 digest.

The traces follow the printed strokes, city arcs, coastlines and shaded
island groups. Borders under symbols and terrain shading are estimates.
Update both sides of a shared segment together. The
[outline checks](../../../tests/world_outlines.test.mjs) compare neighbors
with the graph and test points on the artwork, including the railway in
Buryatia just north of Central Mongolia. Rebuild the
[rules reader](../../../game_content/rules/html/README.md) after editing outlines or focus points.
Movement, sea access and control always come from the engine.

## Finding the evidence

The [field records](../../../game_content/maps/gw36_manual_map_review.json)
start with `open_rulings`. See the [review](uncertain.md) for the questions
and the [method](source_method.md) for sources. Each `physical_pairs` key
joins two sorted IDs with `|`. Its status reflects the final map.
`outside_regional_review` describes the original reviewer’s scope.
For later decisions, check `field_reviews` under `edges/<from>/<to>/<field>`
and `derived_fields` for values calculated from inventories.

## Water access

Once a sea border or coast is confirmed, `derive_water_passability` in
[the map builder](../../../tools/world_map_authoring.py) sets `passable` to
`true` unless the field was explicitly supplied. A3–A5 is one ordinary
step (RB §0.4 p9). At a coast, the same flag establishes contact for loading
or unloading (RB §§9.4.3 p58, 11.4.1 p76).

The [rules for specific passages and coasts](../../../game_content/rules/map_geography_rules.json)
still apply. Suez can close to enemies (RB §1.8 p15). P64 touches Queensland
but the reef bars amphibious assault (RB §1.14 p17). The Northern Sea Route
stays outside ordinary adjacency (RB §1.13 p17).

## Rail regions

`rail_geography.memberships` follows the red boundaries on RB §11.2 p74.
An ordinary route uses capacity in every region it crosses, including river
legs. The [region table](../../../game_content/maps/authoring/rail_regions.json)
and `rail_geography.unassigned` explain every blank.

- **No route possible.** With no railway, river route or ordinary land
  border, a zone needs no capacity. Narrow crossings cannot carry strategic
  rail movement (RB §1.9 p16).
- **Construction only.** Panama, Hispaniola, Borneo, New Guinea and Timor
  have no printed tracks. [RCL-126 and RCL-127](../../questions.md#routes-and-supply)
  ask which allowance a new line would use. The canal divides Panama inside the tile.
- **Australia.** [RCL-117](../../../game_content/rules/clarifications.md#rcl-117-strategic-rail-movement-in-australia)
  is the only open allowance affecting printed routes.

## Rebuilding

Edit the [authoring inputs](../../../game_content/maps/authoring/README.md).
The builders read those records directly. The local board image is optional.

```sh
./.venv/bin/python tools/build_manual_map_json.py
./.venv/bin/python tools/build_nation_home_country_json.py
./.venv/bin/python tools/build_theatre_scenario.py
```

Recheck the campaign setup against the new map and update both setup files'
source hashes and review dates. Run `./.venv/bin/python tools/scenario_factions.py`,
then refresh the map, Home Country and faction index hashes in
[politics](../../../game_content/rules/gw36_politics_v43.json). The
[map tests](../../../tests/test_manual_map.py) check regeneration and the
[world audit tests](../../../tests/test_full_world_audit.py) check the result
against specific board readings.
