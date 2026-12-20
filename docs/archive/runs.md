# Runs

Every run of the campaign program, whether it trains networks, measures speed or
checks a change, keeps its files in its own folder under `studies/campaign/runs/`.
Git ignores that folder, so the files stay on the machine that made them; this
page lists them, oldest first, with what each run was and the record that
reports it. It is part of the [archive](README.md): each run is described as of
its own date.

## How a run folder is named and laid out

- **Name.** What the run is, then the date it started: `one-network-2026-11-17`.
  A training run that went on in parts, each restarted with new code or new
  settings, keeps its parts in one folder, each part named by its place in the
  order and by what it was: `training-2026-11-19/4-choice-b`. A run that was
  attempted more than once keeps its attempts the same way.
- **What the program writes.** A run folder made by `studies.campaign.run` holds
  `manifest.json` (the settings, counters and status), `progress.jsonl` (a line
  for each search wave and network update), `models/` (the model exports),
  `checkpoint.pt` (what a resume needs), in self-play that never stops since
  24 November 2026 `serving.jsonl` (the inference server's totals once a
  minute), and, in runs that keep them,
  `game-moves/` (each game's move log), `crash-reports/` and `failed-positions/`
  ([training runs and resume](../../studies/campaign/README.md#training-runs-and-resume)).
  Since 6 December 2026 the program writes a model export at the start, after
  every 24th network update unless `--model-export-every` says otherwise, and
  whenever the run stops, so the last export is the network the run ended
  with; before, the default was after every network update.
- **What is deleted when a run has ended.** When a run, or a part of one, has
  ended for good, its `checkpoint.pt`, `checkpoint.pt.previous` and `initial.pt`
  are deleted and its line below says so; its model exports and every other
  file stay ([AGENTS.md](../../AGENTS.md)). On 6 December 2026 the
  checkpoints, backups, starting copies and most exports of the runs that had
  ended were deleted at once
  ([files deleted on 6 December 2026](#files-deleted-on-6-december-2026)).
- **What a script keeps beside its run.** A run started by a script keeps, next to
  its run folder, the script, `code/` (the files of the commit it ran, with the
  engine build it used) and its logs. The scripts and logs name the paths of
  their own date.

- **Games against a person.** The play server
  ([Play a network](../../web/campaign_viewer/play.md)) saves each game a person
  plays against a network in its own folder under `human-games/`, named by when
  the game started, the alliance the person played and the seed. These are
  games, not runs, and have no line in the tables below.

Runs from before 22 November 2026 were moved here from `tmp/` or renamed;
[moved and renamed folders](#moved-and-renamed-folders) gives each earlier path,
which the records of their date still name.

## Training runs

| Folder | Started | What it was | Record |
| --- | --- | --- | --- |
| `smoke-test-2026-10-23` | 23 Oct | Two short checks of the training command: one-round games, a 16×1 network, 2 simulations; `1-interrupted` stopped by hand, `2-completed` made two network updates. | |
| `one-round-training-2026-10-23` | 23 Oct | One-round games, a 16×1 network, 4 simulations: 8 games, 2 network updates. | |
| `three-round-training-2026-10-24` | 24 Oct | Three-round games, 16×1, 16 simulations, 4 games at a time: two attempts stopped early (`1-first-attempt`, `2-second-attempt`), an overnight run of 60 games and 15 network updates (`3-first-60-games`), continued to 120 games and 30 network updates on 25 October (`4-sixty-more-games`). | |
| `training-2026-10-30` | 30 Oct | The first night of eleven-round training: 64×2 on the CPU, 11 or 13 games at a time, one per worker process, in four parts one after another: `1-thirteen-games`, stopped by the memory limit; `2-eleven-games`, stopped by a game worker's error; `3-eleven-games-again`, stopped to move to new code; and `4-raider-fix`, the rest of the night on the code with the raider fix, and recorded games of its networks (`games/`). | |
| `gpu-training-2026-10-31` | 31 Oct | Eleven-round training at 64×2 with the network on the GPU: 64 games, 2 network updates. | [One real training sample](records/training_sample_2026_11_05.md) |
| `training-2026-11-02` | 2 Nov | The night run at 256×8 on the GPU: 9 game processes of 13 games, 117 at a time; two game process crashes in its third training iteration, then replayed outside the supervisor (`LINEAGE.md`). | [One real training sample](records/training_sample_2026_11_05.md) |
| `training-2026-11-19` | 19 Nov | The longest training so far, 35.5 hours of play: a 256×8 network on the GPU, 252 games at a time in 6 game processes of 42, every decision searched with 64 simulations and every move drawn from the visit shares, self-play that never stops, in five parts: `1-first-night`, `2-morning`, `3-afternoon`, `4-choice-b` (1% of decisions kept, a replay buffer of 25,000) and `5-restart`, which crashed after 3.6 minutes; 9,576 games and 38 network updates in all. Its game processes crashed six times, and it was stopped on 21 November to look for the cause. | [What it learned in 38 network updates](records/long_run_progress_2026_11_21.md) |
| `memory-check-2026-11-21` | 21 Nov | Training games whose game processes ran an engine built with AddressSanitizer, to find the game process crashes: one process of 14 games, 21.2 hours, 1,276,928 decisions, no report; seven attempts, `1-two-processes` to `7-quarantine-1gb`, the last of which is the run. | [The memory-checked run](records/memory_check_2026_11_21.md) |
| `training-2026-11-22` | 22 Nov | The first training under the rules since RCL-022 and RCL-023 and choice D's searches, from a fresh network. Its first part, `1-memory-checked`, plays one game process of 16 games on an engine built with AddressSanitizer, to find the game process crashes within 8 CPU cores; launches with 42 and 24 games kept about 12 and 10 CPU cores busy and were stopped within minutes. It was stopped at 20:04 on 22 November, when the owner changed the final score, after 8.05 hours, 187 network updates and 2,992 games, with no report. | [A fresh network's first games](records/fresh_network_games_2026_11_22.md); [the memory-checked first part](records/memory_check_2026_11_22.md); [the first 141 network updates](records/training_progress_2026_11_22.md), with the held-out evaluation in its `evaluations` folder |
| `training-land-weighted-2026-11-22` | 22 Nov | The first training under the land-weighted score, from a fresh network, started on the evening of 22 November: every land zone held counts 1 besides its income, and units, infrastructure, treasury and paid construction a twentieth of their IPP. Its first part, `1-memory-checked`, played as the training run of 22 November did, one game process of 16 games on an engine built with AddressSanitizer, and stopped at 10:40 on 24 November, when the owner chose to stop looking for the game process crash (Q-018), after 38.4 hours, 637 network updates and 10,192 games, with no report; one game had failed, at 00:19 on 23 November, on a defect of the rules, and a second failed at 20:07, on another, when Japan and Dadao had both attacked Manchuria-Rehe in one turn (Q-019, answered by RCL-024, which the run's own copy of the code does not have). Its second part, `2-full-speed`, six game processes of 42 games on the ordinary engine from the first part's newest network (`start.sh`, `keeper.sh`, `watchdog.sh`, `log_cpu_memory.py`), started at 10:42 and was stopped at 11:01 at the owner's word, after 223 games and before its first network update, until Q-020 is answered. Its `evaluations` folder holds the held-out evaluations of its 197th, 288th, 363rd and 595th network updates, the Axis's of the last three and every alliance's of the 595th on all 24 held-out seeds, the self-play games rebuilt from their move logs, the replays of the second failed game, and the scripts that made them. | [What it learned overnight](records/training_land_weighted_2026_11_23.md); [at its 288th network update](records/training_land_weighted_update_288_2026_11_23.md); [at its 363rd](records/training_land_weighted_update_363_2026_11_23.md); [the second failed game](records/japan_dadao_one_zone_2026_11_23.md); [its 288th and 363rd network updates on 24 seeds](records/training_land_weighted_24_seeds_2026_11_23.md); [at its 595th](records/training_land_weighted_update_595_2026_11_24.md) |
| `training-256x16-2026-11-25` | 25 Nov | The training at the sizes taken from AlphaZero and KataGo, on the Mac, from a fresh 256×16 network, one network for the three alliances: a quarter of the decisions kept and searched with 800 simulations and exploration noise, the rest with 150, which count the visits a reused tree brings (Q-023), no depth limit, 8 simulations a request (Q-022), the move drawn in game round 1 only, the GPU with compiled layers, self-play that never stops, a network update of 50 training steps of 256 training samples from a replay buffer of 100,000, a model export every 36 network updates. Its first part, `1-six-processes` (code f6d3a31), played 6 game processes of 5 games from 07:13 and kept a median of 8.3 CPU cores busy, over the owner's allowance of 8 cores and 16 GB, so it was stopped at 07:37 after two network updates; `2-five-processes` started afresh at 07:40 with 5 processes of 5 games and a network update after every 25 finished games; its supervisor stopped it four times by 11:21, twice when the Mac's swap had grown by 4 GB and twice when its memory reached the 16 GB allowance during a network update, and after the owner raised the allowance to 20 GB it went on at 11:26 from a new control directory, `run-control-20gb`, which adopted its checkpoint. `report-2026-11-25/` holds the snapshot of the second part's logs at 17:16 and `make_report.py`, which wrote the record of its 19th network update. Its CPU load's ten-minute median had reached 9 cores by then, the owner's limit, and its memory the 19 GB stop line at the start of network updates (15:47, 16:21), so the second part ended at 17:33 after 19 network updates and 517 games (with 1 failed game in batch 18 on a reproducible naval screening retreat defect), and `3-four-games` went on at 17:34 from its 19th network update's network (exported when it last resumed) with 5 processes of 4 games, a network update of 40 training steps after every 20 finished games, a new replay buffer, and the GPU's caches released every 5 training steps. Each part keeps its own `code/`, `start.sh` with the command, `launch.sh`, which starts `keeper.sh`, which restarts the part after a stop, with `watchdog.sh` beside it, and `log_cpu_memory.py`, which writes `cpu_memory.log`. On 26 November the third part was stopped at 06:52, after 55 network updates in all, and started again from its checkpoint at 07:34, while `evaluations-2026-11-26/` played the run's first evaluation against the scripted balanced policy: `play.sh` plays one job, a player in one alliance's seat on a list of seeds; `jobs.txt`, `jobs-again.txt` and `jobs-untrained.txt` list the jobs, `evaluate.sh` and `run_jobs.py` ran them, `reports/` and `logs/` hold their output and `evaluations.log` says when each ran; `summarize.py` and `make_record.py` read the reports. The third part then ran uninterrupted for 22.0 hours through 83 more network updates (with 1 failed game in batch 89 on the same screening retreat defect, Q-025), staying at 6.7 to 7.8 CPU cores (ten-minute median) and ~11 GB median physical footprint, and was paused at 05:39 on 27 November after 138 network updates in all (local generation 119) while `evaluations-2026-11-27/` evaluated `models/generation-000119.pt` (exported from its pause checkpoint) on all 24 held-out seeds against the scripted balanced policy, before resuming from its checkpoint at 06:26. It then ran uninterrupted for 24.4 hours through 92 more network updates with zero failed games (6.7 to 7.8 CPU cores ten-minute median, 11.0 GB median physical footprint), and was paused at 06:52 on 28 November after 230 network updates in all (local generation 211) while `evaluations-2026-11-28/` evaluated `models/generation-000211.pt` (exported from its pause checkpoint) on all 24 held-out seeds against the scripted balanced policy; it remained paused pending Q-024. On 29 November, after Q-024 was answered with historical opponent diversity (keeping the scripted balanced policy strictly unseen) and a wider replay window, `4-opponent-pool` started at 10:51 on frozen commit `294605b` (with the Q-025 naval screening fix and `OpponentPool`) from update 55's weights (`seed-opponents/update-055-gen-036.pt`), seeded with five historical exports (`seed-opponents/`: updates 19, 55, 91, 163 and 230), playing 5 processes of 4 games with 40% mixed-opponent games (half 1-opponent / 2-live, half 2-opponent / 1-live; 2 active MPS opponent slots rotating every 8 games; 150-sim opponent searches), 12% of live decisions kept (800 sims + root noise), a 150,000-sample replay buffer (~1,045 games / ~52 updates), 32 training steps of 256 samples per 20-game update, and a new export added to the pool every 24 updates; its first network update completed cleanly in 23.7 minutes (zero failed games, 5,500–6,146 evals/s, 6.0–6.5 CPU cores ten-minute median, 9.26 GB peak physical footprint during the 14.4-second GPU update, with automatic slot rotation verified). It reached 45 network updates (910 games, zero failed games) by 00:27 on 30 November, then entered a 32–40 minute `memory_limit` restart loop (>20.0 GB) once the 150,000-sample replay buffer neared capacity (~139,000 samples, 2.59 GB `checkpoint.pt`) because legacy `torch.save` buffered `data.pkl` twice in RAM on top of `copy.deepcopy` and dict-of-arrays unpickling fragmented the heap; it was stopped cleanly at 02:24 on 30 November with `models/generation-000045.pt` preserved. On 30 November at 02:45, `5-opponent-pool` continued on frozen commit `5b8d1bf` (streaming ZIP64 replay checkpoints, flat-bytes `CampaignZoneInput` pickling, post-update MPS cache release, and a consecutive-stall breaker in `keeper.sh`) from `4-opponent-pool`'s network update 45 weights (`seed-opponents/4-opponent-pool-gen-045.pt`), seeded with seven historical checkpoints (updates 19, 55, 91, 163, 230 plus `4-opponent-pool` generations 24 and 45) and the same self-play and replay settings; it reached local update 49 (zero failed games, 12.93 GB peak physical footprint across 9 processes) and was paused cleanly at 13:07 while `evaluations-2026-11-30/` evaluated `models/generation-000048.pt` (93 opponent-pool updates past update 55) on all 24 held-out seeds against the unseen scripted balanced policy, then resumed cleanly at 13:47. It ran uninterrupted for 18.5 hours through local update 146 (2,952 games in part 5, zero failed games, 6.3–7.6 CPU cores ten-minute median, 13.45 GB max physical footprint / 14.08 GB supervisor peak) and was paused cleanly at 08:16 on 1 December while `evaluations-2026-12-01/` evaluated `models/generation-000144.pt` (189 opponent-pool updates past update 55) on all 24 held-out seeds against the unseen scripted balanced policy, then resumed cleanly at 09:00. After completing local update 147, it was paused cleanly at 09:26 while `head-to-head-2026-12-01/` played a matched 192-game neural head-to-head of `pool-189` vs `update-55` across all 8 seat configurations and all 24 held-out seeds on the GPU (192/192 terminal in 32.5 minutes, zero failures), then resumed cleanly at 10:00. It reached local update 246 (4,967 games in part 5, zero failed games; two brief Mac-wide `machine_memory_short` pauses on 1 December recovered cleanly in under 2 minutes each, max physical footprint ~13.8 GB, 6.4–7.0 CPU cores ten-minute median) and was paused cleanly at 07:07 on 2 December while `evaluations-2026-12-02/` evaluated `models/generation-000240.pt` (285 opponent-pool updates past update 55) on all 24 held-out seeds against the unseen scripted balanced policy, then resumed cleanly at 07:45. It then ran uninterrupted for 31.0 hours (median 6.2 CPU cores, 11.14 GB median / 14.08 GB max physical footprint, 14.49 GB supervisor peak) through local update 399 (444 opponent-pool updates past update 55; 8,029 games in part 5, 81.20 wall hours and 1.60 billion evaluations, zero failed games, finishing with 0.249 fresh policy KL and 7.01-point fresh value miss) and was stopped cleanly at 14:48 on 3 December at the owner's request with `checkpoint.pt` and exports through `generation-000384.pt` preserved, then resumed cleanly from `checkpoint.pt` at 15:01. On 4 December, after running cleanly to local update 531 (10,693 games in part 5, zero failed games, 4.0–7.1 CPU cores ten-minute median, 11.29 GB median / 13.93 GB max physical footprint since the 3 December resume, one brief Mac-wide `machine_memory_short` pause at 10:32 recovered in under 2 minutes, fresh policy KL down to 0.246 nats in updates 526–573), it paused cleanly after saving `checkpoint.pt` at 18:38 while `evaluations-2026-12-04/` evaluated `models/generation-000528.pt` (573 opponent-pool updates past update 55) on all 24 held-out seeds against the unseen scripted balanced policy (72/72 terminal), then resumed cleanly from `checkpoint.pt` at 19:39. On 5 December, after running uninterrupted overnight for 12.7 hours through local update 589 (11,853 episodes in part 5, zero restarts, zero failed games, 5.5–7.4 CPU cores ten-minute median with median 6.4, 10.73 GB median / 12.81 GB max physical footprint, fresh policy KL down to 0.235 nats and explained variance +0.451), it paused cleanly right after saving `checkpoint.pt` at 08:21 while `evaluations-2026-12-05/` exported `models/generation-000589.pt` (634 opponent-pool updates past update 55) from the paused checkpoint and evaluated it on all 24 held-out seeds against the unseen scripted balanced policy (72/72 terminal), then auto-resumed cleanly from `checkpoint.pt` at 09:26. It then ran through local update 612 (657 opponent-pool updates past update 55; 12,331 episodes in part 5, 126.77 wall hours and 2.50 billion evaluations, zero failed games; one brief Mac-wide `machine_memory_short` pause at 10:03 recovered cleanly by 10:05; 5.7–7.0 CPU cores ten-minute median with median 6.2, 11.31 GB median / 13.36 GB max physical footprint; fresh policy KL down to 0.218 nats and fresh value miss 7.00 points over local updates 601–612) and was paused cleanly at 14:52 on 5 December at the owner's request with `checkpoint.pt` and model exports through `generation-000600.pt` preserved, then resumed cleanly from `checkpoint.pt` at 15:10. It ran uninterrupted through local update 629 (674 opponent-pool updates past update 55; 12,678 episodes in part 5, 130.53 wall hours and 2.58 billion evaluations, zero failed games; 5.6–6.7 CPU cores ten-minute median with median 6.2, 10.37 GB median / 11.98 GB max physical footprint; fresh policy KL 0.218 nats and fresh value miss 6.87 points over local updates 606–629) and was paused cleanly at 18:57 on 5 December at the owner's request with `checkpoint.pt` and model exports through `generation-000624.pt` preserved. On 6 December at 08:13, `6-air-landing-fix` continued on frozen commit `e09d6d9` (adding the Q-029 engine fix so aircraft may attack a land zone where an amphibious assault was already declared earlier in Combat Movement) from `5-opponent-pool`'s exact latest network update 629 weights (`seed-opponents/5-opponent-pool-gen-629.pt`, exported from `5-opponent-pool/run/checkpoint.pt` at 674 opponent-pool updates past update 55) with a fresh replay buffer and optimizer under the new engine, seeded with 14 historical checkpoints spanning pure self-play (updates 19, 55, 91, 163, 230), `4-opponent-pool` (gen 45), and `5-opponent-pool` (gens 48, 144, 240, 336, 432, 528, 589, 629), and the same 5-process / 20-game / 150,000-sample / 40%-mixed self-play settings. It ran uninterrupted for 13.04 hours through local update 58 (732 opponent-pool updates past update 55; 1,162 episodes in part 6, 251.6 million evaluations, zero failed games; 5.6–7.3 CPU cores ten-minute median with median 6.4, 10.04 GB median / 13.32 GB max physical footprint; fresh policy KL 0.280 nats and fresh value miss 8.06 points over local updates 35–58) and was paused cleanly at 21:17 on 6 December at the owner's request with `checkpoint.pt` (2.7 GB, full replay buffer) and model exports through `generation-000048.pt` preserved, then resumed cleanly from `checkpoint.pt` at 06:59 on 8 December. It ran through local update 86 (760 opponent-pool updates past update 55; 1,740 episodes in part 6, 19.20 wall hours and 366.7 million evaluations, zero failed games; one brief Mac-wide `machine_memory_short` pause at 08:08 recovered cleanly by 08:10; 5.1–7.1 CPU cores ten-minute median with median 6.3, 11.82 GB median / 13.98 GB max physical footprint; fresh policy KL 0.274 nats and fresh value miss 8.08 points over local updates 75–86) and was paused cleanly at 13:13 on 8 December at the owner's request with `checkpoint.pt` (2.6 GB) and model exports through `generation-000072.pt` preserved. On 9 December it was set as the active target for automatic nightly training (23:00–05:00 local time via `tools/nightly_campaign_training.sh` and macOS user `launchd` agents). Across ten automatic nightly windows from 9 to 19 December it advanced to local update 354 (1,028 opponent-pool updates past update 55; 7,224 episodes in part 6, 78.47 wall hours and 1.38 billion evaluations, 12 failed games from three auto-recovered game-worker `SIGABRT` aborts matching Q-012; fresh policy KL 0.248–0.266 nats and fresh value miss 7.03–7.76 points across updates 193–354, finishing at 0.265 nats and 7.91 points over updates 343–354) with `checkpoint.pt` (2.80 GB) and model exports through `generation-000336.pt` preserved; nightly training was disabled via `NIGHTLY_DISABLED` on 19 December at the owner's request. | [The training run at 256×16 at its 19th network update](records/training_256x16_update_19_2026_11_25.md); [the training run at 256×16 against the scripted policy after 55 network updates](records/training_256x16_update_55_2026_11_26.md); [after 138 network updates](records/training_256x16_update_138_2026_11_27.md); [after 230 network updates](records/training_256x16_update_230_2026_11_28.md); [after 93 opponent-pool updates](records/training_256x16_pool_93_2026_11_30.md); [after 189 opponent-pool updates](records/training_256x16_pool_189_2026_12_01.md); [head-to-head `pool-189` vs `update-55`](records/head_to_head_pool_189_vs_update_55_2026_12_01.md); [after 285 opponent-pool updates](records/training_256x16_pool_285_2026_12_02.md); [after 573 opponent-pool updates](records/training_256x16_pool_573_2026_12_04.md); [after 634 opponent-pool updates](records/training_256x16_pool_634_2026_12_05.md) |

## Measurements and checks

| Folder | Started | What it was | Record |
| --- | --- | --- | --- |
| `episode-guard-check-2026-10-23` | 23 Oct | A run stopped by its budget of moves per game (status `episode_budget_exhausted`). | |
| `episode-scaling-2026-10-23` | 23 Oct | Games of one, two and eleven rounds at several simulation counts and search depths (`episode-*.json`); the folder was first named after RCL-014. | |
| `one-round-speed-check-2026-10-23` | 23 Oct | The one-round run again, as a speed check. | [Bounded AI orders](records/action_interface_2026_10_24.md) |
| `performance-2026-10-23` | 23 Oct | Profiles of game collection and network updates before and after a speed change (`baseline`, `optimized_paired.json`). | |
| `action-interface-2026-10-24` | 24 Oct | The bounded AI orders: validation plan, behaviour cases, the baseline's code and a one-round run on the new interface. | [Bounded AI orders](records/action_interface_2026_10_24.md) |
| `encoder-pass-2026-10-24` | 24 Oct | One-round runs before and after a change to the input's encoding pass, with the baseline's code. | [Bounded AI orders](records/action_interface_2026_10_24.md) |
| `replay-capture-smoke-test-2026-10-24` | 24 Oct | A short run that captured its game for replay. | |
| `viewer-smoke-test-2026-10-24` | 24 Oct | A short run whose games the Campaign Observatory showed. | |
| `backend-foundation-2026-10-25` | 25 Oct | Positions and scripted games kept as benchmark workloads (`*.workload.json`). | |
| `checkpoint-pilot-10games-2026-10-25` | 25 Oct | Ten three-round games with recovery checkpoints. | |
| `native-concurrency-2026-10-25` | 25 Oct | Games with the engine's game threads running in parallel, old code against new. | |
| `numeric-input-2026-10-25` | 25 Oct | Runs before and after numeric network inputs. | |
| `numeric-input-reuse-2026-10-25` | 25 Oct | The same with the input reused; old and new code each played 1,094 decisions. | |
| `gpu-backend-2026-10-26` | 26 Oct | Measurements of the GPU rules backend, since removed. | |
| `cpu-processes-2026-10-28` | 28 Oct | Self-play with 2 and 10 processes. | |
| `cpu-profile-2026-10-28` | 28 Oct | CPU profiles of applying a move and listing legal moves. | |
| `cpu-scheduling-2026-10-28` | 28 Oct | Self-play timings of two ways to batch work (`batched_menu`, `batched_table`). | |
| `dead-ends-2026-10-28` | 28 Oct | Random games that look for dead ends, before and after a fix. | |
| `eleven-round-2026-10-28` | 28 Oct | The first eleven-round self-play, and two recorded games. | |
| `eleven-round-confirm-2026-10-28` | 28 Oct | Eleven-round self-play repeated (`selfplay_10x10`). | |
| `move-generation-2026-10-28` | 28 Oct | The legal moves checked game by game against the patrol rules (`patrolrules-*`). | |
| `production-benchmark-2026-10-28` | 28 Oct | The network's cost on one CPU core and on the GPU, and self-play at 64×2 with 64 simulations. | |
| `training-workers-2026-10-28` | 28 Oct | Three-round training with no worker processes, 4 and 8. | |
| `worker-queue-2026-10-28` | 28 Oct | Self-play from a queue of games (`queue_10x30`). | |
| `game-cpu-profile-2026-10-29` | 29 Oct | CPU profiles of a game process over 600 to 4,000 seconds. | |
| `landing-plan-2026-10-29` | 29 Oct | Random games that look for dead ends around the landing-plan rule. | |
| `shared-gpu-2026-10-29` | 29 Oct | Self-play of 8 processes of 4 games with one shared evaluator on the GPU. | |
| `games-per-hour-2026-10-30` | 30 Oct | Games an hour with 8 and 10 processes, the network on the CPU or the GPU. | |
| `nine-fixes-2026-10-30` | 30 Oct | An identity check of searches after nine fixes (`identity_all`). | |
| `one-move-skip-2026-10-30` | 30 Oct | Identity checks of searches with and without skipping decisions that have one legal move (`identity_search`, `identity_skip`). | |
| `profile-2026-11-02` | 2 Nov | A profiled training iteration of eleven-round games at 64×2. | |
| `profile-check-2026-11-02` | 2 Nov | A one-round check of the profiler. | |
| `zone-speed-2026-11-02` | 2 Nov | Training iterations with the zone encoding, the network on the CPU and on the GPU. | |
| `search-copies-2026-11-04` | 4 Nov | Matched training iterations before and after the search kept a game copy at every tree position. | [Search copies](records/search_copies_2026_11_04.md) |
| `sample-example-2026-11-05` | 5 Nov | The training iteration whose decision 612 is the design document's running example. | [One real training sample](records/training_sample_2026_11_05.md) |
| `coordinator-lookups-2026-11-12` | 12 Nov | Matched training iterations before and after the fused column lookup. | [The fused column lookup](records/coordinator_lookups_2026_11_12.md) |
| `game-process-profile-2026-11-13` | 13 Nov | A profiled training iteration: where the game processes' time goes. | [Game processes](records/game_processes_2026_11_13.md) |
| `supply-cache-2026-11-14` | 14 Nov | Matched training iterations before and after caching supply answers. | [Supply cache](records/supply_cache_2026_11_14.md) |
| `coordinator-rounds-2026-11-17` | 17 Nov | A profiled training iteration: where a coordinator round's time goes. | [Coordinator rounds](records/coordinator_rounds_2026_11_17.md) |
| `self-play-never-stops-2026-11-17` | 17 Nov | Two matched pairs, self-play that never stops against alternating training iterations. | [Self-play that never stops](records/self_play_never_stops_2026_11_17.md) |
| `one-network-2026-11-17` | 17 Nov | Matched runs of 3.7 hours, one network for the three alliances against three. | [One network](records/one_network_comparison_2026_11_17.md) |
| `compiled-forward-2026-11-18` | 18 Nov | The compiled zone and position layers against the layers as written. | [Compiled forward pass](records/compiled_forward_2026_11_18.md) |
| `gpu-training-2026-11-18` | 18 Nov | Two matched pairs at 256×8 on the GPU, with and without the compiled layers. | [Compiled layers in GPU training](records/gpu_training_compiled_2026_11_18.md) |
| `concurrent-games-2026-11-18` | 18 Nov | 63 and 126 concurrent games at 256×8 on the GPU. | [Concurrent games on the GPU](records/concurrent_games_gpu_2026_11_18.md) |
| `never-stops-gpu-2026-11-18` | 18 Nov | Self-play that never stops on the GPU against alternating training iterations. | [Never stops on the GPU](records/never_stops_gpu_2026_11_18.md) |
| `server-profile-2026-11-18` | 18 Nov | A profiled training iteration: where the inference server's time goes on the GPU. | [Inference server profile](records/inference_server_profile_gpu_2026_11_18.md) |
| `readout-fix-2026-11-18` | 18 Nov | The policy readout without a repeat, in profiled training iterations. | [Readout without a repeat](records/readout_without_repeat_2026_11_18.md) |
| `engine-profile-2026-11-19` | 19 Nov | A profiled training iteration: where the game processes' time goes on the GPU. | [Game processes on the GPU](records/game_processes_gpu_2026_11_19.md) |
| `search-cpp-2026-11-19` | 19 Nov | Two matched pairs before and after the search in C++. | [The search in C++](records/search_in_cpp_2026_11_19.md) |
| `concurrent-cpp-2026-11-19` | 19 Nov | 189, 252 and 378 concurrent games with the search in C++. | [Concurrent games with the C++ search](records/concurrent_games_cpp_search_2026_11_19.md) |
| `speed-256x16-2026-11-24` | 24 Nov | Self-play speed at the sizes taken from AlphaZero and KataGo: a fresh 256×16 network on the GPU, 800 simulations with exploration noise on a quarter of the decisions and 150 on the rest, no depth limit, 25 minutes a part, each part from its own copy of the code: `1-current-code` (48 concurrent games, one simulation a request), `2-eight-per-request-overlapped` (8 simulations a request and overlapped inference batches; stopped after 22 minutes by the supervisor when the Mac's swap had grown by 4 GB), `3-engine-cuts-24-games` (the engine's lighter bookkeeping, 6 game processes of 4 games, and a network update of 300 training steps; stopped after 8 minutes on the Mac's swap), `4-thirty-games` (the same code with 6 game processes of 5 games and network updates of 50 training steps, 20 minutes) and `5-update-releases` (the layout and network update of the third part, with the GPU's caches released every 20 training steps, 15 minutes). `run_part.sh` starts a part and `start_part3.sh` to `start_part5.sh` the later ones; `rates.py`, `summary.py`, `updates.py`, `memory.py` and `evidence.py` read them, `footprints.py` sampled the fourth and fifth parts' physical footprints, and `make_record_json.py` writes the record's evidence file; `benchmarks/` holds the GPU, search and memory benchmarks, the game processes' stack samples and the scripts that classify them. | [Self-play speed at 256×16](records/self_play_speed_256x16_2026_11_24.md) |
| `reused-visits-2026-11-25` | 25 Nov | Network evaluations a search asks for along two games with the training run's search settings and a stand-in network, with and without the fast searches counting the visits their root holds from the reused tree: `counted_visits.py` and its output. | [Fast searches that count a reused tree's visits](records/reused_visits_counted_2026_11_25.md) |
| `play-page-check-2026-12-02` | 2 Dec | Three whole games through the play page, one as each alliance, against the model export `generation-000264.pt` of `training-256x16-2026-11-25/5-opponent-pool`, written after that part's 264th network update, 150 simulations a decision on one CPU thread: `games/` (each game's folder as the play server saved it, with its move log and its replay), `stand-in.js` (the script that chose at random from the page's list for the person), `summarize.py` (the record's numbers from the saved games) and `forward_pass_times.py` with its two outputs (the network's forward pass alone, for one state and for several at once, on one and on two CPU threads). | [Three whole games through the play page](records/play_server_2026_12_02.md) |
| `truce-declarations-2026-12-03` | 3 Dec | Two checks of when the warlords pick sides and when the Chinese Truce is offered after declarations of war on Japan: `attack_after_declarations.py` (seed 0, Japan's Tactical Bomber in Tokyo attacks Shantung after the KMT's declaration of war, with and without the CCP's, the Beiping–Hopeh warlord's die chosen) with its output `variants.json`, and `count_declarations.py` with its output `declarations.json`, which replays up to both Chinese declarations the copies in `game-moves/` of the 20 move logs that `training-256x16-2026-11-25/5-opponent-pool` kept at 06:57 and the owner's game of 2 December (`owner-game-2026-12-02-172900-moves.jsonl`). | [The Chinese Truce after declarations of war on Japan](records/truce_after_declarations_2026_12_03.md) |
| `research-roll-check-2026-12-03` | 3 Dec | Two checks of the research roll: `faces.py` (seed 0, Japan's first Production Phase, each of the sixteen technologies attempted at Tokyo's Major Factory with each face of the twelve-sided die as the roll) with its output `faces.json`, and `count_research.py` with its output `research_in_saved_games.json`, which reads every research attempt and its die from the saved events of the three games in `play-page-check-2026-12-02/games/` and of the owner's game of 2 December in `human-games/`. | [Which rolls pass a research attempt](records/research_roll_2026_12_03.md) |
| `run-memory-2026-12-06` | 6 Dec | What the training run's memory held and what four parts of a run would take kept otherwise, measured in the last minutes of `training-256x16-2026-11-25/6-air-landing-fix` before its pause and in separate processes after it: `sample_footprints.py` with `footprints.jsonl` and `trainer_footprint.txt` (the run's processes by kind of memory), `analyze_samples.py`, `sample_in_memory.py` and `inflate_time.py` with their outputs (a training sample's layout, memory, compression and unpacking), `gpu_memory_probe.py` with its `gpu_memory_*.txt` (the GPU's memory of inference and network updates), `import_cost.py`, `probe_tree_parts.py` with `tree_parts.json` (search copies and the trees of 800-simulation searches) and `make_record.py`, which writes the record's evidence file. | [What the training run's memory holds](records/run_memory_2026_12_06.md) |
| `owner-game-analysis-2026-12-08` | 8 Dec | The analysis of the owner's first game as the Axis, `human-games/2026-12-02-172900-axis-seed-1162807568`: `analyse_game.py` (what happened in a saved game of the play server, read from its replay alone), `network_reads_owner_game.py` (the owner's move log played again, with the network's action probabilities at each of the owner's decisions and its values at the start of each Player Turn, one forward pass each), `network_game.py` (the owner's seed played by generation 288 of `training-256x16-2026-11-25/5-opponent-pool` in all three seats, 150 simulations a decision, through the play server's own code, saved in `network-game/`), `make_record.py` (the record's evidence file and figures), their outputs in `analysis/` and their logs. | [The owner's first game as the Axis](records/owner_game_axis_2026_12_08.md) |

`retired-branch-bundle-2026-10-31` is no run: it keeps, as a git bundle, the
GPU self-play branch retired on 31 October 2026.

## Files deleted on 6 December 2026

On 6 December 2026, when the Mac's disk had 14 GB left, 1,442 files of the
runs above were deleted, 167.3 GB in all, at the owner's answer to
[Q-030](../questions.md#answered) ([record](records/disk_use_2026_12_06.md);
its evidence file lists every path). They were network exports
(`models/generation-NNNNNN.pt`), recovery checkpoints (`checkpoint.pt`), their
backups (`checkpoint.pt.previous`) and starting copies (`initial.pt` and
`evaluation-checkpoint.pt`). Of those kinds these were kept:

- `training-256x16-2026-11-25/6-air-landing-fix`, the part then running, whole;
- every network export of `training-256x16-2026-11-25`, and its
  `5-opponent-pool/run/checkpoint.pt`;
- in every other folder of exports its last export, and the exports that the
  held-out evaluations of four training runs played: generations 0 and 4 of
  `training-2026-11-02`, 0, 5, 6 and 7 of `training-2026-11-19`, 0 and 141 of
  `training-2026-11-22`, and 0, 197, 288, 363 and 595 of
  `training-land-weighted-2026-11-22`;
- the checkpoints and starting copies that records name, in
  `one-round-speed-check-2026-10-23`, `action-interface-2026-10-24`,
  `one-network-2026-11-17/one`, `concurrent-games-2026-11-18/games-126` and
  `training-2026-11-19/4-choice-b`;
- `sample-example-2026-11-05` whole.

Every other file stayed: settings, logs, move logs, reports, scripts and copies
of the code. The tables above describe each run as of its own date, so a
checkpoint or an export they name may be one of the files deleted.

## Moved and renamed folders

| Earlier path | Folder now |
| --- | --- |
| `studies/campaign/runs/m12-smoke-2026-10-23` | `smoke-test-2026-10-23/1-interrupted` |
| `studies/campaign/runs/m12-final-smoke-2026-10-23` | `smoke-test-2026-10-23/2-completed` |
| `studies/campaign/runs/stage-a-guard-check-2026-10-23` | `episode-guard-check-2026-10-23` |
| `studies/campaign/runs/stage-a-one-round-2026-10-23` | `one-round-training-2026-10-23` |
| `studies/campaign/runs/stage-a-speedcheck-2026-10-23` | `one-round-speed-check-2026-10-23` |
| `studies/campaign/runs/scaling-2026-10-23-rcl014` | `episode-scaling-2026-10-23` |
| `studies/campaign/runs/replay-capture-smoke-20261024` | `replay-capture-smoke-test-2026-10-24` |
| `studies/campaign/runs/viewer-complete-smoke-20261024` | `viewer-smoke-test-2026-10-24` |
| `studies/campaign/runs/three-round-10h-2026-10-24` | `three-round-training-2026-10-24/1-first-attempt` |
| `studies/campaign/runs/three-round-10h-2026-10-24-r2` | `three-round-training-2026-10-24/2-second-attempt` |
| `studies/campaign/runs/three-round-10h-2026-10-24-r3` | `three-round-training-2026-10-24/3-first-60-games` |
| `studies/campaign/runs/three-round-60more-2026-10-25` | `three-round-training-2026-10-24/4-sixty-more-games` |
| `studies/campaign/runs/night-2026-10-30` | `training-2026-10-30` |
| `studies/campaign/runs/night-2026-10-30/training` | `training-2026-10-30/1-thirteen-games` |
| `studies/campaign/runs/night-2026-10-30/training-2` | `training-2026-10-30/2-eleven-games` |
| `studies/campaign/runs/night-2026-10-30/training-3` | `training-2026-10-30/3-eleven-games-again` |
| `studies/campaign/runs/night-2026-10-30/training-4` | `training-2026-10-30/4-raider-fix` |
| `studies/campaign/runs/night-2026-11-02` | `training-2026-11-02` |
| `studies/campaign/runs/archive` | `retired-branch-bundle-2026-10-31` |
| `tmp/action-interface-2026-10-24` | `action-interface-2026-10-24` |
| `tmp/encoder-pass-2026-10-24` | `encoder-pass-2026-10-24` |
| `tmp/self-play-never-stops-2026-11-17` | `self-play-never-stops-2026-11-17` |
| `tmp/coordinator-rounds-2026-11-17` | `coordinator-rounds-2026-11-17` |
| `tmp/one-network-2026-11-17` | `one-network-2026-11-17` |
| `tmp/compiled-forward-2026-11-18` | `compiled-forward-2026-11-18` |
| `tmp/server-profile-2026-11-18` | `server-profile-2026-11-18` |
| `tmp/readout-fix-2026-11-18` | `readout-fix-2026-11-18` |
| `tmp/never-stops-gpu-2026-11-18` | `never-stops-gpu-2026-11-18` |
| `tmp/concurrent-games-2026-11-18` | `concurrent-games-2026-11-18` |
| `tmp/gpu-training-2026-11-18` | `gpu-training-2026-11-18` |
| `tmp/engine-profile-2026-11-19` | `engine-profile-2026-11-19` |
| `tmp/concurrent-cpp-2026-11-19` | `concurrent-cpp-2026-11-19` |
| `tmp/search-cpp-2026-11-19` | `search-cpp-2026-11-19` |
| `tmp/training-2026-11-19` | `training-2026-11-19/1-first-night` |
| `tmp/training-2026-11-20` | `training-2026-11-19/2-morning` |
| `tmp/training-2026-11-20b` | `training-2026-11-19/3-afternoon` |
| `tmp/training-2026-11-20c` | `training-2026-11-19/4-choice-b` |
| `tmp/training-2026-11-21` | `training-2026-11-19/5-restart` |
| `tmp/diagnosis-2026-11-21` | `memory-check-2026-11-21` |
| `tmp/diagnosis-2026-11-21/run` | `memory-check-2026-11-21/1-two-processes` |
| `tmp/diagnosis-2026-11-21/run-one-process` | `memory-check-2026-11-21/2-one-process` |
| `tmp/diagnosis-2026-11-21/run-seven-games` | `memory-check-2026-11-21/3-seven-games` |
| `tmp/diagnosis-2026-11-21/run-fourteen-games` | `memory-check-2026-11-21/4-fourteen-games` |
| `tmp/diagnosis-2026-11-21/run-large-quarantine` | `memory-check-2026-11-21/5-quarantine-4gb` |
| `tmp/diagnosis-2026-11-21/run-quarantine-2gb` | `memory-check-2026-11-21/6-quarantine-2gb` |
| `tmp/diagnosis-2026-11-21/run-quarantine-1gb` | `memory-check-2026-11-21/7-quarantine-1gb` |
