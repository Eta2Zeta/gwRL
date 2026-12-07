# What the training run's memory holds, and what could be given back — 6 December 2026

On 6 December 2026 the owner asked whether the memory of the training run could
be cut further, or whether it was close to its limit. This record measures what
the training run at 256×16 held in its part `6-air-landing-fix`
([list of runs](../runs.md#training-runs)), which had played against a pool of
earlier networks since 08:14 that day, in its last minutes before it was paused
at 21:17 at the owner's request, with its replay buffer full at 150,000
training samples. In separate processes, while the run stood paused, it then
measures four parts of a run as they are kept now and as they could be kept.
The [evidence file](run_memory_2026_12_06.json) holds every number below and
the scripts that measured them, which are kept with their outputs in
`studies/campaign/runs/run-memory-2026-12-06`.

## What the run held

At 21:16:51, its last sample before the pause, the run's processes held 12.2 GB
by their physical footprints, which the supervisor counts and Activity Monitor
shows, and which count memory that macOS has compressed at its full size:

| Part | Memory |
| --- | ---: |
| The training process's GPU memory | 4.75 GB |
| The replay buffer, 150,000 training samples of about 24.0 KB (inferred) | 3.60 GB |
| The rest of the training process | 0.92 GB |
| Five game processes, 0.55 to 0.64 GB each | 2.95 GB |

- **The run grew with its replay buffer.** The part's load log put the run at
  6.2 GB at the median of its first hour, its replay buffer nearly empty, and
  at 11.7 to 12.0 GB at the medians of its last four hours. The supervisor's
  samples, one a second, reached 13.7 GB at the most, against the allowance of
  20 GB.
- **The Mac was short of memory, not the run.** At 21:16:51 macOS held 21.1 GB
  of compressed memory in 11.1 GB, kept 9.3 GB wired, and had 6.5 GB of its
  8 GB of swap in use; the rest of the Mac's 36 GB held its other programs, a
  browser, web development servers, a PDF reader, mail and Claude's apps among
  them. More than half of the training process's memory outside the GPU was
  compressed or in swap, 54% and 60% in two readings, and almost none of its
  GPU memory.
- **The supervisor's stops for memory.** It never stopped this part. It stopped
  the part before, `5-opponent-pool`, five times from 30 November to
  5 December, each time because the Mac's swap had grown by 4 GB since the
  training process started; and the part before that, `4-opponent-pool`, nine
  times on the night of 29 to 30 November, for reaching the 20 GB itself.
- **A training sample takes 24.0 KB in memory,** against 16.9 KB as saved: a
  process that loaded 24,000 training samples from the part's checkpoint, as the
  training process loads them, grew by that much a training sample after its
  first chunk of 2,000, chunk by chunk 18.4 to 29.5 KB a training sample. Its
  network input is 13 arrays of 32-bit integers, 16.3 KB on average and 121 KB
  at the most, at a decision with 577 legal actions: 6.6 KB of zone features,
  6.8 KB of the legal actions' features, 1.0 KB of global features and 1.6 KB
  for the legal actions' zones, paths and policy groups. Its search target is a
  list of Python numbers, one for each legal action, 44 on average.

## What could be given back

- **About 1 to 2 GB of GPU memory, held by the last training step's
  gradients.** At the end of a network update the training process releases the
  GPU's caches (`finish_update` in `studies/campaign/run.py`, which calls
  `release_device_memory` in `studies/campaign/learning.py`), while the
  gradients of the update's last training step stay until the next network
  update's first training step sets them to none. In a separate process a
  fresh network of the run's size, 256×16, answered 600 inference batches of 4
  to 72 states, compiled as the inference server runs them, and then took 32
  training steps on minibatches of 256 drawn from 6,000 of the checkpoint's
  training samples,
  releasing the GPU's caches every 5 training steps and at the end, as the
  training process does; four times over. As the program does now, the GPU's
  memory during the inference batches after a network update stayed at 2.5 to
  3.6 GB; with the gradients set to none before the last release, at 1.4 GB
  after every network update. A training step took the GPU's memory to 4.8 to
  4.9 GB either way, and 32 training steps took 6.6 to 7.5 s either way.
- **About 3 GB of the replay buffer, kept compressed.** In the narrowest
  whole-byte widths that hold every value of a chunk of 2,000 training samples, a
  network input takes 5.9 KB. Compressed alone with zlib at level 6 it takes
  2.3 KB as 32-bit integers and 1.9 KB in the narrow widths, and 1.7 KB with
  LZMA. Compressed with zlib at level 1 it takes 2.7 KB and inflates in 24 µs,
  6.1 ms for a minibatch of 256.
- **About 0.7 GB in the game processes, without PyTorch.** A game process loads
  the learning code to play its games (`_play_game` in
  `studies/campaign/episode_workers.py`), and the learning code imports PyTorch,
  though the inference server makes the game process's network evaluations:
  importing it raised a fresh process's footprint by 144 MB, importing the
  engine and the search by 4 MB.
- **Not the peaks of network updates.** Forming each training step's gradient
  from four quarters of its minibatch, one after another, kept the GPU's memory
  at 2.7 GB during the training steps, but left it at 2.4 GB between network
  updates, and 32 training steps took 11.4 to 11.9 s.
- **About half of a long search's tree.** In nine searches of 800 simulations at
  states of a scripted game, with stand-in evaluators whose prior probabilities
  were as concentrated as the network's, a tree held 1,028 and 1,074 nodes on
  average, and 58% of the nodes were reached by one simulation, which saved a
  copy of the game there that no later simulation of that search copied again.
  A search copy took 93 to 124 KB of the heap at six states from game round 1 to
  game round 9.

## How it was measured

- **The run's processes:** `sample_footprints.py` read the training process's
  footprint by kind of memory every 1.5 s, and the game processes' footprints,
  macOS's memory and the run's progress every 30 s, from 21:16:40, with macOS's
  `footprint` tool, `vm_stat` and `sysctl`; it only read. The run was paused at
  21:17, so one sample with every reading came before the pause.
  `trainer_footprint.txt` is the training process's footprint by kind at
  21:15:59. The GPU memory is the footprint's two kinds of graphics memory. The
  replay buffer's memory is inferred from the size of a training sample in
  memory.
- **The run through the day and the stops:** the part's own load log
  (`cpu_memory.log`, one reading a minute) and the supervisor's state files of
  the three parts.
- **The training samples:** `analyze_samples.py` and `inflate_time.py` read the
  38th of the 75 chunks of the part's checkpoint (`replay/000037.pkl`) written
  at 21:17, and `sample_in_memory.py` twelve chunks from its middle, each in its
  own process.
- **The GPU's memory:** `gpu_memory_probe.py` in the run's own Python
  environment, PyTorch 2.14, with a fresh network of the run's size; the
  training steps' targets are stand-ins, their losses those of a network update.
  It ran also on states of two scripted games, for three and for six network
  updates, with the same result: 1.4 GB between network updates with the
  gradients set to none, 2.5 to 3.6 GB without.
- **The search trees:** `probe_tree_parts.py`, with the Python search
  (`VectorMCTS` in `studies/shared/multiplayer_mcts.py`), which makes the
  choices of the C++ search, at nine states of seed 3101's scripted game. One
  stand-in evaluator gave random values, the other each alliance's wealth minus
  the other two alliances' wealth as things stand.
- **Imports:** `import_cost.py`, one fresh process for each module.

## What it shows and does not show

It shows where the run's 12.2 GB were, that the Mac's memory and not the run's
allowance was short, and four parts that could be kept smaller without changing
a game or what is learned: about 1 to 2 GB of the GPU's memory, about 3 GB of
the replay buffer, about 0.7 GB in the game processes and, at long searches,
about half of a search tree. The first three would take the run from about
12 GB to about 7 GB (inferred). It does not show how much the gradients keep in
the run itself, whose inference server also holds the networks of two opponent
slots and answers other inference batches; how much of the Mac's memory each
change would free, since macOS compresses much of the replay buffer and of the
game processes already; what the changes would cost the run's speed, beyond the
6 ms of unpacking a minibatch against a training step of about 215 ms; or what a
tree that saved fewer copies would cost, since a simulation that reached a
state without a saved copy would play its action again. The tree probe used the
Python search and stand-in evaluators on one game's states and one stream of
dice.
