# GW36 v4.3 rule clarifications and open questions

Updated: 30 December 2026.

This is the project's shared register of **unclear official rules**, including
interpretations adopted after discussion. It is **not publisher-issued errata**.
An adopted project clarification is not evidence that the publisher endorsed it.
Record each rule conflict with its source, decision and developer clarification
status. Implementation details belong in the
[engine documentation](../../docs/engine/README.md).

Campaign-specific exclusions, controllers, setup choices and reward definitions
belong in the
[approved scenario decisions](../../docs/plans/japan_china_full_rules_plan.md#approved-scenario-decisions),
not here. Map-reading uncertainties remain in the
[map notes](../README.md) and map audits;
uncertain artwork is not automatically an error in the official rules.

## Status and source conventions

| Status | Meaning |
| --- | --- |
| Open | Nobody has settled the question. |
| Developer answered | A developer said how the v4.3 rule is meant. |
| Fix in v4.4 | A developer said that v4.4, expected [late in 2027](https://discord.com/channels/876158750870863964/1409991574292795392/1583101963908948210), will change the text. The conclusion gives the intended rule and, where it differs, v4.3 as written. |
| Players answered | Only players answered. Their answer is no ruling, and a developer's would replace it. |
| Adopted | The user settled the question for this project. That is no developer's ruling. |

A question that the printed rules answer has no entry here. It goes to the
[archived checks](source_answered_questions.md), where the missing numbers are:
[RCL-002](source_answered_questions.md#rcl-002-influence-spending-before-the-die-roll),
[RCL-006](source_answered_questions.md#rcl-006-when-does-chinese-major-power-evolution-trigger),
[RCL-007](source_answered_questions.md#rcl-007-breaking-the-chinese-truce),
[RCL-008](source_answered_questions.md#rcl-008-ordinary-diplomacy-with-chinese-warlords),
[RCL-011](source_answered_questions.md#rcl-011-construction-bombing-three-point-setbacks) and
[RCL-021](source_answered_questions.md#rcl-021-upgrading-a-unit-aboard-a-transport).

`RB` means [Global War 1936 v4.3 Rulebook](<Global War 1936 v4.3 Rulebook.pdf>);
its printed and PDF page numbers coincide. `Japan`, `CCP` and `KMT` mean their
v4.3 national reference sheets, using one-based PDF pages:
[Japan](<GW36 - NRS - Japan v4.3.pdf>),
[CCP](<GW36 - NRS - CCP v4.3.pdf>),
[KMT](<GW36 - NRS - KMT v4.3.pdf>).
Discord messages are community evidence unless publisher authority is verified.
A new entry requires a genuine omission or incompatible applicable rules after
checking definitions, examples, cross-references and national exceptions.

## Issue index

**Source** links the question or answer, or names who queued an unsent question.
GWE is Global War '36 Enthusiast, the editor of v4.3.
The [unsent list](../../docs/questions.md#questions-for-the-developers)
links to the cases below. [World table choices](../scenarios/world_1936/README.md#table-choices)
let a game proceed while a question is open.

| ID&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; | Status | Question | Conclusion | Source |
| --- | --- | --- | --- | --- |
| [RCL-001](#rcl-001-aaa-in-the-airborne-assault-sequence) | Fix in v4.4 | In which step of an airborne assault does AAA fire, 4 or 5? | In step 4 only, each AAA once. | The Warden, [5 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556725973989462017); GWE, [6 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1557027622016516186) |
| [RCL-003](#rcl-003-whole-warlord-alignment-after-foreign-invasion) | Developer answered | Does a foreign invasion of China align a warlord land zone by land zone, or as a whole? | As a whole, with at most one roll. | reported by the user, 22 Nov 2026 |
| [RCL-004](#rcl-004-ccp-comintern-brothers-rail-versus-supply) | Fix in v4.4 | Do the CCP's Comintern Brothers purchases need a railroad to Soviet land, or any Supply Path? | An undamaged railroad; a path by sea or river alone is not enough. | GWE, [6 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1557179833786835017) |
| [RCL-005](#rcl-005-what-prevents-a-blockade) | Developer answered | Which enemy units prevent a blockade? | Only Surface Warships; submarines alone do not. | reported by the user, 18 Oct 2026 |
| [RCL-009](#rcl-009-japan-soviet-border-clash-geography) | Adopted | Which Soviet land zones may Japan attack in a border clash? | Only Chita, Amur and Primorsky Krai, as the Japan sheet lists them. | the user, 21 Oct 2026 |
| [RCL-010](#rcl-010-dadao-home-country-destination-for-japanese-lend-lease) | Adopted | Where does Japan's lend-lease to the Dadao Government arrive, which has no Home Country? | In any land zone that Dadao possesses in Chinese Home Country. | the user, 22 Oct 2026 |
| [RCL-012](#rcl-012-chinese-truce-combat-and-retreat) | Developer answered | When the Chinese Truce ends, who attacks, and does the KMT's Low Morale apply? | The faction whose turn it is; in a third nation's turn, the one that does not possess the land. Low Morale applies. In v4.4 the side left with land units takes the zone. | The Warden, [23 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073); GWE, [26 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1476578711062057104) |
| [RCL-013](#rcl-013-applying-attrition-restrictions-to-artillery-city-bombing) | Fix in v4.4 | Does Advanced Artillery's bombing of a city follow attrition's limits on range and movement? | Yes: the city must have been adjacent since the turn began, and the artillery does not move. | GWE, [19 Sep 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1550875145378205918) |
| [RCL-014](#rcl-014-third-party-combat-after-damaged-port-evacuation) | Developer answered | Who attacks when ships leaving a damaged port meet an enemy fleet? | The fleet already at sea, in a third nation's turn too; the leaving ships defend. | The Warden, [23 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073) |
| [RCL-015](#rcl-015-neutral-relocation-with-no-friendly-destination) | Adopted | What happens to neutral units that must leave a captured land zone when no Friendly land is left? | They are eliminated, with their cargo. | the user, 23 Oct 2026 |
| [RCL-016](#rcl-016-kmt-low-morale-with-no-legal-retreat) | Developer answered | What happens to a KMT unit that Low Morale sends back but that cannot retreat, as after an amphibious assault? | It is eliminated. | reported by the user, 21 Nov 2026 |
| [RCL-017](#rcl-017-a-patrol-planes-second-chance-against-ships-it-let-pass) | Adopted | May a patrol aircraft that let ships pass still fight them later that turn? | Yes, if they attack it anew; it then chooses again. | the user, 4 Nov 2026 |
| [RCL-018](#rcl-018-an-amphibious-assault-whose-sea-zone-is-not-cleared) | Adopted | What happens to an amphibious assault whose sea zone is not cleared, or whose transports retreat? | It is called off, and its land units stay aboard. A transport that retreats takes out only its own cargo. | the user, 3 Nov 2026 |
| [RCL-019](#rcl-019-one-railroad-per-border-damaged-and-repaired-by-side) | Developer answered | May a border have several railroads, and who repairs what? | One railroad for each border. Each side takes its own damage, and its possessor repairs it. | GWE, [21 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441386670158254080); the user, 4 Nov 2026 |
| [RCL-020](#rcl-020-a-patrol-plane-attacked-in-its-own-sea-zone) | Adopted | Does a patrol aircraft attacked in its own sea zone choose as a patrol or as a carrier aircraft, before or after scrambles? | As a patrol, before any scramble; staying out costs it nothing. | the user, 4 Nov 2026 |
| [RCL-022](#rcl-022-an-attack-on-land-that-was-chinese-at-the-start) | Developer answered | Is an attack on land that was Chinese at the start an attack on all of China, whoever holds it now? | Yes, unless Dadao holds it. It brings war with every Chinese nation outside the attacker's Alliance, and Mongolia may make it. | reported by the user, 22 Nov 2026 |
| [RCL-023](#rcl-023-a-land-battle-that-no-unit-can-end) | Adopted | How does a land battle end when no unit left in it can roll a die? | The attacker retreats; its units with nowhere to go are eliminated. | the user, 22 Nov 2026 |
| [RCL-024](#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller) | Developer answered | May a controlled Minor Power and its controller both attack one land zone in their shared turn? | No, only the first of the two to attack it. | GWE, [11 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1459837998450475040) |
| [RCL-025](#rcl-025-the-usas-2d12-when-japan-attacks-an-originally-neutral-nation) | Fix in v4.4 | How often does the USA gain 2D12 when Japan attacks an Originally neutral nation? | Once for each nation, as intended; each time, in v4.3 as written. | GWE, [15 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427997602686828597) |
| [RCL-026](#rcl-026-naval-supply-of-the-commonwealth-constituents) | Developer answered | Do FEC and ANZAC ships trace Naval Supply from their own Home Country, or from any of the Commonwealth's? | From their own. | GWE, [12 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1416045640831602751) and [13 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1416427553677115493) |
| [RCL-027](#rcl-027-monroe-doctrine-and-income-determined-movement-restrictions) | Fix in v4.4 | May US ships attack under the Monroe Doctrine where the USA's income does not yet let them sail? | Yes, as RB 5.5 says; RB 15.8 and the USA sheet are to say so too. | GWE, [30 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422536922936639500) |
| [RCL-028](#rcl-028-call-to-arms-winter-war-and-the-july-1939-limit-on-stage-iii) | Developer answered | May Call to Arms or Winter War develop Stage III before July 1939? | No, the limit of RB 8.2 holds. | GWE, [18 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1418363505366798467) |
| [RCL-029](#rcl-029-the-usas-income-when-japan-declares-war-on-free-france) | Developer answered | Does the USA gain 2D12 when Japan declares war on Free France, as the Japan sheet says and the USA sheet does not? | Yes, once. | GWE, [14 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427765442570879046) |
| [RCL-030](#rcl-030-airborne-infantry-attack-in-the-first-round-of-an-airborne-assault) | Developer answered | Is the stronger first attack of Airborne Infantry an attack of 3 or a bonus of +1? | A bonus of +1, so artillery does not raise it to 4. RB 13.1.1 is the wrong text. | GWE, [30 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422636029336359052) |
| [RCL-031](#rcl-031-where-aircraft-must-reach-for-a-port-attack) | Fix in v4.4 | Must aircraft in a port attack reach a sea zone next to the facility, or is its land zone enough? | Either is enough, as intended; v4.3 as written needs the sea zone. | GWE, [30 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422551131799945297) |
| [RCL-032](#rcl-032-ships-leaving-a-damaged-port-and-the-aircraft-attacking-it) | Developer answered | Do aircraft waiting for a port attack fight the ships that leave the damaged port? | Only those that the attacker chooses. | GWE, [17 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440142502211485778) and [18 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440331371569483967) |
| [RCL-033](#rcl-033-escorts-and-the-blockade) | Fix in v4.4 | Do warships designated as escorts count towards a blockade? | No, as intended; v4.3 as written counts them. | GWE, [30 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1433659674074419331) |
| [RCL-034](#rcl-034-one-china-when-the-ccp-holds-no-land) | Fix in v4.4 | Does a CCP that holds no land score the point of One China? | No, as intended; v4.3 as written says yes. | GWE, [21 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1474656062312284255) |
| [RCL-035](#rcl-035-where-a-lend-lease-delivery-starts) | Developer answered | Where does the delivery of a lend-leased unit built at a factory start? | At that factory or shipyard, in Home Country. | GWE, [19 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440690233212670044) and [23 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1475648488233766963) |
| [RCL-036](#rcl-036-us-aircraft-on-maritime-air-patrol-and-allied-convoys) | Fix in v4.4 | Do US aircraft on Maritime Air Patrol help Allied convoys while the USA is at peace? | Yes, from 35 IPP on. | GWE, [9 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1480540091767197779) |
| [RCL-037](#rcl-037-interdicting-the-supply-path-of-diplomacy) | Developer answered | What does a hit on the Supply Path of diplomacy do? | It cancels the diplomacy roll, or the 1 IPP a turn from stage 2. | The Warden, [28 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1444109613854363789) and [9 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1480767163437420574) |
| [RCL-038](#rcl-038-straits-and-canals-captured-this-turn) | Developer answered | May a strait or a canal be used in the turn it is captured? | A strait for movement and supply, a canal for supply only. | The Warden, [6 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446886587291144345) and [10 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1481138736757739600) |
| [RCL-039](#rcl-039-strategic-rail-movement-across-impassable-terrain) | Developer answered | May units use a railroad across impassable terrain? | Yes, while it exists. | The Warden, [20 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1484593088528650320) |
| [RCL-040](#rcl-040-strategic-bombing-of-chinese-land) | Developer answered | Does strategic bombing of Chinese land declare war on all of China? | Yes. For port attacks it is not settled. | GWE, [1 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1489036887338385599) |
| [RCL-041](#rcl-041-keeping-some-aircraft-grounded) | Developer answered | May the defender keep only some aircraft grounded? | Yes, aircraft by aircraft. | GWE, [15 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1504958654284304476) |
| [RCL-042](#rcl-042-rivers-in-a-supply-path) | Developer answered | Whose enemy closes a river to a Supply Path, and does a river on its border supply a land zone? | The enemy of the nation that traces the path; and yes, it does. | GWE, [25 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1508680335502872687) and [31 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1532892940173705326) |
| [RCL-043](#rcl-043-naval-supply-of-a-ship-that-becomes-an-escort-where-it-is) | Developer answered | Is Naval Supply determined for a ship that becomes an escort where it is? | Yes, before it is an escort. | GWE, [2 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1511292050300076113) |
| [RCL-044](#rcl-044-the-supply-path-between-italian-airbases) | Developer answered | May Italy's Supply Path between Airbases be joined to other legs, and does Improved Logistics lengthen it? | Yes, but the path may cross sea zones only once; and yes, by 1 zone. | GWE, [4 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1522896215384129657) and [28 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1531798346107191450) |
| [RCL-045](#rcl-045-land-aligned-in-the-production-phase) | Developer answered | Is land that aligns in the Production Phase possessed since the beginning of that turn? | No. | GWE, [20 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1528917866760507392) |
| [RCL-046](#rcl-046-militia-of-the-faction-that-attacks-when-the-chinese-truce-ends) | Developer answered | What do the attacking faction's Militia do when the Chinese Truce ends? | They roll no dice and may be casualties. | GWE, [31 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1455985401050431687) and [24 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1530406209616613436) |
| [RCL-047](#rcl-047-a-land-zone-captured-before-its-declared-bombing) | Developer answered | What happens to a declared bombing of a land zone that is captured first? | It is called off. | GWE, [4 Sep 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1545407634268753980) |
| [RCL-048](#rcl-048-blitzkrieg-and-the-city-penalty) | Developer answered | Does Blitzkrieg lift the city penalty in both of its sequences? | No, only in the second. | GWE, [13 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1493452216814665968); The Warden, [5 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556656976560263171) |
| [RCL-049](#rcl-049-units-that-cannot-leave-a-land-zone-they-must-give-back) | Open | What happens to units that take land they must give back and cannot leave? | None yet. A developer leans to eliminating them. | asked by Captain Napalm, [5 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556884285607120937) |
| [RCL-050](#rcl-050-raiding-submarines-the-pack-bonus-and-the-order-of-the-rolls) | Fix in v4.4 | When is the pack bonus of raiding submarines counted, and in what order are the dice rolled? | At the start, for all of them; then come all convoy rolls, then all defensive rolls. | The Warden, [9 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558330979469230145) |
| [RCL-051](#rcl-051-a-lent-militia-upgrade-when-sender-and-receiver-share-a-turn) | Fix in v4.4 | May a lent Militia upgrade be used at once when sender and receiver share a turn? | Yes, as intended; v4.3 as written says no. | The Warden, [11 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558921107753537569) |
| [RCL-052](#rcl-052-ships-in-port-that-provide-militia) | Fix in v4.4 | May the defender decline the Militia of ships in port, and does a ship that scrambled give one? | Yes, as intended; v4.3 as written leaves no choice. A ship that scrambled gives none. | The Warden, [18 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1561510478495350885) |
| [RCL-053](#rcl-053-how-often-a-supply-path-may-be-interdicted) | Developer answered | How many Supply Paths may one unit interdict, and how often may a nation try to supply one sea zone? | All through its sea zone; once in each phase. | GWE, [7 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436371928230395984) and [18 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1583445839999934589); The Warden, [30 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1565902257621303478) and [6 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1579175459579629629) |
| [RCL-054](#rcl-054-neutral-minor-powers-defending-a-shared-sea-zone) | Developer answered | Do neutral Minor Powers defend a shared sea zone with others at war with the attacker? | Yes, by intent. | GWE, [8 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1569047341543981259) |
| [RCL-055](#rcl-055-what-a-defending-submarine-can-hit) | Developer answered | Which ships can a submarine hit when aircraft on Maritime Air Patrol attack it? | Any of the attacker's in the sea zone. | GWE, [4 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1578401558574665739) |
| [RCL-056](#rcl-056-who-receives-ships-captured-in-port) | Developer answered | Who receives ships captured in port when the land zone changes hands again? | The nation that possesses it when they are rolled for. | The Warden, [6 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1579316304651751537) |
| [RCL-057](#rcl-057-the-sea-zone-of-shore-bombardment) | Developer answered | From which sea zones may ships bombard in support of an amphibious assault? | From any that borders the assaulted land zone. | The Warden, [13 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581752994683424832) |
| [RCL-058](#rcl-058-a-japanese-destroyer-that-takes-a-marine-aboard) | Developer answered | May a Japanese Destroyer take a Marine aboard after its full move, and carry Marines in Non-combat Movement? | No to the first, yes to the second. | The Warden, [23 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1519092555545972800) and [16 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1582892297425657937) |
| [RCL-059](#rcl-059-recalling-a-diplomat) | Developer answered | Does recalling a diplomat lose the stages reached with that nation? | Yes, all of them. A damaged Major Factory loses none. | GWE, [11 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426671437699088444) and [26 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1465521005949620286) |
| [RCL-060](#rcl-060-a-fleet-attacked-by-a-nation-at-peace-as-it-enters-a-sea-zone) | Developer answered | May a fleet leave a screening force when a nation at peace declares war as it enters a sea zone? | No, all its ships fight and stay, unless only submarines declare war. | GWE, [11 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426669942216069261) and [12 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427017841437311018) |
| [RCL-061](#rcl-061-surprise-attack-and-a-transport-that-lands-in-two-zones) | Developer answered | May a transport that used Surprise Attack's +1 movement land in a second land zone too? | Yes, if it also lands a unit in the zone of the Surprise Attack. | GWE, [15 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1428146474247782533) |
| [RCL-062](#rcl-062-which-nations-diplomacy-may-target) | Fix in v4.4 | May diplomacy target a controlled neutral Minor Power, or Spain after its civil war? | Yes, in v4.3 as written; v4.4 is to limit it to the controlling Alliance. | GWE, [1 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1445058048396755068) |
| [RCL-063](#rcl-063-when-artillery-pairs-are-counted) | Developer answered | Do artillery pairs hold for the battle, for a combat round or until a casualty? | For a combat round; a loss to a first strike ends its pair at once. | GWE, [1 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1434146105343348746) |
| [RCL-064](#rcl-064-interdiction-by-a-unit-that-is-itself-attacked) | Fix in v4.4 | May a submarine or a patrol aircraft that is itself attacked interdict? | No, not for the rest of the Combat Movement Phase. For a raiding Battlecruiser it is not settled. | GWE, [7 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436469624811159652) and [4 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1578562313311617045) |
| [RCL-065](#rcl-065-an-airborne-assault-that-starts-a-war-with-a-minor-power) | Developer answered | May an airborne assault start a war with a Minor Power? | Yes. | GWE, [11 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437841670077944028) |
| [RCL-066](#rcl-066-strategic-naval-movement-without-naval-supply) | Developer answered | May transports out of Naval Supply use Strategic Naval Movement? | Yes, up to 3 sea zones. | GWE, [12 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1438129124928520252) |
| [RCL-067](#rcl-067-frances-objective-a-world-power-and-paris) | Fix in v4.4 | Does France's objective A World Power need Paris? | Yes, as intended; v4.3 as written does not say so. | GWE, [21 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441466680629919826) |
| [RCL-068](#rcl-068-lend-lease-to-the-british-commonwealth) | Developer answered | Who receives Lend-lease to the British Commonwealth? | Great Britain, FEC or ANZAC, whichever is named. | GWE, [23 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1442360838710366299) |
| [RCL-069](#rcl-069-the-fortification-of-a-nation-that-has-surrendered) | Developer answered | Does the Fortification of a nation that has surrendered still fire? | Yes. | GWE, [2 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1445352969074774051) and [5 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446461889545633855) |
| [RCL-070](#rcl-070-vichy-units-and-the-second-sequence-of-blitzkrieg) | Developer answered | Do Vichy's units move when Vichy is created in Blitzkrieg's second sequence? | No. | GWE, [13 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1449513849517637745) |
| [RCL-071](#rcl-071-a-landing-spot-beyond-the-attacked-zone) | Developer answered | May an aircraft plan to land beyond the zone it attacks when an Enemy Fighter is there? | Yes. | GWE, [18 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1451433065300623450) and [19 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1451550849552748675) |
| [RCL-072](#rcl-072-lend-lease-for-a-nation-that-no-longer-exists) | Fix in v4.4 | What becomes of Lend-lease for a nation that no longer exists? | It goes back to the nation that built it, as intended; in v4.3 as written it waits. | GWE, [24 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1453387239433175143) |
| [RCL-073](#rcl-073-repairing-a-bombed-city) | Fix in v4.4 | Does repairing a bombed city bring its IPP value back? | Yes, as intended; v4.3 as written says no. | GWE, [2 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1456677572216881255) |
| [RCL-074](#rcl-074-target-selection-in-an-amphibious-assault) | Developer answered | Must Target Selection pick the amphibious units first? | No. Of those it may pick only the ones ashore. | GWE, [15 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1461367713325908111) |
| [RCL-075](#rcl-075-diplomacy-of-the-british-commonwealth) | Developer answered | How does the British Commonwealth conduct diplomacy? | Great Britain rolls, with the Major Factories of all three nations. | GWE, [25 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1464962609727144127) |
| [RCL-076](#rcl-076-the-terrain-of-a-bombed-railroad) | Developer answered | Which side's terrain sets the maximum damage of a bombed railroad? | The bombed side's. | GWE, [14 Aug 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1537836461854818425) |
| [RCL-077](#rcl-077-the-militia-limit-and-decentralized-production) | Open | May the KMT and the CCP place more than one Militia a turn in a land zone not Originally theirs? | None yet. A developer leans to yes. | asked by Gorbon, [23 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1430903434277552149) |
| [RCL-078](#rcl-078-submarines-that-choose-to-fight-when-their-sea-zone-is-attacked) | Open | Do submarines that choose to fight when their sea zone is attacked initiate the combat? | None yet. Players disagree. | asked by PsychedelicMojo, [2 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1478221116832092190) |
| [RCL-079](#rcl-079-an-attrition-attack-on-a-minor-power-at-peace) | Open | Can an attrition attack start a war with a Minor Power? | None yet. Players disagree. | asked by Caesar Seriona, [18 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440457792858357800) |
| [RCL-080](#rcl-080-screening-a-sea-zone-that-holds-both-ships-and-fighters) | Players answered | Which screening rules hold in a sea zone with both ships and Fighters? | Each for its own units: ships and their troops follow the rules for sea zones, aircraft those for Enemy Fighters. What must be eliminated first is not settled. | Silk, [9 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1514031646700212254) |
| [RCL-081](#rcl-081-strategic-bombing-in-the-turn-after-operation-barbarossa) | Open | Does strategic bombing count against the one land zone the USSR may attack after Operation Barbarossa? | None yet. A developer saw the gap and did not settle it. | asked by Shadow10ac, [9 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437236232819310783) |
| [RCL-082](#rcl-082-interdiction-by-free-france-at-peace) | Open | Is Free France at Full Production, so that it may interdict while at peace? | None yet. Players disagree. | asked by BlindCamel, [30 Sep 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1554991029139148873) |
| [RCL-083](#rcl-083-the-two-major-ports-in-istanbul) | Open | May Istanbul have two Major Ports, as the map prints, when a city may have only one? | None yet. Nobody answered. | asked by Shadow10ac, [22 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1452815170333053030) |
| [RCL-084](#rcl-084-the-usas-income-when-the-chinese-declared-war-on-japan-first) | Open | Does the USA gain 5 IPP for Japan's war on China when the Chinese declared it first? | None yet. Players disagree. | asked by Memelord, [5 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1469134856230535349) |
| [RCL-085](#rcl-085-vichy-and-free-french-ships-in-a-british-port) | Open | May Vichy's aircraft attack Free French ships in a British port? | None yet. Nobody answered. | asked by Adalwolf, [2 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1434761694491705444) |
| [RCL-086](#rcl-086-how-often-an-escort-rolls-against-interdiction) | Players answered | Does an escort roll once, or once against each interdicting unit? | Once. | The Veteran, [10 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426399922021863555) |
| [RCL-087](#rcl-087-alignment-after-a-common-war-ends) | Players answered | Do nations stay Aligned when the war that Aligned them ends? | Yes. | Shadow10ac, [20 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1429897915572289647) |
| [RCL-088](#rcl-088-when-a-nation-that-does-not-surrender-is-eliminated) | Players answered | Is a nation that does not surrender eliminated when it has lost its land but still has units? | No, only when it has neither. | Captain Napalm, [15 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1472506785771425895) |
| [RCL-089](#rcl-089-bulgaria-hungary-and-romania-when-the-ussr-attacks-one) | Players answered | Do Bulgaria, Hungary and Romania all align with Germany when the USSR attacks one of them? | No, only the one attacked. | MadManDan, [2 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1478180562798645299) |
| [RCL-090](#rcl-090-allied-ships-in-french-ports-when-paris-is-captured) | Players answered | What becomes of Allied ships in French ports when Paris is captured? | Nothing until the land zone they are in is captured; then they are rolled for. | MadManDan, [2 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1500011666790809670) |
| [RCL-091](#rcl-091-i-want-you-and-militia-upgrades) | Players answered | Does I Want You! make upgrading Militia to Infantry 1 IPP cheaper? | No. | Silk, [18 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1506063716448473168) |
| [RCL-092](#rcl-092-scrambling-against-a-port-attack-from-the-land-zone) | Players answered | May Fighters from zones next to the sea zone scramble when a port is attacked from its land zone? | No, only when it is attacked from the sea zone. | Silk, [17 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1516868737813184643); The Warden, [23 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1475630256051327151) |
| [RCL-093](#rcl-093-a-capital-ship-damaged-while-it-passes-a-narrow-crossing) | Players answered | Does a Capital Ship damaged while it passes a narrow crossing lose 1 movement on that same move? | Yes. | Silk, [5 Aug 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1534737491125338205) |
| [RCL-094](#rcl-094-the-burma-road-in-the-turn-burma-is-taken) | Players answered | Is the Burma Road open in the turn the Allies take Burma? | No. | Silk, [4 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556493396917362690) |
| [RCL-095](#rcl-095-operation-barbarossa-in-a-turn-with-blitzkrieg) | Players answered | Do Operation Barbarossa's bonuses hold in both sequences of Blitzkrieg? | No, only in the first. | Captain Napalm, [8 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436864883537740017); Silk, [5 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556795744487346187) |
| [RCL-096](#rcl-096-carrier-aircraft-flying-home-from-a-surprise-attack) | Players answered | Does an aircraft keep Surprise Attack's +1 movement for its flight home? | Yes, for the whole Player Turn. | Shadow10ac, [2 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1566905968837533777) |
| [RCL-097](#rcl-097-big-blue-fleet-when-neither-side-has-a-capital-ship) | Developer answered | Is Big Blue Fleet met when neither the USA nor Japan has a Capital Ship in the Pacific? | No, the USA needs at least one undamaged. | The Warden, [27 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1443681245748924487) |
| [RCL-098](#rcl-098-going-in-port-with-cargo-through-diplomacy) | Fix in v4.4 | May a loaded transport go in port through diplomacy and unload there? | No, only without cargo. | GWE, [10 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558442739312492665) |
| [RCL-099](#rcl-099-a-naval-facility-blockaded-from-one-of-its-two-sea-zones) | Fix in v4.4 | May Lend-lease from a nation at peace with the blockader enter a Naval Facility on two sea zones through the blockaded one? | No, as intended; v4.3 as written says yes. | The Warden, [13 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581766032362709075) |
| [RCL-100](#rcl-100-scrambled-units-whose-base-or-port-is-bombed-before-they-return) | Developer answered | Are scrambled units lost when their base or port is bombed before they return? | No, only when the land zone is captured. | GWE, [18 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1561485739726733433) |
| [RCL-101](#rcl-101-bulgaria-hungary-and-romania-before-the-surrender-of-france) | Developer answered | Do Bulgaria, Hungary and Romania Align when Germany is at war with the USSR before France has surrendered? | No, except Romania if the USSR has annexed Bessarabia. | GWE, [15 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1428000400572809276) |
| [RCL-102](#rcl-102-the-maginot-line-and-attacks-by-aircraft-alone) | Fix in v4.4 | Does the Maginot Line fire when only aircraft attack across its border? | Yes, as intended; v4.3 as written names only land units. | GWE, [30 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1466936107609624832) |
| [RCL-103](#rcl-103-frances-income-when-japan-attacks-an-originally-neutral-nation) | Developer answered | Does France gain 1 IPP when Japan attacks an Originally neutral nation, as the Japan sheet says and the France sheet does not? | Yes. | GWE, [4 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1468745049813815453) |
| [RCL-104](#rcl-104-foreign-units-with-a-chinese-faction-that-evolves-in-the-same-turn) | Developer answered | Must foreign units leave Chinese land when giving it makes the faction a Major Power, and may their aircraft land there? | They need not leave. Aircraft of that battle may not land there, later ones may. | The Warden, [8 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1470106384820342957); GWE, [8 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1470109674115432539) |
| [RCL-105](#rcl-105-a-strategic-rocket-alone-in-an-enemy-land-zone) | Developer answered | Does a Strategic Rocket alone capture an empty land zone? | No. | GWE, [17 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1450816708892950600) |
| [RCL-106](#rcl-106-heavy-strategic-bombers-and-a-citys-anti-aircraft-artillery) | Developer answered | Does a city's Anti-aircraft Artillery hit Heavy Strategic Bombers only at 2, like a facility's? | No, at 3. | GWE, [24 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1519335697713205360) |
| [RCL-107](#rcl-107-which-patrol-aircraft-are-lost-with-a-carrier) | Developer answered | Who chooses the patrol aircraft that are lost when a Carrier sinks and too few places are left? | Their owner. | The Warden, [29 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1565518862378602638) |
| [RCL-108](#rcl-108-buying-more-ships-than-the-shipyards-can-place) | Developer answered | May a nation buy more ships than its shipyards can place that turn? | No. | The Warden, [21 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1573750159081340949) |
| [RCL-109](#rcl-109-several-bombing-missions-in-one-land-zone) | Developer answered | Are bombing missions against two facilities of one land zone one attack or two? | Two, each with its own escorts and interceptors. | GWE, [22 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441902861234475149) |
| [RCL-110](#rcl-110-the-units-of-technological-supremacy-and-the-factorys-capacity) | Developer answered | Do the units of Technological Supremacy use the factory's capacity? | No, and they are placed at once. | GWE, [30 Sep 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422655943061012480) |
| [RCL-111](#rcl-111-enemy-ships-in-the-port-of-a-nation-that-may-not-be-attacked) | Developer answered | May aircraft attack enemy ships in the port of a nation they may not attack? | No. | GWE, [17 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1517004426349383841) |
| [RCL-112](#rcl-112-an-enemy-fighter-in-the-sea-zone-from-which-a-port-is-attacked) | Open | Must an Enemy Fighter in the sea zone be cleared before aircraft attack a port from there? | None yet. Players disagree. | asked by Captain Napalm, [1 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1423072652435914887) |
| [RCL-113](#rcl-113-which-cities-take-60-damage-before-they-are-destroyed) | Developer answered | Which cities take 60 damage before they are destroyed, and which 45? | 60 for the ten Victory Cities, as intended; v4.3 as written says the Capitals of Major Powers. | GWE, [26 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1530926050861912115) |
| [RCL-114](#rcl-114-when-the-dadao-government-aligns-with-japan) | Developer answered | Does Dadao Align with Japan at once, or at the end of Japan's Combat Phase? | At once. RB 4.7 prints the end of the phase. | The Warden, [10 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426319461035544760) |
| [RCL-115](#rcl-115-moves-in-the-combat-movement-phase-that-lead-to-no-combat) | Fix in v4.4 | May units move in the Combat Movement Phase when neither combat nor a declaration of war can follow? | No, as intended; v4.3 as written allows it. | GWE, [24 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1485996503867855132) |
| [RCL-116](#rcl-116-starting-possession-of-six-pacific-islands) | Open | Does Far East Command (FEC) start with all six Pacific islands listed on p3 of the Terrain Glossary, or does Great Britain start with any of them? | Pending. | queued by the user, 28 Dec 2026. Not yet sent. |
| [RCL-117](#rcl-117-strategic-rail-movement-in-australia) | Open | Does a strategic rail move in Australia use the Commonwealth's allowance for Asia? | Pending. | queued by the user, 29 Dec 2026. Not yet sent. |
| [RCL-118](#rcl-118-german-and-soviet-transports-in-the-danish-straits) | Open | May German and Soviet naval transports cross the Danish Straits while Denmark is neutral? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-119](#rcl-119-landing-on-a-carrier-already-in-port) | Open | Can aircraft land on a carrier that entered port empty and stayed there? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-120](#rcl-120-raiding-the-soviet-arctic-line) | Open | Can a raid on the Soviet Arctic Line take IPP in addition to denying the Soviet bonus? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-121](#rcl-121-a-second-battle-against-ships-leaving-a-damaged-port) | Open | Must a ship that already fought fight again when ships leave a damaged port? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-122](#rcl-122-attacking-ships-in-a-chinese-port) | Open | Does attacking only the ships in a Chinese port bring all of China into the war? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-123](#rcl-123-enemy-ships-in-a-third-country-at-peace) | Open | Can Britain attack German ships in an Italian port while at peace with Italy? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-124](#rcl-124-interdiction-by-an-attacked-raiding-battlecruiser) | Open | Can a raiding battlecruiser interdict after an enemy fleet declares an attack on it? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-125](#rcl-125-changing-rivers-within-a-land-zone) | Open | Can strategic movement or supply switch between disconnected rivers in the same zone? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-126](#rcl-126-a-railway-built-into-panama) | Open | Does a new railway between Central America and Panama use South America’s allowance too? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-127](#rcl-127-new-railways-on-islands-without-a-region-label) | Open | Which strategic rail allowance covers new track on Borneo, New Guinea, Timor or Hispaniola? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-128](#rcl-128-who-stops-lending-after-interdiction) | Open | After attempted interdiction, who must stop sending aid to the interdictor? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-129](#rcl-129-the-pact-and-a-border-clash-in-bavaria) | Open | Can France and Germany clash on their border if Germany attacked Poland without signing the Molotov–Ribbentrop Pact? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-130](#rcl-130-breaking-the-moscow-peace-treaty) | Open | Does paying 5 IPP to break the Moscow Peace Treaty immediately restart the Winter War? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-131](#rcl-131-chinese-truce-after-both-factions-declare-war-first) | Open | Can the CCP and KMT agree to a truce if both declared war on Japan first? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-132](#rcl-132-recruiting-on-the-turn-vichy-forms) | Open | Can Vichy place recruits on its creation turn? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-133](#rcl-133-france-falls-outside-the-german-turn) | Open | If Italy takes Paris on its turn, which French forces and territories pass to Free France? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-134](#rcl-134-choosing-a-new-controller-after-surrender) | Open | Who chooses the next controller of a surrendered power’s controlled minor? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-135](#rcl-135-ships-under-construction-after-a-joint-conquest) | Open | Who gets an unfinished ship when several attackers trigger one surrender? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-136](#rcl-136-conditions-for-an-anti-diplomacy-roll) | Open | Does anti-diplomacy require a war and a Supply Path? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-137](#rcl-137-discounts-on-unfinished-construction) | Open | Does gaining or losing a discount change the unpaid stages of an existing project? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-138](#rcl-138-for-the-motherland-and-multi-turn-ships) | Open | Which ship payments get the Soviet first-war discount? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-139](#rcl-139-soviet-income-after-retaking-home-territory) | Open | Does recapturing Soviet home territory restore lost income before Full Production? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-140](#rcl-140-losing-pacific-expansion) | Open | When does the USSR lose the Pacific Expansion point and movement bonuses? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |
| [RCL-141](#rcl-141-dividing-the-italian-east-africa-award) | Open | Can Italy split the two Militia awarded for Africa Orientale Italiana? | Pending. | queued by the user, 30 Dec 2026. Not yet sent. |

## Discord discussion reviews

The register covers the whole of the game's `v4_3-general-discussion` channel:
10,651 messages, from the first on 26 August 2025 to the last read, 27 December
2026, 2:59 PM. A question counts when the printed text leaves it open or
contradicts itself. One that the rulebook or a national sheet answers is in the
[archived checks](source_answered_questions.md#answered-in-the-channel), and proposals for new rules are left out. Every answer taken
from the channel links to its message, and the quotations were compared with the
messages.

Implementation notes refer to the China training campaign unless they specify
the world game. [Q-037](../../docs/questions.md#q-037-which-of-the-developers-rulings-should-the-engine-follow-now) asks which
rulings to build, [Q-034](../../docs/questions.md#q-034-may-a-japanese-destroyer-take-a-marine-aboard-after-moving-farther-than-it-may-move-with-one), [Q-035](../../docs/questions.md#q-035-does-the-dadao-government-align-with-japan-at-once-or-at-the-end-of-japans-combat-phase) and [Q-036](../../docs/questions.md#q-036-may-ships-sail-in-combat-movement-when-neither-a-fight-nor-a-declaration-of-war-can-follow) explain three of them.

- **Authority.** Global War '36 Enthusiast, the editor of v4.3 (RB p4), and The
  Warden, who [leads the game's design](https://discord.com/channels/876158750870863964/1409991574292795392/1557183350895280258), hold the channel's Developer role. Morten
  is the rules author, whom Global War '36 Enthusiast asks. MadManDan is a
  Commander and Silk the Tournament Moderator; all others are members. What
  these say is community evidence only.
- **Evidence.** Times are as Discord shows them in America/Chicago. The links
  open for members of the game's Discord server. Some rulings came through the
  user; where the channel does not show one, its entry says so. The first month
  has an [audit page of its own](discord_audits/2025-08-26_2025-09-26/README.md).

The [HTML rules reader](html/index.html) places a note for each entry of this register beside the
rules it concerns, under the same status labels.

## RCL-001: AAA in the airborne-assault sequence

**Status: Fix in v4.4.** The Warden, [5 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556725973989462017), and Global War '36
Enthusiast, [6 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1557027622016516186). Applied to this project at the user's request, 23
October 2026.

**Sources:** RB §10.6.1 pp65–66; [developer's corrected sequence](https://discord.com/channels/876158750870863964/1409991574292795392/1557027622016516186).

**Correction:** both sides' Fighters and AAA resolve in step 4; each AAA fires
once. Step 5 moves the surviving transporting aircraft to a suitable landing
spot. It does not give defending AAA another volley.

In steps 3 and 4, airborne infantry and its transporting aircraft are linked:
selecting that casualty destroys both and counts as one casualty. Destroyed cargo
does not land or attack.

**Evidence:** The Warden, 5 October 2026, [12:53 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556725973989462017), on AAA rolling in both
steps: "This will be cleaned up in v4.4". Global War '36 Enthusiast, 6 October,
showed the text with the error, [8:51 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1557027468798599178), and the corrected one, [8:51 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1557027622016516186). When
MadManDan (Commander) asked about a Heavy Air Transport that loses one of its
two Airborne Infantry, [2:46 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1557116748568862731), the developer pointed to the sentence "an
airborne assaulting infantry may not be taken as a casualty separate from its
transporting aircraft", [4:50 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1557148097673429013).

## RCL-003: whole-warlord alignment after foreign invasion

**Status: Developer answered.** Reported by the user, 22 November 2026, who had
adopted the same reading on 5 October 2026.

**Sources:** RB §4.9, pp30-31.

**Problem:** RB §4.9 p30 says that an attack by a foreign nation causes all
warlords to Align, each with the CCP, the KMT or the Dadao Government according
to the factions it borders, and then introduces the table with "For each land
zone, roll a D12", as if each land zone of a warlord could go its own way.

**Clarified rule:** the user reported on 22 November 2026 that the game's
developers have closed this question: the entire warlord aligns. Resolve
foreign-invasion alignment for each **whole warlord**, with one roll whenever
the alignment table calls for a roll. Determine the qualifying neighboring
factions across all territories belonging to that warlord, select the
corresponding existing table category, and apply the single result to the
entire faction and its surviving forces. Preserve the table's automatic KMT
outcome where no qualifying CCP/Dadao neighbor exists.

Beiping/Hopeh form one warlord for this procedure, as do Kwangtung/Hainan.
Foreign-invasion alignment and ordinary CCP/Japanese influence retain their
distinct triggers, eligibility, probabilities and timing; both keep the warlord
intact. This is the shared rule, not a campaign-only exception.

**Evidence:** the user's report. In the channel The Veteran (member) had
answered the same on 5 October 2026, [10:01 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1556682732514574517): "Entire warlords". On 6 October,
[4:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1557149221461819494), Global War '36 Enthusiast called it "a good suggestion" that the
alignment table name the warlord instead of the land zone.

## RCL-004: CCP Comintern Brothers, rail versus supply

**Status: Fix in v4.4.** Global War '36 Enthusiast, [6 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1557179833786835017). The user
reported on 17 October 2026 that the developers have fixed the wording for the
next version.

**Sources:** RB §15.2, p103; CCP p3 ability text and minor build chart.

**Problem:** the full ability requires an undamaged railroad from CCP-possessed
land to Soviet-possessed land during Production; the same national sheet's
purchase notes say supply path.

**Recorded rule:** use the specific railroad condition and its placement
restriction; a sea-only or river-only supply path does not unlock Artillery/AAA
purchases.
Do not confuse this Soviet-**possessed** land requirement with the separate
income bonus's Soviet **Home Country** requirement (CCP p2).

**Evidence:** 6 October 2026, on the proposal that the purchase notes name the
undamaged railroad: MadManDan (Commander), [5:49 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1557162982402826341), "It could also just say
"Only available via 'Comintern Brothers' ability""; Global War '36 Enthusiast,
[6:56 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1557179833786835017), agreed.

## RCL-005: what prevents a blockade?

**Status: Developer answered.** Reported by the user, 18 October 2026.

**Resolution:** the user clarified this with the developers and reports that
only enemy **Surface Warships** prevent a blockade under the enemy-presence
condition. The broader naval-unit summary wording does not expand that condition
to every enemy unit type.

**Sources:** RB §9.4.6, p60 versus §13.1.6, p89.

**Problem:** the detailed blockade rule excludes enemy Surface Warships from
the sea zone; the naval-unit summary instead excludes any enemy units.

**Clarified rule:** follow the detailed §9.4.6 condition. Enemy submarines alone do
not prevent a qualifying surface fleet from blockading. Preserve the fleet
size/alliance requirements and coverage of every sea access of a shared facility.

**Evidence:** the user's report; the channel shows no developer's answer to this
question. The text of RB 9.4.6 for v4.4, which Global War '36 Enthusiast posted
on 30 October 2025, [10:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1433659677505355816), keeps "without Enemy Surface Warships". Memelord
(member) held on 18 October 2026, [12:10 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1561245064137670661), that aircraft on Maritime Air Patrol
might prevent a blockade too.

## RCL-009: Japan-Soviet border-clash geography

**Status: Adopted.** By the user, 21 October 2026: Japan's national reference sheet
decides.

**Sources:** Japan p1; RB §10.5.2, pp64-65.

**Adopted resolution:** treat Japan's printed border-clash target list as
exhaustive. Japanese border-clash attacks may target Soviet units only in
**Chita, Amur and Primorsky Krai**. Soviet possession of another territory,
including incorporated Mongolian territory, does not add that territory to
Japan's permitted target list.

Retain the shared-border, unit-eligibility, single-round, no-conquest and
Japanese-Soviet Non-Aggression Pact restrictions in §10.5.2. This resolution
follows Japan's attack permissions; it does not create a new list of permitted
USSR attack origins. The mechanic remains inactive in the current campaign
because USSR is excluded.

In the Discord channel Shadow10ac (member) read the list the same way on 21
October 2026, [10:38 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1562490245235216417), and left out Mongolian land that the USSR occupies,
[10:39 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1562490443567079495). No developer answered.

## RCL-010: Dadao Home Country destination for Japanese lend-lease

**Status: Adopted.** By the user, 22 October 2026; no developer has answered yet.

**The question.** The rules let Japan send lend-lease to the Dadao Government,
but they deliver lend-lease only into the receiving nation's Home Country, and
Dadao has none. Where does Japan's lend-lease to Dadao arrive, and where does
Dadao place a lend-leased base or Militia upgrade?

**What the rules say.**

1. **The gift is allowed.** RB §8.7 (p52) gives each sender's lend-lease
   conditions in a table. For Japan it lists the Dadao Government with a plain
   "Yes", while any other recipient must be at war with a Major Power. Japan p4
   and RB §15.4 (p105), under Dadao Government, say the same in words: as long as
   Japan controls Dadao, Dadao may receive lend-lease from Japan. Japan's own
   lend-lease table (Japan p3) has a single row, any nation at war with a Major
   Power, and does not name Dadao; the Dadao Government ability on the next page
   adds it.
2. **Lend-lease arrives only in the receiving nation's Home Country.** RB §12.4
   (p80): the delivery starts in the sender's Home Country and moves along a
   Supply Path to a land zone in the receiving nation's Home Country, and it
   stops in the first land zone of that Home Country which the receiver
   possesses. A lend-leased base or Militia upgrade goes to the receiver's build
   queue and is placed anywhere in the receiver's Home Country in its next Place
   Units Phase. Lend-lease that cannot be delivered waits on the build queue and
   is tried again the next Player Turn.
3. **Dadao has no Home Country.** RB p6 (Home Country) lists the Home Country of
   each nation it names; Dadao is not among them. A nation not listed has as its
   Home Country all its Originally possessed land zones except offshore ones.
   RB p7 (Originally) means since the start of the game: the nation whose roundel
   is printed in the land zone on the map. No land zone carries a Dadao roundel.
   Dadao comes into being during play, when Japan's influence roll succeeds on a
   Chinese warlord and that warlord's land zones and units become or join the
   Dadao Government (Japan p4; RB §15.4, p105). After a foreign invasion of
   China, a warlord bordering Dadao's land may also align with Dadao (RB §4.9,
   pp30-31). So Dadao originally possesses no land zone, and its Home Country is
   empty.
4. **The land zones Dadao holds belong to China's Home Country.** RB p6 gives
   the CCP and the KMT one Home Country: every land zone originally with a
   Chinese warlord, KMT, CCP, Manchukuo or Mongolian roundel, with Formosa and
   Hong Kong. Every land zone that Dadao gets from a warlord, or takes from the
   KMT or the CCP, is therefore in Chinese Home Country.

Read literally, these rules let Japan declare lend-lease to Dadao but give the
delivery no land zone to arrive in, so it would wait on Japan's build queue for
the rest of the game. Dadao's recruitment has no such gap: a recruited unit is
placed in a land zone that Dadao has possessed since the beginning of the Player
Turn, with no mention of a Home Country (RB §12.7, p82).

**Another reading the developers might give.** The Dadao ability says that the
first warlord's land zones become the Dadao Government. If Dadao took over that
warlord's roundel, it would originally possess that warlord's printed land
zones, and its Home Country would be those zones, less any offshore one, and no
others: not the land zones of warlords that join it later, nor those it takes
in battle.

**Adopted project ruling.** Japan's lend-lease to Dadao may be delivered to any
land zone that Dadao possesses within Chinese Home Country, and a delivered base
or Militia upgrade is placed in such a land zone. Everything else in RB §12.4
still applies: the delivery starts in Japan's Home Country and needs a real
Supply Path, the naval facilities it uses must be undamaged and possessed since
the beginning of the Player Turn, blockades and interdiction apply, and Japan
sends Dadao at most one lend-lease a Player Turn (RB §8.7, p52). The ruling does
not give Dadao a Home Country for any other rule. The user will report the
question to the developers; this is a user-approved campaign interpretation,
not a reported developer ruling.

**What the program does.** `lendLeasePermitted` (`src/economy_lendlease.cpp`)
allows Japan's lend-lease to Dadao while Japan controls Dadao.
`lendLeaseSupplyRoute` (`src/movement.cpp`) and `recipientHome`
(`src/economy_lendlease.cpp`) accept as the destination a land zone that Dadao
possesses in Chinese Home Country, while Dadao's own Home Country stays empty
(`src/campaign_setup.cpp`). For example, once a successful influence roll has
brought the warlord of Beiping and Hopeh over to Dadao, Japan's lend-lease to
Dadao may arrive in Beiping or Hopeh, by a Supply Path from Japan's Home
Country.

**The question for the developers.** The Dadao Government has no printed roundel
and so no Home Country. Where is lend-lease from Japan to Dadao delivered, and
where does Dadao place a lend-leased base or Militia upgrade?

Shadow10ac (member) asked in the Discord channel whether Dadao has a Home
Country, 23 November 2026, [1:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1574508853368848507), and would let it share China's, "but that
doesn't appear to be stated anywhere", [1:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1574508942531494029). No one answered.

## RCL-012: Chinese Truce combat and retreat

**Status: Developer answered.** The Warden, [23 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073), on a third party's
turn, and Global War '36 Enthusiast, [26 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1476578711062057104), on who then holds the
land zone. That Low Morale holds after automatic termination too is the user's
clarification, 22 October 2026.

**Sources:** RB §0.2 p5; §6.6 p42; §10.3 p62; §10.10.1 p73; §15.7 p107;
city/tundra limits, pp12-13.

**Resolved rules:**

- On CCP's or KMT's turn, the active faction attacks and the other defends,
  regardless of land possession.
- **Developer clarification:** when a third party triggers evolution, the
  possessor of the shared land defends and the other Chinese faction attacks.
- Eligible attacking minor-KMT regular Infantry and Cavalry in shared zones
  are eliminated on their attack rolls of 10+. This applies after both voluntary
  and automatic termination. There is no additional preliminary roll.
  Defending KMT does not suffer Low Morale; Major-Power KMT is exempt.

**Who holds the land zone afterwards:** a faction that still has land units
there, at once, a victorious defender too. Morten agreed, and v4.4 adds to the
end of the Chinese Truce: "If a faction has one or more surviving land units,
that faction captures the land zone and takes Possession" (Global War '36
Enthusiast, 26 February 2026, [7:56 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1476578711062057104)). As written, only an Attacker takes it
(RB 10.10 p73). Players apply the sentence also when the faction that broke the
truce had moved its units out first (The Veteran, member, 22 June 2026,
[8:51 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1518795603033854054)).

**Evidence:** Jambaaro (member) asked who holds the land zone, 26 February 2026,
[12:32 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1476466818888630385); Global War '36 Enthusiast first said the possessor, [7:06 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1476565997845745715), then "It
should change possession", [7:12 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1476567657061945396). PsychedelicMojo (member), 22 June, [2:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1518702751113150535):
the faction that broke the truce attacks, and Low Morale applies. The Warden, on
a third party's turn: 22 October, [8:19 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1562998835955900518), "I believe the Defender is then who
owns the territory", but "that's not clearly defined", [8:19 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1562998906265141353); 23 October,
[12:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073), the same. What the attacking faction's Militia do is in [RCL-046](#rcl-046-militia-of-the-faction-that-attacks-when-the-chinese-truce-ends).

**What the program does:** the roles and the Low Morale rule above. It does not
play the amendment: when the defender wins, or when only the other faction's
units stand there, the land zone stays with its possessor (`finishBattle`,
`src/land_combat.cpp`).

## RCL-013: Applying attrition restrictions to artillery city bombing

**Status: Fix in v4.4.** Global War '36 Enthusiast, [19 September 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1550875145378205918). The user
had adopted the same rule before that answer was known here, 22 October 2026.

**Sources:** RB §10.5.3 p65; §10.6.2 pp66-67; §13.1.3 p86.

**Already explicit:** attrition attacks require adjacency since the start of the
Player Turn, last one combat round, allow no defending return fire, ignore terrain
modifiers, and prohibit movement that turn. Their attack value is 2, reduced by
fortifications. Ordinary attrition needs no clarification.

**Clarified rule:** Advanced Artillery's city bombardment uses the same
starting-adjacency and no-movement conditions as attrition: remain in the
original zone and fire at a city adjacent since the Player Turn began. City
bombardment still deals 1D6 strategic damage under §10.6.2 and §13.1.3; it does
not use the attrition hit-at-2 roll against units. v4.4 adds these conditions to
§10.6.2; v4.3 does not print them.

**Evidence:** Jambaaro (member) asked, 19 September 2026, [4:12 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1550796757028311092); The Veteran
(member) answered yes, [7:20 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1550844073160478721). Global War '36 Enthusiast, [9:24 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1550875145378205918), gave the
text for v4.4: "Advanced Artillery can conduct strategic bombing of cities
located in land zones they have been adjacent to since the beginning of the
Player Turn", in a combat of its own, without terrain modifiers or return fire.

## RCL-014: Third-party combat after damaged-port evacuation

**Status: Developer answered.** The Warden, [23 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073); supplied by the
user the same day.

**Sources:** RB §0.2 p5; §11.5 p78.

**Clarified rule:** when damaged-port evacuation forces combat, the evacuating
fleet defends and the enemy fleet already at sea attacks, including during a
third nation's turn. This replaces the earlier provisional ruling.

The developer's example is German bombing that forces Commonwealth ships to
fight Italian ships outside the port. Applying the same roles to KMT evacuation
into CCP ships during Japan's turn extends that principle to three alliances;
that exact example was not in the developer's message.

**Evidence:** The Warden: 7 February 2026, [9:33 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469898970993135799), "if France bombs a port with
Italian ships in it and UK has units blockading, the Italians have to fight the
UK ships on the French turn"; 23 October, [12:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1563250497199276073), the example above, where the
Commonwealth ships are "still the defender because its not their turn, making
the Italians the attacker".

## RCL-015: Neutral relocation with no Friendly destination

**Status: Adopted.** By the user, for now, 23 October 2026; no developer has answered
yet.

**The question.** When an attacker takes a land zone, units in it that did not
take part in the battle are moved to the nearest Friendly-possessed land zone
(RB §0.3, p8). What happens to them when no such land zone exists anywhere?

**How the case comes about.** Units of two nations share a land zone only when
the two are Aligned, or when the CCP and the KMT have signed the Chinese Truce
(RB §0.3, p8). On this campaign's map only the Truce brings it about: until it
becomes a Major Power the CCP aligns with no one (CCP p1), and the program
merges a minor power that aligns with another nation into that nation
(`incorporateNation` in `src/politics.cpp`), so no other two nations share a
land zone. The case needs every step below.

1. **A foreign Major Power declares war on China, and the CCP and the KMT sign
   the Chinese Truce** (RB §6.6, p42). Under the Truce each may move freely in
   the other's land zones, so CCP units may stand in KMT land.
2. **The CCP loses all its own land but keeps units** in KMT land. The CCP
   never surrenders (CCP p1), so it stays in the game with units and no land.
3. **A nation at war with the KMT but not with the CCP attacks the KMT land
   zone where those CCP units stand.** Dadao can be that nation: its attacks on
   Chinese land are not a declaration of war on all of China (RB §4.9, p30;
   RB §15.4, p105), so if the KMT has attacked Dadao and the CCP has not, Dadao
   is at war with the KMT alone. Mongolia can be another: an attack of its own
   on Chinese land puts it at war only with the Chinese nations outside the
   Comintern, its alliance and the CCP's ([RCL-022](#rcl-022-an-attack-on-land-that-was-chinese-at-the-start)). The CCP units sit out the
   battle unless the CCP or the attacker declares war (RB §0.3), and neither can
   then. Against Dadao, Japan may not put Dadao into a war it is not already in
   (RB §4.5, p27), and the CCP declares war on a Minor Power only by moving land
   units to attack it (RB §5.1, p35), which it cannot do in another nation's
   turn. Against Mongolia, no nation may declare war on a member of its own
   alliance (RB §5.1).

   In this campaign the attacker cannot be a Major Power. Japan is the only one
   while the Truce lasts, since a Chinese faction that becomes one ends the
   Truce (RB §6.6), and the program offers the Truce only after Japan has
   attacked a land zone Originally possessed by the CCP, the KMT or a warlord,
   which RB §4.9 (p30) counts as a declaration of war on all of China, the CCP
   included (`recordLandAttack` in `src/politics.cpp`,
   `beginCombatPoliticalResolution` in `src/politics_warlords.cpp`). CCP units
   in a KMT land zone that Japan attacks therefore defend with the KMT's units
   and are eliminated with them if Japan takes the zone. The campaign has no
   USSR: the Comintern plays Mongolia alone (`china_minor_setup.json`).

   In the full game the USSR can be the nation of this step, and the outcome
   could then differ. A Major Power of the Comintern, the CCP's alliance, it
   goes to war with the KMT but not with the CCP when it attacks KMT land
   ([RCL-022](#rcl-022-an-attack-on-land-that-was-chinese-at-the-start)), and neither it nor the CCP may declare war on the other
   (RB §5.1). A Major Power that conquers a land zone of Chinese Home Country
   it did not Originally possess must at once keep the zone or give it to a
   Chinese faction (RB §10.10.1, p73). The USSR may give it to the CCP if its
   conquering units can move to a Friendly land zone or naval transport in the
   following Noncombat Movement Phase, since the two are not Aligned (CCP p1).
   Given to the CCP, the zone is Friendly-possessed land for the CCP units
   standing in it, and they would need to move nowhere, if the gift comes
   before the move that RB §0.3 orders. The rules do not say which comes
   first.
4. **The attacker takes the zone.** The units that sat out must move to the
   nearest Friendly-possessed land zone, regardless of distance (RB §0.3). A
   land zone is Friendly to a nation that possesses it or is Aligned with its
   possessor (RB p6); the program counts KMT land as Friendly to the CCP while
   the Truce lasts, since the two move and defend together as if Aligned
   (RB §6.6).
5. **No Friendly land is left.** If the zone was the KMT's last, the KMT
   surrenders, as it does when it possesses no land zone (KMT p1). The CCP
   possesses none either, and no nation is Aligned with it. Mongolia's land
   does not count: Mongolia shares the Comintern with the CCP, but members of
   one Alliance are not Aligned by that alone (RB p5; RB p6 gives London, not
   Friendly to the USA until the two are Aligned), Mongolia Aligns only with
   the USSR (RB §4.7, p29), and the CCP Aligns with no one until it becomes a
   Major Power (CCP p1), which ends the Truce (RB §6.6). The program agrees
   (`politicallyFriendly` in `src/politics.cpp`). RB §0.3 names no other
   destination and no other outcome, and the CCP cannot surrender.

**Adopted ruling.** Units that RB §0.3 must relocate are eliminated, with any
units they carry, only when no Friendly-possessed land zone exists. Otherwise
the printed rule applies: they move to the nearest Friendly-possessed land zone,
and their owner chooses among equally near ones. The elimination is a
provisional project interpretation, not a developer-confirmed rule.

**What the program does.** `captureLand` (`src/politics.cpp`) sends the units
that sat out to `queueNeutralRelocation`, which looks for the nearest Friendly
land zones (`nearestFriendlyLand`). It moves a unit at once when one land zone
is nearest, lets the owner choose with `politics_relocate_neutral` when several
are, and with none eliminates the unit and its cargo and records the
elimination under RCL-015 (`destroyUnrelocatableNeutralUnit`). When a
conquest also gives a Major Power the choice of RB §10.10.1, `captureLand`
moves or eliminates these units before the Major Power answers it; in this
campaign only Japan has that choice, and its conquests leave no unit that sat
out. The test
`neutralRelocationWithoutFriendlyLandUsesAdoptedElimination`
(`tests/politics_warlords_tests.cpp`) plays the case above: under the Truce,
with the CCP's land in Japan's hands, Dadao takes the KMT's last land zone, in
which three CCP units stand, one of them an air transport carrying a fourth, and
all four are eliminated. In the 240 random games of 14 November neither the Truce
nor a relocation came up ([record](../../docs/archive/records/move_census_2026_11_14.md)).

**The question for the developers.** After a conquest, RB §0.3 moves units that
did not take part to the nearest Friendly-possessed land zone. When none exists,
as for CCP units in the KMT's last land zone, taken by Dadao while the CCP is
not at war with Dadao, what happens to those units? And when the conqueror is a
Major Power that may give the zone to a Chinese faction under RB §10.10.1, as
the USSR may give the KMT's last land zone to the CCP, does that choice come
before the move, so that CCP units in a zone given to the CCP stay where they
are?

## RCL-016: KMT Low Morale with no legal retreat

**Status: Developer answered.** Reported by the user, 21 November 2026, who had
adopted the same ruling on 2 November 2026.

**Sources:** RB §15.7 p107 and KMT reference sheet p3 (Low Morale); §10.3 p62
and §10.8.3 p71 (no retreat from an amphibious assault); §§1.7.5 and 1.7.7
pp12-13 (city and tundra/ice round limits); §6.6 p42; the user's report of the
developers' clarification, 21 November 2026.

**Problem:** an attacking minor-KMT regular Infantry or Cavalry unit that rolls
10+ must retreat to the zone it attacked from. A unit that landed in an
amphibious assault attacked from a sea zone, and land units cannot retreat from
an amphibious assault. The Low Morale text does not say what happens when that
retreat is impossible.

**Clarified rule:** the unit is eliminated. The rest of Low Morale is
unchanged: a unit that can retreat to the zone it attacked from still does so,
it still cannot be taken as a casualty, and Major-Power KMT remains exempt.
When the user adopted the ruling on 2 November 2026, it followed the city and
tundra/ice rules, which eliminate attackers that must retreat but cannot, and
matched the 10+ elimination under the Chinese Truce ([RCL-012](#rcl-012-chinese-truce-combat-and-retreat)).

**Evidence:** the user's report. In the channel, 2 November 2026: MadManDan
(Commander), [4:26 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566941630454436031), "It dies"; Silk (Tournament Moderator), [5:18 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566954695724114086), "win that
fight in 1 round or die"; The Warden answered only with a moving picture of
someone walking into the sea, [5:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566956156881211402), and the words "retreating KMT", [5:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566956190867529901).

## RCL-017: A patrol plane's second chance against ships it let pass

**Status: Adopted.** By the user, 4 November 2026; found in random-play seed 9487
on 2 November. The user first adopted one decision per turn and reversed it
later that day, after weighing §0.3.

**Sources:** RB §0.3 p9 (zone sharing); §9.3.1 pp55-56; §9.4 p57; §9.4.2 p58;
§10.4 p63; §10.8.1 p70.

**Question:** surface ships with no attacking aircraft enter a sea zone where an
enemy aircraft is on Maritime Air Patrol. The plane may fight them or let them
pass, and it lets them pass. Later in the same Combat Movement, may those ships
still offer the plane a battle, which it may then accept with scrambled support?

**Readings:**

- **One decision per turn (adopted first, then reversed):** the refusal
  settles combat with those ships for the turn. Ships without aircraft that can
  attack cannot force combat on a patrol plane (§§9.3.1 and 9.4), and §§9.4.2
  and 10.8.1 treat an aircraft on MAP "which declined combat" as out of the
  fight.
- **Two chances (adopted):** §0.3 lists a patrol plane's refusal among the ways
  units at war come to share a sea zone, and such units take no part in combat
  until one power makes a new combat move against the others there. The ships
  may make one; the plane, attacked again, may again decline or accept, and if
  it accepts its side may scramble units under §10.4. The engine allowed this
  second battle before the first ruling.

**Example:** in seed 9487 a captured KMT transport entered P16, where a Japanese
tactical bomber on patrol let it pass. Random play then engaged the bomber;
Japan accepted and scrambled a destroyer from Honshu's port, both missed, and
the transport retreated to P15.

**Adopted ruling (revised):** two chances.

- A patrol plane that lets ships pass shares its sea zone with them (§0.3). It
  takes no part in their screening battle there or the battle where their route
  ends, and it does not count against their screening (§9.4.2) or their
  amphibious assault (§10.8.1).
- The ships may still attack it in Combat Movement, a new combat move (§0.3).
  The battle is fought in the Combat Phase, where the plane chooses again by
  the patrol rule ([RCL-020](#rcl-020-a-patrol-plane-attacked-in-its-own-sea-zone)): it may stay out unless the Attacker has aircraft
  with an attack value present, and it chooses before any scramble.
- If it stays out, it has declined combat again. If it fights, it is no longer
  an aircraft on MAP which declined combat: if it survives, it stops an
  amphibious assault from its sea zone, which is then called off ([RCL-018](#rcl-018-an-amphibious-assault-whose-sea-zone-is-not-cleared)).
- Ships it has not let pass, such as ships that started the turn beside it,
  may engage it as before, and ships entering its zone later get a fresh choice.

In seed 9487 the second battle at P16 can therefore happen, with the bomber now
choosing before the Honshu destroyer may scramble.

**Authority:** the user in chat on 4 November 2026, first for one decision per
turn ("Refusal settles it"), then, after the conflict with §0.3 was raised:
"RCL 017 is wrong, it can accept later after it passed".

## RCL-018: An amphibious assault whose sea zone is not cleared

**Status: Adopted.** By the user, 3 November 2026; found in self-play on the night
of 2 November (seed 4238465544019468396).

**Sources:** RB §10.8.1 p70 (naval combat by the screening force); §10.4 p63
(scrambling); §10.8.3 pp70-71.

**Problem:** all Enemy Surface Ships and aircraft (except aircraft on MAP that
declined combat) in the sea zone an amphibious assault starts from must first be
eliminated, and defending players may scramble units into that sea zone. The
rules do not say what happens when they are not eliminated, for example when
the screening force retreats or ships scrambled into the sea zone survive.

**Adopted ruling:** the amphibious assault is called off. Its land units stay
aboard their transports for the rest of the turn. A transport that retreats
takes its cargo out of the assault, which still goes ahead with any cargo whose
transports remain in the cleared sea zone.

**Example:** a captured KMT transport carrying one Infantry sailed from P41 into
P32, where only Japanese submarines were, and declared an assault on Formosa.
In the naval battle in P32 Japan scrambled a light carrier and a destroyer from
Formosa's port, and the transport retreated to P41. Before this ruling the
engine could neither start nor drop the assault, and KMT had no legal move.

## RCL-019: One railroad per border, damaged and repaired by side

**Status: Developer answered.** Global War '36 Enthusiast, [21 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441386670158254080), on
damage by side; that a border has one railroad is the user's ruling, 3 and 4
November 2026. For borders whose two sides differ in terrain, [RCL-076](#rcl-076-the-terrain-of-a-bombed-railroad) says which
terrain sets each side's maximum.

**Sources:** RB §13.2.8 pp98-99 (railroads: placement, price, maximum damage,
repair cost); §10.6.2 p67 (strategic bombing of railroads); §1.6 p10.

**Problem:** a railroad is placed on a land-zone border and takes at most 1
damage in normal terrain or 2 in desert, jungle, marsh, mountain or tundra,
repaired at 1 IPP per point. The rules do not say whether a second railroad may
be built on a border that already has one; §10.6.2's "all railroads on that
border" suggests several are possible. Nor do they say whether the maximum
damage applies to each side of the border, or who repairs a damaged side.

**Clarified rule:**

- A border has at most one railroad. Building a railroad is not offered on a
  border that already has one, damaged or not, or that has one under
  construction. A railroad is therefore named by the two land zones it connects.
- Each side of the border holds its own damage, up to the border terrain's
  maximum. A railroad with damage on either side cannot be used.
- The nation possessing the zone on a damaged side may repair that side, at
  1 IPP per point.

**Why one railroad per border changes no outcome:** a second railroad on a
border would give nothing that the first, repaired, does not. Bombing damages
every railroad on the border together (§10.6.2), so a second one gives no
protection, and repairing both sides at their maximum damage costs exactly the
building price: 2 IPP in normal terrain, 4 in difficult terrain. The one
difference is who pays: when the damaged side belongs to a friendly nation,
repairing it is that nation's decision and cost, while a new railroad would be
paid for by its builder. Building toward another nation needs that nation's
permission anyway.

The user's statement of 3 November gave the normal-terrain numbers: two damage,
one on each side. On 4 November the user confirmed the difficult-terrain case:
such a border takes up to 2 damage on each side.

**Example:** the railroad between Manchuria Northern and Manchuria Western is
`rail_land_manchuria_northern__land_manchuria_western`. In random-play seed 7004
it has 1 damage on the Manchuria Northern side, and Japan, possessing Manchuria
Northern, repairs that side for 1 IPP.

**Evidence:** The Veteran (member) asked whether a repair needs both sides, 19
and 20 November 2025, [8:43 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440895424272666664) and [8:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1441256138518822922). The Warden first said both, or the
other side's permission, [9:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440909931636064257). Global War '36 Enthusiast, 21 November,
[5:16 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1441386670158254080), answered with a video on repair costs, which The Veteran summed up,
[10:18 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1441462894435766343): "damage is actually specific to the side / territory bombed". Jambaaro
(member), 3 November 2026, [4:03 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1567298221649428512): a nation "can only repair his side of the
railroad". On one railroad per border Shadow10ac (member), 13 September 2026,
[6:19 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1548835616710594571): "there is technically only a single rail connection that connects the
entire border".

## RCL-020: A patrol plane attacked in its own sea zone

**Status: Adopted.** By the user, 4 November 2026.

**Sources:** RB §0.3 p9 (zone sharing); §9.3.1 pp55-56; §9.4 p57; §9.4.2 p58;
§10.1 p61; §10.4 p63 (scrambling); §10.7 p69 (naval combat sequence).

**Question:** ships already in a patrol plane's sea zone, such as ships that
started the turn there or survived its single round as they entered, may
attack it: the attack is declared in Combat Movement (§0.3) and fought in the
Combat Phase. The rulebook describes the plane's choice to fight only for ships
entering its zone. In this battle, does the plane choose as a patrol plane or
as an aircraft on a carrier (§10.7, step 2), and before or after its side
scrambles units into the battle (§10.4)?

**The engine before this ruling** gave the plane the carrier choice, after the
scrambles. Ships in port could scramble in, the plane could then stay out, and
a plane that stayed out was destroyed when its side lost, as a lone plane
always did. It offered that choice even against aircraft that could attack it.

**Adopted ruling:**

- The plane chooses by the patrol rule (§§9.3.1 and 9.4), not the carrier rule.
  It may stay out unless the Attacker has aircraft with an attack value
  present, and staying out costs it nothing: it stays in its sea zone, on
  patrol. Aircraft on carriers keep the choice of §10.7, step 2.
- It chooses before any scramble. If it stays out and no other unit of its side
  defends, there is no battle and nothing to scramble into, since §10.4 sends
  units into combat where their side has a defending unit. If other units
  defend, the battle goes on without the plane, and units may scramble to join
  them.
- A plane that stays out has declined combat again: it does not count against
  those ships' screening (§9.4.2) or their amphibious assault (§10.8.1).
- Nothing scrambles into the single round a patrol plane fights against
  entering units during Combat Movement, where other units may not take part
  except paired destroyers (§9.3.1). The engine already worked this way.
- A plane that fought that single round may fight the same ships again in the
  Combat Phase, since §10.1 exempts single rounds at sea from its one-battle
  limit, and it chooses again by the same rule.

**Authority:** the user in chat on 4 November 2026: "of course we need to fix
the MAP and the aircraft on a carrier difference, they are not the same", and
for the order, "the MAP plane can choose to fight again, or not. Only then the
ships can scramble into this [sea zone] because this is combat phase."

**In the channel** no developer answered. Shadow10ac (member), 4 November 2026,
had the plane choose first and others scramble only if it fights, [1:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1567621470094364673) and
[1:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1567621472329932991), also after its single round against entering units, [2:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1567629527796949144). MadManDan
(Commander), 6 November, [12:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1568330011088261225), recalled that a plane that fought that round
is done for the turn.

**Related fix, from the rulebook alone:** when ships enter a patrol plane's sea
zone, the plane may let them pass only if the Attacker has no aircraft with an
attack value present (§9.4). The engine had offered the choice regardless.

**Example:** a KMT fighter patrols P14, where a Japanese destroyer has been since
before Japan's turn, and a KMT destroyer is in port at Shantung. Japan's
destroyer attacks the fighter. Before this ruling, KMT was first asked whether
to scramble the Shantung destroyer, and the fighter, if it stayed out, was
destroyed when Japan won. Now the fighter is asked first. If it stays out, there
is no battle and nothing is lost; if it fights, the Shantung destroyer may
scramble to join it.

## RCL-022: An attack on land that was Chinese at the start

**Status: Developer answered.** Reported by the user, 22 November 2026. It replaces the reading the user had adopted for now on 19 November
2026, under which no nation could make an attack that put it at war with its
own alliance, so Mongolia never could.

**Sources:** RB glossary p7 (originally); §4.3 p26 (alliances); §4.5 p27
(controlled minor powers); §4.7 p29 (Mongolia); §4.9 p30 (an attack on China);
§5.1 p35 (declarations of war); §14.3 p101 (entering Chinese land); §15.4 p105
(the Dadao Government); the user's report of the developers' clarification, 22
November 2026.

**Question:** §4.9 makes an attack by a foreign nation on a land zone that was
originally a warlord's, the CCP's or the KMT's a declaration of war on all of
China. Two questions follow, written up as Q-001 and Q-002 in the project's
list of questions.

- Does the zone's printed owner decide, when a nation outside China, such as
  Japan, now holds the zone?
- May an attacker make that attack if it may not go to war with every Chinese
  nation? §4.5 forbids a controlled minor power to declare war or take any
  action that puts it at war with a nation it is not at war with yet, and
  §5.1 lets nobody declare war inside its own alliance. Mongolia, a controlled
  minor power of the Comintern, shares its alliance with the CCP (§4.3), and in
  the full game so does the USSR; the KMT is in the Allies.

**The case.** Before 19 November the engine let Mongolia attack such a zone
whenever the nation holding it was already at war with Mongolia, or nobody held
it, and the attack then put Mongolia at war with the CCP, the KMT and every
warlord that had not joined a side. In 70 of 480 random games Mongolia came to
be at war with the CCP this way: once the KMT or Japan had attacked Mongolia, a
Mongolian unit attacked a zone that had been a warlord's and that the KMT (45
games) or Japan (25 games) held
([record](../../docs/archive/records/answer_census_2026_11_15.md#mongolia-as-the-invader-of-china)).

**Ruling:**

- The printed owner decides: an attack by a nation that is not Chinese on a
  land zone that was originally a warlord's, the CCP's or the KMT's is an
  invasion of China whoever holds the zone now, or if nobody does. A zone the
  Dadao Government holds is the one exception (§4.9, §15.4).
- The invasion puts the attacker at war with every Chinese nation outside its
  own alliance: the KMT, the CCP and every warlord that has not joined a side,
  except a nation of the attacker's alliance. So Mongolia's invasion puts it at
  war with the KMT and those warlords, never with the CCP; in the full game, a
  nation of the Allies that invades China is put at war with the CCP and those
  warlords, never with the KMT.
- Any nation that is not Chinese may make the attack, Mongolia too, although
  the wars it starts are wars that §4.5 would not let Mongolia start otherwise.
- Read here, not stated by the developers: Mongolia still attacks only a zone
  whose holder it is already at war with, or one that nobody holds (§4.5). The
  developers' answer is about the wars the attack starts with the rest of
  China, not about which zones Mongolia may attack.

**Authority:** the user in chat on 22 November 2026: "I got developer
confirmation that Mongolia can attack any land originally chinese and the rule
will be it making mongolia at war with all of chinese except the ones in its
own alliance, same for the other side if allies want to take chiense land and
it will not put it at war with kmt".

**The channel shows no such answer.** A week earlier, on 15 November 2026,
Global War '36 Enthusiast took v4.3 to keep Mongolia out of China, [11:48 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1571582644146274375) and
[12:19 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1571590438870192340), and did not think a change worth making, [12:18 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1571590228907528202): "First, it's going
to be super rare", and "I don't make the final ruling". Shadow10ac (member) held
that an invasion brings no war with a member of the invader's own Alliance,
[11:00 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1571570688492437537), and asked for a clause in RB 4.9 that says so, [11:38 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1571580154457755659).

**Examples:** the KMT has attacked Mongolia and holds Tsinghai, which was the
Ma Clique's. A Mongolian cavalry in Central Mongolia may attack Tsinghai, and
Mongolia is then at war with the KMT and every warlord that has not joined a
side, never with the CCP. Japan holds Suiyuan, which was Mengjiang's, and is at
war with Mongolia; the cavalry may attack Suiyuan, which is an invasion of
China too. While the Ma Clique holds Tsinghai and Mongolia is not at war with
it, the cavalry may not attack Tsinghai; after Mongolia's invasion of China it
may.

## RCL-023: A land battle that no unit can end

**Status: Adopted.** By the user, 22 November 2026. It answers Q-014 of the
project's list of questions, raised on 21 November 2026 after a training game
failed on such a battle.

**Sources:** RB §1.7.5 p12 and §1.7.7 p13 (tundra or ice and city round
limits); §10.3 p62 (retreating from combat); §10.5 p64, steps 9 and 10 (the
attacker may retreat if possible; the rounds repeat until the battle is over);
§10.8.3 p71 (no retreat from an amphibious assault); [RCL-016](#rcl-016-kmt-low-morale-with-no-legal-retreat).

**Question:** how does a land battle end when the attacker's remaining units
can neither fire nor retreat, and the defender's units cannot fire either?
§10.5 repeats the combat rounds "until the battle is over" (p64, step 10).
Aircraft and land units that attacked from neighbouring land zones may retreat,
while units that came from the sea or by air drop must stay (§10.3 p62) and
"must continue the attack until combat is resolved" (§10.8.3 p71). Only a city
battle, after three rounds, and a tundra or ice battle, after one, have a
printed end for units that must retreat and cannot: they are eliminated (§1.7.7
p13, §1.7.5 p12).

**The case.** On 20 November 2026 Japan attacked the KMT in Manchuria-Rehe, a
zone of normal terrain with no city, with a Self-propelled Artillery that came
overland from Korea and an Anti-aircraft Artillery landed from sea zone P14;
the KMT defended with one Anti-aircraft Artillery. Japan retreated after the
first round: the Self-propelled Artillery went back to Korea, and the
Anti-aircraft Artillery, having come from the sea, had to stay. Neither
Anti-aircraft Artillery fires at land units, so no unit could roll a die again,
and the engine stopped the game
([record](../../docs/archive/records/land_battle_without_end_2026_11_20.md)).

**Ruling:**

- When no unit of either side could roll a die in the next combat round, the
  battle could never end by fighting, and the attacker retreats: retreating is
  its only action. Its units that may retreat go back as in any retreat, each
  to a zone it may retreat to (§10.3 p62). Its units with nowhere to go are
  eliminated: those that came from the sea or by air drop, and land units with
  no Friendly zone to go back to. The defender keeps the zone.
- The same holds when the attacker retreats by choice and leaves behind units
  that came from the sea or by air drop: if no unit of either side could roll a
  die in the next round, those units are eliminated at once.
- Read here, not stated by the user: every other battle keeps the printed
  rules. Units that came from the sea or by air drop stay and fight on after a
  retreat whenever some unit of either side can still roll, and the attacker
  may fight another round instead of retreating.

**Authority:** the user in chat on 22 November 2026: "Let's say the player is
allowed to retreat as an action and if the unit has nowhere to go that unit
dies."

**Examples:** in the case above, Japan's retreat takes the Self-propelled
Artillery back to Korea and eliminates the Anti-aircraft Artillery, and the KMT
keeps Manchuria-Rehe. Had Japan attacked with the Anti-aircraft Artillery
alone, overland from Korea, the first round would roll no die, and Japan's only
action would be to retreat it to Korea. Had it landed from the sea, it would be
eliminated after the first round.

## RCL-024: Two attacks on one land zone by a controlled Minor Power and its controller

**Status: Developer answered.** Global War '36 Enthusiast, [11 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1459837998450475040), on
Germany and Vichy. The user chose the same rule for Japan and Dadao on 24
November 2026, answering Q-019 of the project's list of questions, raised the
day before after a training game failed when both had attacked one land zone.

**Sources:** RB §7.1 p43 (controlled Minor Powers share the Player Turns of
their Controlling Major Power, and "They may not attack together"); §0.3 p8
(nations may not share land zones until they are Aligned); §5.1 p35 (no
declaration of war on a member of one's own Alliance); §10.1 p61 (the attacker
orders the declared combats; a unit takes part in one battle a Player Turn,
with four exceptions, blitzing among them); §10.5.1 p64 (blitz); §10.5.3 p65
(attrition attacks); §10.10 p73 (constituents of the British Commonwealth may
together conquer a land zone); §10.10.1 p73 (liberated land returns to its
original owner); §15.4 p105 and Japan p1 (Dadao is a Minor Power that Japan
controls); USA p5 (Operation Overlord).

**Question:** may a controlled Minor Power and its Controlling Major Power each
attack the same land zone in their shared Player Turn, in battles of their own?
In this scenario the pair is Dadao and Japan. §7.1 forbids them to "attack
together" but does not say whether two separate attacks on one zone count as
attacking together.
Where the rules let two nations attack together, they mean units of both
against one land zone: Operation Overlord lets USA and British Commonwealth
units "together amphibiously attack" a land zone (USA p5), and constituents of
the British Commonwealth may "together conquer a land zone" (§10.10 p73).

**The case.** In game 5967 of the training run under the land-weighted score,
in game round 4 on 23 November 2026, Japan declared an assault on
Manchuria-Rehe, which the KMT held and which was Japan's at the start, from sea
zone P14, and Dadao attacked Rehe overland from Suiyuan. In a line of play that
the search imagined, Dadao's battle was fought first and won; Rehe went back to
Japan (§10.10.1), and Japan's landing then made a battle of Japan against
Japan, which stopped the game. Played again from the same game round in
other orders, with the dice chosen, the two attacks left Japanese and Dadao
units together in one zone, which §0.3 forbids, or let the second battle take
the zone from the nation that won the first, a member of the same Alliance
(§5.1)
([record](../../docs/archive/records/japan_dadao_one_zone_2026_11_23.md)).

**Ruling:**

- Of the nations that share a Player Turn, only the first to attack a land
  zone may attack it in that turn. The other may not attack it in any way:
  not overland or across a strait, not from the sea, not by air drop, not with
  aircraft, not by blitzing and not by an attrition attack. The first may add
  attacks of its own, which join its battle there as the rules provide.
- An aircraft supports only a battle of its own nation, so neither nation's
  aircraft joins a battle of the other.
- The zone is open to both again in their next Player Turn.
- Read here, not stated by the user: an attack counts from the moment it is
  made or declared, even if the battle is then lost or the assault is called
  off ([RCL-018](#rcl-018-an-amphibious-assault-whose-sea-zone-is-not-cleared)). Strategic bombing of a zone's facilities, cities or railroads
  and rocket attacks on them are not attacks on the zone: they target no unit
  and take nothing, and §10.1 p61 tells "an attack on" a land zone apart from
  "strategic bombing of" a facility.

**Authority:** the user in chat on 24 November 2026: "Go with A for Q19",
choice A of Q-019, one attacker for each zone.

**Evidence:** Davvyk Lysander (member) asked about German and Vichy ships
against one fleet, 10 January 2026, [5:15 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1459687013610426549). Global War '36 Enthusiast: [7:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1459714742133198973),
"I think the German player has to decide"; 11 January, [3:15 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1459837998450475040), a land zone may
be attacked "either ... with German units from Paris or with Vichy units from
Southern France, not both", "whether that be a land zone or a sea zone";
[7:54 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1459908243718541504), Germany may bomb a facility in a land zone that Vichy attacks, "Those
are 2 separate attacks", which is the exception above. For declaring war on
China, bombing does count as an attack on the land zone ([RCL-040](#rcl-040-strategic-bombing-of-chinese-land)). Captain
Napalm (member), [2:09 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1460002775420113050): "I don't think the rules are clear." Memelord
(member), 20 April, [4:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1495902958079185006), on two separate combats: "I had that conversation
with Morten long ago. That isn't allowed."

**Not settled:** whether one nation may fight the screening battle and the
other's units then land from the same sea zone (Memelord, 19 April 2026,
[7:26 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1495581445580656831); The Veteran, member, 20 April, [4:18 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1495896441506500638); MadManDan, Commander, [4:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1495902928463069295):
it "may be another rule gap").

**Examples:** in the case above, once Japan has declared its assault on
Manchuria-Rehe, Dadao may not attack Rehe that turn; had Dadao attacked first,
Japan could have made no attack on Rehe, but could still have attacked
Shantung from the same sea zone. If Dadao attacks Hopeh and loses, Japan's
armour may not blitz into Hopeh later in that Combat Phase.

## RCL-025: The USA's 2D12 when Japan attacks an Originally neutral nation

**Status: Fix in v4.4.** Global War '36 Enthusiast, [15 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427997602686828597), with
Morten's agreement. v4.3 as written differs.

**Sources:** USA p2 (Peacetime Income Increases and the example under it); RB
glossary p7 (Originally).

**Question:** USA p2 raises the USA's income by "+2D12 (each time)" when "Japan
attacks an Originally neutral nation". Is each land zone Japan attacks, or each
turn in which it attacks the same nation, another time?

**Already printed:** the example under the table has Japan attack Borneo and
Sumatra in one turn, after the Netherlands East Indies have aligned with Great
Britain, and gives the USA 2D12 once. So alignment does not end a nation's
original neutrality, and two land zones attacked in one turn count once. The
developer's total of 7D12 for a war on the Commonwealth that takes in the East
Indies is the +5D12 of the row for Japan's declaration of war on the British
Commonwealth and this 2D12.

**Clarified rule:** the 2D12 is charged once for each Originally neutral nation
that Japan attacks, for all its land zones, in whichever turns they are
attacked. The words "(each time)" change to "(each nation)". As written,
attacking the same nation again in a later turn costs another 2D12.

**Evidence:** michae1jay (member) saw the new row, 11 September 2025, [11:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1415918443651137588).
Global War '36 Enthusiast, 12 September: [6:53 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416028906859003914), of the Netherlands East Indies
(DEI), Japan "cannot avoid the 2D12 income increase for DEI by having Germany
align DEI to the Commonwealth"; [7:06 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416032212771541072), "The total will be 7D12"; [7:28 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416037863660851302), "We
only want to charge 2D12 for all the land zones". MadManDan (Commander) asked
about the East Indies attacked over two turns, 14 October, [4:15 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427766889764884611); the
developer read the printed words as 2D12 twice, [4:54 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427776510072324338), and after asking Morten
changed them, 15 October, [7:32 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1427997602686828597). The Warden, 1 April 2026, [8:17 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489071287623225374), when
NinjaEskimo012 (member) held that an Aligned nation no longer exists, [8:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489069563726270595):
the East Indies are "still an originally neutral nation".

The campaign has no USA; nothing in the program depends on this rule.

## RCL-026: Naval supply of the Commonwealth constituents

**Status: Developer answered.** Global War '36 Enthusiast, [12 September](https://discord.com/channels/876158750870863964/1409991574292795392/1416045640831602751) and
[13 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1416427553677115493).

**Sources:** RB glossary pp5-7 (British Commonwealth; Home Country, which gives
Great Britain, FEC and ANZAC one each; Naval Supply; Supply Path, traced "from
your Home Country"); RB 1.11 p16; RB 7.1 p43; RB 10.10 p73.

**Question:** the constituents of the British Commonwealth "move/attack/defend
together as if one nation" (RB 7.1 p43), but each has its own Home Country
(RB p6). Do FEC and ANZAC ships trace naval supply from their own Home Country,
or from any of the three?

**Clarified rule:** each from its own: Great Britain's ships from Great Britain's
Home Country, FEC's from FEC's and ANZAC's from ANZAC's. An FEC path may still
be refreshed at British Naval Facilities on the way. Ships of two constituents
in one sea zone can therefore differ. In the developer's example, an Italian
submarine in sea zone I4 interdicts the FEC path to the sea zone of Lower Egypt's
major dockyard but not the British path, so FEC ships there are out of naval
supply and British ships are not; the FEC ships still get the dockyard's +1
movement, the dockyard being in British supply.

**Already printed:** who takes a land zone the Commonwealth captures, which the
developer also answered (12 September 2025, [7:58 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416045242737492080)): FEC units alone take it
for FEC, constituents together for Great Britain, and a liberated zone goes back
under its original roundel (RB 10.10 p73).

**Evidence:** mp7 (member) asked, 12 September 2025, [5:25 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416006891535990914). Silk (Tournament
Moderator), [7:29 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416038120805371935): "FEC ships now need to trace supply back to FEC home
country (and Anzac too)". Global War '36 Enthusiast: [7:41 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416040909950292142), "You do need to
differentiate FEC ships from GB now"; [7:59 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416045640831602751), "FEC can "refuel" at British
ports, but must trace supply from FEC home country"; 13 September, [9:17 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416427553677115493), the
example above; 12 November, [8:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1438172421013114971), the same, and v4.4 moves the FEC ships to
the British sheet.

The campaign has no Commonwealth nation.

## RCL-027: Monroe Doctrine and income-determined movement restrictions

**Status: Fix in v4.4.** Global War '36 Enthusiast, [30 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422536922936639500).

**Sources:** RB 5.5 pp37-38; RB 15.8 p108; USA p2 (income-determined abilities)
and p5 (Monroe Doctrine); RB 10.10.1 p73.

**Question:** RB 5.5 lets the USA attack Comintern units bordering North or
South American land zones "without declaring war and regardless of its own
income level or income determined movement restrictions". RB 15.8 and USA p5
leave out the movement restrictions. May US ships sail to such an attack where
the USA's income does not yet let them go, for instance through the Panama
Canal, which USA p2 opens to them only at 63 IPP?

**Clarified rule:** RB 5.5's wording holds, and the developer expects v4.4 to
give RB 15.8 and the USA sheet the same words. Morten, consulted, judged the
USSR unlikely to give up a ship to free the US fleet; the developer will look at
the rule again if it becomes a problem in play.

**By the developer's stated intent:** when the USA takes Commonwealth land back
from the Comintern under the Monroe Doctrine, a case RB 10.10.1 does not cover,
the rule for China in RB 10.10.1 applies: the conquering units must be able to
move to a Friendly land zone or naval transport in the following Non-combat
Movement Phase.

**Evidence:** 5stargeneral (member) asked about the Panama Canal, 19 September
2025, [3:06 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1418508446105337867). Captain Napalm (member), [8:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418778097527816325), posted RB 5.5 beside the USA
sheet: "It's in the rulebook, but not on the National Reference Sheet". jm0jm0
(member), [9:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418790968630448128), asked about US attacks on Soviet units in Canada. Global War
'36 Enthusiast, 30 September: [5:53 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1422536922936639500), "In v4.4, we'll likely mimick 5.5's
verbiage ... for both 15.8 and USA's NRS"; [6:07 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1422540334084263967), the case "isn't laid out in
10.10.1 Liberation, but RAI would be to follow the same rules as we do in
China".

The campaign has no USA.

## RCL-028: Call to Arms, Winter War and the July 1939 limit on Stage III

**Status: Developer answered.** Global War '36 Enthusiast, [18 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1418363505366798467),
with the rules author's answer of 1 February 2025.

**Sources:** RB 8.2 p45; RB chapter 15 p102 (special abilities supersede normal
rules when in conflict); RB 15.5 p106 and GB p3 (Call to Arms); RB 3.3 p23 and
USSR p4 (Winter War).

**Question:** Great Britain's special ability Call to Arms and the Soviet
strategic objective Winter War each move two technologies up one stage. RB 8.2
says "Stage III cannot be developed before July, 1939", and RB p102 lets special
abilities override normal rules where the two conflict. May either take a
technology to Stage III before July 1939?

**Clarified rule:** no. The July 1939 limit of RB 8.2 holds for both. Nor does
Germany keep Call to Arms from Great Britain by declaring war on France in
Germany's Place Units Phase: the ability comes in the first Production Phase
after the British Commonwealth is at war with an Axis Major Power (Global War
'36 Enthusiast, 30 September, [6:16 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1422542515831046145), quoting RB 15.5).

**Not settled:** whether an advance that the limit blocks is lost or waits. No
developer answered; players in the channel held it lost (The Veteran, 18
September 2025, [1:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418302915042349087) and [4:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418353051609337866)).

**Evidence:** Crooked Leg (member) asked, 18 September 2025, [9:44 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1418246362562170920). Global War
'36 Enthusiast: [12:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418287561465532610), "No, they may not go beyond Stage 2 before July,
1939"; [5:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418362191639347371), on Winter War, "You may not"; [5:30 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418363505366798467), a screenshot of the
developer's question to Morten of 1 February 2025, whether Call to Arms or
Winter War should be an exception, and Morten's answer: "No", "RAW", "Important
for balance".

The campaign has neither ability.

## RCL-029: The USA's income when Japan declares war on Free France

**Status: Developer answered.** Global War '36 Enthusiast, [14 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427765442570879046).

**Sources:** Japan p2; USA p2.

**Question:** Japan p2, in its table of Japanese actions that raise other
nations' income, gives the USA +2D12 when Japan "Declares War on Free France".
USA p2 has no such row. Its rows for Japan give +5D12 once for a declaration of
war on the British Commonwealth or France, unless an Allied Major Power has
declared war on Japan, and +2D12 for an attack on an Originally neutral nation,
which Free France is not. Does the USA gain 2D12?

**Clarified rule:** yes, once. The developer posted the USA's table as it is
meant, with the row "Japan declares war on Free France", "+2D12 (once)", which
USA p2 leaves out.

**Why the printed text does not settle it:** v4.3 rewrote the USA's rows for
Japan, replacing those for war on "any other nation" and on Free France
(michae1jay, member, 11 September 2025, [11:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1415918443651137588)), so either the Japan sheet
kept a row that v4.3 dropped or the USA sheet lost one.

**Evidence:** Captain Napalm (member), 11 September 2025, [11:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1415920885021544538): "Free France
has been lost in this "clarification"". MadManDan (Commander), 19 September,
[3:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418689398408482918), with Japan's table: "I think that might be a discrepancy, its not on
the USA sheet"; The Veteran (member), [3:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1418689817272909989): "they took it off on purpose".
Davvyk Lysander (member) asked for a look at both sheets, 14 October, [4:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427764980920619128);
Global War '36 Enthusiast, [4:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427765436048740353): "This is what is intended:", with the table,
[4:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427765442570879046).

The campaign has neither the USA nor Free France.

## RCL-030: Airborne Infantry attack in the first round of an airborne assault

**Status: Developer answered.** Global War '36 Enthusiast, [30 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422636029336359052),
after checking with Morten. The note in RB 13.1.1 is the wrong text.

**Sources:** RB 13.1.1 p83; the build chart of every v4.3 national sheet (Japan
p5, for one); RB 0.5 p9; RB 8.2.1 p47.

**Question:** RB 13.1.1 says Airborne Infantry conducting an airborne assault
"attack at "3" on the first round only"; the build charts of all thirteen
national sheets say they gain "+1 attack on the first round only". As an attack
value of 3, the +1 bonus for pairing with artillery (RB 13.1.1) raises it to 4.
As a +1 bonus, it does not, since a unit claims only its highest positive bonus
each round (RB 0.5 p9).

**Clarified rule:** the national sheets are right: the airborne +1 is a bonus.
Pairing artillery with an air-assaulting Airborne Infantry does not raise its
first-round attack above 3. Only Elite Airborne Infantry, whose attack is 3
(RB 8.2.1 p47), attack at 4 when paired with artillery.

**What the program does:** `landCombatStats` (`src/land_combat.cpp`) adds the
airborne first-round +1 as a bonus, so a paired Airborne Infantry attacks at 3,
as ruled. It also gives that +1 to an air-assaulting Elite Airborne Infantry,
which RB 8.2.1 p47 says has no higher attack in the first round, so an unpaired
one attacks at 4 instead of 3.

**Evidence:** MadManDan (Commander), 20 September 2025, [11:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1419171311929917630): "its probably
supposed to be a +1 bonus". Silk (Tournament Moderator), 21 September, [9:52 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1419335555149463673),
read RB 13.1.1 the other way: "Airborne do hit at 4 (on round 1) if there is an
artilery boosting them". Global War '36 Enthusiast, 30 September, [12:27 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422636029336359052): RB
13.1.1 "is the incorrect one", so "you can't get to a "4" by pairing artillery
with an air assaulting airborne infantry".

## RCL-031: Where aircraft must reach for a port attack

**Status: Fix in v4.4.** Global War '36 Enthusiast, [30 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422551131799945297). v4.3 as
written differs.

**Sources:** RB 10.6.4 p68; RB 10.6.3 p67.

**Question:** RB 10.6.4 says attacking aircraft "have to be able to reach a sea
zone adjacent to the facility to do a port attack". Must they, when they can
reach the land zone that holds the facility?

**Clarified rule:** as written, yes. As intended, they may reach either a sea
zone next to the facility or its land zone, and v4.4 will say so; strategic
bombing still needs the land zone. The developer posted the intent on Discord at
Morten's request, there being no errata since v4. Fighters in the facility's
land zone may always defend, as step 2 of RB 10.6.4 prints. Fighters of other
zones must be able to scramble to the sea zone, not to the land zone.

**What the program does:** it follows v4.3 as written. `navalOperationActions`
(`src/naval_operations.cpp`) offers a port attack only to an aircraft that can
reach a sea zone the facility opens onto.

**Not settled:** who may scramble when the attack comes from the land zone. The
players' answer is [RCL-092](#rcl-092-scrambling-against-a-port-attack-from-the-land-zone).

**Evidence:** Global War '36 Enthusiast: 30 September 2025, [6:50 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1422551131799945297), pinned, "it
is RAI that attacking aircraft may either reach sea zone A21 OR Southern
England. This will be clarified in v4.4"; [6:56 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1422552783651078306), "Morten told me to post on
Discord. We haven't been doing errata in v4+."; [10:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422786338733822045), answering Captain
Napalm (member), "only all the fighters in the land zone can defend"; [10:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422788672859803680),
the facility "is treated the same as if the mission were strategic bombing of
that naval facility"; 1 October, [8:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1423121821330309260), on the clause about scrambling to the
sea zone, "More untangling to do"; 16 November, [8:43 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1439626968202088568), either zone, after
talking with Morten. The Warden, 23 February 2026, [5:07 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475630256051327151): "planes in the naval
facility zone can always intercept", and others "have to be able to scramble to
the SZ, not the land zone".

## RCL-032: Ships leaving a damaged port and the aircraft attacking it

**Status: Developer answered.** Global War '36 Enthusiast, [17 November](https://discord.com/channels/876158750870863964/1409991574292795392/1440142502211485778) and
[18 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440331371569483967). The developer says the rules do not state it.

**Sources:** RB 10.1 p61; RB 10.6.4 p68; RB 10.10 p73; RB 11.5 p78; [RCL-014](#rcl-014-third-party-combat-after-damaged-port-evacuation).

**Question:** strategic bombing damages a port, and up to three ships leave it
for the adjacent sea zone, where combat occurs "with all Enemy units" if an
Enemy Surface Warship is present (RB 11.5). Do aircraft that declared a port
attack from that sea zone fight the leaving ships, when a unit fights only one
battle a Player Turn (RB 10.1)?

**Clarified rule:** the combat aftermath (RB 10.10) follows each combat, so the
order the attacker chooses decides. If the port attack is resolved first, its
aircraft have already flown home. If the strategic bombing is resolved first,
the attacker chooses for each of these aircraft whether it fights the leaving
ships or makes the port attack. The leaving ships are fought at all only if the
attacker has a Surface Warship in that sea zone.

**Not settled** ([RCL-121](#rcl-121-a-second-battle-against-ships-leaving-a-damaged-port)): whether enemy units that have already fought a battle this turn
fight the leaving ships. RB 11.5 says all Enemy units, RB 10.1 allows one
battle. Global War '36 Enthusiast first thought they fight again and gave no
ruling (15 October 2025, [7:46 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1428001045761757326)); The Warden holds to one battle (17 November
2025, [8:35 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440168518673891429)).

**What the program does:** `commitEvacuation` (`src/naval_operations.cpp`) puts
every enemy ship and aircraft in the sea zone into the battle with the leaving
ships, whether or not it has fought this turn. Aircraft waiting there for a port
attack get no choice.

**Evidence:** Captain Napalm (member) asked, 16 November 2025, [8:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1439802637196197989). Global
War '36 Enthusiast: 17 November, [6:52 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440142502211485778), "do the combat aftermath step after
each combat"; 18 November, [7:22 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1440331371569483967), the attacker's choice, "It doesn't say this
in the rules, but that would be RAI"; [8:37 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1440350255605616653), the Surface Warship.

## RCL-033: Escorts and the blockade

**Status: Fix in v4.4.** Global War '36 Enthusiast, [30 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1433659674074419331), with
Morten's ruling. v4.3 as written differs.

**Sources:** RB 9.4.5 pp59-60; RB 9.4.6 p60.

**Question:** three or more Surface Warships in a sea zone "automatically
blockade" (RB 9.4.6), and only their elimination opens the port. Enemy units may
ignore warships designated as escorts (RB 9.4.5). Do escorts count towards a
blockade?

**Clarified rule:** no. Morten ruled that ships designated as escorts may not be
used to blockade, and v4.4 adds that sentence to RB 9.4.5. As written, v4.3
counts them.

**Evidence:** Gorbon (member) asked, 29 October 2025, [8:51 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1433090919770362006). The Warden, 30
October, [7:55 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1433439201164267530), held the same view, and that ships bombarding the shore may
blockade. Global War '36 Enthusiast, [10:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1433659674074419331), "Morten has ruled", with a
picture of the v4.4 text, [10:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1433659677505355816).

The campaign leaves escorts out, so every warship there counts.

## RCL-034: One China when the CCP holds no land

**Status: Fix in v4.4.** Global War '36 Enthusiast, [21 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1474656062312284255), with
Morten's intent. v4.3 as written differs.

**Sources:** RB 3.3 p23; CCP p2.

**Question:** the CCP's objective One China scores 1 point when the KMT
possesses no Chinese Home Country land zone. The condition "if CCP possesses a
land zone at time of KMT surrender" stands in the Bonus column, beside the
3 Cavalry and 2 Infantry. Does a CCP without land score the point?

**Clarified rule:** as written, yes. As Morten intended, no: the CCP must still
possess at least one land zone when the KMT loses its last one, and v4.4 will
say so.

**What the program does:** nothing changes. The campaign scores wealth, not
victory points, and `surrenderNation` (`src/politics.cpp`) already gives the
troops only to a CCP that holds land.

**Evidence:** Chovely (member) asked, 20 February 2026, [9:43 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1474612396768235684). Global War '36
Enthusiast, 21 February, [12:36 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1474656062312284255), pinned: "This has been clarified by Morten!"

## RCL-035: Where a lend-lease delivery starts

**Status: Developer answered.** Global War '36 Enthusiast, [19 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440690233212670044) and
[23 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1475648488233766963).

**Sources:** RB 8.7 p52; RB 12.1 p79; RB 12.4 p80.

**Question:** RB 12.4 says "You must start the Lend-lease delivery in your Home
Country". May a unit built at a factory start its Supply Path in another Home
Country land zone, one that no Supply Path joins to the factory?

**Clarified rule:** no. A unit that needs a factory or a shipyard is first placed
at one under RB 12.1: in Home Country, in a Supply Path, with free capacity,
possessed since the beginning of the Player Turn. Its delivery starts in that
land zone. Militia, Militia upgrades and bases need no factory and start in
Home Country.

**What the program does:** `lendLeaseActions` (`src/economy_lendlease.cpp`)
accepts any factory of the sender with free capacity and traces the delivery
from any Home Country land zone held since the turn began
(`lendLeaseSupplyRoute`, `src/movement.cpp`).

**Evidence:** Captain Napalm (member) asked, 18 November 2025, [11:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440569917978972170). Global
War '36 Enthusiast, 19 November, [7:08 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1440690233212670044): "The unit is built in Moscow and you
must trace a supply path from there. No teleportation." Adalwolf (member) asked
again, 23 February 2026, [12:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475557864104923290). The Warden, [3:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475606682020221093): the start at the factory
is common sense but "not objectively stated". Global War '36 Enthusiast:
[6:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475648488233766963), "There is no "teleportation""; [6:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475649230784958496) and [6:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475654747103957046), the start at the
factory. Silk (Tournament Moderator), [6:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475653859127984344), a ship starts at the shipyard,
and [6:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475654012371079252), clearer words for v4.4 are being discussed; Global War '36
Enthusiast agreed, [6:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475654138598658099).

## RCL-036: US aircraft on Maritime Air Patrol and Allied convoys

**Status: Fix in v4.4.** Global War '36 Enthusiast, [9 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1480540091767197779), with Morten's
intent.

**Sources:** USA p2 (35 IPP); RB 10.9 p72.

**Question:** from 35 IPP the USA, still at peace, may perform escort duty for
Allied convoy lines within 3 sea zones of its Home Country (USA p2). The sheet
names ships only. Does a US aircraft on Maritime Air Patrol there give the
convoy the "+2 per aircraft on MAP in sea zone" of RB 10.9?

**Clarified rule:** yes, each one from 35 IPP on, as Morten wants it; below
35 IPP none does. v4.4 is to say so.

**Evidence:** Jambaaro (member) asked, 7 March 2026, [2:20 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1479755733259124816). Global War '36
Enthusiast: 8 March, [5:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1480338094086684819), no benefit before 35; 9 March, [7:17 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1480540091767197779), "Morten
does want each USA aircraft on MAP to confer the +2".

The campaign has neither the USA nor convoys.

## RCL-037: Interdicting the Supply Path of diplomacy

**Status: Developer answered.** The Warden, [28 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1444109613854363789) and [9 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1480767163437420574).

**Sources:** RB 8.8 p53; RB 12.5 pp80-81.

**Question:** a diplomacy roll and its benefits need a Supply Path (RB 8.8), and
Supply Paths can be interdicted. RB 12.5 says only that a hit eliminates "the
delivery". What does a hit do when nothing is delivered?

**Clarified rule:** it cancels the diplomacy roll. The 1 IPP a turn from stage 2
can be interdicted in the same way.

**Evidence:** The Warden, 28 November 2025, [5:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1444109613854363789): "yes, diplo income is
interdictable"; Global War '36 Enthusiast agreed, 30 November, [3:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1444807408999338165).
PsychedelicMojo (member) asked about the roll, 9 March 2026, [10:11 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1480765044395610295); The
Warden, [10:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1480767163437420574): "if they hit they negate the diplo roll".

The campaign has neither diplomacy nor interdiction.

## RCL-038: Straits and canals captured this turn

**Status: Developer answered.** The Warden, [6 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446886587291144345) and [10 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1481138736757739600).

**Sources:** RB 1.8 pp14-15; RB 1.11 p16; RB 11.1 p74.

**Question:** RB 1.11 asks that railroads, rivers and Naval Facilities be
possessed since the beginning of the Player Turn, and does not say whether
straits and canals must be. May a nation use a strait or a canal in the turn it
captures the controlling land zone?

**Clarified rule:** a strait may be sailed through, and a Supply Path traced
through it, in the same turn. A canal may carry a Supply Path in the same turn
but no movement, which RB 11.1 already forbids in Non-combat Movement.

**Evidence:** The Warden, 6 December 2025: [9:30 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1446886587291144345), "For Straits, you can move
through and draw supply through the same turn as captured", "For Canals, you
cannot move through but you can draw supply"; [10:35 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1446902804496252998), both are map features,
not facilities. Caesar Seriona (member) asked about canals, 10 March 2026,
[9:35 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1481118354403102843); The Warden, [10:56 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1481138736757739600), showed the same lines in the list of
clarifications for the Clash tournament.

The campaign's map has no canal, and no strait that ships pass.

## RCL-039: Strategic Rail Movement across impassable terrain

**Status: Developer answered.** The Warden, [20 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1484593088528650320).

**Sources:** RB 1.7 p11; RB 11.2 p74; RB 15.3 p104 (Scorched Earth).

**Question:** land units cannot move into terrain marked impassable, and no
railroad can be built there (RB 1.7). May units use Strategic Rail Movement on a
railroad printed across such terrain?

**Clarified rule:** yes, while the railroad exists. If it is destroyed, by
Scorched Earth for instance, it cannot be rebuilt.

**Evidence:** GrottoGuru (member) asked, 20 March 2026, [11:37 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1484591713183072468). The Warden:
[11:42 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1484593088528650320), "If the rail line exists, then yes"; [11:43 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1484593153917849650), "it can't be built
back".

The campaign's map has no impassable terrain.

## RCL-040: Strategic bombing of Chinese land

**Status: Developer answered.** Global War '36 Enthusiast, [1 April 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1489036887338385599). Port
attacks are not settled.

**Sources:** RB 4.9 p30; RB 5.1 p35; RB 10.6.2 pp66-67; [RCL-022](#rcl-022-an-attack-on-land-that-was-chinese-at-the-start); [RCL-024](#rcl-024-two-attacks-on-one-land-zone-by-a-controlled-minor-power-and-its-controller).

**Question:** "An attack by a foreign nation" on a land zone that was originally
a warlord's, the CCP's or the KMT's is a declaration of war on all of China
(RB 4.9). Is strategic bombing of a facility or a city in such a zone an attack
on it?

**Clarified rule:** yes. Facilities and cities are in land zones, so bombing them
attacks the land zone: the warlords align, and the attacker is at war with the
Chinese nations of [RCL-022](#rcl-022-an-attack-on-land-that-was-chinese-at-the-start). A nation declares war on a Minor Power only by a land
combat move (RB 5.1), so the case needs a Chinese faction that declared war
first.

**Not settled** ([RCL-122](#rcl-122-attacking-ships-in-a-chinese-port)): a port attack. Global War '36 Enthusiast held that it should
count by intent but is unclear as written ([5:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489030148031516823)), and ended inclined to leave
it as it is ([6:14 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489040245403156480)). The Warden counts it ([6:01 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489036927930994749)).

**What the program does:** a bombing mission (`air_bomb`, `src/air.cpp`) is not
recorded as an attack on China. In random play with seed 326, in the third game
round, Japan was at war with the KMT alone, and its bombing of Hunan left six
warlords out of the war. An attrition attack, which RB 10.5.3 p65 makes "on land
zones", is not recorded either (`registerAttritionBattle`,
`src/land_combat.cpp`).

**Evidence:** The Veteran (member) asked, 1 April 2026, [1:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1488976134837375228). The Warden,
[2:15 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1488980240142303333): "it would trigger Warlords". Global War '36 Enthusiast, [6:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489036887338385599): "you
are attacking a land zone".

## RCL-041: Keeping some aircraft grounded

**Status: Developer answered.** Global War '36 Enthusiast, [15 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1504958654284304476).

**Sources:** RB 10.5 p63, step 2; the same step in RB 10.6.1 p66, 10.7 p69 and
10.8.3 p71.

**Question:** before a battle the defender decides "if his aircraft should
participate in combat or not". Is that one choice for all of them?

**Clarified rule:** no. The defender chooses how many take part and which ones, as
in scrambling.

**What the program does:** the same. `continueDefence` (`src/air.cpp`) asks for
each aircraft.

**Evidence:** Jambaaro (member) asked, 15 May 2026, [7:40 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1504825874166579312). Global War '36
Enthusiast, [4:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1504958654284304476): "You may choose how many participate and which ones."

## RCL-042: Rivers in a Supply Path

**Status: Developer answered.** Global War '36 Enthusiast, [25 May](https://discord.com/channels/876158750870863964/1409991574292795392/1508680335502872687) and
[31 July 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1532892940173705326).

**Sources:** RB glossary p6 (Enemy); RB 1.11 p16.

**Question:** RB 1.11 lets a Supply Path follow a river, and "if a river travels
between two land zones, one side may not be possessed by an Enemy nation".
Whose enemy? And does a river that only borders a land zone supply it?

**Clarified rule:** the enemy of the nation that traces the path, whoever owns
the land zones along it. A river on a land zone's border supplies that land zone.

**What the program does:** the same. `riverRouteAvailable` (`src/movement.cpp`)
refuses a river only if an enemy of the nation tracing the path holds a bank,
and carries a path between the two land zones that a river divides.

**Evidence:** Shadow10ac (member) asked about the enemy, 25 May 2026, [6:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1508606942711644160);
Global War '36 Enthusiast, [10:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1508680335502872687): "The sender of supply." The Veteran
(member) asked, 31 July 2026, [1:02 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1532810644926238801), whether the USSR, holding Hungary and
Slovakia, supplies Slovakia by the river on its border; Global War '36
Enthusiast, [6:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1532892940173705326): "Yes, via the Danube."

## RCL-043: Naval supply of a ship that becomes an escort where it is

**Status: Developer answered.** Global War '36 Enthusiast, [2 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1511292050300076113), after
asking Morten.

**Sources:** RB glossary p7 (Naval Supply); RB 7.3 p44; RB 9.4.5 p59.

**Question:** Naval Supply is determined "when moving Surface Ships". Is it
determined for a ship that is designated as an escort without leaving its sea
zone?

**Clarified rule:** yes. Morten counts the designation as moving, so the ship's
Supply Path is traced before it is an escort, and the ship cannot protect that
path from interdiction.

**Evidence:** The Veteran (member) asked, 28 May 2026, [6:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1509692898965459035). Global War '36
Enthusiast, 2 June, [3:55 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1511292050300076113): "it does count as movement".

The campaign has neither escorts nor interdiction.

## RCL-044: The Supply Path between Italian Airbases

**Status: Developer answered.** Global War '36 Enthusiast, [4 July](https://discord.com/channels/876158750870863964/1409991574292795392/1522896215384129657), after asking
Morten, and [28 July 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1531798346107191450).

**Sources:** RB 3.3 p21 and Italy p2 (Impero Italiano); RB 1.11 p17; RB 8.2.1 p49
(Improved Logistics).

**Question:** the objective Impero Italiano lets Italy trace a Supply Path between
two Airbases within 5 zones. May such a leg be joined to legs by rail, river and
sea, and does Improved Logistics lengthen it?

**Clarified rule:** legs by land, air and sea may be joined. Morten lets RB 1.11
p17 stand for them: once the path has come back to land from sea zones, by ship
or by air, it cannot cross sea zones again. Legs between Airbases that cross only
land zones may follow one another. Improved Logistics makes the 5 zones 6.

**Evidence:** Shadow10ac (member) asked, 26 June 2026, [9:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1520250744111104000), and 28 July,
[3:25 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1531759514179866777). Global War '36 Enthusiast: 4 July, [4:25 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1522896215384129657), Morten "doesn't want
multiple sea jumps"; [11:27 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1523002319988326490), the same by air; [1:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1523027811013496863), legs over land; 28
July, [5:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1531798346107191450), Improved Logistics.

The campaign has no Italy.

## RCL-045: Land aligned in the Production Phase

**Status: Developer answered.** Global War '36 Enthusiast, [20 July 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1528917866760507392).

**Sources:** RB 4.6 p28; RB 4.7 p29 (Iraq, Siam); RB 7.3 p44; RB 12.1 p79.

**Question:** Iraq aligns "at the beginning of the German / Italian Production
Phase", the first phase of the Player Turn. Has Germany then possessed Iraq
"since the beginning of the Player Turn", as placing a facility there requires?

**Clarified rule:** no. The Player Turn has begun before its first phase, so a
land zone that aligns in the Production Phase counts as possessed only from the
next Player Turn. Aircraft may land there in the same turn, since the zone was
neither captured nor liberated (RB 4.6 p28 has the same example).

**Evidence:** Adalwolf (member) asked, 20 July 2026, [4:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1528876500844023929). Global War '36
Enthusiast, [7:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1528917866760507392): "you cannot build a facility in a land zone the turn you
align it".

In the campaign no land aligns in a Production Phase.

## RCL-046: Militia of the faction that attacks when the Chinese Truce ends

**Status: Developer answered.** Global War '36 Enthusiast, [31 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1455985401050431687) and
[24 July 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1530406209616613436).

**Sources:** RB 6.6 p42; RB 13.1.1 p83; CCP p3; [RCL-012](#rcl-012-chinese-truce-combat-and-retreat).

**Question:** when the truce ends, combat is resolved in every land zone that
holds units of both factions. Militia "May not be used for attacking"
(RB 13.1.1). What do the attacking faction's Militia in such a zone do?

**Clarified rule:** they are in the battle. They roll no dice and may be taken as
casualties.

**What the program does:** the same. `queueSharedBattles`
(`src/politics_warlords.cpp`) enters every unit of the faction, and Militia have
no attack value to roll.

**Evidence:** Jambaaro (member) asked, 31 December 2025, [11:55 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1455982667051962473). Global War
'36 Enthusiast, [12:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1455985401050431687): "they do not get to roll, but can be taken as losses".
Mufooy (member) asked again, 24 July 2026, [6:17 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530353377173832002). The Warden leaned to leaving
them out of the battle, [6:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530359439289356420) and [6:52 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530361952629559406). Global War '36 Enthusiast, [9:47 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530406209616613436):
Militia "soak hits, but it doesn't roll". The Warden still questioned it,
[10:25 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530415546984829038).

## RCL-047: A land zone captured before its declared bombing

**Status: Developer answered.** Global War '36 Enthusiast, [4 September 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1545407634268753980).

**Sources:** RB 10.1 p61; RB 10.6.2 p66; RB 10.10 p73.

**Question:** the attacker has declared a land attack on a zone and strategic
bombing of a facility there, and captures the zone before the bombing is
resolved. What happens to the bombing?

**Clarified rule:** it is called off. The combat aftermath follows each combat, so
the attacker already possesses the zone and cannot bomb it. A Strategic Rocket
stays unfired. An attacker who wants the damage resolves the bombing first
(RB 10.1).

**What the program does:** it resolves the bombing all the same. In random play
with seed 4, Japan captured Shantung and then rolled its declared bombing against
Shantung's railroads (`air_begin_bombing`, `src/air.cpp`).

**Evidence:** Jambaaro (member) asked, 4 September 2026, [5:30 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1545380449889812600). Global War '36
Enthusiast, [7:18 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1545407634268753980): "you cannot bomb yourself and the attack is called off".

## RCL-048: Blitzkrieg and the city penalty

**Status: Developer answered.** Global War '36 Enthusiast, [13 April 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1493452216814665968), and
The Warden, [5 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556656976560263171).

**Sources:** RB 1.7.7 p13; RB 15.1 p102 and Germany p3 (Blitzkrieg).

**Question:** Blitzkrieg gives Germany a second sequence of movement and combat,
and "Attacking vehicle-class units do not suffer -2 attack penalty when attacking
cities". In both sequences, or only in the second?

**Clarified rule:** only in the second.

**Evidence:** Jambaaro (member) asked, 13 April 2026, [4:18 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1493178486985064572). Captain Napalm
(member) held that only the second sequence has it, [9:43 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1493441575441928283); Global War '36
Enthusiast, [10:25 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1493452216814665968): "You persuaded me, Napalm!" Mufooy (member) asked again, 5
October, [7:43 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1556647988816773172). The Warden: [8:19 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1556656976560263171), "only on the 2nd impulse"; [1:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556727854970966036), the
text could say it more clearly.

The campaign has no Germany.

## RCL-049: Units that cannot leave a land zone they must give back

**Status: Open.** Asked by Captain Napalm, [5 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556884285607120937). The Warden leans to
elimination.

**Sources:** RB 0.3 p8; RB 4.3 p26; RB 10.10 p73; RB 10.10.1 p73; RB 14.3.1 p101;
[RCL-015](#rcl-015-neutral-relocation-with-no-friendly-destination); [RCL-027](#rcl-027-monroe-doctrine-and-income-determined-movement-restrictions).

**Question:** a nation that takes a land zone originally owned by another Major
Power of its Alliance must return it at once (RB 10.10.1). Until the KMT evolves
it aligns with no one, so its units may not share the zone. If KMT airborne
infantry take Hong Kong from Japan and have no Friendly land zone or transport to
move to, what happens to them?

**Where it stands:** RB 10.10.1 asks for a way out only when a Major Power gives
Chinese land to a Chinese faction. The Warden would eliminate the units, like
aircraft without a landing spot, and adds that "this is not specified in the
rules" (5 October 2026, [11:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556893728948625459)).

**The question for the developers:** are units eliminated when they take a land
zone that must be returned to a nation they are not Aligned with and cannot leave
it?

**Evidence:** Captain Napalm (member) asked, 5 October 2026, [11:22 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556884285607120937).

The campaign's map has neither Hong Kong nor other land that the KMT would have
to give back.

## RCL-050: Raiding submarines: the pack bonus and the order of the rolls

**Status: Fix in v4.4.** The Warden, [9 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558330979469230145). v4.3 as written allows two
readings.

**Sources:** RB 8.2.1 p48; RB 10.9 pp71-72.

**Question:** with Advanced Submarines each raiding submarine gets +1 "if more
than one raiding submarine in sea zone". Two submarines raid, and the first is
sunk by the defensive rolls after its own convoy roll. Does the second still get
the +1?

**Clarified rule:** as v4.4 is to say, yes. The raids on a sea zone are one
operation: the bonus is counted at the start, then come all convoy rolls, then
all defensive rolls, and the attacker chooses which submarines are lost. RB 10.9
rolls for each raiding unit separately and does not say when the bonus is
counted, so v4.3 can also be read raid by raid, in which case the second
submarine loses the +1.

**Evidence:** BlindCamel (member) asked, 9 October 2026, [10:52 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558326303097356351). Silk
(Tournament Moderator), [10:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558327570825744526), counts the bonus at each raid. The Warden,
[11:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558330979469230145), names both readings, has played raid by raid for years, and prefers
the other one: "This is definitely a worthwhile clarification for v4.4."

The campaign has no convoy raiding.

## RCL-051: A lent Militia upgrade when sender and receiver share a turn

**Status: Fix in v4.4.** The Warden, [11 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558921107753537569). v4.3 as written differs.

**Sources:** RB 7.1 p43; RB 12.4 p80; [RCL-010](#rcl-010-dadao-home-country-destination-for-japanese-lend-lease).

**Question:** a lend-leased Militia upgrade goes to the receiver's place units box
"to be placed anywhere in their Home Country in their next Place Units Phase"
(RB 12.4). Germany and Nationalist Spain, or Japan and the Dadao Government,
share a Player Turn. May the receiver use the upgrade in the Place Units Phase in
which it arrives?

**Clarified rule:** as intended, yes, at once. As written, no: the next Place
Units Phase is that of the next Player Turn.

**What the program does:** it follows the text. An upgrade Japan lends to Dadao
waits until their next Place Units Phase (`applyLendLeaseAction`,
`src/economy_lendlease.cpp`).

**Evidence:** Jambaaro (member) asked, 11 October 2026, [2:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558917114000179402). The Warden:
[2:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558918498527350846), a German upgrade need not wait, "because they share a turn"; [2:11 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558920015250456577),
"the text looks to state otherwise"; [2:14 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558920723475599474), "I believe that's RAI"; [2:15 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558921107753537569),
"I can clarify this in the next rules update". Silk (Tournament Moderator),
[2:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558921248912703658), for the league: "Immediate. Same for the Republicans."

## RCL-052: Ships in port that provide Militia

**Status: Fix in v4.4.** The Warden, [18 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1561510478495350885). v4.3 as written differs.

**Sources:** RB 10.1 p61; RB 10.4 p63; RB 11.5 p78.

**Question:** when a land zone with ships in port is attacked, each Heavy Cruiser,
Battlecruiser, Carrier and Battleship "temporarily provides one Militia". May the
defender decline, to keep a ship free to scramble? Does a ship that has scrambled
still provide one?

**Clarified rule:** a ship that scrambled provides none: it returns only after the
Combat Phase (RB 10.4) and has fought its one battle (RB 10.1). Declining is
intended, and the text will say "may". As written, v4.3 leaves no choice.

**What the program does:** v4.3 as written. `preparePortLandDefence`
(`src/naval_operations.cpp`) adds a Militia for each such ship in port without
asking; a scrambled ship is not in port and adds none.

**Evidence:** The Veteran (member) asked, 18 October 2026, [4:15 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561487914423156788). Global War
'36 Enthusiast, [4:19 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561488846322147339), on RB 10.4. The Warden: [5:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561507044878454878), one combat a turn;
[5:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561510478495350885), "we're gonna make that a "may"".

## RCL-053: How often a Supply Path may be interdicted

**Status: Developer answered.** Global War '36 Enthusiast, [7 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436371928230395984) to
[18 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1583445839999934589), and The Warden, [30 October](https://discord.com/channels/876158750870863964/1409991574292795392/1565902257621303478) and [6 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1579175459579629629).

**Sources:** RB glossary p7 (Naval Supply); RB 9.4.1 p57; RB 12.5 pp80-81.

**Question:** RB 12.5 gives no limit to what one unit interdicts in a turn. Does a
submarine interdict one Supply Path or every one through its sea zone? And how
many attempts does a nation have to supply one sea zone?

**Clarified rule:** a unit may interdict every Supply Path traced through its
sea zone, for production, lend-lease or naval supply, each on its own. Naval
supply is rolled once for a sea zone, together with the Naval Facilities next to
it, not for each ship or facility. If that path is interdicted, no second path
may be traced to the same sea zone in that phase, and the nation's ships there
are out of naval supply. A facility next to it may still be supplied another
way, such as by rail, and ships in a port on two sea zones may draw supply from
either. Each phase is judged on its own.

**Evidence:** Global War '36 Enthusiast, answering Jambaaro (member), 7 November
2025, [9:09 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1436371928230395984): "Roll once for each sea zone as a destination. Roll multiple
times for each sea zone which is just being traced through"; 1 December,
[5:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1445197879194030090): "supply in a particular sea zone during one phase doesn't guarantee or
prevent supply in the same sea zone in another phase"; answering Shadow10ac
(member), 25 January 2026, [3:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465096329884598577), a facility may try another way, [3:43 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465099728290316392), a
sea zone may not, [3:56 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465103140352299030), ships in port on two sea zones. lewis.cr77 (member)
asked about production and lend-lease, 30 October 2026, [7:49 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565890468577812663); The Warden,
[8:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565902257621303478), yes to both. 5stargeneral (member) asked, 6 December, [9:24 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1579156540428910595); The
Warden, [10:39 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1579175459579629629): "for as many different "paths" that are drawn thru the zone".
Shadow10ac asked, 17 December, [2:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1583221929576501513); Global War '36 Enthusiast, 18 December,
[5:28 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1583445839999934589): "You roll for a sea zone, not ship-by-ship".

The campaign leaves interdiction out.

## RCL-054: Neutral Minor Powers defending a shared sea zone

**Status: Developer answered.** Global War '36 Enthusiast, [8 November 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1569047341543981259), who
agrees that the text could say it.

**Sources:** RB 0.3 pp8-9; RB 4.3 p26; RB 4.7 p28 (Turkey).

**Question:** members of one Alliance, and members of different Alliances, defend
a shared sea zone together against a power both are at war with (RB 0.3). A
nation in no Alliance is not named. If Germany, at war with Turkey and Great
Britain, attacks a sea zone that holds ships of both, do they defend together?

**Clarified rule:** yes, by intent: neutral Minor Powers at war with the same
attacker defend together with the others.

**Evidence:** Jambaaro (member) asked, 7 November 2026, [3:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1568739052478529650). Global War '36
Enthusiast, 8 November, [11:53 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1569047341543981259): they "should defend together".

Every nation of the campaign that can have ships is in an Alliance.

## RCL-055: What a defending submarine can hit

**Status: Developer answered.** Global War '36 Enthusiast, [4 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1578401558574665739).

**Sources:** RB 9.4.2 p58; RB 10.7 pp68-69.

**Question:** aircraft on Maritime Air Patrol, with paired Destroyers, attack a
submarine in their sea zone. The submarine may limit its own casualties to hits
by those units (RB 10.7). May its hits, and its Target Selection at "1", fall on
the attacker's other ships in the sea zone?

**Clarified rule:** yes, on any of the attacker's ships there. The attacker cannot
hold ships back as a continuing force, since submarines are not screened.

**What the program does:** the submarine may hit any ship of the force that
attacks it (`targetsFor`, `src/naval_combat.cpp`), but none that the attacker
left out of the attack.

**Not settled:** whether v4.4 will allow such a continuing force; Global War '36
Enthusiast meant to ask The Warden (4 December 2026, [7:46 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1578407107689185311)).

**Evidence:** lewis.cr77 (member) asked, 1 December 2026, [7:32 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1577497748469579878). Global War
'36 Enthusiast first answered that a continuing force would be safe, 3 December,
[7:14 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1578218002879619126). The Veteran (member), 4 December, [7:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1578401292471107696): "no such requirement to
screen a sub"; the developer: [7:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1578401421450281002), "I stand corrected"; [7:24 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1578401558574665739), "the
coastal submarine may target everything".

## RCL-056: Who receives ships captured in port

**Status: Developer answered.** The Warden, [6 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1579316304651751537).

**Sources:** RB 10.10.1 p73; RB 11.5 p78; RB 12.6 p81.

**Question:** ships in port in a conquered land zone are rolled for in the Place
Units Phase, and on 10-12 are "Captured by Attacking player" (RB 12.6). Who gets
them when the attacker had to return the zone, or gave it away (RB 10.10.1)?

**Clarified rule:** the nation that possesses the land zone when the ships are
rolled for. If Free France takes Malta, the zone returns to Great Britain, and so
do the captured ships.

**What the program does:** `resolveCapturedPorts` (`src/naval_operations.cpp`)
marks the ships for the nation that took the zone, which keeps them. The two
differ when Japan gives a zone to a Chinese faction, and when Dadao takes back
land that was Japan's.

**Evidence:** Caesar Seriona (member) asked, 6 December 2026, [7:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1579307212487131227). The
Warden: [7:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1579316304651751537), "whomever owns the territory at that time"; [8:04 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1579317584833028238), Malta.

## RCL-057: The sea zone of shore bombardment

**Status: Developer answered.** The Warden, [13 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581752994683424832).

**Sources:** RB 1.10 p16; RB 10.8.2 p70; RB 13.2.7 pp97-98.

**Question:** may ships bombard in support of an amphibious assault from a sea
zone other than the one the transports unload from?

**Clarified rule:** yes, from any sea zone that borders the assaulted land zone. A
Coastal Artillery fires only at ships in a sea zone it borders, one shot for each
ship and three at most. In the special fortification areas of RB 1.10 it borders
them all.

**What the program does:** `shoreCandidates` (`src/naval_operations.cpp`) offers
only ships in the sea zone of the assault.

**Evidence:** Jambaaro (member) had asked, 8 October 2025, [12:54 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1425541929860337705), and players
disagreed: the same sea zone (The Veteran, member, [12:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1425542042045517855)), or any that
borders the land zone (MadManDan, Commander, [12:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1425542673829199973)). The Veteran asked again,
13 December 2026, [12:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581746377585721496). The Warden: [1:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581752994683424832), "You can bombard from alternate
SZs that border the same LZ"; [1:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581757749883052033), the Coastal Artillery.

## RCL-058: A Japanese Destroyer that takes a Marine aboard

**Status: Developer answered.** The Warden, [23 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1519092555545972800), on the movement, and
[16 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1582892297425657937), on the full move.

**Sources:** Japan p4 and RB 15.4 p106 (Destroyer Transports); RB 9.4.3 p58;
RB 11.4.1 p76.

**Question:** a Destroyer has -1 movement "while transporting Marines", and ships
may pick up units during their movement. May it sail its full movement, then take
a Marine aboard and assault from the same sea zone? May it carry Marines in
Non-combat Movement?

**Clarified rule:** no to the first: the reduced movement binds a Destroyer that
loads on the way as well. Yes to the second, with the Marine picked up on the way
and the same reduced movement, 2 instead of 3 before bonuses.

**What the program does:** it takes the 1 off only when the Destroyer sails with
the Marine already aboard, so it allows the first
([Q-034](../../docs/questions.md#q-034-may-a-japanese-destroyer-take-a-marine-aboard-after-moving-farther-than-it-may-move-with-one)).

**Evidence:** Wessel (member) asked about the full move, 3 October 2025,
[6:33 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1423634178133594174), and the member Ruling, 4 May 2026, [1:22 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1500925631859265687), without a developer's
answer; Shadow10ac (member) asked again, 15 December, [4:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1582521822249881685); The Warden, 16
December, [4:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1582892297425657937): "No". Justin (member) asked about Non-combat Movement, 23
June 2026, [3:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1519084035807383833); The Veteran (member) answered yes, [3:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1519084118342631475), and The Warden,
[4:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1519092555545972800), gave the movement of 2.

## RCL-059: Recalling a diplomat

**Status: Developer answered.** Global War '36 Enthusiast, [11 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426671437699088444) and
[26 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1465521005949620286).

**Sources:** RB 8.8 p53.

**Question:** a player may recall diplomats, and must when it loses a Major
Factory that a relationship needs. Is the stage reached with that nation lost?
And what does a damaged Major Factory still support?

**Clarified rule:** all stages with that nation are lost. A damaged Major Factory
gives no roll, but the relationships already reached stay, with their benefits.

**Not settled:** the developer meant to ask Morten about the recall (11 October
2025, [3:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426671063177232445)); the channel shows no answer of Morten's.

**Evidence:** Captain Napalm (member) asked, 11 October 2025, [11:38 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1426609870861238394); Crooked
Leg (member) answered yes to both, [12:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426624127615369339). Global War '36 Enthusiast, [3:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426671437699088444):
"I agree with your assessment Crooked. It will work well this way." Caesar
Seriona (member) asked about bombed factories, 26 January 2026, [1:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465435575090938011); Global
War '36 Enthusiast, [7:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465521005949620286): "To advance a relationship, you need an undamaged
factory. To maintain it - you just need to possess it." The Warden, [8:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1465535888896557128), the
same.

The campaign has no diplomacy.

## RCL-060: A fleet attacked by a nation at peace as it enters a sea zone

**Status: Developer answered.** Global War '36 Enthusiast, [11 October](https://discord.com/channels/876158750870863964/1409991574292795392/1426669942216069261) and
[12 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1427017841437311018).

**Sources:** RB 9.1 p54; RB 9.4 p57; RB 9.4.2 p58.

**Question:** a fleet enters a sea zone with ships of a nation at peace with it,
and that nation declares war. May the fleet leave a screening force there and
sail on with the rest?

**Clarified rule:** no. A screening force can be declared only against ships that
are already enemies. All the ships that entered are in the battle, and none of
them moves on that turn. Ships brought there later in the phase may be divided
into a screening and a continuing force. If only submarines declare war, they
fight one combat round and the fleet may sail on.

**What the program does:** it still lets the fleet divide. After
`naval_entry_defender_declare`, `resumeEntry` (`src/naval_movement.cpp`) treats
the ships as any enemy's, and `screenChoice` offers a screening force when the
route goes on.

**Evidence:** Jambaaro (member) asked, 11 October 2025, [10:14 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1426588783238709290). Global War '36
Enthusiast: [3:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426669942216069261), "They pounce on you, attacking all enemy surface ships!";
[3:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426671840901730394), after a round against submarines the fleet may go on; [3:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426671949962023085), "enemy
surface ships declaring war and engaging your fleet will stop that fleet cold
that turn"; 12 October, [2:39 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1427017841437311018), answering MadManDan (Commander), "whatever
forces got declared on are in the battle".

## RCL-061: Surprise Attack and a transport that lands in two zones

**Status: Developer answered.** Global War '36 Enthusiast, [15 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1428146474247782533).

**Sources:** Japan p4 (Surprise Attack); RB 9.4.3 p58.

**Question:** Japanese ships gain +1 movement "to reach this zone", the zone of the
Surprise Attack. May a Naval Transport that used the +1 also land a unit in
another land zone next to its sea zone?

**Clarified rule:** yes, if it lands at least one unit in the zone of the Surprise
Attack.

**What the program does:** it gives the +1 to ships bound for the sea zone Japan
names (`surpriseBonus` in `src/naval_movement.cpp`) and does not ask where their
cargo lands. Aircraft on Carriers, to which Japan p4 gives the +1 as well, do not
get it, which is an error.

**Evidence:** The Veteran (member) asked, 15 October 2025, [11:50 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1428062536049103011); Captain
Napalm (member) thought not, [12:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1428075371114397936). Global War '36 Enthusiast, [5:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1428146474247782533): "To
gain the extra movement, you have to drop off at least one unit in that land
zone." Captain Napalm asked for it in writing; the developer, 4 January 2026,
[1:34 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1457457188313497757), held that the rules already allow it.

## RCL-062: Which nations diplomacy may target

**Status: Fix in v4.4.** Global War '36 Enthusiast, [1 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1445058048396755068), after
asking Morten. v4.3 as written differs.

**Sources:** RB 8.8 p53; RB 4.3 p26; RB glossary p7 (Spanish
Nationalists/Republicans); RB 4.10 p31.

**Question:** the target for diplomacy "are neutral nations". Does that take in a
neutral Minor Power that another nation controls, and Spain after its civil war?

**Clarified rule:** as written, yes to both, except the Minor Powers in the
Alliance table of RB 4.3, which are not neutral. Morten finds diplomacy with
Nationalist or Republican Spain odd, and v4.4 is to let only nations of the
controlling Alliance conduct diplomacy with a controlled nation. While the
Spanish Civil War lasts both sides belong to an Alliance, so no one may target
them (Shadow10ac, member, 12 December 2026, [1:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581394922487939074)).

**Evidence:** StarlightSaphron (member) asked, 28 October 2025, [7:46 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1432893331314053341). Global
War '36 Enthusiast, 29 October, [4:29 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1433024826703876158): "I checked with Morten."; of Spain, 1
December, [8:24 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1445058048396755068): "RAW in v4.3, you can, but Morten agrees it is weird.", with
the v4.4 text, [8:25 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1445058125760696511).

The campaign has no diplomacy.

## RCL-063: When artillery pairs are counted

**Status: Developer answered.** Global War '36 Enthusiast, [1 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1434146105343348746).

**Sources:** RB 13.1.3 p86; RB 10.2 pp61-62; RB 10.5 pp63-64.

**Question:** an artillery-class unit gives +1 to one paired infantry-class unit and
loses 1 when unpaired. Do pairs hold for the battle, for a combat round, or
change with each casualty?

**Clarified rule:** they are counted again each combat round. A unit lost to a
first strike is gone at once, which ends its pair. A unit chosen by Target
Selection still counts in that round, as it still fires. Units of two nations
fighting on one side may pair.

**What the program does:** the same. `requestPairing` (`src/land_combat.cpp`)
pairs at the start of each combat round, whoever owns the units, and
`landCombatStats` drops a pair only when one of its units has left the battle.

**Evidence:** Captain Napalm (member) asked, 1 November 2025, [2:21 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1434080008086884464). Global
War '36 Enthusiast: [6:44 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1434146105343348746), "first strikes affect the bonus, but target
selection does not"; [6:47 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1434146898075451505), the same for the penalty; 2 November, [4:06 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1434483680109264958), "It
seems fine to pair with an ally artillery".

## RCL-064: Interdiction by a unit that is itself attacked

**Status: Fix in v4.4.** Global War '36 Enthusiast, [7 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436469624811159652) and
[4 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1578562313311617045). v4.3 does not print it.

**Sources:** RB 12.5 pp80-81; RB 9.4.1 p57.

**Question:** in the example of RB 9.4.1 Japan attacks a submarine first, so that
it cannot interdict the Supply Path of a fleet that moves later. No rule says
that an attacked unit cannot interdict. Is that what stops it?

**Clarified rule:** yes. From the moment an attack on it is declared, a submarine
or an aircraft on Maritime Air Patrol cannot interdict for the rest of the Combat
Movement Phase. v4.4 adds the sentence to RB 12.5.

**Not settled** ([RCL-124](#rcl-124-interdiction-by-an-attacked-raiding-battlecruiser)): whether the same holds for a Battlecruiser designated as a
raider, which must first be discovered to be engaged (RB 10.7 p69). MadManDan
(Commander) held that it may still interdict, 7 November 2025, [3:39 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436470184293695681), and 28
April 2026, [11:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1498721333218115716), when Jambaaro (member) asked, [10:57 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1498714793500999783). Shadow10ac
(member) asked about v4.4's text, 9 December 2026, [6:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1580378706839470123), without an answer.

**Evidence:** Jambaaro asked, 7 November 2025, [8:58 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1436369351719653507). Global War '36
Enthusiast: [3:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436469624811159652), "An engaged submarine cannot interdict (and neither can an
aircraft on MAP)"; [3:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436471505507717261), "this should be explicit". Shadow10ac asked again, 4
December 2026, [5:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1578555865244639254); the developer showed the new sentence, [6:02 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1578562154250895380): "This is
being clarified in v4.4", [6:03 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1578562313311617045).

The campaign leaves interdiction out.

## RCL-065: An airborne assault that starts a war with a Minor Power

**Status: Developer answered.** Global War '36 Enthusiast, [11 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437841670077944028).

**Sources:** RB 5.1 p35; RB 10.6.1 pp65-66.

**Question:** war on a Minor Power is declared "only by means of a land unit combat
movement against that nation". Is Airborne Infantry dropped from an aircraft
such a movement?

**Clarified rule:** yes.

**What the program does:** it does not offer it. `AirRules::actions`
(`src/air.cpp`) offers an airborne assault only on land of a nation already at
war with the attacker. Attrition attacks are not settled
([RCL-079](#rcl-079-an-attrition-attack-on-a-minor-power-at-peace)).

**Evidence:** Gorbon (member) asked, 11 November 2025, [10:17 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1437838682844430488). Global War '36
Enthusiast, [10:29 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1437841670077944028): "yes".

## RCL-066: Strategic Naval Movement without Naval Supply

**Status: Developer answered.** Global War '36 Enthusiast, [12 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1438129124928520252),
after asking Morten.

**Sources:** RB 11.4.2 p77; RB 9.4.1 p57; RB 11.4 p76.

**Question:** Strategic Naval Movement goes "up to 4 sea zones in a Supply Path" and
ends at a Naval Facility in a Supply Path. May Naval Transports that are out of
Naval Supply use it?

**Clarified rule:** yes, with the usual -1 movement, so up to 3 sea zones. The
Supply Path meant is the one from the starting Naval Facility to the last.

**What the program does:** it is stricter. `validateNavalRoute`
(`src/naval_movement.cpp`) requires every sea zone of the route to be in supply
from Home Country and never shortens it.

**Evidence:** Jambaaro (member) asked, 12 November 2025, [5:10 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1438123857868357715), about an ANZAC
transport at a British port. Global War '36 Enthusiast, [5:25 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1438127628522487901): "9.4.1 still
applies and the strategic naval movement would have -1 range"; [5:31 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1438129124928520252): "Morten
just confirmed that this is correct."

## RCL-067: France's objective A World Power and Paris

**Status: Fix in v4.4.** Global War '36 Enthusiast, [21 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441466680629919826). v4.3 as
written differs.

**Sources:** RB 3.3 p22 and France p3 (A World Power).

**Question:** the objective gives 2 points while France is "a Major Power at war
with an Axis Major Power". Once Paris is liberated, one of the points "can not be
taken away". What takes the other away?

**Clarified rule:** the loss of Paris. The objective is also meant to require that
France possess Paris. v4.4 will say so; v4.3 leaves it out.

**Evidence:** Jambaaro (member) asked, 21 November 2025, [6:01 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1441398021009969202); Captain Napalm
(member) named the missing condition, [10:15 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1441461967393914972). Global War '36 Enthusiast,
[10:33 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1441466680629919826): "We will clarify #3 for v4.4!"

The campaign has no France.

## RCL-068: Lend-lease to the British Commonwealth

**Status: Developer answered.** Global War '36 Enthusiast, [23 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1442360838710366299).

**Sources:** RB 4.1 p26; RB 8.7 p52; RB 12.4 p80; RB glossary p6 (Home Country).

**Question:** the recipient of Lend-lease must be named, and the delivery goes to
its Home Country. RB 4.1 counts the British Commonwealth as one Major Power, the
glossary gives Great Britain, FEC and ANZAC a Home Country each. Which is the
recipient?

**Clarified rule:** Great Britain, FEC or ANZAC, each a Major Power of its own. The
developer said so while proposing to reword RB 4.1 and 4.3; that a delivery
therefore goes to the one named is this register's reading of the answer.

**Evidence:** Shadow10ac (member) asked, 23 November 2025, [5:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1442292648970031114). Global War
'36 Enthusiast, [9:47 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1442360838710366299): "The British Commonwealth is composed of 3 major power
nations: ANZAC, FEC, and Great Britain."

The campaign has no Commonwealth nation.

## RCL-069: The Fortification of a nation that has surrendered

**Status: Developer answered.** Global War '36 Enthusiast, [2 December](https://discord.com/channels/876158750870863964/1409991574292795392/1445352969074774051) and
[5 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446461889545633855).

**Sources:** RB 5.7 p38; RB 13.2.6 pp96-97.

**Question:** a surrendered nation's units are removed and nobody possesses its land
zones. A Fortification protects against attacks "by Enemy units". Does one there
still fire at whoever walks in?

**Clarified rule:** yes. The land zone must be captured in a Combat Movement, and
the Fortification makes its two first strikes, as in any empty land zone.

**What the program does:** the same. `shoot` (`src/land_combat.cpp`) lets an
undamaged Fortification fire whoever possesses the land zone.

**Evidence:** Caesar Seriona (member) asked, 2 December 2025, [12:45 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1445304741792972830). Global
War '36 Enthusiast, [3:56 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1445352969074774051): "you would need to walk a unit into Tobruk and face
the fortification first strikes". MadManDan (Commander) doubted that troops are
enemies of a nation that has surrendered, [12:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1445476216621629501); the developer, 5 December,
[5:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1446461889545633855): "empty fortifications still get their first strikes".

## RCL-070: Vichy units and the second sequence of Blitzkrieg

**Status: Developer answered.** Global War '36 Enthusiast, [13 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1449513849517637745).

**Sources:** RB 4.11.2 pp32-34; Germany p3 (Blitzkrieg).

**Question:** Vichy may make Non-combat Movement "in the same Player Turn it is
created". If France surrenders in the second sequence of Blitzkrieg, do Vichy's
units move in the Non-combat Movement that ends it?

**Clarified rule:** no. The second sequence is for German land and air units only.

**Evidence:** MadManDan (Commander) asked, 13 December 2025, [10:45 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1449442151477022873). Global
War '36 Enthusiast, [3:30 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1449513849517637745): "No, but the sentence forbidding Vichy naval units
from moving was necessary due to the potential for Vichy being created on the
1st impulse." The Warden, 28 October 2026, [4:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565121867239526442), of German ships: "its only
land and air units that are eligible".

The campaign has no Germany.

## RCL-071: A landing spot beyond the attacked zone

**Status: Developer answered.** Global War '36 Enthusiast, [18 December](https://discord.com/channels/876158750870863964/1409991574292795392/1451433065300623450) and
[19 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1451550849552748675).

**Sources:** RB 9.3 p55.

**Question:** each attacking aircraft needs "a suitable landing spot", and "Attacks
which potentially may eliminate Enemy Fighters cannot create shorter flight paths
for landing". May an aircraft plan to fly on over the zone it attacks, when an
Enemy Fighter is there?

**Clarified rule:** yes. The zone the aircraft is in never blocks its way on, as a
retreat may leave it on any side. Another zone with an Enemy Fighter that has not
been cleared does.

**What the program does:** the same. `flightPaths` (`src/air.cpp`) stops only at
Enemy Fighters in zones other than the one the aircraft is in.

**Evidence:** The Veteran (member) asked, 18 December 2025, [3:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1451332154440028274). Global War
'36 Enthusiast first wrote the opposite, [10:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1451431613069262890), and corrected it, [10:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1451433065300623450).
Jambaaro (member), 19 December, [6:22 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1451550344826847367): "So you can plan to cross fighters if
you attack them ?" The developer: [6:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1451550454063567001), "Yes"; [6:24 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1451550849552748675), "you don't have to
clear the zone you are in".

## RCL-072: Lend-lease for a nation that no longer exists

**Status: Fix in v4.4.** Global War '36 Enthusiast, [24 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1453387239433175143). v4.3 as
written differs.

**Sources:** RB 12.4 p80 (Failure to Deliver); RB 8.7 p52; RB 4.6 p28.

**Question:** Lend-lease that cannot be delivered "must wait on the build queue and
be attempted again". What if its recipient has ceased to exist, as a side of the
Spanish Civil War does when that war ends?

**Clarified rule:** in v4.4 it goes back in the next Production Phase to the nation
that built it, which places it in the Place Units Phase of that turn. v4.3
prints only the waiting.

**What the program does:** it follows v4.3. A gift named for Dadao or the KMT stays
in the giver's queue for good once Dadao has become Japan's or the KMT has
surrendered (`lendLeaseActions` in `src/economy_lendlease.cpp`).

**Not settled:** a Militia upgrade already delivered to a nation that then
Aligns or ends. As written it stays on the build queue, of use to no one (Global
War '36 Enthusiast, 8 February 2026, [12:07 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1469937696012107837)). The Warden would have it Align
like the nation's units, [12:09 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1469938203682406483), which the developer found "persuasive" for
Spain, [12:16 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1469939839779602568). In the program the whole build queue passes to the nation
Aligned with (`incorporateNation`, `src/politics.cpp`).

**Evidence:** Shadow10ac (member) asked, 23 December 2025, [1:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1453109505326841958). Global War
'36 Enthusiast: 24 December, [8:02 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1453387239433175143), "if a nation no longer exists, the LL in
the place units box will be reassigned in the production phase to arrive in the
place units phase for the nation that built it"; [4:56 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1453521867586666629), of the Spanish Civil
War, "one country is created from 2"; 8 February 2026, [12:22 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1469941557716058216), the sentence
for RB 12.4. The Warden asked about a delivered upgrade, 7 February, [9:46 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469902245733863446).

## RCL-073: Repairing a bombed city

**Status: Fix in v4.4.** Global War '36 Enthusiast, [2 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1456677572216881255), after asking
Morten. v4.3 as written differs.

**Sources:** RB 10.6.2 pp66-67; RB 8.6 p51.

**Question:** bombing a city "permanently destroys IPPs", 1 for every 20 damage
"inflicted". Does repairing the city bring the IPP value back?

**Clarified rule:** yes, as Morten intends: the loss follows the damage the city has
now, and v4.4 will say "currently assigned" for "inflicted".

**What the program does:** it follows v4.3. `applyCityBombDamage` (`src/air.cpp`)
keeps the highest loss, and a repair leaves it.

**Evidence:** Shadow10ac (member) asked, 1 January 2026, [4:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1456416700269592831) and [4:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1456416703528308849);
The Veteran (member) held that repaired damage no longer counts, [4:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1456416920411574304) and
[4:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1456417156957995252). Global War '36 Enthusiast, 2 January, [9:56 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1456677572216881255): Morten "agreed with both
of The Veteran's answers".

## RCL-074: Target Selection in an amphibious assault

**Status: Developer answered.** Global War '36 Enthusiast, [15 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1461367713325908111).

**Sources:** RB 10.8.3 p70; RB 10.2 p62.

**Question:** when other land units attack together with amphibious ones, the
amphibious ones "must be chosen as casualties before these other land units". Does
that bind a defender who scores a Target Selection hit?

**Clarified rule:** no. Target Selection may pick any attacking unit of its class.
Of the amphibious units it may pick only those already ashore.

**What the program does:** it applies the order to Target Selection too:
`eligibleHits` (`src/land_combat.cpp`) leaves out the other land units as long as
an amphibious one is in the battle. Units still aboard cannot be picked, as the
developer says.

**Evidence:** Hyaw (member) held that Target Selection is bound, 15 January
2026, [1:30 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1461261357461667911). Global War '36 Enthusiast, [8:33 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1461367713325908111), pinned: "I'm ruling that
target selection is not bound by the requirement to pick amphibiously assaulting
units first".

## RCL-075: Diplomacy of the British Commonwealth

**Status: Developer answered.** Global War '36 Enthusiast, [25 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1464962609727144127),
after asking Morten.

**Sources:** RB 8.8 p53; ANZAC p1; FEC p1; RB glossary p5 (British Commonwealth).

**Question:** the ANZAC and FEC sheets say that neither can conduct diplomacy. Do
their Major Factories count for the Commonwealth's rolls, and where does its
Supply Path start?

**Clarified rule:** as for technology, Great Britain rolls, with the Major Factories
of all three. The Supply Path to the target nation starts in Great Britain's Home
Country. The factories themselves need no supply. The line on the two sheets is
left over from v4.2.

**Evidence:** MadManDan (Commander) asked, 24 January 2026, [3:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1464731492788998265). Global War
'36 Enthusiast: [3:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1464737737340092529), the line is "a v4.2 artifact"; [3:51 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1464739395742597375), nothing asks
for supply to the factories; 25 January, [6:38 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1464962609727144127), "Talked with Morten.
Commonwealth Diplomacy will work like Commonwealth Technology as far as rolls."

The campaign has no Commonwealth nation and no diplomacy.

## RCL-076: The terrain of a bombed railroad

**Status: Developer answered.** Global War '36 Enthusiast, [14 August 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1537836461854818425), who
agrees that the text is not clear.

**Sources:** RB 10.6.2 p67; RB 13.2.8 pp98-99.

**Question:** a railroad takes 1 damage in normal terrain and 2 in desert, jungle,
marsh, mountain or tundra, and "the terrain on the border the railroad is in"
decides. Which side's terrain is it when the two differ, as on the border of
Austria and Hungary?

**Clarified rule:** that of the bombed land zone's side, where the damage is marked,
for the maximum damage and so for the cost of the repair. The terrain of the
other side counts only for the price of building the railroad. In the rulebook's
example a railroad in Alsace-Lorraine toward Switzerland has a maximum of 1.

**What the program does:** the opposite on borders with two terrains.
`applyRailBombDamage` (`src/air.cpp`) reads the terrain met on entering the other
land zone. Of the railroads at the start this concerns four: Beiping to Suiyuan,
Hopeh to Shensi, Hunan to Kwangtung and Korea to Rehe. Bombed in Shensi, which is
mountain, the second takes 1 damage instead of 2; bombed in Hopeh, 2 instead of 1.

**Bearing on [RCL-019](#rcl-019-one-railroad-per-border-damaged-and-repaired-by-side):**
[RCL-019](#rcl-019-one-railroad-per-border-damaged-and-repaired-by-side) gives each side "the border terrain's maximum" without saying which when
the sides differ; this entry says it. One railroad per border still changes no
outcome, since repairing both sides of such a border costs 3 IPP and a new
railroad 4.

**Evidence:** The Veteran (member) asked, 12 August 2026, [12:56 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1537157731524542484); Global War
'36 Enthusiast pointed to a video, 13 August, [2:18 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1537359749455155250). 14 August: asked by
Shadow10ac (member), [9:52 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1537836311065399437), whether both sides count, the developer answered
"no", [9:52 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1537836367147700306), "only the bombed side", [9:53 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1537836461854818425); of the text, "not clear",
[1:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1537893857474248766), "I would suggest we follow the terrain glossary", [1:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1537894886395613226). Shadow10ac,
10 November, [4:01 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1569834453931528346), of the border of Rehe and Suiyuan: bombed in Rehe, the
railroad is in normal terrain.

## RCL-077: The Militia limit and Decentralized Production

**Status: Open.** Asked by Gorbon, [23 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1430903434277552149). A developer leans to no
limit, but is not sure.

**Sources:** RB 12.1 p79; KMT p3; CCP p3.

**Question:** a nation may place at most 1 Militia per Player Turn in a land zone
that was not Originally its own. Decentralized Production lets the KMT and the
CCP place "infantry-class units and Cavalry in any Chinese Home Country land
zone" they have possessed since the beginning of the turn. Does it lift the
limit?

**Where it stands:** Global War '36 Enthusiast leaned to yes, [7:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1431071914247458969), since
"Special Abilities trump regular rules", and 38 minutes later wrote "I could
definitely be wrong", [7:46 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1431081402614419567). Captain Napalm (member) held that the ability
only spares units a factory, which Militia never need, [6:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1431066833368387724) and [7:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1431080886912290928);
Memelord (member) keeps the limit too, [8:00 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1430903821189648605). The Veteran (member) remembered
the intent as no limit, [7:52 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1431082911272272014).

**What the program does:** it keeps the limit (`militiaAllowance` in
`src/economy.cpp`).

**The question for the developers:** may the KMT or the CCP, while a Minor Power,
place more than one Militia in a turn in a Chinese land zone that was not
Originally its own?

**Evidence:** Gorbon (member) asked, 23 October 2025, [7:59 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1430903434277552149); all the answers
are of the same day.

## RCL-078: Submarines that choose to fight when their sea zone is attacked

**Status: Open.** Asked by PsychedelicMojo, [2 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1478221116832092190). Players disagree.

**Sources:** RB 10.7 p68; RB 9.4 p57.

**Question:** defending submarines may take casualties only from aircraft on
Maritime Air Patrol and Destroyers paired with them, "unless the submarines
initiated the combat". When the attacker attacks their sea zone and they do not
decline, have they initiated it?

**Where it stands:** Captain Napalm (member) held that they have not, [10:31 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478248405032767600):
they initiate combat only against ships that pass through, [10:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478251165475934338). MadManDan
(Commander) held that they have, [12:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478463150654230591), as did The Veteran, [9:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478225532611985489), and
Shadow10ac, [9:22 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478230986528657501) (members), and that submarines alone in the sea zone may
fight only during the movement, [12:51 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478464829932179536); for this last MadManDan cited Global
War '36 Enthusiast, [12:53 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478465304504832083), whose words nobody showed.

**What the program does:** it follows the first reading. Each submarine that joins
the battle chooses whether to take casualties only from such aircraft and
Destroyers (`prepareSubmarines` in `src/naval_combat.cpp`).

**The question for the developers:** in a battle the attacker declares in the
submarines' sea zone, may submarines that take part refuse the hits of the other
ships?

**Evidence:** PsychedelicMojo (member) asked, 2 March 2026, [8:42 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478221116832092190); the answers
are of 2 and 3 March.

## RCL-079: An attrition attack on a Minor Power at peace

**Status: Open.** Asked by Caesar Seriona, [18 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1440457792858357800). Players disagree.

**Sources:** RB 5.1 p35; RB 9.1 p54; RB 10.5.3 p65.

**Question:** war on a Minor Power is declared "only by means of a land unit combat
movement against that nation". Advanced Artillery makes an attrition attack on the
next land zone without moving. Can it start that war?

**Where it stands:** Captain Napalm (member) held that it cannot, as nothing
moves, [8:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440532186749997179), and so did Davvyk Lysander (member), [4:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440464854212284486); Hyaw (member) held
that it can, as the attack is declared in the Combat Movement Phase, [8:54 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440535686955663461). An
airborne assault can ([RCL-065](#rcl-065-an-airborne-assault-that-starts-a-war-with-a-minor-power)).

**What the program does:** it offers attrition attacks only against nations already
at war with the attacker (`LandCombatRules::actions` in `src/land_combat.cpp`).

**The question for the developers:** is an attrition attack a land unit combat
movement in the sense of RB 5.1?

**Evidence:** Caesar Seriona (member) asked, 18 November 2025, [3:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1440457792858357800); all the
answers are of the same day.

## RCL-080: Screening a sea zone that holds both ships and Fighters

**Status: Players answered.** Silk, [9 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1514031646700212254). What must be eliminated is not
settled.

**Sources:** RB 9.4.2 p58.

**Question:** RB 9.4.2 has one set of rules for sea zones, whose continuing force
may land troops, and one for Enemy Fighters, whose continuing force "can only
consist of aircraft". A sea zone with Enemy ships and a Fighter fits both. Which
holds for a force of ships and aircraft that wants to go on?

**The players' answer:** ships and the units they land may go on, and so may
aircraft, each by its own rules; an airborne assault may not follow a screening
force, and what goes on may not have fought there. Laker (member) asked about a
British fleet with a Carrier and a Fighter before Egypt, 9 June 2026, [4:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1514014515971358880).
Silk (Tournament Moderator): [5:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1514031646700212254), "Amphib units yes / aircraft yes";
[5:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1514031658796318811), "Airborne no"; [5:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1514031824228319252), only aircraft that did not fight at sea.
Shadow10ac (member), [10:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1514104851229970482): transports and land units "deal with naval
screening rules, not air screening rules". Global War '36 Enthusiast doubted
only the ban on airborne assaults and accepted it on seeing RB 9.4.2, 10 June,
[8:08 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1514255037969334303).

**Not settled:** what the screening force must have eliminated before ships and
aircraft go on together. Captain Napalm (member), 10 June, [10:56 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1514297175964647604): "It isn't
clear which set of rules you use, or both."

**What the program does:** both, each for its own units: ships go on or land when no
Enemy Surface Warship or patrol aircraft bars them (`barring` in
`src/naval_movement.cpp`), aircraft when no Enemy Fighter is left
(`finishAirCombat` in `src/air.cpp`).

## RCL-081: Strategic bombing in the turn after Operation Barbarossa

**Status: Open.** Asked by Shadow10ac, [9 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437236232819310783). A developer saw the gap
and did not settle it.

**Sources:** Germany p4 (Operation Barbarossa).

**Question:** on its next Player Turn after Operation Barbarossa the USSR may not
"attack more than one German-possessed land zone". Does strategic bombing count
as such an attack?

**Where it stands:** The Veteran (member), [6:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437239403213750424), and Silk (Tournament
Moderator), [1:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437523227290370501), read the limit as one on land combat, which leaves battles
at sea and raids free. Of bombing Silk answered no, then "maybe", [1:26 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437523818334654515). The
Warden (developer), [1:32 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437525224651489432): bombing strikes a facility, not a land zone, "But
clarification never hurts", [1:32 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437525333753594008). For war with China it later counted as an
attack on the land zone ([RCL-040](#rcl-040-strategic-bombing-of-chinese-land)).

**Evidence:** Shadow10ac (member) asked, 9 November 2025, [6:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1437236232819310783); Silk and The
Warden answered on 10 November.

The campaign has neither Germany nor the USSR.

## RCL-082: Interdiction by Free France at peace

**Status: Open.** Asked by BlindCamel, [30 September 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1554991029139148873). Players disagree.

**Sources:** RB 12.5 p81.

**Question:** a nation at peace may interdict only "At Full Production" or in a
civil war with the receiver. Free France has no income steps to climb. Is it at
Full Production?

**Where it stands:** The Veteran (member) says yes, [8:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1555031175955873893). Silk (Tournament
Moderator), [9:33 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1555044975417499669), and MadManDan (Commander), [11:39 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1555076579263258625), say no, as does Davvyk
Lysander (member), 27 December 2026, [2:58 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1586850703161434404).

**Evidence:** BlindCamel (member) asked, 30 September 2026, [5:59 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1554991029139148873); the first
three answers are of the same day.

The campaign has no Free France.

## RCL-083: The two Major Ports in Istanbul

**Status: Open.** Asked by Shadow10ac, [22 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1452815170333053030). Nobody answered.

**Sources:** RB 13.2 p92; the printed map.

**Question:** "Cities can only contain one minor and one major Naval Facility", but
the map prints two Major Ports in Istanbul. Which holds?

**Evidence:** Shadow10ac (member) asked, 22 December 2025, [6:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1452815170333053030).

The campaign's map has no Istanbul.

## RCL-084: The USA's income when the Chinese declared war on Japan first

**Status: Open.** Asked by Memelord, [5 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1469134856230535349). Players disagree.

**Sources:** USA p2; RB 4.9 p30.

**Question:** the USA gains 5 IPP when "Japan declares war on China". Does it when
the KMT and the CCP declared war on Japan first and every warlord has aligned?

**Where it stands:** HybridHunter775 (member) says no, [7:14 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469139056414822566), since Japan is
by then at war with all of China. Shadow10ac (member) says yes, [8:37 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469160136227688702) and
[8:41 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469161088808386610), since an attack on Chinese land "is considered declaration of war on
all of China" (RB 4.9).

**Evidence:** Memelord (member) asked, 5 February 2026, [6:57 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1469134856230535349); the answers are
of the same day.

The campaign has no USA.

## RCL-085: Vichy and Free French ships in a British port

**Status: Open.** Asked by Adalwolf, [2 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1434761694491705444). Nobody answered.

**Sources:** RB 4.11.4 p34.

**Question:** Vichy may attack Free French land zones, and Free French ships at sea
beside other Allies. May its aircraft attack Free French ships in a British port,
such as Gibraltar?

**Evidence:** Adalwolf (member) asked, 2 November 2025, [10:30 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1434761694491705444).

The campaign has neither Vichy nor Free France.

## RCL-086: How often an escort rolls against interdiction

**Status: Players answered.** The Veteran, [10 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426399922021863555).

**Sources:** RB 9.4.5 pp59-60; RB 12.5 p81.

**Question:** "Each escorting ship gets one defensive roll" (RB 9.4.5), but escorts
"get one defensive roll against each interdicting submarine and aircraft on MAP"
(RB 12.5). Which holds when several units interdict?

**The players' answer:** one roll for each escort. BlindCamel (member) asked, 10
October 2025, [9:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426396305810391110); The Veteran (member), [9:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426399922021863555): "1 destroyer 1 shot";
Captain Napalm (member) agreed, 11 October, [3:34 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1426488139110682635).

The campaign has neither escorts nor interdiction.

## RCL-087: Alignment after a common war ends

**Status: Players answered.** Shadow10ac, [20 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1429897915572289647).

**Sources:** RB 4.6 p27.

**Question:** nations of an Alliance are Aligned "when they are at war with the same
Major Power". Does that end when the war does?

**The players' answer:** no. Jambaaro (member) asked, 20 October 2025, [1:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1429895110153207862);
Shadow10ac (member), [1:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1429897915572289647): "Aligning is permanent"; Memelord (member),
[1:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1429899045912187030): "Even for major powers".

In the campaign no common war Aligns two nations
([politics](../../docs/engine/politics.md#1-war)).

## RCL-088: When a nation that does not surrender is eliminated

**Status: Players answered.** Captain Napalm, [15 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1472506785771425895).

**Sources:** RB 5.7 p39; RB 14.3 p101.

**Question:** such a nation may be eliminated "when they no longer have land zones or
units". Is it enough that one of the two is gone, as when Denmark is taken and its
ship remains?

**The players' answer:** no, both must be gone. GrottoGuru (member) asked, 15
February 2026, [1:32 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1472495800582934528); Captain Napalm (member), [2:16 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1472506785771425895): "Both must be true."
MadManDan (Commander) said the same of Denmark's fleet, 23 November 2026,
[8:02 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1574606192767012987).

**What the program does:** for the CCP it goes by RB 14.3, by which the Chinese Civil
War ends "when one faction no longer has any surviving units". A CCP without units
counts as eliminated even while it still has land, and the KMT may then attack
warlords (`markEliminatedChineseFactions`, `src/politics.cpp`).

## RCL-089: Bulgaria, Hungary and Romania when the USSR attacks one

**Status: Players answered.** MadManDan, [2 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1478180562798645299).

**Sources:** RB 4.7 p28.

**Question:** "Bulgaria, Hungary & Romania Align with Germany if attacked by USSR". Do
all three when one is attacked?

**The players' answer:** no, only the one attacked. Adalwolf (member) asked, 2
March 2026, [6:01 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478180493013942332); MadManDan (Commander), [6:01 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478180562798645299) and [6:02 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478180675466166364); The Veteran
(member), [6:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1478181542831587570).

The campaign has none of these nations.

## RCL-090: Allied ships in French ports when Paris is captured

**Status: Players answered.** MadManDan, [2 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1500011666790809670).

**Sources:** RB 4.11.2 p32; RB 12.6 p81.

**Question:** when Paris is captured, Allied land units and aircraft elsewhere in the
French Home Country may leave. What becomes of Allied ships in port there?

**The players' answer:** nothing special: they are rolled for when the land zone
they are in is captured (RB 12.6). The Veteran (member) asked, 1 May 2026,
[11:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1499987081609482261); MadManDan (Commander), 2 May, [12:50 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1500011666790809670); Captain Napalm (member),
[2:58 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1500043865447465030).

The campaign has no France.

## RCL-091: I Want You! and Militia upgrades

**Status: Players answered.** Silk, [18 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1506063716448473168).

**Sources:** USA p5 (I Want You!); RB 8.4 p51.

**Question:** for one Production Phase "infantry-class units cost -1 IPP". Does
upgrading Militia to Infantry cost 1 less too?

**The players' answer:** no. PsychedelicMojo (member) asked, 18 May 2026,
[12:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1505979836005351528); The Veteran (member), [12:10 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1505980849798123720): "upgrading a unit is not the same as
buying one"; Silk (Tournament Moderator), [5:39 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1506063716448473168), "with absolute certainty".
Apaullo Leonhardt (member) thought the text unclear, [5:33 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1506062287666942053), and took Silk's
word, [5:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1506063951249670285).

The campaign has no USA.

## RCL-092: Scrambling against a port attack from the land zone

**Status: Players answered.** Silk, [17 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1516868737813184643). The Warden (developer) had
given part of the answer, [23 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1475630256051327151).

**Sources:** RB 10.6.4 p68; [RCL-031](#rcl-031-where-aircraft-must-reach-for-a-port-attack).

**Question:** Fighters "from zones adjacent to the sea zone" may scramble against a
port attack. May they when the attack is made from the port's land zone, as [RCL-031](#rcl-031-where-aircraft-must-reach-for-a-port-attack)
allows?

**The players' answer:** no, only when it is made from the sea zone; Fighters
already in the port's land zone may always defend. Shadow10ac (member) asked, 10
June 2026, [11:58 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1514312817421979728). Silk (Tournament Moderator), 17 June: [1:14 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1516868737813184643), "Can only
scramble to SZ port strikes, not land zone port strikes"; [1:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1516869100532662293), those in the
land zone. The Warden, 23 February 2026, [5:07 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1475630256051327151): scrambling aircraft "have to
be able to scramble to the SZ, not the land zone".

**What the program does:** it has only attacks from the sea zone.

## RCL-093: A Capital Ship damaged while it passes a narrow crossing

**Status: Players answered.** Silk, [5 August 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1534737491125338205).

**Sources:** RB 13.1.6 p90; RB 13.2.7 p98.

**Question:** a damaged Capital Ship has 1 less movement. Does one hit by Coastal
Artillery while it passes a narrow crossing lose it on that same move?

**The players' answer:** yes. Jambaaro (member) asked, 5 August 2026, [4:51 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1534498968204218430);
Silk (Tournament Moderator), [8:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1534737491125338205): "All effects are immediate", unless the
text says otherwise.

No route in the campaign has to pass such a crossing.

## RCL-094: The Burma Road in the turn Burma is taken

**Status: Players answered.** Silk, [4 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556493396917362690).

**Sources:** RB 1.12 p17; RB 1.11 p16.

**Question:** the Burma Road is open while the Allies possess Burma. Is it open in the
turn they take Burma, when a railroad or a port taken that turn could not be used
(RB 1.11)?

**The players' answer:** no. Mufooy (member) asked, 4 October 2026, [7:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556463199241375766);
Silk (Tournament Moderator), [9:29 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556493396917362690): no, as with a port; Shadow10ac (member),
[9:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556497594107302029): as written yes, but Silk is likely right on the intent.

The campaign's map has no Burma Road.

## RCL-095: Operation Barbarossa in a turn with Blitzkrieg

**Status: Players answered.** Captain Napalm, [8 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1436864883537740017), and Silk,
[5 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1556795744487346187).

**Sources:** Germany p4 (Operation Barbarossa) and p3 (Blitzkrieg).

**Question:** Operation Barbarossa's bonuses hold "in the subsequent German Combat
Phase". In a turn with Blitzkrieg, which has two sequences of combat, do they hold
in both?

**The players' answer:** no, only in the first. The Veteran (member) asked, 8
November 2025, [5:36 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436862045373992982); Captain Napalm (member) agreed, [5:48 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436864883537740017); Silk
(Tournament Moderator), 5 October 2026, [5:30 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1556795744487346187).

The campaign has no Germany.

## RCL-096: Carrier aircraft flying home from a Surprise Attack

**Status: Players answered.** Shadow10ac, [2 November 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1566905968837533777).

**Sources:** Japan p4 (Surprise Attack).

**Question:** Japanese ships and aircraft on Carriers gain +1 movement "to reach this
zone", that of the Surprise Attack. Does an aircraft keep the +1 after the attack, to
fly home?

**The players' answer:** yes, for the whole Player Turn, if it took part in the
Surprise Attack. 5stargeneral (member) asked, 2 November 2026, [1:44 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566900773256699965);
Shadow10ac (member), [2:04 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1566905968837533777).

**What the program does:** it gives these aircraft no +1 at all, which is an error
([RCL-061](#rcl-061-surprise-attack-and-a-transport-that-lands-in-two-zones)).

## RCL-097: Big Blue Fleet when neither side has a Capital Ship

**Status: Developer answered.** The Warden, [27 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1443681245748924487).

**Sources:** RB 3.3 p22.

**Question:** the objective asks that the USA have "Twice as many undamaged Capital
Ships" in the Pacific as Japan. Is that met when neither has any?

**Clarified rule:** no, the USA needs at least one. The same holds for Japan's
Kidō Butai, which asks for more undamaged Capital Ships than the Allies have.

**Evidence:** Jambaaro (member) asked, 27 November 2025, [10:32 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1443640760175038535); Shadow10ac
(member) thought yes, as twice 0 is 0, [10:34 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1443641267811520625). The Warden: [1:11 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1443680763622195211), "0 is not
more than 0"; [1:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1443681245748924487), "You need at least 1 to score it......for either side."
Silk (Tournament Moderator), [2:27 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1443699664103932037), the same.

The campaign has no USA.

## RCL-098: Going in port with cargo through diplomacy

**Status: Fix in v4.4.** Global War '36 Enthusiast, [10 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558442739312492665). v4.3 does
not say it.

**Sources:** RB 4.10 p31; RB 8.8 p53; RB 11.5 p77.

**Question:** stage 1 of diplomacy opens a neutral nation's Naval Facilities
"for going in port", and Naval Transports go in port "with or without cargo" (RB
11.5). Only of Spain does the text say "without cargo" (RB 4.10). May a loaded
transport go in port in another neutral nation, and unload its troops there?

**Clarified rule:** no. RB 11.5 speaks of Friendly facilities. Through diplomacy
ships go in port only without cargo, and v4.4 will say so in RB 8.8.

**Evidence:** sholden054 (member) asked, 9 October 2026, [7:53 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558281230548467804). The Warden,
[8:11 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558285883554275480), found RB 4.10 and RB 11.5 inconsistent; Shadow10ac (member), [8:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1558287068864446565),
did not. Global War '36 Enthusiast, 10 October, [6:35 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1558442739312492665): "v4.4 is going to
clarify in 8.8 that you may not go in port with cargo via diplomacy", with the
new sentence, [6:35 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1558442743515058239); [6:38 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1558443597765021758), RB 11.5 is about Friendly facilities.

The campaign has no diplomacy.

## RCL-099: A Naval Facility blockaded from one of its two sea zones

**Status: Fix in v4.4.** The Warden, [13 December 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581766032362709075). v4.3 as written differs.

**Sources:** RB 1.11 p16; RB 9.4.6 p60; RB 12.4 p80.

**Question:** a Naval Facility on two sea zones is blockaded only when both are,
and a blockade stops only "Enemy Supply Paths". Nanking lies on P32, which Japan
blockades, and on P14. May the USA, at peace with Japan, deliver Lend-lease to
Nanking through P32?

**Clarified rule:** as written, yes: neither the facility nor, for that nation,
the sea zone is blockaded. As intended, no: each approach is blockaded by
itself, so Nanking can be closed from P32 and open from P14. v4.4 will say so.

**What the program does:** v4.3 as written (`facilityBlockaded` and
`traceSupply`, `src/movement.cpp`). For a nation at war with the blockader the
two are the same, as its path enters no blockaded sea zone.

**Evidence:** Shadow10ac (member) asked, 13 December 2026, [1:58 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581762132121227305). The Warden,
[2:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581762722620506154), sent the delivery to the northern side; Hyaw (member), [2:04 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581763793288044816): only
the sea zone is blockaded. The Warden: [2:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581764382986084654), not for the USA at peace with
Japan; [2:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1581766032362709075), "I'll close that loophole up in v4.4."

## RCL-100: Scrambled units whose base or port is bombed before they return

**Status: Developer answered.** Global War '36 Enthusiast, [18 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1561485739726733433).

**Sources:** RB 10.4 p63; RB 11.5 p78.

**Question:** scrambled units return after the Combat Phase, and are eliminated
if their original location "is no longer available, because it was destroyed or
captured". Is a base or a port that has been bombed meanwhile destroyed?

**Clarified rule:** no. Bombing damages a facility; "destroyed" means a Heavy
Fleet Carrier with Radar. The units return to the damaged facility, where ships
then stay until it is repaired (RB 11.5). They are eliminated only when the land
zone has been captured.

**What the program does:** the same (`AirRules::finishPhase`, `src/air.cpp`;
`finishNavalOperationPhase`, `src/naval_operations.cpp`).

**Not settled:** when scrambled aircraft land: RB 10.10 lands aircraft after
each combat, RB 10.4 after the Combat Phase. The developer sees no difference in
the result, [4:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561487139600994479).

**Evidence:** Jambaaro (member) asked, 18 October 2026, [6:13 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1561336366334353529). Global War '36
Enthusiast first answered that they are eliminated, [6:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1561339025867153459). MadManDan
(Commander), [4:02 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561484633055559783), named the Carrier. The developer: [4:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561485380866412585), "I stand
corrected"; [4:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561485739726733433), "they would only be eliminated if the land zone they flew
from was captured"; [4:07 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1561485979204976773), ships return to a damaged port "and would be
pinned".

## RCL-101: Bulgaria, Hungary and Romania before the surrender of France

**Status: Developer answered.** Global War '36 Enthusiast, [15 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1428000400572809276).

**Sources:** RB 4.7 pp28-29; RB 6.4 pp40-41.

**Question:** after France has surrendered Germany may Align one of the three
each turn, and "As soon as Germany is at war with USSR, the remaining nations
Align." Do they all Align at once when that war begins before France has
surrendered?

**Clarified rule:** no. The remaining nations are those not yet Aligned after
the surrender of France. The exception is Romania, which Aligns if the
Molotov-Ribbentrop Pact is signed and the USSR has annexed Bessarabia. An attack
by the USSR is another case ([RCL-089](#rcl-089-bulgaria-hungary-and-romania-when-the-ussr-attacks-one)).

**Evidence:** mp7 (member) asked, 15 October 2025, [1:02 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1427899348632600576); Memelord (member)
thought not, [1:21 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1427904076313530430). Global War '36 Enthusiast, [7:43 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1428000400572809276): "Memelord is correct,
with a caveat", which is the exception.

The campaign has none of these nations.

## RCL-102: The Maginot Line and attacks by aircraft alone

**Status: Fix in v4.4.** Global War '36 Enthusiast, [30 January 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1466936107609624832). v4.3 as
written differs.

**Sources:** RB 13.2.6 pp96-97; France p1 (Maginot Line).

**Question:** Fortifications protect "from attacks across that border by Enemy
units", but the Maginot Line "from attacks by Enemy land units across that
border". Does it fire when only aircraft attack across the border?

**Clarified rule:** yes, like every Fortification: whatever crosses its border
to attack the land zone sets it off. "Land units" is left over from an earlier
version. An airborne assault by a nation with Airborne Doctrine is excepted, as
RB 13.2.6 prints.

**Evidence:** GeneralMalaize (member) asked, 30 January 2026, [4:18 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1466920634108870816). Global
War '36 Enthusiast, [5:20 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1466936107609624832): "If you cross the fortification border when
attacking a land zone, it triggers the fortification", and "We'll get that
corrected for v4.4".

The campaign has no France.

## RCL-103: France's income when Japan attacks an Originally neutral nation

**Status: Developer answered.** Global War '36 Enthusiast, [4 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1468745049813815453).

**Sources:** Japan p2 and France p2 (income increases).

**Question:** Japan's sheet gives France 1 IPP when Japan "Attacks an Originally
neutral nation"; France's own sheet has no such row. Does France gain it?

**Clarified rule:** yes. The row is missing on France's sheet.

**Evidence:** Shadow10ac (member) asked, 4 February 2026, [1:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1468689634358722610), about a
Japanese attack on the Dutch East Indies after the Netherlands had Aligned with
Great Britain; The Veteran (member), [1:50 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1468695154725486774), counts 2 IPP for France, with the
1 for the declaration of war on Great Britain. Global War '36 Enthusiast,
[5:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1468745049813815453): "France's NRS should include the originally neutral nation condition"
(the national sheet).

The campaign has no France.

## RCL-104: Foreign units with a Chinese faction that evolves in the same turn

**Status: Developer answered.** The Warden, [8 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1470106384820342957), and Global War '36
Enthusiast, [8 February 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1470109674115432539).

**Sources:** RB 0.3 p8; RB 10.10 and 10.10.1 p73; RB 14.3.1 p101.

**Question:** a Major Power may give conquered Chinese land to a Chinese faction
if the two are Aligned or its units can leave (RB 10.10.1). When that land makes
the faction a Major Power, and so Aligns the two, must the units still leave?
And may the giver's aircraft land on the faction's land in that turn?

**Clarified rule:** the units must be able to leave, but need not. Aircraft of
the battle that brings the evolution cannot land there, as aircraft land before
possession changes (RB 10.10). Aircraft of a later battle of the turn can, and
so can aircraft that move only in the Non-combat Movement Phase, on land the
faction has held since the turn began.

**Evidence:** feckingwrecked (member) asked for the USSR and the CCP, 8 February
2026, [9:27 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470078524504146043). The Warden first answered no, [10:32 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470094899524403430), and after a talk with
Global War '36 Enthusiast and Silk, [11:17 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470106384820342957): "if its the last territory then
you dont have to move during non-combat". Global War '36 Enthusiast: [11:29 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470109217946992661),
"first you land planes, then you take possession"; [11:30 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470109674115432539), a later battle. The
Warden, [11:53 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1470115444881883463), Non-combat Movement.

The campaign has no Major Power that shares an Alliance with a Chinese faction.

## RCL-105: A Strategic Rocket alone in an Enemy land zone

**Status: Developer answered.** Global War '36 Enthusiast, [17 December 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1450816708892950600), who
agrees that the rules do not define a land unit.

**Sources:** RB 8.2.1 p50; RB 9.4.3 p58; RB 10.10 p73; RB 11.4.1 p76.

**Question:** the attacker captures a land zone with "one or more surviving land
units" (RB 10.10), and Strategic Rockets "can be moved like any other unit" (RB
8.2.1). Is a rocket a land unit, so that it captures an empty land zone alone?

**Clarified rule:** no. It may move into a land zone together with other units
in Combat Movement but captures nothing. RB 11.4.1 lets transports carry "land
units and Strategic Rockets", which names the rockets apart.

**What the program does:** it lets a Japanese Strategic Rocket move alone into
an empty Enemy land zone and capture it: `finishBattle` (`src/land_combat.cpp`)
counts the rocket as a land unit.

**Evidence:** Gorbon (member), 16 December 2025, [3:16 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1450597440586776596), and Caesar Seriona
(member), [3:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1450599400681242808), asked; MadManDan (Commander), [3:25 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1450599638444015708), and Silk (Tournament
Moderator), [5:33 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1450631914028535944), thought that a rocket can capture. Global War '36
Enthusiast, 17 December, [5:47 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1450816708892950600): "they may not capture territory alone".

## RCL-106: Heavy Strategic Bombers and a city's Anti-aircraft Artillery

**Status: Developer answered.** Global War '36 Enthusiast, [24 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1519335697713205360).

**Sources:** RB 1.7.7 p13; RB 8.2.1 p49; RB 10.6.2 pp66-67; RB 13.2 p92.

**Question:** against a nation with Heavy Strategic Bombers "Enemy facilities'
inherent Anti-aircraft Artillery defends at "2" instead of "3"". Cities have
such artillery too, but are not among the facilities of RB 13.2, though the
bombing sequence of RB 10.6.2 names only a facility's. Does it hold for a
city's?

**Clarified rule:** no. A city is not a facility, and its Anti-aircraft
Artillery stays at 3.

**What the program does:** against Heavy Strategic Bombers,
`aaThreshold` in [air.cpp](../../src/air.cpp) uses 3 for cities in the
world game and 2 in training.

Shadow10ac's [separate question](https://discord.com/channels/876158750870863964/1409991574292795392/1519031234053800109)
on repairs follows from [RB §§8.6–8.7](source_answered_questions.md#closed-after-checking-not-new-official-errata).

**Evidence:** Laker (member) asked, 23 June 2026, [9:23 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1518984727074308116); The Veteran (member)
said no, [10:03 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1518994921326121100); MadManDan (Commander) read the bombing sequence the other
way, [10:22 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1518999725049643160). Global War '36 Enthusiast: [10:29 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1519001537425309837), "RAW a city is not a
facility", with a question to Morten; 24 June, [8:37 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1519335697713205360), "the RAW stands" (the
rules as written).

## RCL-107: Which patrol aircraft are lost with a Carrier

**Status: Developer answered.** The Warden, [29 October 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1565518862378602638).

**Sources:** RB 9.3.1 p56.

**Question:** an aircraft on Maritime Air Patrol is eliminated when its Carrier
is destroyed and it has no other landing spot. If two Carriers become one, and
more aircraft are on patrol than it can take, who chooses the ones that are
lost?

**Clarified rule:** their owner.

**What the program does:** the same. The owner gives up aircraft until the rest
can land, in its next Combat Movement Phase (`air_failed_landing`,
`src/air.cpp`).

**Evidence:** Davvyk Lysander (member), 29 October 2026, [5:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565496778005155962): "Owner
decides". The Warden, [7:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565518862378602638): "In general, the owner will always decide which
units to lose, unless its a target select."

## RCL-108: Buying more ships than the shipyards can place

**Status: Developer answered.** The Warden, [21 November 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1573750159081340949).

**Sources:** RB 8.3.1 p50; RB 12.1 p79.

**Question:** "For units requiring a factory to be built, there must be factory
capacity available." Ships are built at shipyards, which the sentence does not
name. May a nation buy more ships than its shipyards can place, and keep the
rest for a later turn or for Lend-lease?

**Clarified rule:** no. The sentence holds for ships too. A unit needs its place
when it is bought, and is placed in that turn. Two things wait: units in an
earlier stage of construction, and Lend-lease that could not be delivered.

**What the program does:** the same. The last payment for a ship needs a free
place at a shipyard, for a Capital Ship at a Major Shipyard (`canFactoryBuy`,
`src/economy.cpp`).

**Evidence:** Captain Napalm (member) saw the gap, 23 October 2025, [11:57 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1430963478247641089).
Adalwolf (member) asked, 21 November 2026, [10:43 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1573740657254596752). The Warden: [10:45 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1573741195526414368),
"8.3.1 includes naval units"; [11:21 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1573750159081340949), "must have the matching industrial
production capacity to be purchased and must be placed the turn they are
purchased".

## RCL-109: Several bombing missions in one land zone

**Status: Developer answered.** Global War '36 Enthusiast, [22 November 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441902861234475149).

**Sources:** RB 10.6.2 p66; RB 10.6.3 p67.

**Question:** bombers attack two facilities of one land zone in the same turn.
Is that one attack or two, and do the escorts and the intercepting Fighters
fight in both?

**Clarified rule:** each facility is an attack of its own; two bombers on one
facility make one. The attacker says which bombers and which escorts go to which
facility, and each intercepting Fighter joins one of the attacks.

**What the program does:** the same (`air_bomb`, `air_escort` and
`continueBombing`, `src/air.cpp`).

**Evidence:** Jambaaro (member) asked, 22 November 2025, [1:40 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1441875975817269258). Global War '36
Enthusiast, [3:27 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1441902861234475149): "the missions are separate attacks", with an example. The
Veteran (member), [3:28 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1441903092923633797), on two bombers.

## RCL-110: The units of Technological Supremacy and the factory's capacity

**Status: Developer answered.** Global War '36 Enthusiast, [30 September 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1422655943061012480).

**Sources:** RB 3.3 p23 (American Technological Supremacy) and p24 (Soviet); RB
13.2.1 pp92-93.

**Question:** the objectives give the USSR 1 Jet Fighter and 1 Strategic Rocket,
and the USA a B-29 as well, "to be placed at an eligible factory (once per
game)". Do these units use the factory's capacity, and when are they placed?

**Clarified rule:** they are placed at once and use no capacity. The factory
must be undamaged and in supply. Units that an objective gives each Player Turn
are placed in the Place Units Phase and do use capacity.

**Evidence:** Gorbon (member) asked, 30 September 2025, [1:04 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422645286919999660) and [1:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422647220301332661).
Global War '36 Enthusiast first answered yes, [1:38 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422653824698417252), then: [1:45 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422655539187417158), "Anything
which is per turn production happens during the place units phase and would
consume capacity"; [1:46 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1422655943061012480), "Anything which is immediate … does not utilize
capacity".

The campaign has neither the USSR nor the USA.

## RCL-111: Enemy ships in the port of a nation that may not be attacked

**Status: Developer answered.** Global War '36 Enthusiast, [17 June 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1517004426349383841).

**Sources:** RB 10.6.4 p68; RB 14.1 p100.

**Question:** in the Spanish Civil War German submarines are in port at a base
of the Spanish Nationalists, whom no foreign nation may attack. May Allied
aircraft attack the submarines there, from the sea zone?

**Clarified rule:** no. The base belongs to the Spanish Nationalists.

**What the program does:** it asks only whose the ships are (`portDefenders`,
`src/naval_operations.cpp`). The only such ports in the campaign are Dadao's,
with Japanese ships in them, and a Chinese faction at war with Japan may attack
Dadao too.

**Not settled** ([RCL-123](#rcl-123-enemy-ships-in-a-third-country-at-peace)): German submarines in an Italian base when the attacker is at
peace with Italy, asked in the same discussion, [9:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1516986034292785304), and Free French ships
in a British port ([RCL-085](#rcl-085-vichy-and-free-french-ships-in-a-british-port)).

**Evidence:** NinjaEskimo012 (member) asked, 17 June 2026, [8:55 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1516984654173962392); Silk
(Tournament Moderator) thought not, [9:33 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1516994244093411361). Global War '36 Enthusiast,
[10:13 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1517004426349383841): "No."

## RCL-112: An Enemy Fighter in the sea zone from which a port is attacked

**Status: Open.** Asked by Captain Napalm, [1 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1423072652435914887). A developer called
the rule not intuitive and did not settle it.

**Sources:** RB 9.3 p55; RB 9.4.2 p58; RB 10.6.4 p68.

**Question:** aircraft attack a port from the sea zone next to it. An Enemy
Fighter on patrol there must be "removed by a screening force" before aircraft
fly on (RB 9.3), but RB 10.6.4 names as defenders only the ships in port, the
Fighters in the land zone and those that scramble. Must the Fighter at sea be
cleared first, does it fight, or neither?

**Where it stands:** Captain Napalm (member) held that it must be cleared,
[7:00 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1423097233640914944). MadManDan (Commander) held that as worded it takes no part, [6:17 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1423086516401340428);
Davvyk Lysander (member), that it fights along, [9:06 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1423129042537939074); The Veteran (member),
that it fires at the aircraft as they enter the sea zone, [12:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1460338413923340319). Global War
'36 Enthusiast, 1 April 2026, agreed with MadManDan that the rule is not
intuitive, [6:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1489037935813591173).

**What the program does:** the Fighter at sea neither bars nor joins the port
attack (`portDefenders`, `src/naval_operations.cpp`).

**The question for the developers:** when an Enemy Fighter is in the sea zone
from which aircraft attack a port, must a screening force remove it first, and
if not, does it fight in the port attack?

**Evidence:** Captain Napalm asked, 1 October 2025, [5:22 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1423072652435914887); the first three
answers are of the same day, The Veteran's of 12 January 2026.

## RCL-113: Which cities take 60 damage before they are destroyed

**Status: Developer answered.** Global War '36 Enthusiast, [26 July 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1530926050861912115), with
Morten's agreement. v4.3 as written differs, and so will v4.4.

**Sources:** RB 3.2 p20; RB 10.6.2 p67.

**Question:** the maximum damage is 60 for "Major Power Capitals" and 45 for
"Other Cities". Does it change when a nation surrenders, moves its Capital or,
like a Chinese faction that evolves, chooses one?

**Clarified rule:** 60 is meant for the ten Victory Cities of RB 3.2: Berlin,
Rome, Tokyo, London, Calcutta, Sydney, Paris, Moscow, Stalingrad and Nanking.
The change of the term comes too late for v4.4. As written it follows the
Capital: a Chinese city takes 60 once it is the Capital of a Major Power.

**What the program does:** v4.3 as written (`applyCityBombDamage`,
`src/air.cpp`).

**Evidence:** Jambaaro (member) asked of Nanking, 23 June 2026, [11:30 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1519016744725774406), and
showed the developer's answer of 26 June that the damage "increases from 45 to
60", [12:50 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530633313969115239). Shadow10ac (member) asked of Paris and London, 25 July, [10:44 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1530601727676387418).
Global War '36 Enthusiast: [9:23 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1530762482430382191), "I believe the key is being a victory city,
rather than a major power capital"; 26 July, [8:13 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1530926050861912115), "Morten agrees".

## RCL-114: When the Dadao Government Aligns with Japan

**Status: Developer answered.** The Warden, [10 October 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1426319461035544760). RB 4.7 prints
another time, and the user has not chosen yet ([Q-035](../../docs/questions.md#q-035-does-the-dadao-government-align-with-japan-at-once-or-at-the-end-of-japans-combat-phase)).

**Sources:** RB 4.7 p29; RB 15.4 p105; Japan p4.

**Question:** Dadao Aligns with Japan when Japan is at war with both China and a
Major Power. RB 4.7 says "at the end of the Japanese Combat Phase"; Japan's
sheet gives no time. May Japan use Dadao's units as its own in the Combat
Movement Phase in which the second war begins?

**Clarified rule:** yes, Dadao Aligns at once. That contradicts the printed
time, which The Warden did not mention.

**What the program does:** it follows RB 4.7 (`considerDadaoAlignment`,
`src/politics_warlords.cpp`).

**Evidence:** Jambaaro (member) asked, 10 October 2025, [4:21 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426318842468237324). The Warden,
[4:24 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1426319461035544760): "Once at war with both China and a Major Power, Dadao aligns
immediately as Japanese." MadManDan (Commander) put the two texts side by side,
8 November, [3:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436825854150971663), without a developer's answer; Captain Napalm (member),
[6:32 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1436876006274371757): "Rules state it clearly."

## RCL-115: Moves in the Combat Movement Phase that lead to no combat

**Status: Fix in v4.4.** Global War '36 Enthusiast, [24 March 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1485996503867855132), for Morten.
v4.3 as written differs. The engine waits for the user's answer to [Q-036](../../docs/questions.md#q-036-may-ships-sail-in-combat-movement-when-neither-a-fight-nor-a-declaration-of-war-can-follow).

**Sources:** RB 9.1 and 9.2 p54.

**Question:** RB 9.1 says when ships must move in the Combat Movement Phase. May
units also move in it when neither combat nor a declaration of war can follow?

**Clarified rule:** as written, yes, as nothing forbids it. v4.4 is to allow a
move in that phase only for combat or where a declaration of war is possible.

**Not settled:** the exceptions, such as Carriers that move to give attacking
aircraft a landing spot, which the developer wants to keep, [10:05 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1486199211715465248).

**What the program does:** ships may move so; a land unit must start a combat
with its move (`MovementRules::apply`, `src/movement.cpp`).

**Evidence:** Global War '36 Enthusiast, 24 March 2026, [8:35 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1485995599349420104), the new
sentence: "Combat movement is used to either perform combat or when a DoW is
possible" (a declaration of war). The Warden, 28 October, [9:08 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1565185568231661578), the same for
all units; mixing the two kinds of movement "shouldnt be a problem" where the
players agree.

## RCL-116: Starting possession of six Pacific islands

**Status: Open.** Queued by the user, 28 December 2026. Not yet sent to the developers.

**Question:** Does Far East Command (FEC) start
with Fiji, New Hebrides, the Solomon Islands, the Gilbert Islands, the Line
Islands and Pitcairn Island? If Great Britain starts with any of them, which
ones? The Terrain Glossary (p3) lists all six under FEC. Their roundels are
dark blue, while Hong Kong's is red. Does that color difference matter?
For example, which treasury could pay for a Militia in Fiji if the holder
keeps it from turn start (RB §§12.1 p79, 13.1.1 p83)?

**Sources:** [Terrain Glossary p3](GW1936_Terrain_Glossary_v1.pdf), RB §0.2
p7, §1.3 p10 and §10.10.1 p73. Neither setup lists units on the six islands
([FEC p6](<GW36 - NRS - FEC v4.3.pdf>), [Great Britain p4](<GW36 - NRS - Great Britain v4.3.1.pdf>)).

The [map review](../../docs/map_audits/full_world/uncertain.md) preserves the
source values. The training campaign excludes these islands.

## RCL-117: Strategic Rail Movement in Australia

**Status: Open.** Queued by the user, 29 December 2026. Not yet sent to the developers.

**Question:** Without Improved Logistics, if FEC moves one unit by rail in
India, can ANZAC also move one by rail from Sydney to New South Wales that
turn? If Australia has a separate allowance, how many units can it move?

The Commonwealth shares rail capacity (ANZAC p1). RB §11.2 p74 gives Asia
one unit per player turn. The table has no Australia row and leaves the
mainland unlabeled on the map. Which region covers Australia?

**Sources:** [ANZAC p1](<GW36 - NRS - ANZAC v4.3.pdf>) and RB §§8.2.1 p49
and 11.2 p74. Improved Logistics adds one unit per region.

The [region list](../maps/authoring/rail_regions.json) leaves Australia
unassigned. The training campaign excludes Australia.

## RCL-118: German and Soviet transports in the Danish Straits

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Germany starts with a Torpedo Boat Destroyer and a Naval
Transport in A12 (Germany p8). Can both sail directly to A10 while
Denmark is neutral? Would a Soviet transport have the same right?

RB §1.8 p14 treats a strait like a sea border. Its closure list names British
Commonwealth, French, Free French and US Surface Ships. It separately permits
Soviet and German Warships. A transport is a Surface Ship, but the definition
of Warship excludes it (RB §0.2 pp7–8). Does naming Warships bar the
transport even though neither country appears on the closure list?

**Sources:** [Germany p8](<GW36 - NRS - Germany v4.3 Iron Cross Version.pdf>)
shows the starting fleet. The
[crossing](../../docs/rules/naval_geography.md#world-game) is the direct
A12–A10 border, distinct from Germany’s canal to A11.

## RCL-119: Landing on a carrier already in port

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** A fleet carrier entered port empty last turn. Its own fighter
can reach it this turn. Can the fighter land on its deck while the ship stays
in port, or must the carrier sail first?

RB §11.5 pp77–78 requires an empty deck on entry. It places the ship in the
land zone and lists what it can do there. RB §11.3 p75 allows a return to a
carrier without addressing a berthed deck.

**Sources:** See also RB §§9.3–9.3.1 pp55–56, 10.10 p73 and 13.1.6 pp90–91.

## RCL-120: Raiding the Soviet Arctic Line

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The USSR holds Kola, is at war with Germany and is at peace with
the Allied major powers. A German submarine on the Soviet Arctic Line denies
the 2 IPP bonus. Can it also raid the line for IPP? If so, what is the maximum
loss?

The line has no printed loss number. RB §1.5 p10 says a number is usual. RB
§10.9 pp71–72 caps losses at the line’s value. The USSR sheet p3 describes the
bonus separately.

**Sources:** [USSR p3](<GW36 - NRS - USSR v4.3.1.pdf>) and the
[board line](../../docs/map_audits/full_world/evidence/root_convoy_arctic.jpg),
recorded as `convoy_soviet_arctic_line` in the
[map](../maps/gw36_manual_map.json).

## RCL-121: A second battle against ships leaving a damaged port

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** A British destroyer has finished a normal naval battle. A later
bombing damages a German port and German ships come out into the destroyer’s
sea zone. Does the British destroyer fight again?

RB §11.5 p78 calls for combat with all enemy units if an enemy Surface Warship
is present. RB §10.1 p61 allows one battle per turn with specific exceptions.
Does the evacuation override that limit?

**Sources:**
[RCL-032](#rcl-032-ships-leaving-a-damaged-port-and-the-aircraft-attacking-it)
resolves the case of aircraft still waiting for a port attack. Here the
destroyer has already fought.

## RCL-122: Attacking ships in a Chinese port

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The KMT has declared war on Japan. The CCP has not. Japan
attacks only KMT ships in port at Nanking from the adjacent sea, without
bombing the city or port. Does that count as attacking a Chinese land zone,
bringing the CCP and warlords into the war?

RB §4.9 p30 uses the land zone as the trigger. RB §10.6.4 p68 targets ships,
which §11.5 p78 locates in the land zone.

**Sources:** [RCL-040](#rcl-040-strategic-bombing-of-chinese-land) records the
developers’ differing views on ships. The answer for strategic bombing of a
city or facility is yes.

## RCL-123: Enemy ships in a third country at peace

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Britain is at war with Germany and at peace with Italy. German
submarines are in an Italian submarine base. May British aircraft reaching the
adjacent sea attack just the submarines without declaring war on Italy?

RB §10.6.4 p68 permits attacks on enemy ships in port. Under §11.5 p78 the
ships are in Italy’s land zone and its facility provides anti-aircraft fire.

**Sources:**
[RCL-111](#rcl-111-enemy-ships-in-the-port-of-a-nation-that-may-not-be-attacked)
covers the Spanish Civil War’s special protection.
[RCL-085](#rcl-085-vichy-and-free-french-ships-in-a-british-port) covers
Vichy’s separate restrictions.

## RCL-124: Interdiction by an attacked raiding battlecruiser

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** A British fleet declares an attack on a German battlecruiser
designated as a raider. Another British fleet then traces supply through that
sea. Can the raider interdict? Does the answer change when it is discovered?

RB §12.5 p80 lists raiders as interdictors. RB §§9.4.4 pp58–59 and 10.7 p69
require discovery to engage them. The clarification on attacked submarines and
patrol aircraft does not name raiders.

**Sources:**
[RCL-064](#rcl-064-interdiction-by-a-unit-that-is-itself-attacked) records the
developer’s answer for submarines and aircraft, and a player’s view on
raiders.

## RCL-125: Changing rivers within a land zone

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Assume one nation has held Tibet, Sikang, Yunnan and Kweichow
since turn start. A river route reaches Yunnan through Sikang. Continuing to
Kweichow requires changing to a separate channel in Yunnan. With no connecting
railroad, is the whole route legal for Strategic Rail Movement? For a Supply
Path?

RB §§1.7.6 p12, 1.11 p16 and 11.2 pp74–75 allow rivers and railroads in one
path. Do the waterways have to meet on the map?

**Sources:** [RCL-042](#rcl-042-rivers-in-a-supply-path) settles supply along
a bank. The [channel records](../maps/authoring/river_routes.json) distinguish
the two rivers.

## RCL-126: A railway built into Panama

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** A player holds Central America and Panama and has built track
across their shared border. One unit travels only between them. Does this
consume just North American capacity, or South American capacity too? What
about a move from Panama to Colombia?

RB §11.2 p74 charges both regions on a crossing. The red line runs inside
Panama along the canal. The roundel is on the North American side. Which
region covers the land zone?

**Sources:** RB §13.2.8 p98 permits new track. The
[region review](../maps/authoring/rail_regions.json) distinguishes these
borders from printed track.

## RCL-127: New railways on islands without a region label

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The Commonwealth has held both halves of New Guinea since turn
start and has an undamaged railway between them. If FEC uses Asia’s only rail
move in India, can ANZAC still use that line without Improved Logistics?
Would track across Borneo or Timor use the same region? Does the
Haiti–Dominican Republic border use North America?

RB §13.2.8 p98 permits construction across ordinary land borders. The capacity
map in §11.2 p74 leaves these islands unlabeled and lists no island allowance.

**Sources:** [ANZAC p1](<GW36 - NRS - ANZAC v4.3.pdf>) and the
[region review](../maps/authoring/rail_regions.json). Narrow crossings
cannot carry strategic rail movement (RB §1.9 p16).

## RCL-128: Who stops lending after interdiction

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** At Full Production and at peace with Britain, the USSR tries
and fails to interdict British aid to Spain. Later the USSR is fighting
Germany, and Britain and France would otherwise both be able to lend to it.
Is Britain alone barred, all the Allies, or every potential sender?
How long does the bar last?

RB §8.7 p52 bars aid to a nation that has attempted interdiction or is at war
with a member of the sender’s alliance. RB §12.5 pp80–81 refers to the sending
nation. Does the alliance wording apply to both conditions?

**Sources:** RB §§5.1 p36, 8.7 pp52–53 and 12.5 pp80–81. Assume there is no
war between Allied and Comintern major powers.

## RCL-129: The pact and a border clash in Bavaria

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Germany has attacked Poland but never signed the
Molotov–Ribbentrop Pact. France and Germany are still at peace. May French
units in Alsace-Lorraine attack German units in Bavaria for one round without
declaring war?

Both national sheets p1 name the attack on Poland and refer to RB §10.5.2 p65.
Its table also requires the pact. Does the table impose a second condition?

**Sources:** [France p1](<GW36 - NRS - France v4.3.pdf>),
[Germany p1](<GW36 - NRS - Germany v4.3 Iron Cross Version.pdf>) and RB §§6.4
p41, 10.5.2 pp64–65.

## RCL-130: Breaking the Moscow Peace Treaty

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The USSR took Viipuri and signed peace with Finland. Germany and
the USSR are still at peace. If the Soviet player pays 5 IPP to break the
treaty without moving a unit into Finland, are Finland and the USSR
immediately at war again? Can Finland recruit and receive aid again before any
new attack?

RB §6.5 p42 gives the cost. Section 4.7 p29 addresses Finnish alignment when
Germany and the USSR are at war. What happens before that war?

**Sources:** RB §§4.7 p29, 5.1 p35, 6.4–6.5 pp41–42.

## RCL-131: Chinese Truce after both factions declare war first

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The CCP and KMT have both declared war on Japan. Japan’s first
invasion of Chinese land is an attack on KMT-held Nanking. Can the two
factions agree to a truce at the end of this Combat Phase? If they decline,
can a later attack trigger another offer?

RB §4.9 p30 treats an attack on originally Chinese land as a declaration
against all China. Sections 6.6 p42 and 14.3 p101 require a foreign
declaration. Does the attack count even though Japan was already at war with
both factions?

**Sources:** [CCP p2](<GW36 - NRS - CCP v4.3.pdf>) and
[KMT p2](<GW36 - NRS - KMT v4.3.pdf>).
[Q-027](../../docs/questions.md#q-027-is-the-chinese-truce-offered-when-both-chinese-factions-declared-war-on-japan-first)
covers the training campaign.
[RCL-084](#rcl-084-the-usas-income-when-the-chinese-declared-war-on-japan-first)
concerns US income.

## RCL-132: Recruiting on the turn Vichy forms

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Germany creates Vichy during its turn. Vichy succeeds on its
first recruitment roll. Can it place a Foreign Legion in Southern France or
Militia in its new territories? If land placement is barred, can the roll only
advance a ship or repair a facility?

RB §4.11.2 p34 specifically allows the roll that turn. Section 12.7 p82
requires land held since the turn began, including for the Foreign Legion.
Vichy then held no land.

**Sources:** [Vichy p1](<GW36 - NRS - Vichy v4.3.pdf>) identifies its home
territory.
[RCL-070](#rcl-070-vichy-units-and-the-second-sequence-of-blitzkrieg) concerns
movement.

## RCL-133: France falls outside the German turn

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Italy takes Paris on the Italian turn. French infantry still
hold Normandy, a French garrison remains overseas and a French ship is at sea.
Do all three join Free France? Does the removal of home garrisons still apply?
What happens to unoccupied territories and ships under construction?

RB §§4.11.1–2 pp31–34 put the French player in charge of Free France. The
Vichy procedure starts with surrender on Germany’s turn. Section 5.7 p38
excepts France from normal unit removal.

**Sources:** [Free France p1](<GW36 - NRS - Free France v4.3.pdf>) assumes
Vichy has been created when the Free French capital is chosen.

## RCL-134: Choosing a new controller after surrender

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Japan surrenders before Siam aligns in January 1939. Germany and
Italy are both still playing. Who chooses which of them controls Siam? If
France surrenders while Abyssinia is still controlled, does Britain have
priority over other eligible Allies?

RB §5.7 p38 transfers control to another member of the alliance. Section
4.11.2 p34 sends controlled French minors to this rule and treats already
aligned minors separately. Is there a priority order, or does a player choose?

**Sources:** RB §§4.3 p26, 4.5 p27, 4.7 p29, 14.2 p100. The examples assume
Siam and Abyssinia remain controlled.

## RCL-135: Ships under construction after a joint conquest

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Germany holds Washington, Chicago and New York. Japan takes San
Francisco last. The USA surrenders at the end of its turn, and a ship on its
build queue rolls 10. Does Germany get it for holding the capital, Japan for
taking the last required city, or does someone choose?

RB §5.7 p39 awards a roll of 8–12 to the attacking player. Here the surrender
condition depends on both attackers and neither is taking a turn when the roll
occurs.

**Sources:** RB §5.7 pp38–39.
[RCL-056](#rcl-056-who-receives-ships-captured-in-port) concerns completed
ships in a captured port.

## RCL-136: Conditions for an anti-diplomacy roll

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Britain has reached diplomacy stage 2 in Ireland. Germany has
Improved Logistics. Can Germany try to reset Britain’s progress while Germany
is at peace? Once at war with a major power, can it do so without a Supply
Path to Ireland? Does it use a factory’s diplomacy roll?

RB §8.2.1 p49 gives one anti-diplomacy roll per turn. Section 8.8 p53 places
war, supply and factory limits on diplomacy rolls. Which of those apply to
this technology?

**Sources:** RB §§8.2.1 p49 and 8.8 p53 use different names for the two rolls.

## RCL-137: Discounts on unfinished construction

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The USA paid 5 IPP to start a Fleet Carrier. Before its next
payment the USA qualifies for Big Blue Fleet, then loses the objective before
the final payment. With no other discounts, does the middle stage cost 4 IPP
or the original 5? Does completing Improved Construction also affect existing
projects?

RB §3.3 pp20–22 makes bonuses effective immediately. Sections 8.2–8.3 pp45–46,
50 describe per-stage discounts and per-turn prices. When is the price of an
unpaid stage fixed?

**Sources:** RB §13.1.6 p90 lists the carrier’s three payments. The example
uses separate stages throughout.

## RCL-138: For the Motherland and multi-turn ships

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** During the USSR’s first Production Phase at war with a major
power, it advances a Battleship already in the queue and starts another. Does
each 6 IPP payment made now cost 5, with later payments back at 6? Or does the
discount attach to the newly purchased ship, and if so for how many stages?

For the Motherland reduces unit costs by 1 IPP in that phase (USSR p5,
RB §15.3 p104). A Battleship has three separate payments (p90). Other
bonuses explicitly say “per stage” (pp21–22).

**Sources:** [USSR p5](<GW36 - NRS - USSR v4.3.1.pdf>) and RB §§15.3 p104, 8.3
p50, 13.1.6 p90 and 3.3 pp21–22.

## RCL-139: Soviet income after retaking home territory

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The USSR declared war first. Germany took Soviet land worth 3
IPP, dropping Soviet income from 30 to 27 and Full Production from 46 to 43.
The USSR retakes all of it before its next increase. Is income now 30, or is
it still 27 with only the ceiling restored to 46?

RB §5.2 p37 gives the loss example. Section 10.10 p73 adjusts income on
capture. Section 15.3 p104 delays Soviet income from captured land. Does that
delay include retaking Soviet home territory?

**Sources:** [USSR pp1–2, 5](<GW36 - NRS - USSR v4.3.1.pdf>) defines Full
Production, rearmament and Inefficiency.

## RCL-140: Losing Pacific Expansion

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** The USSR held South Sakhalin and all of Manchukuo. Japan retakes
only South Sakhalin or just one Manchurian territory. Does the USSR keep the
victory point and the extra rail and naval moves? What if the Axis and Allies
divide Manchukuo between them?

RB §3.3 pp20, 23 generally requires current possession but specifically
mentions losing this objective when an enemy alliance holds all of Manchukuo.
Is that the only loss condition?

**Sources:** [USSR p3](<GW36 - NRS - USSR v4.3.1.pdf>) gives the same
condition and both movement bonuses.

## RCL-141: Dividing the Italian East Africa award

**Status: Open.** Queued by the user, 30 December 2026. Not yet sent to the developers.

**Question:** Italy holds Eritrea, Abyssinia and Italian Somaliland. Can it
put one bonus Militia in Eritrea and the other in Abyssinia? Must the Airbase
and Minor Factory also share the same zone?

RB §3.3 p22 lists all four pieces together and names the three destinations
joined by “or”. Is that a choice per piece or one location for the whole
award?

**Sources:** [Italy p2](<GW36 - NRS - Italy v4.3.pdf>) repeats the list.
[RCL-110](#rcl-110-the-units-of-technological-supremacy-and-the-factorys-capacity)
addresses timing and capacity.

## Maintenance

Keep issue IDs stable. Record sources, the rule question, resolution or remaining
question, and the authority for any ruling. How a ruling is implemented belongs
in the engine page of the rule it changes (`docs/engine`); the history of the
change and its check results belong in the commit message. Do not promote
community discussion to a publisher ruling without verifying its authority.
