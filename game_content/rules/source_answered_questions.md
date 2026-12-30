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

The [last table](#answered-in-the-channel) lists the questions asked in the game's `v4_3-general-discussion`
channel up to 27 December 2026 that the printed rules answer.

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
| Naval transports | A transport is a Surface Ship. RB §0.2 pp7–8 expressly excludes it from Warships. [RCL-118](clarifications.md#rcl-118-german-and-soviet-transports-in-the-danish-straits) asks only about passage. |
| Extra factories from objectives | A zone may have several factories (RB §13.2.1 p93). Lebensraum places its two Minor Factories in different qualifying cities (§3.3 p21). Neither needs to be empty. |
| Lend-lease for a city repair | RB §8.6 p51 distinguishes cities and facilities. Section 8.7 p52 allows aid for a facility repair. [RCL-106](clarifications.md#rcl-106-heavy-strategic-bombers-and-a-citys-anti-aircraft-artillery) confirms a city is outside that class. |
| Research rolls | RB §8.2 p45 prints minimum rolls. An 8+ succeeds on 8 through 12. [Q-028](../../docs/questions.md#q-028-should-a-research-attempt-pass-on-a-high-roll-as-the-technology-chart-prints) concerns the training engine. |
| AAA attack and facility/city distinction | Movable AAA attacks and defends (RB §13.1.4 p87). Facility AA is not an airborne defense; city AA is expressly separate (RB §10.6.1 p66, §§10.6.2/10.6.4, §13.2). The duplicate-step issue is closed by the developer correction in RCL-001. |
| Chinese Major strategic naval capacity | KMT/CCP p1 explicitly grant capacity 1 after evolution; this is a national exception to the generic table in RB §11.4.2 p76, not an unknown zero-versus-one choice. |
| Japan lending to Dadao | The explicit permission in Japan p4 and RB §8.7 p52 must not be suppressed by the condensed Japan p3 table. |
| Several tracks on one border | RB §10.6.2 p67 applies bombing damage to all railroads on the selected border. Separate track names do not change that rule. |
| Parenthesized Japanese Light Carriers | Japan p9's parenthesized footnote explains the `(1)` and `(2)` build-queue entries: available once at war with USA. Our earlier claim that no explanatory key existed was wrong. Whether that trigger can occur in a campaign is a scenario question. |
| Ship queues without a starting tile | Units enter the national build queue and are placed at eligible locations; fixed construction-site markers apply to facilities (RB §§8.3.1-8.3.2 pp50-51, §12.1 p79). Ships need an eligible, supplied, beginning-of-turn-owned shipyard and capacity; Capital Ships require a Major Shipyard. No printed starting tile is needed to interpret a national ship queue, and placement is not literally unrestricted. |
| Supposed Kamikaze trigger conflict | RB §15.4 p105 and Japan p4 use USA reaching Wartime Income. Japan p9's parenthesized build-queue footnote belongs to the Light Carrier entries, not the unparenthesized six off-board Kamikaze counters. Our earlier war-with-USA alternative for Kamikaze was a misattribution, not a genuine source conflict. |
| One China objective versus troop award | RB §3.3 p23 has different explicit conditions for the objective and the material award at KMT surrender. Meeting the objective does not by itself award the troops. These are separate clauses, not contradictory triggers. The rules author meant the CCP to need land for the point as well, and v4.4 is to say so ([RCL-034](clarifications.md#rcl-034-one-china-when-the-ccp-holds-no-land)). |
| CCP elimination versus surrender | CCP's never-surrender rule (CCP p1), the no-surviving-units end of the civil war (RB §14.3 p101), and possible revival after a KMT attack on a warlord (§4.9 p30) are distinct concepts; elimination does not imply irreversible surrender. |
| The KMT's war permission after the CCP comes back | RB §5.1 p35 and KMT p2 let the KMT declare war on Chinese warlords or Mongolia, via combat movement, "if CCP previously has been eliminated", and §4.9 p30 says the KMT cannot attack a warlord until the CCP is eliminated. Both describe a past event: once the CCP has had no surviving units (§14.3 p101), the permission lasts for the rest of the game, even after the CCP has units again, for instance through the warlord that a KMT attack makes join the CCP (§4.9). The engine had allowed these attacks only while the CCP had no units; the user confirmed the printed reading on 21 November 2026, answering Q-006. The developer gave the same reading that day: "previously" unlocks the permission "even if currently they have come back" (Global War '36 Enthusiast, [1:12 PM](https://discord.com/channels/876158750870863964/1409991574292795392/1573778212910272533)). |
| When a ship's naval supply is fixed | Naval Supply is "Determined when moving Surface Ships" (RB glossary p7): once, as each ship moves, and its -1 movement (RB 9.4.1 p57) holds for that move. The example in 9.4.1 has Japan attack a submarine before moving the fleet whose Supply Path it threatens. So a ship that starts its move in supply keeps its full movement when it sails out of supply, and one that starts out of supply keeps the -1 when it sails back in. The rules author answered so on 12 September 2025, citing the glossary: "That is out of supply, as per the glossary above" and "you dtermine it, just before you move it" (Morten, [4:26 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1415991980395335753) and [4:26 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1415992056710692894)). The program checks the sea zone where the ship starts its move (`allowanceBeforeSurprise` in `src/naval_movement.cpp`). |
| Naval supply judged per sea zone | "Sea zones in a Supply Path are in Naval Supply" (RB glossary p7), and a nation traces its Supply Path from its own Home Country (RB glossary p7, 1.11 p16). So all ships of one nation in a sea zone share one status, and ships of nations on different paths can differ. The developer said the same on 13 September 2025: "Naval supply is determined by sea zone for simplicity" (Global War '36 Enthusiast, [7:46 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416404654480298077)). The developer's example of FEC and British ships in one sea zone rests on [RCL-026](clarifications.md#rcl-026-naval-supply-of-the-commonwealth-constituents). How often such a path may be interdicted is in [RCL-053](clarifications.md#rcl-053-how-often-a-supply-path-may-be-interdicted). |
| Naval supply of Free France and Vichy | Naval Supply is "Applicable for Major Powers" (RB glossary p7), and its -1 movement falls on "Major Powers' Surface Ships" (RB 9.4.1 p57, 11.4 p76). Free France and Vichy are Minor Powers (RB 4.1-4.3 p26; Vichy p1), so neither needs naval supply. RB 13.1.6 p89 leaves out "Major Powers'", but Naval Supply itself applies to Major Powers only. The developer answered MadManDan's question for Free France on 13 September 2025: "No, they do not. This will be clarified." (Global War '36 Enthusiast, [7:48 AM](https://discord.com/channels/876158750870863964/1409991574292795392/1416405135931867137)). Vichy, asked about by Von_Dox on 12 and 13 September and not answered, falls under the same text. |

## Answered in the channel

These questions were asked as if the rules left them open, but the printed text
answers them. They stand in the order of the rulebook. The last column links the
answer given in the channel. GWE is Global War '36 Enthusiast; GWE and The
Warden are developers, Silk is the Tournament Moderator.

| Rule | Question | The printed answer | In the channel |
| --- | --- | --- | --- |
| RB 1.7.2 | May a Motorized Infantry of the Deutsches Afrika Korps (DAK) tow another artillery through desert? | No: "All land units immediately end their movement" when they enter desert; only DAK units are excepted (RB 1.7.2 p12). | The Warden, [20 Sep 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1551447120010285138) |
| RB 1.7.7 | What do defenders get in a surrounded city with a Fortification? | Infantry-class units get +2 and -1 in the first combat round and -1 afterwards (RB 0.5 p9; RB 1.7.7 p13; RB 13.2.6 p97). | GWE, [6 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1523817813612167268) |
| RB 1.11 | Does a closed strait stop Supply Paths as well as ships? | Yes: a Supply Path uses a strait with its possessor's permission (RB 1.11 p16), and the USSR needs a printed exception to trace one through the closed Turkish Straits (RB 1.8 p15). | GWE, [9 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437278898978164806): "You need the owner of the strait to give you permission to use the strait as a supply path." |
| RB 3.2 | Does destroying a city take the point of a strategic objective from the nation that holds it? | No: destroyed cities still count for strategic objectives (RB 10.6.2 p67). Only a Victory City loses its own point (RB 3.2 p20). | The Warden, [9 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1558269770908827649) |
| RB 3.3 | Does income from diplomacy count for Triumph of Capitalism? | Yes: the objective compares incomes "including bonuses" (RB 3.3 p23), and diplomacy gives "bonus income" (RB 8.8 p53). | GWE, [13 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1471805033975910551) |
| RB 4.6 | May the CCP or the KMT Align before it has evolved? | No: "Until evolved, CCP and KMT do not Align with anyone" (RB 14.3.1 p101). v4.4 is to say so in RB 4.6 too. | GWE, [29 Mar 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1487975494837080105) |
| RB 4.7 | Who controls Finland when the USSR attacks it after the Molotov-Ribbentrop Pact was broken? | Germany: it is enough that the Pact "has been signed" (RB 4.7 p29). | Memelord (member), [7 May 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1502044644136058880) |
| RB 4.11.2 | May ships that become Vichy's, and were already in the sea zone next to Southern France, still move that turn? | No: "No further movement this turn"; they may go in port in Southern France (RB 4.11.2 p32). | GWE, [7 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1425073290212540527) |
| RB 4.11.3 | May Germany take a part of Vichy's income? | No: either Germany or Vichy collects it (RB 4.11.3 p34). | Shadow10ac (member), [2 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1489467645085351957) |
| RB 5.1 | May a fleet that entered a sea zone in peace declare war later in the same phase? | Yes: war may be declared on a Major Power "at any time" (RB 5.1 p35). | The Warden, [6 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1579216152679288905) |
| RB 5.1 | May the USA declare war on a Turkey that Great Britain controls? | Yes, for 10 IPP: a controlled Minor Power is not in the controller's Alliance unless RB 4.3 p26 lists it (RB 5.1 p36). | GWE, [20 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441254997143715951) |
| RB 5.1 | Does the interdiction of a Supply Path without Lend-lease let the USA declare war, as that of Lend-lease does? | No: RB 5.1 p36 names only "an Allied Lend-lease delivery". v4.4 is to count every interdiction of an Allied Major Power. | The Warden, [6 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446944837395021945); GWE, [7 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1447428668845592590) |
| RB 6.4 | Does the USSR break the Molotov-Ribbentrop Pact when it interdicts German Lend-lease? | No: the Pact forbids attacks (RB 6.4 p40), and neutral units may interdict (RB 12.5 p80). | The Veteran (member), [11 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437694757278060615) |
| RB 7.3 | May a player see one diplomacy roll before choosing the next nation? | Yes: a phase's actions may be performed "in any order" (RB 7.3 p44), and each roll is for one nation (RB 8.8 p53). | GWE, [21 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1463674423180656796): "it's okay for you to roll and see" |
| RB 8.2 | Do free technology stages count as the one roll for a technology in a Calendar Turn? | No: RB 8.2 p45 limits rolls, and a free stage is no roll. Stage III still waits for July 1939 ([RCL-028](clarifications.md#rcl-028-call-to-arms-winter-war-and-the-july-1939-limit-on-stage-iii)). | The Warden, [17 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1462165039007011002) |
| RB 8.2.1 | Improved Construction: which stages can be condensed, and what gets the discount? | The first two stages; either the condensing or the discount; and a ship under way gets the discount on the stages it has left (RB 8.2.1 p46). | The Warden, [16 Aug 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1538593320853446666): "Yes, Yes, Yes" |
| RB 8.4 | May a damaged facility be upgraded? | Yes: the conditions of an upgrade do not mention damage (RB 8.4 p51; RB 12.3 p80). | GWE, [3 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1578219113451360451): "There is no rule against it" |
| RB 8.4 | Do Militia upgrades sent as Lend-lease count towards the limit of two a turn? | Not for the sender, but for the receiver: the limit is on upgrading Militia (RB 8.4 p51). | GWE, [18 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1462529849263526110) |
| RB 8.6 | May a damaged city be repaired? | Yes, until it has taken its maximum damage (RB 8.6 p51). | MadManDan (Commander), [18 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1583651301374431396) |
| RB 8.7 | When must the receiver of a lent unit be named that takes several turns to build? | When its construction starts: it is produced "for the purpose of lending", and its recipient has to be specified (RB 8.7 p52). | GWE, [3 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1489670273778323496); The Warden, [21 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1573763302339649558) |
| RB 8.8 | How many diplomatic relationships may a nation keep? | As many as the Major Factories it possesses, damaged or not; only undamaged ones give a roll (RB 8.8 p53). | GWE, [26 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1465528165341593705) |
| RB 8.8 | Does diplomacy open straits and canals? | No: stage 1 opens Naval Facilities (RB 8.8 p53), and a strait is no facility (RB 13.2 p92). | GWE, [8 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1425427187242373130) |
| RB 8.8 | Do ships get the +1 movement of a port that diplomacy opened? | No: stage 1 gives going in port and the Supply Path (RB 8.8 p53); the bonus is for the possessor and nations Aligned with it (RB 13.2.3 p94). | The Veteran (member), [21 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1441662577477419028) |
| RB 9.3 | May Soviet aircraft fly over the land of a CCP that has not evolved? | No: it is neither Aligned nor controlled (RB 9.3 p55; RB 14.3.1 p101). International Red Aid is the exception (USSR p5). | Hyaw (member), [12 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1438335943873396756); GWE, [8 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1459041465496899709), that the CCP is not controlled |
| RB 9.4 | What may a submarine do against an amphibious assault that brings no screening force? | Fight all the ships for one combat round as they enter, without scrambles (RB 9.4 p57 and its example; RB 10.4 p63). | GWE, [1 Sep 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1544325414929825872) |
| RB 9.4.2 | Is a fleet that assaults two land zones from one sea zone one continuing force? | Yes: the attacker makes one screening force and one continuing force (RB 9.4.2 p58). | GWE, [10 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1459682606537900173) |
| RB 9.4.4 | May a Battlecruiser designated as a raider attack alone? | Yes: it may not attack "together with other units", and in the example it attacks two Naval Transports by itself (RB 9.4.4 p59). | GWE, [9 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1580385385945497633) |
| RB 9.4.5 | May aircraft on Maritime Air Patrol be attacked alone while every ship with them is an escort? | Yes: enemy units may ignore the escorts "when attacking other units in that sea zone" (RB 9.4.5 p60). | GWE, [5 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1424319635364253727) |
| RB 9.4.6 | Does a blockade of the Mediterranean sea zone next to Istanbul close its Minor Shipyard, which lies behind the strait? | Yes: the map draws it on that sea zone (RB 9.4.6 p60). | GWE, [30 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1444808578501181582) |
| RB 10.1 | Does a Target Selection number count when terrain lowers the attack value below it? | No: Target Selection chooses the casualty of a hit "within a certain range" (RB glossary p8), and a roll above the attack value is no hit (RB 10.1 p61). | GWE, [14 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1560062361493045269) |
| RB 10.1 | When does a land zone taken without a fight change possession, and close its convoy line? | In the Combat Phase, in the order the attacker chooses (RB 10.1 p61; RB 10.10 p73). | GWE, [20 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1573406098596171797) |
| RB 10.2 | May the attacker decline a Target Selection hit? | No: such units "assign casualties the opposing player must remove" (RB 10.2 p62). | The Veteran (member), [5 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1490237369000132608) |
| RB 10.3 | May ships that leave a blockaded port to fight go back into it? | No: they "Must retreat to adjacent sea zones" (RB 10.3 p62), and no ship goes in port at a blockaded facility (RB 9.4.6 p60). | Adalwolf (member), [31 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1455895760443801740) |
| RB 10.4 | May the defender scramble into the battle with a screening force? | Yes: in the example Japan does (RB 10.4 p63). | Asked by Gorbon (member), [11 Nov 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1437873405830500565); nobody answered |
| RB 10.4 | May German Fighters scramble to defend Vichy? | No: they need a Friendly unit or facility there (RB 10.4 p63), and Vichy Aligns only after the Combat Phase (RB 4.11.3 p34). | GWE, [20 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1452092037573902518) |
| RB 10.6 | May Seaplanes in a port attack hit a Naval Transport while another unit defends? | No: only when it is "the only surviving Enemy unit" (RB 10.6 p65). | GWE, [13 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1460634622785486979), after asking Morten |
| RB 10.7 | Do submarines that raid defend like other submarines? | Yes: RB 9.4 p57 and RB 10.7 p68 give one rule for all defending submarines. | GWE, [18 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1473873970980716555) |
| RB 10.8.3 | May artillery and vehicles land in the second round when only units that attacked over land survived the first? | Yes: "At least one land unit has to survive", whichever way it came (RB 10.8.3 p70). | GWE, [6 Oct 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1557028817657274541) |
| RB 10.10 | Do attacking aircraft land before the land zone changes possession? | Yes: RB 10.10 p73 lands them first. | GWE, [7 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1458430691829092362) |
| RB 10.10.3 | Does Cape Town stay Home Country once Great Britain has taken London back? | Until Great Britain moves its Capital back, which it may but need not do (RB 10.10.3 p73). | MadManDan (Commander), [24 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1431313424075460619) |
| RB 11.1 | May ships go in port in a land zone captured this turn? | Yes: RB 11.1 p74 excepts going in port. Ships that bombarded or landed units there may go in port nowhere else (RB 11.5 p77). | The Warden, [25 Jul 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1530612053516226660) |
| RB 12.5 | Do escorts fire when the interdiction fails? | Yes: they fire "After the attacker's interdiction roll", with no condition (RB 12.5 p81). | The Warden, [6 Dec 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1446941985045876899): "They still fire" |
| RB 12.5 | May an enemy submarine in a fleet's own sea zone interdict the fleet's Naval Supply? | Yes: any sea zone of a Supply Path that contains a non-Submerged submarine will do (RB 12.5 p80). | The Warden, [10 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1470924941959499911) |
| RB 12.6 | Does a nation keep a captured ship that it has not the technology to build? | Yes: on 10-12 the ship is "Captured by Attacking player" with no further condition (RB 12.6 p81). | The Warden, [26 Feb 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1476723585031602207) |
| RB 13.2.2 | Do bases need a Supply Path for their movement bonus? | Yes, so the Airbase on Sardinia, an island without a port, gives none (RB 13.2.2 p93). GWE proposes to drop it. | GWE, [17 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1572254059530944716) and [19 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1572964789989146675) |
| RB 13.2.3 | What tells a port, a dockyard and a shipyard apart? | The tables of RB 13.2.3 to 13.2.5 pp94-96: all give supply, and the major ones take ships in port; dockyards also repair; shipyards also build. | GWE, [23 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1496963428764483686) |
| RB 13.2.6 | Do attacking aircraft set off a Fortification? | Yes: it protects against "Enemy units", airborne assaults included (RB 13.2.6 p96). | GWE, [23 Nov 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1574379657040494734) |
| RB 13.2.6 | May a Fortification face a sea zone? | Yes: it goes on the "Border of any possessed land zone" and protects against amphibious assaults (RB 13.2.6 pp96-97). | The Warden, [12 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581411687771279481) |
| RB 14.2 | May Italy go on attacking Abyssinia after Abyssinia has won? | Yes: the two begin at war (RB 14.2 p100), and nations at war do not go back to neutrality unless a rule says so (RB 5.1 p36). | GWE, [23 Apr 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1496985113341202533) |
| RB 15.4 | May Japan declare war in its Production Phase and still make its Surprise Attack? | No: the attack is itself the declaration of war (RB 15.4 p106). | GWE, [10 Jan 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1459682735336591475) |
| RB 15.7 | Does Low Morale end in the middle of the KMT's Combat Phase, once its land is worth 13 IPP? | Yes: a Major Power has no Low Morale, and only Decentralized Production may still be used that turn (RB 14.3.1 p101). | The Veteran (member), [10 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1514370786939506738); Silk, [10 Jun 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1514426509232832674) |
| Japan p2 | Does Japan collect its peacetime bonus while at war with the USSR? | No: the wartime bonus takes its place "When at war with a Major Power" (Japan p2). | The Warden, [11 Dec 2026](https://discord.com/channels/876158750870863964/1409991574292795392/1581142192196427899) |
| USSR p3 | Has the USSR lost its income from the Molotov-Ribbentrop Pact and from Lend-lease, which its v4.3 sheet does not print? | No: a misprint. The sheet v4.3.1 prints both. | GWE, [8 Oct 2025](https://discord.com/channels/876158750870863964/1409991574292795392/1425452934677790741) |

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
