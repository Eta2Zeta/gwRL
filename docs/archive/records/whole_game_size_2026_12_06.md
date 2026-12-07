# How much larger the whole game is than the campaign, and what training it would cost — 6 December 2026

On 6 December 2026 the owner asked whether a computer with a 16-core Ryzen 9
and a GPU matched to it could train the whole game, every nation on the world
map rather than the Japan–China campaign alone, to the superhuman yardstick of
the design document within two years
([section 11](../../design/README.md#how-big-should-the-network-and-the-search-be)).
This record measures what can be measured now: the world map against the
campaign's map, and the whole game's nations, starting income and length from
the printed rules. The campaign's speed comes from the training run at 256×16.
The engine plays only the campaign, so a whole game's decisions and the
engine's work for each network evaluation in it are inferred, not measured. The
[evidence file](whole_game_size_2026_12_06.json) holds every number below and
the script that worked them out.

- **The world map has 14.6 times the campaign's zones.** It has 539 zones, 381
  land and 158 sea, joined by 1,400 borders; the campaign has 37, 31 land and 6
  sea, joined by 80 (`game_content/maps/gw36_manual_map.json`,
  `game_content/scenarios/japan_china_1936/map.json`). Its land zones print
  310 IPP of income against the campaign's 33. It is 17 borders across against
  7, and two of its zones are 8.2 borders apart on average against 3.2.
- **Eleven nations take turns in each game round, against the campaign's four.**
  The whole game's are Germany, Italy, Japan, the CCP, the USSR, Great Britain,
  the FEC, ANZAC, France, the KMT and the USA (rulebook, section 2.1, page 18),
  with Free France and Vichy once they exist. The campaign's are the CCP,
  Mongolia, Japan and the KMT ([the scenario](../../engine/scenario.md)).
- **The whole game starts with 89 IPP of income, the campaign with 23.** The
  national reference sheets give, on page 1 of each: Germany 20, Japan 16, Great
  Britain 11, Italy 10, France 6, the KMT 6, the USA 6, the FEC 5, the USSR 4,
  ANZAC 3 and the CCP 2. The campaign starts Japan with 15, the KMT with 6 and
  the CCP with 2 (`scenario_contract.json`).
- **A whole game lasts about 20 game rounds, the campaign 11.** Game round 1 is
  July 1936 (rulebook, section 2.5, page 19). From July 1944, game round 17,
  the game ends when a twelve-sided die rolls at most 1, then at most 2, 3 and
  5 in the next three game rounds and at most 6 after that, one less for each
  original Major Power capital an enemy holds (section 3.4, page 24). With no
  such capital held, a game lasts 19.9 game rounds on average; each one held
  shortens it.
- **The campaign's speed.** The training run at 256×16, in its part
  `5-opponent-pool` up to its 589th network update, made 2,399,313,796 network
  evaluations in 121.44 hours, 5,488 a second, on a median of 6.4 CPU cores,
  in 11,853 games: 202,422 network evaluations a game, and a median of about
  1,500 decisions a game
  ([record of `pool-634`](training_256x16_pool_634_2026_12_05.md)). That is
  1.17 ms of a CPU core for each network evaluation.

## How the estimate was worked out

- **The campaign's yardstick.** Section 11 of the design document puts
  KataGo's superhuman network, after 2.5 million games of about 250 moves,
  at about 900,000 games of 693 searched decisions here. Counted in decisions,
  that is about 530,000 of today's games, which are longer (about 1,500
  decisions against 883 on 24 November). So the campaign needs 107 to
  182 billion network evaluations: 226 to 384 days on the Mac at the run's
  speed, and 90 to 154 days on a computer with 16 CPU cores, if each of its
  cores does the work of one of the Mac's, at 13,700 network evaluations a second.
- **A whole game's decisions:** 1.81 times the game rounds, and in each game
  round between 3.87 times, the ratio of starting income, and 9.39 times, the
  ratio of printed map income, if a game round's decisions grow with the forces
  bought and moved, which grow with income: 7 to 17 times the campaign's.
- **The network's arithmetic for one network evaluation:** 14.6 times, since
  its layers work at every zone: 5.0 billion FLOPs at 256×16 and 13.7 billion
  at 384×20.
- **The CPU time of the engine and the search for one network evaluation:**
  taken as 5, 8 or 15 times the campaign's. It grows with the state, which every
  saved copy in the search tree holds (section 4.7 of the design document), and
  with the forces of the nation acting.

Years on one computer with 16 CPU cores, the CPU being the limit:

| CPU time a network evaluation, against the campaign's | As many decisions in all as the campaign | As many games as the campaign |
| --- | ---: | ---: |
| 5 times | 1.2 to 2.1 | 9 to 36 |
| 8 times | 2.0 to 3.4 | 14 to 57 |
| 15 times | 3.7 to 6.3 | 26 to 107 |

At 8 times, the 16 cores would feed about 1,700 network evaluations a second;
a GPU keeping up would need 3.3 times the arithmetic the Mac's GPU did at
256×16 (7,600 network evaluations a second,
[record](self_play_speed_256x16_2026_11_24.md)), and 9.1 times at 384×20.

## What it shows and does not show

It shows that the whole game is larger than the campaign in every measure that
sets the cost of training: zones, nations, income and game rounds; and that
whichever way the yardstick is carried over, one computer of 16 cores needs
more than a year, and years to a century if the whole game needs as many games
as the campaign. It does not show how many decisions a whole game has or what
the engine's work for one network evaluation costs in it, which wait for an
engine that plays the whole game; whether the whole game needs as many games or
only as many decisions as the campaign; or the 16-core computer's speed, which
was not measured. The yardstick itself is carried over from Go.
