# What the replay buffer and the manifest take, and how training samples compress — 5 December 2026

On 5 December 2026 the owner asked what besides the replay buffer would take
much memory in a training run long enough to reach superhuman play, and
whether 96 GB would hold one. This record measures the two parts of a run that
grow with the games it has played, in the checkpoint and the manifest that the
training run at 256×16 of 25 November wrote at 10:03 that day, in its fifth
part, which plays against a pool of earlier networks
(`studies/campaign/runs/training-256x16-2026-11-25/5-opponent-pool/run/`). The
[evidence file](replay_memory_2026_12_05.json) holds every number below and the
two scripts that measured them. The design document works out what they mean
at the scale of KataGo's yardstick
([design document, section 11](../../design/README.md#how-big-should-the-network-and-the-search-be)).

- **A training sample takes about 15.5 KB as saved.** The checkpoint's replay
  buffer held 150,000 training samples in 75 chunks of 2,000, 2,324,559,416
  bytes in all, 15,497 bytes a training sample. The record of 18 November
  measured about 17 KB a training sample in memory
  ([record](memory_in_training_2026_11_18.md)).
- **Training samples compress 9 to 35 times.** One chunk of 2,000 training
  samples, 29,193,653 bytes, shrank to 2,040,604 bytes with zlib at level 6,
  14.3 times, in 0.35 s, and to 831,028 bytes with LZMA at preset 6, 35.1 times,
  in 2.27 s. Cut into 400 pieces of 15,497 bytes, each compressed alone with
  zlib at level 6, the same chunk shrank 9.2 times on average and at least 4.3
  times.
- **The manifest grows about 5.7 KB a game.** `manifest.json` held 67,824,457
  bytes after 11,891 games and 590 network updates. Nearly all of it is the
  list of network updates (`runner["updates"]`), about 63 KB each as compact
  JSON, of which about 53 KB are the summaries of that network update's games
  (`episodes`). After every network update, `persist` in
  `studies/campaign/run.py` appends that entry and writes the whole manifest
  again; the checkpoint is saved only when a recovery checkpoint is due, every
  30 minutes in this run.

## How it was measured

Two scripts, in the evidence file, read the checkpoint as a ZIP archive and the
manifest as JSON while the run went on; they changed neither file. The chunk
compressed was the 38th of 75 (`replay/000037.pkl`). Its pieces of one
training sample's length were cut at fixed offsets, not at the training
samples' own boundaries.

## What it shows and does not show

It shows that the replay buffer's training samples repeat much of their
content, so a replay buffer kept compressed would take a ninth to a fourteenth
of the memory, and that the manifest grows with every game played. It does not
show how much one training sample compresses on its own, since the pieces did
not follow the training samples' boundaries; nor what compressing and
decompressing would cost a training step, whose minibatch is drawn from
anywhere in the replay buffer; nor how much memory the manifest's game
summaries take in the training process, which may be more than their JSON. One
chunk was measured, from one run's games against a pool of earlier networks.
