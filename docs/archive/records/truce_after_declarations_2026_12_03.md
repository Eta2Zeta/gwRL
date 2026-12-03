# The Chinese Truce after declarations of war on Japan — 3 December 2026

Two checks of the engine as of commit `7cc3b08`, whose rules fingerprint
(`614f8808…`) is the one the move logs below carry: whether Japan's attack on
land of the KMT makes the warlords pick sides after the KMT has declared war on
Japan, and whether the engine then offers the Chinese Truce; and how often, in
self-play, the KMT and the CCP both declare war on Japan before Japan's first
Player Turn. The scripts, their outputs and copies of the move logs are in
`studies/campaign/runs/truce-declarations-2026-12-03/`; the
[evidence file](truce_after_declarations_2026_12_03.json) holds both outputs
and the SHA-256 of each copied log.

## Japan attacks KMT land after declarations of war

`attack_after_declarations.py` played seed 0 of the full game. In the CCP's
first Player Turn, the first of the game, the KMT declared war on Japan; in two
games the CCP declined to declare, in two it declared too. In Japan's first
Combat Movement Phase, Japan's Tactical Bomber in Tokyo attacked Shantung,
whose original owner in the scenario's `map.json` is the KMT. Every other
choice ended the phase or declined. Three warlords border the CCP's Shensi and
roll a twelve-sided die to pick a side (rulebook 4.9, page 30): the
Beiping–Hopeh warlord, whose die was chosen, and the warlords of Suiyuan and
Tsinghai, whose dice were drawn.

| Declarations of war on Japan before the attack | Beiping–Hopeh die | Warlords that joined the CCP | The KMT after | The CCP after | Truce offered |
| --- | --- | --- | --- | --- | --- |
| The KMT's only | 3 | Beiping–Hopeh and Tsinghai | Minor power, 11 IPP | Minor power, 5 IPP | Yes, to the CCP |
| The KMT's and the CCP's | 3 | Beiping–Hopeh and Tsinghai | Minor power, 11 IPP | Minor power, 5 IPP | No |
| The KMT's only | 10 | Tsinghai | Major power, 14 IPP | Minor power, 2 IPP | No |
| The KMT's and the CCP's | 10 | Tsinghai | Major power, 14 IPP | Minor power, 2 IPP | No |

In all four games no warlord was at war with Japan before the attack, and at
the end of Japan's Combat Phase every warlord had joined the KMT or the CCP:
the attack by aircraft alone, on land of the faction that had declared the war,
was an invasion of China. The Truce was offered only where the attack started
a new war, with the CCP, and both factions were still minor powers
(`beginCombatPoliticalResolution` in `src/politics_warlords.cpp`).

Whether the KMT becomes a major power at that moment follows from the IPP of
the zones (`ipp_value` in `map.json`; 13 IPP or more makes a major power, KMT
sheet page 1). The KMT holds 6 IPP. The five warlords whose land borders no
CCP land, those of Sinkiang, Sikang, Yunnan, Kwangtung and Hainan, and Tibet,
hold 4 IPP and join the KMT without a roll. The Beiping–Hopeh warlord holds 3,
Suiyuan's 1 and Tsinghai's 0. So, when no warlord has picked a side before and
Japan's attack has taken no Chinese land, the KMT reaches 13 IPP exactly when
the Beiping–Hopeh warlord joins it, on a roll of 7 to 12, and the CCP never
reaches 13. Half the time both factions are still minor powers. This is
worked out from the zones, not measured.

## Both factions declare war on Japan in the first Player Turn

The training run's part `training-256x16-2026-11-25/5-opponent-pool`, at its
358th network update, keeps the move log of each game in play and removes it
when the game ends (`tools/replay_game_moves.py`). The 20 logs in its
`game-moves/` folder at 06:57 on 3 December 2026, games 7350 to 7376, were
copied, and `count_declarations.py` replayed each from its seed up to the
moment both Chinese factions had declared war on Japan. It replayed the same
way the move log of the owner's game against the model export
`generation-000288.pt` of that part, started through the play page on
2 December 2026 at 17:29.

- In all 20 games and in the owner's game, the KMT and the CCP both declared
  war on Japan in game round 1, during the CCP's Player Turn, before Japan's
  first Player Turn: in 17 games by move 4 of the log, which counts from move 0,
  and in all by move 12.
- No Truce action appears in any of the 20 logs, which ran from 31 to 2,063
  moves when copied.
- Seven games read in the same folder a few minutes earlier, which ended before
  the copy, showed both declarations within the first nine moves of their logs;
  they were not replayed.

## What this shows and does not show

It shows that, under the engine's reading of rule 6.6 (page 42), the Truce does
not come up in this run's self-play: Japan's first invasion starts no new war
with the KMT or the CCP when both have declared war on Japan, so the factions
are never asked. The warlords pick sides all the same. Whether the rules mean
this is [Q-027](../../questions.md#q-027-is-the-chinese-truce-offered-when-both-chinese-factions-declared-war-on-japan-first).

It does not show why the networks declare war at once, how they would play if
the Truce could come up, or how often the Truce would then be signed. The 20
games are the ones in play at one moment, not a sample of finished games.
