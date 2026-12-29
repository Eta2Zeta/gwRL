# World-map authoring inputs

Edit reviewed facts here, then run `tools/build_manual_map_json.py`. The builder
starts from the legacy transcription, applies these explicit records, validates
the result, and writes `gw36_manual_map.json` plus `gw36_manual_map_review.json`.
It does not read the historical audit reports or require local image files.

| File | Purpose |
|---|---|
| `americas_atlantic.json`, `europe_africa_middle_east.json`, `asia_pacific.json` | Reviewed node and edge operations, field-specific evidence and finding dispositions. |
| `global_review.json` | Physical additions and removals, regional evidence, global findings and deferred alternatives. |
| `land_marks.json` | Printed city boundaries, income labels, airfields, victory cities and starting capital references. |
| `naval_facilities.json` | One center per printed naval symbol, with all sea accesses and explicit empty inventories. |
| `geographic_features.json` | Convoys, passages, exceptional routes, [crossing diamonds and naval paths](../../../docs/rules/naval_geography.md) and coast restrictions. |
| `rail_regions.json` | Strategic regions (RB §11.2 p74) and [reasons for omissions](../../../docs/map_audits/full_world/implementation.md#rail-regions). |
| `river_routes.json` | Traced waterways and bank dependencies. Regional files also record channels on their existing links. |
| `verified_existing_rail_gauges.json` | Individually verified printed track colors. Construction defaults and owners cannot supply these values. |
| `approaches.json` | Reviewed origins, terrain and combat river crossings by destination. Board readings cover omitted rows and exceptions. |
| `adopted_directional_values.json` | Existing Canadian and China-theatre decisions preserved from the checkpoint, explicitly labeled as adopted project values. |

Operation phases are node creation (10), node attributes (20), physical removals
(30), physical additions (40), adopted directions (45), border attributes (50/55)
and directed glossary attributes (60). A physical deletion takes precedence over
a field annotation. Attribute operations cannot create missing connections.
Reciprocal rail gauges swap their source and target sides.
`apply_approaches` checks every origin against the destination row after
physical edits. Changing a coast or border requires updating that row.
The build rejects any disagreement with an explicit earlier review.

New unreviewed attributes are `null`. Legacy values retained from the checkpoint
are not automatically certified: consult the generated review sidecar for exact
field scope. A confirmed physical adjacency does not certify its rail, terrain,
river or facility attributes. Preserve source references and finding IDs when
editing; mark deferred fields explicitly rather than choosing an alternative.

The facility registry identifies each physical facility once. Node and coast
arrays project its contents. The review file preserves historical shore spur
claims. Only land borders carry rail. A printed railroad through impassable
terrain requires both `rail_through_impassable: true` and `passable: false`
([RCL-039](../../rules/clarifications.md#rcl-039-strategic-rail-movement-across-impassable-terrain)).

A river link has a `river_channel_id` or, when several channels cross the
same border, `river_channel_ids`. At Sikang–Yunnan the western stream comes
from Tibet. The eastern stream continues to Kweichow. `river_banks` lists
zones whose possession affects use. A closed scenario retains every bank.
After checking a changed border, update `reviewed_land_borders_sha256` in
`river_routes.json` with the digest of sorted `left|right` land pairs, lesser
ID first and one newline after each pair (`resolve_river_routes`).

The [review file](../../../docs/map_audits/full_world/implementation.md#finding-the-evidence)
uses schema 3. The map uses schema 2. Rule behavior belongs in
`game_content/rules/map_geography_rules.json`. Scenarios and runtime state
supply setup, control, damage and use counters.
