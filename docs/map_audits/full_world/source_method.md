# World map sources

The [builders](implementation.md#rebuilding) read the
[authoring files](../../../game_content/maps/authoring/README.md).
The [earlier proposal registers](../../archive/README.md#full-world-map-audit)
remain in Git. Evidence labels such as `WG` (world), `AM` (Americas),
`EA` (Europe and Africa) and `AP` (Asia and Pacific) identify the original
reviews. An old proposal or note can differ from the applied result.

## How to read a record

1. Use the 9900 × 4888 board `game_content/maps/gw36map_full.png` for
   printed zones, colors, borders and symbols. Older references call this
   image `gw36map.png`. Gaps between a zone’s neighbors flagged junctions
   to inspect. Only a visible shared segment counted as a border. Follow the
   [Canadian seam rulings](../../../game_content/README.md#canadian-map-audit)
   where the printed margins do not align.
2. Check the v4.3 rulebook for the role of each symbol. The Terrain Glossary
   pp2–12 lists effects **into** each destination. A river crossing on attack
   and travel along a waterway are different facts. The [review](uncertain.md)
   explains exceptions and inferences.
3. Use national sheets and the neutral setup for starting ownership and
   capital references. Troop deployments, current possession, damage and
   permission to use a route belong to the scenario or game state.
4. Compare the [world graph](../../../game_content/maps/gw36_manual_map.json)
   with the [field records](../../../game_content/maps/gw36_manual_map_review.json).
   A successful build checks consistency. The printed source establishes where
   the boundary lies.

## Board views

Coordinates are `(left, top, right, bottom)` in the original PNG. Use these coordinates
when a local evidence image is absent. Other views are keyed to individual
records in the authoring files.

| Evidence filename | Rectangle |
|---|---|
| `root_atlantic_north.jpg` | (1050, 500, 2700, 2100) |
| `root_atlantic_middle.jpg` | (1050, 2050, 2850, 3600) |
| `root_atlantic_south.jpg` | (1050, 3550, 3300, 4888) |
| `root_indian_ocean.jpg` | (4600, 2800, 6500, 4650) |
| `root_pacific_east.jpg` | (8050, 2050, 9850, 3550) |
| `root_legend.jpg` | (8650, 4500, 9900, 4888) |
| `root_convoy_caribbean.jpg` | (0, 1700, 1300, 3500) |
| `root_convoy_arctic.jpg` | (1700, 0, 4600, 950) |
| `root_convoy_med.jpg` | (2650, 2150, 4750, 3250) |
| `root_convoy_far_east.jpg` | (6450, 2550, 8400, 3850) |
| `root_convoy_south_africa.jpg` | (3100, 3650, 5150, 4888) |
| `root_convoy_brazil.jpg` | (350, 2900, 1800, 4450) |
| `root_convoy_baltic.jpg` | (3500, 400, 4500, 1650) |
| `root_convoy_baltic_line.jpg` | (2950, 600, 3950, 1900) |
| `root_convoy_western_pacific.jpg` | (7200, 800, 9650, 2850) |
| `root_convoy_north_sea_full.jpg` | (2450, 0, 3650, 1900) |
| `root_convoy_baltic_full.jpg` | (3000, 350, 4070, 1530) |
| `root_convoy_italy_detail.jpg` | (3000, 1870, 3520, 2800) |
| `root_convoy_canada_start.jpg` | (850, 1190, 1460, 1670) |
| `root_convoy_aden_detail.jpg` | (4800, 3500, 5360, 3890) |
| `root_convoy_suez_full.jpg` | (4450, 3000, 5100, 3920) |
| `root_convoy_singapore.jpg` | (6320, 2800, 6920, 3500) |
| `root_convoy_australia_end.jpg` | (7470, 3590, 8390, 4320) |
| `root_convoy_kola_end.jpg` | (3740, 0, 4560, 380) |
| `root_convoy_atlantic_27_28.jpg` | (1590, 1560, 1940, 2060) |
| `root_convoy_sydney_end.jpg` | (7790, 4100, 8630, 4888) |
| `root_convoy_soviet_start.jpg` | (1680, 0, 2780, 1520) |
| `root_convoy_north_atlantic_start.jpg` | (600, 1360, 1390, 2160) |
| `root_convoy_manila_west_end.jpg` | (6840, 2950, 7350, 3330) |
| `root_convoy_manila_35_45_43.jpg` | (7100, 2490, 8490, 3170) |
| `root_convoy_manila_sf.jpg` | (9130, 1690, 9900, 2250) |
| `root_convoy_east_asian_java.jpg` | (6500, 3350, 7590, 3860) |
