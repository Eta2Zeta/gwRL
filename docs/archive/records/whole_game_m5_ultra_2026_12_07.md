# What training the whole game would cost on one M5 Ultra — 7 December 2026

On 7 December 2026 the owner asked how long one Mac Studio with the best M5
Ultra and enough memory, all its cores training continuously, would take to
bring all three alliances of the whole game, every nation on the world map, to
superhuman strength. This record carries the estimate of
[6 December](whole_game_size_2026_12_06.md), made for a computer with 16 CPU
cores and a GPU chosen to keep up with them, over to the M5 Ultra. Nothing was run
on an M5 Ultra: its speed here is inferred from the campaign's measured speed
on the Mac, an M4 Max with 10 performance and 4 efficiency CPU cores and a
32-core GPU, and from published benchmarks of both chips. The
[evidence file](whole_game_m5_ultra_2026_12_07.json) holds every number below,
its sources and the script that worked them out.

- **The M5 Ultra.** Apple's
  [tech specs](https://support.apple.com/en-us/128107) give the 30-core CPU as
  10 super cores and 20 performance cores; the 36-core CPU comes with an 80-core
  GPU, a memory bandwidth of 1.2 TB/s and 96 GB of memory, or 256 or 512 GB.
  Notebookcheck's
  [page on the chip](https://www.notebookcheck.net/Apple-M5-Ultra-Processor-Benchmarks-and-Specs.1445843.0.html)
  splits the 36 cores into 12 super cores at about 4.6 GHz and 24 performance
  cores at about 4.4 GHz.
- **Its CPU does about 2.6 times the Mac's work.** In Cinebench 2026 on all
  cores the M5 Ultra scored 16,900 (Notebookcheck), 16,971 (cpu-monkey, in
  [a table of Apple chips](https://bpetrynski.github.io/apple-m-chips-benchmarks/))
  and 17,850 ([Pokde's review](https://pokde.net/review/mac-studio-m5-ultra-review)),
  against 6,602 for the 14 cores of the M4 Pro (cpu-monkey), the same 10
  performance and 4 efficiency cores as the Mac's M4 Max: 2.56 to 2.70 times.
  Counting an efficiency core as 0.19 of a performance core, as the M4 Max's 16
  cores against the M4 Pro's 14 give in the same table, or as 0.35, the Mac's
  14 cores do the work of 10.8 to 11.4 performance cores, and the M5 Ultra's 36
  that of 28 to 31. Cinebench 2024's
  scores disagree between sources, 3,073 by Pokde and 4,630 by Notebookcheck,
  and were not used.
- **Its GPU does about 2.1 to 2.9 times the Mac's.** Against the 40-core GPU
  of an M4 Max, Pokde measured 2.0 to 2.3 times in Cinebench's and 3DMark's GPU
  tests, and Geekbench 7 Metal gives 1.66 times. The Mac's GPU has 32 cores and
  410 GB/s against that one's 40 and 546 GB/s, and the M5 Ultra has 1.2 TB/s.
  The low end is Geekbench 7 Metal scaled by 32/40, the high end the ratio of
  memory bandwidth.
- **PyTorch is not known to use the GPU's matrix units.** Each core of an M5
  GPU has a matrix unit, which Apple calls a Neural Accelerator. Hugging Face's
  [post on PyTorch 2.15's GPU backend for the Mac](https://huggingface.co/blog/mps-pytorch-2-15)
  (20 October 2026) names no use of them for any operation or data type. The
  network runs on that backend in 32-bit arithmetic.

## How the estimate was worked out

- **What the cores would feed.** The training run at 256×16 spent 1.166 ms of
  a CPU core on each network evaluation, on the Mac's performance cores
  ([record of 6 December](whole_game_size_2026_12_06.md)). The M5 Ultra's cores
  would then feed 23,600 to 26,400 network evaluations of the campaign a
  second, and of the whole game, at 5, 8 or 15 times the campaign's CPU time
  for each, 4,700 to 5,300, 3,000 to 3,300 or 1,600 to 1,800.
- **What the GPU would evaluate.** The Mac's GPU evaluated about 7,600 states
  of the campaign a second at 256×16 in self-play, where it and the CPU cores
  limited together, and 0.11 ms a state on its own, about 9,100 a second
  ([record](self_play_speed_256x16_2026_11_24.md)). A state of the whole game
  takes 14.6 times the arithmetic, one share for each zone, so the M5 Ultra's
  GPU would evaluate 1,080 to 1,820 states of the whole game a second at
  256×16 and 390 to 660 at 384×20.
- **So the GPU sets the pace.** At 256×16 it is the limit at 5 and 8 times the
  campaign's CPU time, and about level with the cores at 15 times; at 384×20 it
  is always the limit. At 8 times, about half the cores would wait for it.

Years to the campaign's superhuman yardstick (section 11 of the
[design document](../../design/README.md#how-big-should-the-network-and-the-search-be)),
on one M5 Ultra, as the program runs now unless the row says otherwise:

| Case | Network evaluations of the whole game a second | As many decisions in all as the campaign | As many games as the campaign |
| --- | ---: | ---: | ---: |
| 256×16, the GPU the limit | 1,080 to 1,820 | 1.9 to 5.3 | 13 to 91 |
| 384×20, the GPU the limit | 390 to 660 | 5.2 to 14.8 | 36 to 251 |
| The cores the limit, at 5 times the CPU time | 4,700 to 5,300 | 0.6 to 1.2 | 4 to 21 |
| The cores the limit, at 8 times | 3,000 to 3,300 | 1.0 to 2.0 | 7 to 33 |
| The cores the limit, at 15 times | 1,600 to 1,800 | 1.9 to 3.7 | 13 to 62 |

The last three rows hold only if the GPU kept up, for instance with half
precision on its matrix units.

**Memory.** In the training run at 256×16, 20 games in play on a median of 6.4
CPU cores made 274 network evaluations a second each; a game of the whole game
on the same share of a core would make a 5th to a 15th of that, so 20 to 100
games in play would keep the M5 Ultra's GPU busy at 256×16. Their search trees
of 1 to 1.5 GB each at 800 simulations (section 11 of the design document)
would take 20 to 150 GB, and 150,000 training samples of the whole game,
360 KB each as the program keeps them now, 54 GB: 74 to 204 GB before the
training process, whose GPU memory, 4.75 GB in the campaign
([record](run_memory_2026_12_06.md)), grows with the zones for what a training
step keeps of each layer's outputs, and before macOS. So the M5 Ultra would
need 256 GB of memory, with little to spare at the top of that range, and not
96 GB (inferred).

## What it shows and does not show

It shows that on one M5 Ultra its GPU, not its 36 CPU cores, would set the
pace of training the whole game as the network runs now, so that it would
train the whole game about as fast as the computer with 16 CPU cores and a
matched GPU of [6 December](whole_game_size_2026_12_06.md), 1.2 to 6.3 and 9 to
107 years, not 1.8 times as fast as its cores alone would; and that it would
take years if the whole game needs as many decisions as the campaign, and
decades if it needs as many games. It does not show the M5 Ultra's speed on
this program, which was not run on one; whether the GPU does more or less for
each zone with the whole game's 539 zones and 1,400 borders than with the
campaign's 37 and 80; whether half precision on the GPU's matrix units would
lift its limit, which needs a program that uses them; or anything the
6 December record left open: a whole game's decisions and engine cost, whether
learning follows decisions or games, and the yardstick itself, carried over
from Go.
