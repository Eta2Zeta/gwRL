# World, July 1936

[The setup](setup.json) uses the [whole map](../../maps/gw36_manual_map.json).
The [China campaign](../japan_china_1936/README.md) keeps its own accounts,
calendar and map for training. Japan opens with 16 IPP worldwide (Japan p1)
and 15 in the campaign.

- `participants`, `turn_order` and `seats` follow the national sheets p1 and
  RB §§2.1–2.5 pp18–19, 4.3 p26, 4.7 pp28–30, 7.1 p43 and 14 pp100–101.
  Great Britain, FEC and ANZAC share a turn and keep separate accounts.
- `deployments` counts pieces once, including embarked aircraft and ships
  in port. `in_port` and `carrier_aircraft` identify those pieces by location
  and type. In the USA chart p9, New York’s “25” is Atlantic. US coastal
  submarines remain at sea. FEC’s blue fighter at Hong Kong rides its carrier
  (FEC p6). The Japanese carrier assignment follows the campaign (Japan p9).
- `ship_queues` counts already paid stages. Position 1 means ready to place.
  Vichy forces and Japan’s parenthesized carriers wait in `reinforcements`
  (neutral setup p1, Japan p9). Spanish forces use neutral setup p2.
- The map supplies printed bases, ports and yards. Setup adds factories and
  defences. Outside the areas in RB §1.10 p16, a defence faces the border
  named on the setup row. The two numbered coasts on Primorsky Krai and
  Southern Norway use the sea named on each row.
- `sources` identifies the sheet, setup page and file hash. Unlisted nations
  use their original land except offshore territories for Home Country
  (RB p6). The [two pending map rulings](../../../docs/map_audits/full_world/uncertain.md)
  stay separate from the source map.
