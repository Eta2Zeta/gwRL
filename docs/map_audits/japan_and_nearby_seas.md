# Japan and nearby seas

The [world map](full_world/implementation.md) uses the 9900 × 4888 board
in `game_content/maps/gw36map_full.png`. Japan’s starting pieces are in the
[setup](../../game_content/scenarios/japan_china_1936/japan_setup.json).

## Japanese tiles

All five are Japanese-owned mountain terrain. Tokyo alone is a city land zone,
capital and victory city. None has a printed river route or river-crossing penalty.

| Tile | IPP | Intrinsic facilities | Master-map land neighbors | Master-map sea neighbors |
| --- | ---: | --- | --- | --- |
| Tokyo | 2 | Airfield | Honshu | P16 |
| Honshu | 2 | Airfield | Tokyo, Kyushu, Hokkaido | P15, P16 |
| Hokkaido | 1 | None | Honshu, South Sakhalin, Kurile Islands | P7, P15, P16 |
| Kyushu | 2 | None | Honshu | P15 |
| Okinawa | 0 | None | None | P33 |

Honshu wraps west and north of Tokyo. The Nagasaki dot lies inside Kyushu.
Tokyo–Honshu and Honshu–Kyushu carry white-check railways. The tracks on
Honshu and Hokkaido stop at opposite shores. Coasts use `coast` outbound
and `mountain` inbound.

## Narrow crossings

| Land pair | Units | Blocking seas |
| --- | ---: | --- |
| Honshu–Hokkaido | 2 | P16 |
| Hokkaido–South Sakhalin | 1 | P7, P8, P16 |
| Hokkaido–Kurile Islands | 1 | P9, P16 |
| Hainan–Kwangtung | 1 | P41 |

RB §1.9 p16 prohibits strategic rail across these lines. The blocking seas
follow the [printed line](../rules/naval_geography.md). Neither South Sakhalin
nor the Kuriles has a P16 coast.

## Coastal infrastructure

| Shore | Printed facilities |
| --- | --- |
| Tokyo–P16 | Major shipyard |
| Honshu–P15 | Two major shipyards, northwest and south |
| Honshu–P16 | Major port (RB §10.4 p63) |
| Hokkaido–P7 | Major port |
| Hokkaido–P15 and P16 | None |
| Kyushu–P15 | Major port and major shipyard |
| Okinawa–P33 | Minor port and seaplane base |

## Complete audited sea neighbor sets in the master map

| Sea | Sea neighbors | Land neighbors |
| --- | --- | --- |
| P14 | P15, P32 | Beiping, Hopeh, Shantung, Nanking, Rehe, Korea |
| P15 | P7, P14, P16, P32, P33, P34 | Korea, Hokkaido, Honshu, Kyushu |
| P16 | P7, P8, P9, P15, P17, P18, P26, P34, P35 | Hokkaido, Honshu, Tokyo |
| P32 | P14, P15, P33, P41, P42, P43 | Nanking, Hunan, Formosa |
| P33 | P15, P32, P34, P43 | Okinawa |
| P41 | P32, P42, P50 | Annam-Tonkin, Kwangtung, Hong Kong, Hainan, Formosa, Luzon and the Visayas |

The P16–P35 border and Hokkaido’s P15 shore are short but finite.
P41 reaches Annam-Tonkin and its minor port. The P41 entry to Luzon and
the Visayas crosses jungle before reaching the mountain roundel.

## Closed campaign

The [campaign map](../../game_content/scenarios/japan_china_1936/map.json)
retains 31 land zones and six seas. It excludes Hong Kong and Tannu Tuva.
Hokkaido’s P7 port and its two northern crossings lie outside this selection.
The remaining Honshu–Hokkaido and Hainan–Kwangtung crossings keep their
blocking seas. The extractor rejects a retained crossing missing a blocker.

## Reproducible visual evidence

These crop rectangles use the original image's pixel coordinates
`(left, top, right, bottom)`; no generated imagery was used to infer boundaries.

| Feature | Rectangle |
| --- | --- |
| Tokyo/Honshu boundary and northern facilities | (7470, 1900, 7850, 2410) |
| Honshu's southern shipyard relative to sea boundary | (7480, 2310, 7600, 2480) |
| Hokkaido coasts and three crossing lines | (7550, 1550, 8090, 2060) |
| Rail gap between Honshu and Hokkaido | (7640, 1870, 7780, 2030) |
| Kyushu | (7240, 2280, 7580, 2610) |
| Okinawa | (7200, 2590, 7410, 2820) |
| P16 eastern borders | (7550, 1670, 8330, 2480) |
| P16 southern border | (7520, 2400, 8210, 2700) |
| P32/P33/P41 region | (6520, 2410, 7750, 3300) |
| Annam-Tonkin port/rail | (6490, 2760, 6770, 3130) |
