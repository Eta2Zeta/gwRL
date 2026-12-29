# World map review

Two questions are [queued for the developers](../../questions.md#open-elsewhere).
Neither affects the Japan–China campaign. All remaining blank rail regions
are [accounted for](implementation.md#rail-regions).

[Q-044](../../questions.md#q-044-can-a-unit-change-rivers-in-a-land-zone-without-a-rail-link)
is a separate gameplay decision. The map records the two waterways.
The engine still allows switching between them in a land zone.

- [RCL-116](../../../game_content/rules/clarifications.md#rcl-116-starting-possession-of-six-pacific-islands)
  covers the six Pacific islands (Q-042, AP-094). The [world map](../../../game_content/maps/gw36_manual_map.json)
  keeps Fiji and New Hebrides with the United Kingdom and leaves the other
  four unassigned. All six yield zero IPP. The nation holding Fiji since the
  start of its turn can spend 2 IPP to place a Militia there (RB §§12.1 p79,
  13.1.1 p83). [British administration of Fiji](https://www.auckland.ac.nz/assets/library/cultural-collections/documents/guide-to-the-western-pacifc-archive.pdf#page=4)
  predates [Far East headquarters](https://www.thegazette.co.uk/London/issue/38183/supplement/535/data.pdf).
  [Fiji and Hong Kong](https://www.flaginstitute.org/wp-content/uploads/2021/02/Badges-of-the-British-Commonwealth.pdf)
  both used Blue Ensigns in 1936 (FJ5 p47, HK4 p50). History alone cannot
  identify which game budget pays.
- [RCL-117](../../../game_content/rules/clarifications.md#rcl-117-strategic-rail-movement-in-australia)
  covers Australia's rail region (Q-043). The [Sydney–New South Wales railway](evidence/ap_naval_sydney_nsw.png)
  is printed. The [region list](../../../game_content/maps/authoring/rail_regions.json)
  leaves its allowance open. In a [discussion of Hawaii](https://discord.com/channels/876158750870863964/1409991574292795392/1418693125169483816),
  a player distinguished [Asia-Pacific in the Terrain Glossary](https://discord.com/channels/876158750870863964/1409991574292795392/1418693568557486222)
  from [Asia in the rail rule](https://discord.com/channels/876158750870863964/1409991574292795392/1418693857910198333).
  The [Discord review](../../../game_content/rules/clarifications.md#discord-discussion-reviews)
  found no developer ruling on Australia.

## What the sources settle

The [review file](../../../game_content/maps/gw36_manual_map_review.json)
records the evidence by finding and direction. Board coordinates start at the
upper left of the 9900 × 4888 image. RB refers to the v4.3 rulebook.

| Finding | Map result and deciding evidence |
|---|---|
| EA-544 | A3 and A5 share an ordinary sea border. Crossing it costs one movement point (RB §0.4 p9). The builder [derives physical access](implementation.md#water-access) from that confirmed border. |
| EA-652 | Cape Town has a minor dockyard on A54. Its circled anchor matches the legend. Both minor facilities have the range used in the supply example (RB pp16, 94–95). |
| AP-095, WG-031 | The US setup p9 puts surface ships in port at Luzon and the Visayas on P50. This locates the major port and the Manila Line endpoint. Mindanao has neither. The submarine base is separate. |
| AP-098 | Keep P42–P50. A sea border runs across water near (7132,3169)–(7145,3182). The convoy still bends through P51. |
| AM-033, AM-232 | Keep Baffin and classify Greenland as tundra. RB §1.7.5 p12 includes bare ice. The Azores are mountainous (Terrain Glossary p8). |
| AM-073, AM-235 | Colombia, Ecuador and Peru meet impassable Amazon terrain. Legal approaches into Amazonas, including A41, cross a river (Terrain Glossary p6, RB §1.7 pp11–12). |
| AM-175, AM-228 | Keep both adopted Canadian borders. Align the US seam by the two railways. Great Plains reaches Heartlands by rail and Texas by land. Upper Midwest also touches Heartlands, even after allowing for the artwork offset. Manitoba touches Upper Midwest at a corner only. |
| WG-043 | [Printed gauges](../../../game_content/maps/authoring/verified_existing_rail_gauges.json) follow white and yellow track checks (RB §1.6 p10). The [Alberta–Manitoba railway](../../../game_content/README.md#canadian-map-audit) has white checks at both margins. Lubelskie reaches Lithuania and Königsberg. The railway to Southern Belorussia crosses Podlachia. |
| AM-229 | Only a rail crossing a land border establishes zone coverage (RB §13.2.8 p98). The review file retains earlier shore spur claims. |
| AM-176, AP-086 | The Mississippi runs through Midwest, Heartlands and Texas, outside the Chicago and New Orleans circles. Transport follows traced channels. Combat uses the direction of approach ([RCL-042](../../../game_content/rules/clarifications.md#rcl-042-rivers-in-a-supply-path), RB §1.7.6 p12). |
| EA-554, WG-044 | The Nile arm meets Chad only at (3768,3781). Oubangui-Chari’s stream begins separately. Syria and Southern Iraq share a border southwest of Baghdad. River access there uses both Iraqi banks ([routes](../../../game_content/maps/authoring/river_routes.json)). |
| WG-045 | South African Union zones belong to Great Britain (RB §0.2 p5, Great Britain sheet pp1, 4). French control of Abyssinia leaves its original possession intact (France sheet p1, neutral setup p1). |
| WG-046 | Queensland’s anchor is east of Cape York in P64. [Istanbul’s shipyard](https://discord.com/channels/876158750870863964/1409991574292795392/1444808578501181582) faces M10. The Southern England seaplane base straddles A6 and A23. Donets-Kuban has the M11 seaplane base. Two broad-gauge tracks reach Western Kazakhstan’s Caspian port. |
| WG-047 | A24 and M12 each contain a whole convoy, capped at 2 US and 1 Soviet IPP respectively. The separate Baku–Turkmenistan dashes lack a roundel (RB §1.5 p10). |
| WG-048 | Follow the [sea dividers](../../../game_content/maps/authoring/global_review.json) to the shore. Normandy separates A22 and A29. M4 meets M7 west of Crete. Angola reaches A51 and A53 without a port. The Java crossing enters P60 beyond the island itself. |
| WG-049 | The [crossing diamonds](../../../game_content/maps/authoring/geographic_features.json) give capacities. The dotted line touches three seas at Java and South Sakhalin, only one at Gibraltar. [Ship routes](../../rules/naval_geography.md) use the actual channel. |
| WG-050 | The Tripoli arc reaches Tunisia. Chicago and Lake Michigan separate Midwest from Great Lakes. Syria’s railway enters Akdeniz. Its river enters Eastern Anatolia. The short approach from Azerbaijan crosses a river inside Southern Iraq (RB §1.7 p11). |
| EA-363 | The board shows no direct rail from Peloponnese to Thessaly, Ivory Coast to French Sudan, or Bechuanaland to Cape Town. Both Northern Ireland crossings lie in A17 and each carries two units. |
| EA-364 | The Sahara and Pripet Marshes block specific borders. The printed Southern Belorussia–Western Ukraine railway works while intact ([RCL-039](../../../game_content/rules/clarifications.md#rcl-039-strategic-rail-movement-across-impassable-terrain)). |
| EA-365 | Use the 1936 Spanish Nationalist and Republican roundels. Madrid is Republican and the Balearics Nationalist (RB §0.2 p7, neutral setup p2). |
| EA-366, AP-085 | Trace the destination side of each river (RB §1.7 p11, Terrain Glossary pp11–12). Western Russia into Karelia crosses one. The reverse does not. Sibir into Vyatka crosses one, Yugria into Vyatka does not. |
| AP-049, AP-099 | White checks cross Southern Iran–Punjab near (5384,2755). Yellow checks cross Saratov–Ural near (5053,1273). Neither changes gauge. |
| AP-083 | Turkmenistan touches Sinkiang across impassable terrain. Keep the five blocked Himalayan borders. Hidden boundaries confer no passage (RB §1.7 p11). |
| AP-084 | Kobdo touches Novosibirsk near x=6202, y=1509–1524. Tannu Tuva is separate from Mongolia and outside KMT and CCP Home Country (RB pp6, 29). |
| AP-092, AP-093 | The unnamed emblem on P27 creates no territory. Japan includes the four Manchukuo roundels (RB §§0.2, 1.1–1.3 pp7, 10). |
