# World map

The [world graph](../../../game_content/maps/gw36_manual_map.json) has 381 land
zones, 158 sea zones and 1,410 reciprocal connections. Every land border
records passability and rail presence. Combat terrain and river crossings
depend on the direction of approach. A river crossing alone gives no transport
route. A railway can cross the [Pripet Marshes](../../engine/movement.md)
while the track is intact.

The facility registry identifies 209 naval facilities and 36 airfields. A
facility can serve several coasts. The graph also records 16 convoy lines,
25 narrow crossings with capacity and blocking seas, eight passages, four
exceptional routes and the Queensland landing restrictions. The
[Japan–China campaign](../../../game_content/scenarios/japan_china_1936/README.md)
uses a closed selection of these zones and connections.

## Finding the evidence

Use the [review](uncertain.md) for the decisions and remaining gaps. In the
[field records](../../../game_content/maps/gw36_manual_map_review.json), look
up a pair by its two sorted IDs joined with `|` or a direction by
`edges/<from>/<to>/<field>`. A confirmed border establishes contact only.
Unknown gauges, river segments and regional assignments stay unverified.
Inherited values can lack evidence even when populated.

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
