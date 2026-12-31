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

## Table choices

The host picks [table rulings](rulings.json) when starting the game.
`loadWorld` checks them and keeps them with the save.
Open an RCL number during setup or under **Table rulings** to read the
[clarification](../../rules/clarifications.md#issue-index). The
[unsent questions](../../rules/html/index.html#developer-questions) give
examples. A default governs only this game.

- `islands` assigns the six colonies to FEC by default (Terrain Glossary p3).
  Choose Great Britain for any subset (RCL-116).
- `australia` shares Asia’s allowance by default. The alternatives are a
  separate allowance of one or no strategic movement (RCL-117). For new
  construction, Panama defaults to North America, with South America as
  the other choice. East Indies and New Guinea default to Asia. The host
  can disable strategic movement there. Hispaniola uses North America
  (RCL-126, 127).
- `rivers` allows a transfer within a land zone (Q-044, RCL-125). With continuous
  waterways, a unit can follow Tibet–Sikang–Yunnan, but continuing to
  Kweichow requires switching channels. The same choice applies to supply
  (RB §§1.11 p16, 11.2 pp74–75, `traceSupply` and `validateSingleRoute`
  in `src/movement.cpp`).

[National charts](charts.json) list source pages by unit group and
national exceptions. `world::catalog` expands the common rows of the
[shared catalog](../../catalog/gw36_v43/build_charts.json) at load time.
The training catalog stays fixed.

The world game treats 7+, 8+ and 9+ as minimum research rolls (RB p45).
The [research guide](technologies.json) summarizes each benefit in play.
The host can reverse that comparison. The first invasion by a foreign
major power opens Chinese truce negotiations even when China declared
war first (RCL-131). The campaign keeps its existing comparison and truce trigger
(Q-027, Q-028).

Other disputed defaults keep the printed Istanbul ports separate, enforce
the one-militia limit in non-original Chinese holdings and allow defending
submarines to refuse ordinary hits. Attrition alone cannot start a war.
A Japanese declaration triggers the US China bonus. Vichy cannot attack
Free French ships in another Ally’s port. A patrolling fighter in the
approach sea takes no part in the port battle. Troops unable to leave a
compulsorily liberated territory are eliminated (RCL-049, 077–079,
083–085, 112).

## National turns

`worldRules` in [rules.cpp](../../../src/world/rules.cpp) runs the shared
engine with these world-specific decisions. The browser pairs the
[national summaries](nations.json) with the current declaration restrictions
from `mayDeclareWar` in [politics.cpp](../../../src/politics.cpp).

- [Income](../../../src/world/economy.cpp) follows RB §§5.1–5.4 pp35–37,
  12.9 p82 and each national sheet’s income tables. Rearmament rolls change
  the income rate. The treasury receives it at the end of the turn.
  By default, retaking Soviet home territory restores only the production
  lost there. Hosts may require new rolls instead (RCL-139).
  Japan’s attack on an originally neutral country counts even after it
  aligns. The East Indies trigger one US roll for the Netherlands (RCL-025,
  103). The host can count one per country per turn instead.
  Japan loses one US oil IPP per peacetime turn that it moves into land
  to attack. Artillery and rocket fire leave the unit in place (Japan p2).
- [Production](../../../src/world/production.cpp) keeps separate treasuries.
  Great Britain, FEC and ANZAC share one [research allowance](../../../docs/engine/economy.md#6-research)
  and technology levels (Great Britain p1, RCL-075). Factory rolls start
  at 10 IPP for the USA and 15 IPP for the USSR, including opening income
  increases (RB §§8.1–8.2 p45). The USSR can use Rapid Industrialization
  and Molotov–Ribbentrop rolls earlier (USSR pp2, 4, RB §6.4 p40). `spendResearchRoll`
  uses these first to preserve factory movement.
  The default applies new discounts to unpaid stages, except that
  combining stages precludes the Improved Construction discount. For the
  Motherland reduces Soviet payments only during the first wartime
  Production phase. Hosts can lock prices at purchase or apply the Soviet
  discount to entire new orders (USSR p5, RCL-137, 138).
  National placement exceptions follow RB §§1.12 p17 and 13.1 p84.
  Repairing a city normally restores the income
  lost to its current damage (RCL-073).
- **Call to Arms and Winter War.** Neither grants Stage III before July 1939
  (RB pp23, 45, 106, RCL-028). [Q-072](../../rules/html/index.html#Q-072)
  defaults to losing an advance when no eligible technology remains.
  The alternative holds only advances blocked by the date. **Nations**
  shows the balance. `bonusTechnology` in [victory.cpp](../../../src/world/victory.cpp)
  reopens it in that nation’s July Production phase.
- Before becoming major powers, the KMT can buy and place artillery and
  anti-aircraft artillery in Yunnan while the Burma Road is open. The CCP
  needs undamaged rail to Soviet land for these purchases. Its 2 IPP
  income bonus requires a link to Soviet Home Country since turn start
  (KMT p3, CCP pp2–3, RCL-004).
- [Lend-lease](../../../src/economy_lendlease.cpp) starts at the producing
  factory or shipyard, even on a detour (RCL-035). Free France receives at
  its capital (sheet p1). Germany can fund one Vichy ship payment in lieu
  of other aid that turn (RB §4.11 p33, §8.7 p52). The table defaults to
  facility repairs only (RB §§8.6–8.7 pp51–52). If the recipient ceases to exist,
  undelivered pieces return to the sender next turn (RCL-072). The table
  refunds unspent aid payments at the same time. Hosts can keep both in
  the queue under RB §12.4 p80. An already delivered Militia upgrade passes
  to the power absorbing the recipient unless the host chooses expiry
  ([Q-073](../../rules/html/index.html#Q-073), `inheritQueue` in
  [relations.cpp](../../../src/world/relations.cpp)). A defeated Spanish
  faction loses its unused upgrades in either case.
- [Relations](../../../src/world/relations.cpp) and
  [diplomacy](../../../src/world/diplomacy.cpp) handle declarations, treaties,
  control, alignment and annexations (RB §§4–6 pp26–42, 8.8 p53). A neutral
  defender gets a player for battle decisions before control changes.
  A controlled minor can counterattack its enemies across the border,
  including Turkey against the USSR (RB §4.5 p27). The closest Axis
  homeland is measured in map steps. By default, a common
  war permanently aligns major allies (RCL-087). Major powers at war block
  aid between their alliances (RB §5.1 p36). Losing a major factory can
  force a recall. Damage alone only costs the roll (RB §8.8 p53, RCL-059).
  Diplomats can visit controlled neutrals. Transports using diplomatic
  ports must arrive empty by default (RCL-062, 098). Improved Logistics
  gives one anti-diplomacy roll in Production. A 1 or 2 clears another
  major’s stages with one neutral. Hosts can require war and supply for
  this roll (RCL-136). Breaking the Moscow
  peace defaults to resuming the war. Hosts can require a fresh attack
  instead (RCL-130). When the USSR attacks Bulgaria, Hungary or
  Romania, only the one attacked aligns with Germany, including if
  already controlled (RB §4.7 p28, RCL-089, 101).
- [Succession](../../../src/world/succession.cpp) resolves French surrender,
  the fleet and territory rolls, Vichy, Free France, liberation and capital
  choices (RB §§4.11 pp31–34, 5.7 pp38–39, 10.10 p73). Each player
  handles their [ship placements and withdrawals](../../../src/world/french_moves.cpp).
  After encirclement, use **Occupy encircled Paris** in Noncombat Movement.
  After liberation, France takes over pending Free French attacks.
  Orders against former Vichy defenders stand down if no enemy remains.
  A relocated capital can return in Production. Britain and FEC can
  surrender while ANZAC continues on the same turn. Each defeated nation
  resolves its own ship queue (RB §5.7 pp38–39). An ordinary minor
  with no territory remains in play while any unit survives (RCL-088).
  Check this after combat, before transferring control or aligning nations.

For a joint conquest, the occupier of the printed capital gets captured
ship projects by default. The host can select the occupier of the last
required site taken (RCL-135). Outside France, a defeated player chooses among
surviving major allies to control each minor. If none remain, surviving
allied turns qualify. Hosts can use the first eligible turn instead
(RCL-134).

The French defaults give Britain first claim to control of remaining
minors and apply capture rolls to other Allied ships in home ports
(RCL-134, 090). Vichy can recruit at home when formed and move in the first
movement sequence only (RCL-132, 070). If France falls outside Germany’s
turn, surviving forces join Free France without Vichy (RCL-133). Hosts
can change these choices in **France**.

See [naval passage](../../../docs/rules/naval_geography.md#world-game)
for straits, canals, coastal fire, the Northern Sea Route and US sea limits.

## Land operations

[National operations](../../../src/world/operations.cpp) use the
[land combat engine](../../../src/land_combat.cpp).

- A drop can start a war with a Minor Power (RCL-065). Commit troops
  before moving Strategic Rockets into enemy land (RCL-105). Aimed hits
  can select troops arriving by land during a landing (RCL-074). Under
  Airborne Doctrine, forts can still fire at the ground column. Dropped
  Elite Airborne attack at 3 before other modifiers (RB §8.2.1 p47).
- An attack on original Chinese land, including [bombing](../../../src/air.cpp)
  and attrition, brings the remaining Chinese opponents into the war
  (RB §§4.9 p30, 10.5.3 p65, RCL-022, 040). If Japan attacks the KMT
  after the KMT declared first, a new war with the CCP still raises
  British, FEC and ANZAC production by 2 each, French by 1 and US by 5.
  Count the declaration once across China (Japan p2).
  Resolve a raid before taking its target or recall it
  (RCL-047). Damage uses the bombed side of the rail (RCL-076).
  City guns hit heavy bombers on 3 (RCL-106). By default, the ten
  victory cities take 60 damage and other cities take 45. Hosts can
  give 60 to major capitals instead (RCL-113).
- Return aircraft before awarding a conquest. If giving the land to
  a Chinese faction would make it a major power, the giver still needs a
  way out. After the two align, its troops may stay. Later flights may
  land on territory held since turn start (RB §10.10 p73, RCL-104).
- After the Chinese truce ends, the sole remaining land force takes
  possession by default. Hosts can restrict this to attackers (RCL-012).

- Select **Blitzkrieg** before July 1941 in Combat Movement. The second
  sequence resets German land and air movement, permits strategic rail
  and removes the vehicle city penalty (RB §15.1 p102, RCL-048, 070).
  **Barbarossa** applies to the first sequence by default. The Soviet
  reply is limited to one German land zone, with strategic bombing
  excluded. Both interpretations are configurable (Germany p4,
  RCL-081, 095).
- A **Border clash** lasts one round without movement or capture. Japan
  and the USSR require the named borders and no non-aggression pact.
  The German–French border requires the Polish attack and, by default,
  a signed Molotov–Ribbentrop Pact (RB §§6.4 p41, 10.5.2 pp64–65,
  Germany and France p1, RCL-009, 129). Slow Mobilization bars French land
  attacks into German or Italian Home Country, including airborne
  assaults, until France has started and ended a turn at war. Aircraft
  can still bomb those zones (France p3). The Maginot Line applies only on
  its original approach (RB §13.2.6 p97, RCL-102).
- Soviet Katyushas may bombard an adjacent city for 1D6 damage or use
  attrition against units. Both require staying put. A moving Katyusha
  may pair with blitzing armor. German Panzergrenadiers can blitz
  independently but cannot lead a pair (RB §§10.5.1 p64, 13.1.2–3
  pp85–86, RCL-013).
- For a Soviet militia attack, send another land unit into the same
  homeland battle first. Scorched Earth removes a facility or a rail
  link in Combat. Clear berthed ships before destroying a port. Only
  passable borders can take new track (USSR pp5–6, RB §§13.2.8 p98
  and 15.3 p104, RCL-039).

[German expeditions](../../../src/world/expeditions.cpp) transfer an
existing fighter to Nationalist Spain or a limited force to Italian
North Africa. Choose the pieces in Production, then dispatch them during
placement. Each Afrika Korps delivery can be interdicted separately.
Recall uses Noncombat Movement (Germany p4, RB §§15.1 pp102–103).

[Relations](../../../src/world/relations.cpp) allows local fighting in
the Soviet sphere and after the Abyssinian campaign without a general
declaration (RB §§4.8 p30 and 14.2 pp100–101). Dadao joins Japan
immediately once both war conditions hold. Lent militia upgrades can
be used on a shared turn. Hosts can select the printed later timing for
each (RCL-051, 114).

## Joint landings

From January 1943, the US player can propose Operation Overlord in
Combat Movement. Select one German-held Atlantic coast. Great Britain
chooses which unmoved Commonwealth units to contribute. Approval spends
the operation. The US player can use the chosen pieces for the landing.
Declare the amphibious assault before adding British air support.
Surviving units keep their national ownership. The USA takes the land
(USA p5, RB §15.8 p108). On the Commonwealth turn a joint conquest
goes to Great Britain (RB §10.10 p73, [cooperation.cpp](../../../src/world/cooperation.cpp)).
British, FEC and ANZAC ships may sail and fight together. Naval supply
is checked separately for each constituent, even in one fleet
(RB §7.1 p43, RCL-026). They share decks with one another. Other
Allied powers cannot use those carriers (RB §4.6 p28).

The default allows ordinary combat sailing under v4.3. Hosts can limit
it to routes with a possible encounter, declaration, carrier landing,
amphibious or bombardment support, convoy duty or Monroe Doctrine
trigger (RB §9.1 p54, RCL-115). A third setting requires a compatible attack
flight in range before a carrier sails solely to recover it. Launch the
fighter first, then sail to its landing zone before ending Combat Movement
([Q-076](../../rules/html/index.html#Q-076), RB §9.3 p55,
`canRecoverAttacker` in [air.cpp](../../../src/air.cpp)).

By default a controlled minor and its controller must each clear their
own approach. If the host allows separate battles, declare the sea attack
first, then sail the other nation’s loaded transports there. They wait
without fighting. A win permits a landing. A loss sends them back with
their cargo ([Q-071](../../rules/html/index.html#Q-071), RB §§7.1 p43
and 10.8.1 p70, `landingBehindPartner` in [naval_movement.cpp](../../../src/naval_movement.cpp)).

In A23, removing the British fighter frees waiting German bombers even
if a destroyer survives (RB §9.4.2 p58). With ships waiting too, the
default still tests each group separately. Hosts can have a failed naval
screen turn both groups back ([Q-074](../../rules/html/index.html#Q-074),
`finishAirCombat` in [air.cpp](../../../src/air.cpp)).

Scrambled aircraft normally return at the end of Combat. The alternative
returns them after their battle. They cannot defend again. Losing their
base can cost them either way ([Q-075](../../rules/html/index.html#Q-075),
RB §§10.1 p61 and 10.4 p63, `returnScrambledAircraft`). Strategic
interception retains its own rule (§10.6.3 pp67–68).

A new enemy in a zone under attack joins its defenders. In the Combat
Phase a different alliance can no longer join a naval battle this way.
Sharing a quiet sea remains legal (RB §0.3 pp8–9, RCL-054).

Only patrol aircraft may hit a defending Advanced Submarine, even when
a destroyer pairs against an ordinary submarine alongside it. Ships
defend normally if the submarine initiates combat. Aircraft may attack
it in port (RB pp49, 57, 68, 91). A grounded aircraft on a sunk carrier
is lost on defeat. Otherwise it gets one move to land after the battle
(RB §10.7 p69).

## Ports and coastal defense

Carriers enter port empty (RB §11.5 p77). The default keeps their decks
closed until they sail. The host may allow aircraft to land on a carrier
already in port (RCL-119). Both choices let it sail out for a pickup.

[Port operations](../../../src/naval_operations.cpp) allow aircraft to attack
from the port’s land zone or an approach sea. Only local fighters defend
a land approach by default (RCL-031, 092). An attack on ships alone does
not widen the war in China by default (RCL-122).

If bombing forces ships out, a waiting plane in the encounter sea can
switch to that battle. The default excludes units that already fought
(RCL-014, 032, 121). Ship owners may keep crews aboard instead of supplying
temporary militia. Captured ships go to the final land holder (RCL-052,
056). The host can change approach, scramble, crew and repeat-combat
rulings. Spanish bases are protected during the civil war. By default,
other ports at peace with the attacker also shelter visiting enemy ships
(RCL-111, 123).

Bombard from any adjacent sea. Each coastal battery targets only ships
on the coast it covers (RB §1.10 p16, RCL-057). A defending submarine
attacked by patrol aircraft can hit the attacker’s other ships there
(RCL-055).

A fleet fighting hostile surface ships also faces transports, surfaced
submarines and carrier aircraft. The attacker chooses whether to engage
escorts and raiders. Carrier aircraft may launch or stay aboard. A
submarine that declines the screening battle can still intercept a
continuing force (RB §§9.4, 10.7 pp57–60, 68–69, RCL-054).
Fleets screening together keep separate onward routes.

Allied rail access is per turn and per player. Nations sharing a seat
can use each other’s track when aligned. A separate player must grant
access first. A rail or river route spends capacity in every region
crossed (RB §11.2 p74). The Commonwealth shares its allowance.

When sailing a transport and its escort into hostile warships, put the
escort into the screening force. Victory releases the transport for
the landing. Without a mandatory landing, **Fight with the whole fleet**
commits everyone instead
(RB §§9.4.2 p58, 10.8.1 p70). If a nation at peace declares war as
the fleet enters, its surface ships stop the whole fleet. Submarines
alone fight for one round (RCL-060).

## Japan at sea

Choose the Surprise Attack target before plotting a bonus move. A
carrier aircraft gets the extra point on its attack flight. A transport
using the bonus to land must commit one unit to the surprise beach
before directing any others elsewhere. For a selected sea, its first
bonus landing chooses that beach. A destroyer must have enough movement
left to take a Marine aboard, including during noncombat movement
(Japan p4, RCL-058, 061).

[Japan](../../../src/world/japan.cpp) uses the
[national rule](../../rules/map_geography_rules.json) and four sea
steps from Japanese Home Country. The first bordering sea counts as
one. The board’s printed symbols match that reach. No sea tile needs a
special flag. When the USA reaches wartime income, Japan can assign two
kamikaze strikes per calendar turn and six per game. First strike hits on
1–7 and Japan picks the ship on 1–3. Only surface ships are eligible.
Japan can also defend home waters or respond during shore bombardment
(Japan p4, RB §15.4 p105).

## Convoys

[Commerce](../../../src/world/commerce.cpp) uses the printed lines and
endpoints (RB §§1.5 p10, 9.4.5 pp59–60, 10.9 pp71–72). Assign escorts
or declare raids in Combat Movement. Resolve each sea zone in Combat.
The raider allocates losses across its chosen lines, up to their remaining
limits and the cash on hand. The wolfpack bonus uses the starting group.
All raids precede defensive rolls. An escort fires once, ASW once per
raiding submarine (RB p46, RCL-050). US patrols protect Allied lines
from 35 IPP (RCL-036).

The Soviet Arctic line has no printed loss number. `arctic` defaults to
its income effect only (RCL-120). The alternative allows uncapped raids.
`escort_blockade` excludes escorts from the three ships making a
blockade (RCL-033). The printed v4.3 option includes them.

## Supply and interdiction

[Supply](../../../src/world/supply.cpp) follows RB §§1.11–1.12 pp16–17,
8.7–8.8 pp52–53 and 12.1–12.5 pp79–81. A safe path takes precedence.
When different exposed routes exist, choose one before the dice. Units
committed together at an overseas factory share the result. A hit can
also stop aid, repair, a diplomatic roll or that turn’s income from a
diplomat. Naval supply is checked before a surface ship moves or joins
escort duty, once per nation, starting sea and phase (RCL-026, 037, 043,
053). A submarine or patrol under attack cannot interdict in that Combat
Movement (RCL-064).

The host can change four interpretations. By default an attacked raiding
battlecruiser can interdict (RCL-124), Free France cannot do so at peace
(RCL-082), an escort fires once per encounter (RCL-086) and an attempted
interdiction stops future aid from the sender alone (RCL-128).

The Soviet transport must be able to fly to the CCP and back. This
special delivery does not enable US **Contain Communism** aid (USSR p5,
USA p5). Other Soviet deliveries to the CCP do. By default, the Allies
must hold Burma and, for the Ledo extension, Bengal from the start of
the turn (RCL-094).

An unsupplied strategic transport loses one zone of range. The route
runs between eligible naval facilities (RCL-066). Italy’s Impero
Italiano objective permits five-zone airbase links, six with Improved
Logistics (Italy p2, RCL-044). The Soviet Mediterranean objective allows
one minor factory per turn to cross gauges or leave Home Country
(USSR p4). The USA may deliver aid to Great Britain in Canada.
British port attacks on Vichy ships under Operation Catapult do not
start a war (RB §15.5 p106).

## Victory

[Scoring](../../../src/world/victory.cpp) separates qualifying for a bonus
from scoring points. The [objective descriptions](objectives.json) explain
each condition and reward in the browser. Each alliance’s total includes the victory cities and
objectives of its active nations at war with a major power (RB §§3.1–3.3
pp20–24). Destroyed cities still count for objectives but score no city
points (RB §10.6.2 p67). Each turn’s recurring pieces go in Place Units.
By default, a one-time territorial award prompts for its sites once
the action and its battles resolve. Hosts can move those choices to
Place Units or keep Italy’s two East Africa militia together (RCL-141).
Germany may add a factory to an industrial city,
with each bonus factory in a different city (RB pp21, 93). Technological
Supremacy awards use no production capacity (RCL-110).

By default, One China requires CCP land, and France needs Paris for both
points (RCL-034, 067). Pacific Expansion lasts until one opposing alliance
holds all Manchukuo (RCL-140). Hosts may instead require continuous
possession. The German and Soviet two-point objectives can each retain
one point after a loss.

From July 1944 the US turn ends with a game-end roll (RB §§3.4–3.4.1
pp24–25). A successful roll with a tie for first starts sudden death.
A sole leader may then request a roll after any national turn, once per
alliance per calendar turn. Germany, the USA and the USSR normally make
that choice for their alliances. If the USA surrendered, the first
surviving Allied seat in turn order makes it. This clock and score never replace the training
campaign’s fixed horizon or wealth objective.
