# Source-answered questions — archived checks

Archived from the active clarification register on 23 October 2026. These are
resolved source lookups or earlier audit mistakes, not missing official rules.
Their IDs and original source conclusions are retained for traceability. No rule
or project decision changes as a result of this cleanup.

RCL-002 was moved here from the register on 22 November 2026, when the user
judged that the printed text allows only one reading. RCL-021 followed on
23 November 2026, closed at the user's word once RB §12.3, which keeps an
upgrade that cannot reach a suitable unit on the build queue, was seen to answer
it with the transports' printed limits.

The last three rows of the [table of checks](#closed-after-checking-not-new-official-errata)
come from the user's reading of the game's v4.3 Discord channel, reported on
16 December 2026, and the [table after it](#answered-in-the-channel-october-2025-to-december-2026)
from the rest of the channel, checked on 22 December 2026: the printed rules
answer them. The register's
[Discord discussion reviews](clarifications.md#discord-discussion-reviews) say
how the readings were checked and how their times are given.

## RCL-002: influence spending before the die roll

**Status: closed after checking, 22 November 2026.** First recorded on
5 October 2026 as an interpretation the user adopted.

**Sources:** RB §15.2 p104 and §15.4 p105; CCP p3; Japan p4. The four print the
same sentences.

**Source-backed conclusion:** before rolling for influence, the CCP or Japan may
spend IPP "up to the amount of its original influence roll", and each IPP spent
subtracts 1 from the roll. The payment is made before the die is rolled, so the
words cannot mean a die result: "its original influence roll" is the number the
roll is compared with before the payment lowers it, the total number of
qualifying adjacent land zones, which a raw roll must not exceed to succeed. So
the nation spends any whole number of IPP from 0 up to that number, and no more
than its treasury holds; the attempt succeeds when the raw roll minus the IPP
spent is at most that number, except that a raw 12 always backfires to the KMT,
as printed. Eligibility, the Influencing Zone requirement and the one attempt a
turn are as printed.

Example: with 3 qualifying adjacent land zones, the nation may spend up to
3 IPP. Spending 2 makes raw rolls of 1 to 5 succeed, and a raw 12 still
backfires.

## RCL-006: when does Chinese major-power evolution trigger?

**Status: closed after checking, 6 October 2026.**

**Sources:** RB §14.3.1, p101; KMT/CCP p1; RB §10.10, p73 (possession and IPP
chart updates), §12.9, p82 (income collection).

**Source-backed conclusion:** KMT or CCP evolves immediately once the IPP values
of its possessed land zones total **13 or more**. A legal capture, alignment or
influence transfer updates possession at that event's specified time; evaluate
the threshold as that transfer resolves, including during another nation's turn.
The trigger does not wait for income collection, the end of the current turn or
the start of the faction's next turn. Treasury and income bonuses do not count
toward this possessed-land threshold.

No contradictory rule has been identified. Evolution changes the faction's
abilities and automatically terminates a Chinese Truce as specified by the
rules. The explicit exception preserves decentralized production for the
remainder of its own turn if it evolves during that turn. Neither consequence
delays evolution or repeats a phase already completed.

## RCL-007: breaking the Chinese Truce

**Status: closed after checking, 18 October 2026.**

**Source:** RB §6.6, p42.

The truce may be formed when a foreign Major Power declares war on China,
by agreement at the end of that attacker's Combat phase. It is not a freely
available prewar agreement; the foreign Major need not specifically be Japan.

**Source-backed sequence:**

1. During **Combat Movement**, the player may move some or all of its units out
   of land zones shared with the other faction, following normal movement
   restrictions and the explicit separation permission in §6.6.
2. During **Combat**, the player may break the truce.
3. Resolve combat in land zones still containing units from both factions.
   Preserve the printed KMT Low Morale consequence: eligible KMT units in shared
   zones are eliminated on rolls of 10+ when KMT breaks the truce.

The rule expressly allows separation before the formal break. **No declaration
or prior commitment to breaking the truce is required during Combat Movement.**
The player may decide to break it during Combat. Breaking the
truce in Combat does not let the player go back and redo movement or grant an
additional movement phase. This sequence does not permit attacks while the
truce is still in effect or replace ordinary combat-declaration rules.

## RCL-008: ordinary diplomacy with Chinese warlords

**Status: closed after checking, 18 October 2026. No additional clarification
or scenario ruling is needed.**

**Sources:** RB §§4.2-4.4, p26; §§4.8-4.9, p30; §8.8, p53.

**Source-backed conclusion:** ordinary diplomacy targets neutral **nations**.
The Minor Power and neutrality definitions apply to nations; a separate warlord
roundel does not make a Chinese province an independent neutral nation. Section
4.9 classifies these as semi-autonomous Chinese warlord provinces, treated as
part of KMT by outside nations. Section 4.8 explicitly distinguishes Sinkiang's
original Chinese-warlord status from territory originally possessed by a neutral
Minor Power when applying the Soviet-sphere rule.

Chinese warlords therefore are not ordinary neutral-nation diplomacy targets.
Use their specifically defined influence/alignment mechanics when legal. Their
special foreign-relations classification does not grant KMT possession, income
or asset attribution at setup. No conflicting rule has been identified; the
earlier entry overstated a source-classification question as an unresolved
interpretation. Retain the entry as a resolved reference.

## Closed after checking: not new official errata

These notes prevent earlier misunderstandings from returning as open questions.

| Topic | Source-backed conclusion |
| --- | --- |
| AAA attack and facility/city distinction | Movable AAA attacks and defends (RB §13.1.4 p87). Facility AA is not an airborne defense; city AA is expressly separate (RB §10.6.1 p66, §§10.6.2/10.6.4, §13.2). The duplicate-step issue is closed by the developer correction in RCL-001. |
| Chinese Major strategic naval capacity | KMT/CCP p1 explicitly grant capacity 1 after evolution; this is a national exception to the generic table in RB §11.4.2 p76, not an unknown zero-versus-one choice. |
| Japan lending to Dadao | The explicit permission in Japan p4 and RB §8.7 p52 must not be suppressed by the condensed Japan p3 table. |
| Several tracks on one border | RB §10.6.2 p67 applies bombing damage to all railroads on the selected border. Separate track names do not change that rule. |
| Parenthesized Japanese Light Carriers | Japan p9's parenthesized footnote explains the `(1)` and `(2)` build-queue entries: available once at war with USA. Our earlier claim that no explanatory key existed was wrong. Whether that trigger can occur in a campaign is a scenario question. |
| Ship queues without a starting tile | Units enter the national build queue and are placed at eligible locations; fixed construction-site markers apply to facilities (RB §§8.3.1-8.3.2 pp50-51, §12.1 p79). Ships need an eligible, supplied, beginning-of-turn-owned shipyard and capacity; Capital Ships require a Major Shipyard. No printed starting tile is needed to interpret a national ship queue, and placement is not literally unrestricted. |
| Supposed Kamikaze trigger conflict | RB §15.4 p105 and Japan p4 use USA reaching Wartime Income. Japan p9's parenthesized build-queue footnote belongs to the Light Carrier entries, not the unparenthesized six off-board Kamikaze counters. Our earlier war-with-USA alternative for Kamikaze was a misattribution, not a genuine source conflict. |
| One China objective versus troop award | RB §3.3 p23 has different explicit conditions for the objective and the material award at KMT surrender. Meeting the objective does not by itself award the troops. These are separate clauses, not contradictory triggers. The rules author meant the CCP to need land for the point as well, and v4.4 is to say so ([RCL-034](clarifications.md#rcl-034-one-china-when-the-ccp-holds-no-land)). |
| CCP elimination versus surrender | CCP's never-surrender rule (CCP p1), the no-surviving-units end of the civil war (RB §14.3 p101), and possible revival after a KMT attack on a warlord (§4.9 p30) are distinct concepts; elimination does not imply irreversible surrender. |
| The KMT's war permission after the CCP comes back | RB §5.1 p35 and KMT p2 let the KMT declare war on Chinese warlords or Mongolia, via combat movement, "if CCP previously has been eliminated", and §4.9 p30 says the KMT cannot attack a warlord until the CCP is eliminated. Both describe a past event: once the CCP has had no surviving units (§14.3 p101), the permission lasts for the rest of the game, even after the CCP has units again, for instance through the warlord that a KMT attack makes join the CCP (§4.9). The engine had allowed these attacks only while the CCP had no units; the user confirmed the printed reading on 21 November 2026, answering Q-006. The developer gave the same reading that day: "previously" unlocks the permission "even if currently they have come back" (Global War '36 Enthusiast, 1:12 PM). |
| When a ship's naval supply is fixed | Naval Supply is "Determined when moving Surface Ships" (RB glossary p7): once, as each ship moves, and its -1 movement (RB 9.4.1 p57) holds for that move. The example in 9.4.1 has Japan attack a submarine before moving the fleet whose Supply Path it threatens. So a ship that starts its move in supply keeps its full movement when it sails out of supply, and one that starts out of supply keeps the -1 when it sails back in. The rules author answered so on 12 September 2025, citing the glossary: "That is out of supply, as per the glossary above" and "you dtermine it, just before you move it" (Morten, 4:26 AM, [message](https://discord.com/channels/876158750870863964/1409991574292795392/1415991980395335753), [message](https://discord.com/channels/876158750870863964/1409991574292795392/1415992056710692894)). The program checks the sea zone where the ship starts its move (`allowanceBeforeSurprise` in `src/naval_movement.cpp`). |
| Naval supply judged per sea zone | "Sea zones in a Supply Path are in Naval Supply" (RB glossary p7), and a nation traces its Supply Path from its own Home Country (RB glossary p7, 1.11 p16). So all ships of one nation in a sea zone share one status, and ships of nations on different paths can differ. The developer said the same on 13 September 2025: "Naval supply is determined by sea zone for simplicity" (Global War '36 Enthusiast, 7:46 AM, [message](https://discord.com/channels/876158750870863964/1409991574292795392/1416404654480298077)). The developer's example of FEC and British ships in one sea zone rests on [RCL-026](clarifications.md#rcl-026-naval-supply-of-the-commonwealth-constituents). How often such a path may be interdicted is in [RCL-053](clarifications.md#rcl-053-how-often-a-supply-path-may-be-interdicted). |
| Naval supply of Free France and Vichy | Naval Supply is "Applicable for Major Powers" (RB glossary p7), and its -1 movement falls on "Major Powers' Surface Ships" (RB 9.4.1 p57, 11.4 p76). Free France and Vichy are Minor Powers (RB 4.1-4.3 p26; Vichy p1), so neither needs naval supply. RB 13.1.6 p89 leaves out "Major Powers'", but Naval Supply itself applies to Major Powers only. The developer answered MadManDan's question for Free France on 13 September 2025: "No, they do not. This will be clarified." (Global War '36 Enthusiast, 7:48 AM, [message](https://discord.com/channels/876158750870863964/1409991574292795392/1416405135931867137)). Vichy, asked about by Von_Dox on 12 and 13 September and not answered, falls under the same text. |

## Answered in the channel, October 2025 to December 2026

A first pass over the channel called these 24 genuine clarifications. The printed
rules answer each of them, and the developer's word agrees. GWE is Global
War '36 Enthusiast; times are America/Chicago.

| Question | The printed answer | The developer's word |
| --- | --- | --- |
| May aircraft on Maritime Air Patrol be attacked alone while every ship with them is an escort? | Yes: enemy units may ignore the escorts "when attacking other units in that sea zone" (RB 9.4.5 p60). | GWE, 5 October 2025, 3:57 AM |
| Do escorts fire when the interdiction fails? | Yes: they fire "After the attacker's interdiction roll", with no condition (RB 12.5 p81). | The Warden, 6 December 2025, 1:10 PM: "They still fire" |
| Do free technology stages count as the one roll for a technology in a Calendar Turn? | No: RB 8.2 p45 limits rolls, and a free stage is no roll. Stage III still waits for July 1939 ([RCL-028](clarifications.md#rcl-028-call-to-arms-winter-war-and-the-july-1939-limit-on-stage-iii)). | The Warden, 17 January 2026, 1:21 PM |
| May a player see one diplomacy roll before choosing the next nation? | Yes: a phase's actions may be performed "in any order" (RB 7.3 p44), and each roll is for one nation (RB 8.8 p53). | GWE, 21 January 2026, 5:19 PM: "it's okay for you to roll and see" |
| How many diplomatic relationships may a nation keep? | As many as the Major Factories it possesses, damaged or not; only undamaged ones give a roll (RB 8.8 p53). | GWE, 26 January 2026, 8:05 PM |
| May an enemy submarine in a fleet's own sea zone interdict the fleet's Naval Supply? | Yes: any sea zone of a Supply Path that contains a non-Submerged submarine will do (RB 12.5 p80). | The Warden, 10 February 2026, 5:30 PM |
| Does income from diplomacy count for Triumph of Capitalism? | Yes: the objective compares incomes "including bonuses" (RB 3.3 p23), and diplomacy gives "bonus income" (RB 8.8 p53). | GWE, 13 February 2026, 3:47 AM |
| Do submarines that raid defend like other submarines? | Yes: RB 9.4 p57 and RB 10.7 p68 give one rule for all defending submarines. | GWE, 18 February 2026, 8:48 PM |
| Does a nation keep a captured ship that it has not the technology to build? | Yes: on 10-12 the ship is "Captured by Attacking player" with no further condition (RB 12.6 p81). | The Warden, 26 February 2026, 5:32 PM |
| What tells a port, a dockyard and a shipyard apart? | The tables of RB 13.2.3 to 13.2.5 pp94-96: all give supply, and the major ones take ships in port; dockyards also repair; shipyards also build. | GWE, 23 April 2026, 2:58 PM |
| May Italy go on attacking Abyssinia after Abyssinia has won? | Yes: the two begin at war (RB 14.2 p100), and nations at war do not go back to neutrality unless a rule says so (RB 5.1 p36). | GWE, 23 April 2026, 4:23 PM |
| Does a closed strait stop Supply Paths as well as ships? | Yes: a Supply Path uses a strait with its possessor's permission (RB 1.11 p16), and the USSR needs a printed exception to trace one through the closed Turkish Straits (RB 1.8 p15). | GWE, 9 November 2025, 9:13 PM: "You need the owner of the strait to give you permission to use the strait as a supply path." |
| How much damage destroys a Chinese city that has become a Major Power's capital? | 60 instead of 45, unless it was destroyed before, for a destroyed city stays destroyed (RB 10.6.2 p67; RB 14.3.1 p101). | GWE, in a message of 26 June 2026 that Jambaaro (member) showed on 25 July. On 26 July, 8:13 AM, Morten agreed that "Major Power Capitals" (RB 10.6.2 p67) should read "Victory Cities", in a version after v4.4; Nanking is one from the start (RB 3.2 p20). |
| What do defenders get in a surrounded city with a Fortification? | Infantry-class units get +2 and -1 in the first combat round and -1 afterwards (RB 0.5 p9; RB 1.7.7 p13; RB 13.2.6 p97). | GWE, 6 July 2026, 5:27 PM |
| May ships go in port in a land zone captured this turn? | Yes: RB 11.1 p74 excepts going in port. Ships that bombarded or landed units there may go in port nowhere else (RB 11.5 p77). | The Warden, 25 July 2026, 11:25 AM |
| Improved Construction: which stages can be condensed, and what gets the discount? | The first two stages; either the condensing or the discount; and a ship under way gets the discount on the stages it has left (RB 8.2.1 p46). | The Warden, 16 August 2026, 12:00 PM: "Yes, Yes, Yes" |
| What may a submarine do against an amphibious assault that brings no screening force? | Fight all the ships for one combat round as they enter, without scrambles (RB 9.4 p57 and its example; RB 10.4 p63). | GWE, 1 September 2026, 7:37 AM |
| Does a Target Selection number count when terrain lowers the attack value below it? | No: Target Selection chooses the casualty of a hit "within a certain range" (RB glossary p8), and a roll above the attack value is no hit (RB 10.1 p61). | GWE, 14 October 2026, 5:50 PM |
| Do attacking aircraft set off a Fortification? | Yes: it protects against "Enemy units", airborne assaults included (RB 13.2.6 p96). | GWE, 23 November 2026, 5:02 AM |
| May a damaged facility be upgraded? | Yes: the conditions of an upgrade do not mention damage (RB 8.4 p51; RB 12.3 p80). | GWE, 3 December 2026, 7:19 PM: "There is no rule against it" |
| May a fleet that entered a sea zone in peace declare war later in the same phase? | Yes: war may be declared on a Major Power "at any time" (RB 5.1 p35). | The Warden, 6 December 2026, 1:21 PM |
| May a Battlecruiser designated as a raider attack alone? | Yes: it may not attack "together with other units", and in the example it attacks two Naval Transports by itself (RB 9.4.4 p59). | GWE, 9 December 2026, 6:47 PM |
| Does Japan collect its peacetime bonus while at war with the USSR? | No: the wartime bonus takes its place "When at war with a Major Power" (Japan p2). | The Warden, 11 December 2026, 8:54 PM |
| May a Fortification face a sea zone? | Yes: it goes on the "Border of any possessed land zone" and protects against amphibious assaults (RB 13.2.6 pp96-97). | The Warden, 12 December 2026, 2:45 PM |

## RCL-011: construction bombing, three-point setbacks

**Status: closed after checking the explicit examples, 22 October 2026.**

**Source:** RB §8.3.2 p51.

**Issue to report:** the prose says a facility under construction may take up to
three damage before further damage pushes it back. The examples require each
full three damage to cause a setback: a Major Factory at stage 2 takes five
damage and becomes stage 3 with two damage; six damage removes it entirely.
A four-point setback threshold would contradict those examples.

**Resolution:** follow both explicit examples: every full three
damage moves construction back one stage; the remainder is damage requiring
repair before construction can advance. A setback past the starting stage
removes the project. No refund or subtraction of historical paid IPP is implied.
This is an example-supported reading, not a user or publisher-issued ruling.
The wording remains useful to report to the developers.

## RCL-021: Upgrading a unit aboard a transport

**Status: closed after checking, 23 November 2026.** First recorded on
5 November 2026 as an interpretation the user adopted, and its part on ships at
sea on 6 November 2026.

**Sources:** RB §8.4 p51 (upgrades); §12.3 p80 (placing upgrades, and an
upgrade that cannot reach a suitable unit); §11.3.1 p75, §11.4.1 p76 and §11.5
pp77-78 (cargo still aboard; a ship in port); §13.1.1 p83 and §13.1.2 pp84-85
(unit classes); §13.1.5 pp88-89 and §13.1.6 p92 (what each transport carries).

**The question it answered.** An upgrade replaces one of a nation's units with a
better unit in the Place Units Phase (RB §8.4). If that unit is still aboard a
transport then, may the upgrade be placed when the transport may not carry the
upgraded unit, and may it be placed while the transport is a ship at sea?

**Source-backed conclusion:**

1. **A unit can be aboard a transport in the Place Units Phase.** An air
   transport may unload its cargo in a Friendly-possessed land zone but need not
   (RB §11.3.1). A naval transport may go in port with its cargo aboard
   (RB §11.5). A unit of an Aligned member of the transport owner's alliance
   boards on its own Player Turn, travels on the owner's and leaves only on its
   own next one (RB §§11.3.1, 11.4.1).
2. **Not aboard a ship at sea.** RB §12.3 requires a Supply Path to the land
   zone the upgraded unit is in. A ship in port is located in the land zone of
   its Naval Facility (RB §11.5, p78), and its cargo with it; a ship at sea and
   its cargo are in a sea zone, which is no land zone. So an upgrade cannot
   reach a unit aboard a ship at sea.
3. **Not into cargo the transport may not carry.** An Air Transport carries one
   infantry-class unit (RB §13.1.5, p88), a Heavy Air Transport one
   infantry-class unit, one Artillery or one Anti-aircraft Artillery (p89), and
   a Naval Transport two infantry-class units, or one infantry-class unit and
   one other land unit or Strategic Rocket (RB §13.1.6, p92). Militia and
   Infantry are infantry-class (RB §13.1.1); Motorized Infantry is vehicle-class
   (RB §13.1.2). An upgrade that would leave a transport carrying a unit it may
   not carry cannot replace that unit: an Infantry aboard an Air Transport may
   not become Motorized Infantry, and of two Infantry aboard one Naval Transport
   only one may.
4. **Such an upgrade waits.** An upgrade that cannot reach a suitable unit
   stays on the build queue until a Supply Path reaches a suitable unit in a
   later Place Units Phase (RB §12.3).

Other upgrades of carried units are allowed: an Infantry aboard a Naval
Transport in port may become Motorized Infantry when nothing else aboard is
outside the infantry class, and a Militia aboard an Air Transport may become
Infantry. No rule makes cargo leave its transport before the Place Units Phase,
so it may stay aboard; the user kept that choice open on 5 November 2026 because
staying aboard can be better, as carpet bombing attacks only land units
(RB §10.6.5, p68).

Examples: a KMT Air Transport landed in Sikang still carries an Infantry in the
KMT's Place Units Phase, and the KMT has bought an upgrade to Motorized
Infantry; the upgrade is offered only on an Infantry not aboard a transport, or
aboard one that could carry the result. A Japanese Naval Transport at sea off
Tokyo carries an Infantry and a Militia, and Japan has bought an upgrade for
each; neither is offered for them until the ship is in port or the units are
ashore.

The program has followed this reading since 6 November 2026:
`upgradeUnitLegal` (`src/economy.cpp`) offers an upgrade on a unit only if the
unit is in a land zone that a Supply Path reaches and if `upgradeKeepsCargo`
finds that its transport, if it has one, could still carry its cargo; the tests
`upgradesKeepCargo` and `upgradesWaitAtSea` (`tests/economy_tests.cpp`) check
both parts.
