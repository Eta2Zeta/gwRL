# Repository instructions

## Version control

- Commit completed, validated work in coherent units and push it to the current
  branch's configured upstream before reporting that repository work is finished.
  The user expects commits and pushes as part of the normal workflow.
- Keep dependent code, data and tests together. Use descriptive commit subjects;
  do not accumulate several completed milestones as one uncommitted backlog.
- Inspect the working tree before staging. Stage explicit paths, review the
  staged diff and run the checks appropriate to the change. Preserve unrelated
  user changes and personal notes.
- Respect the existing ignore policy for local images, build products, caches
  and training scratch output. Never commit credentials or temporary files.
- Every run of the campaign program, training or measurement, writes into its
  own folder under `studies/campaign/runs/`, named by what the run is and the
  date it started (`training-2026-11-22`). A run in parts keeps its parts
  inside, named by order and what they are (`training-2026-11-19/4-choice-b`).
  A run started by a script keeps the script, its code and its logs in its
  folder; nothing of a run goes in `tmp/`. When a run starts, add its line to
  [the list of runs](docs/archive/runs.md).
- When a run, or a part of one, has ended for good and will not be resumed,
  delete its `checkpoint.pt`, `checkpoint.pt.previous` and `initial.pt` (up to
  2.7 GB each at 256×16) and say so in its line of the list of runs. Its
  network exports stay: the program exports the network a run stops with, so
  the last of them is its final network. Git ignores the run folders and the
  Mac keeps no other copy, so ask the owner before deleting anything else of a
  run (Q-030). Check the disk's free space before a run starts.
- Fetch before pushing and inspect upstream divergence. Preserve remote work;
  do not force-push, rewrite shared history or discard changes without an explicit
  user request.
- Report the commits, push status and verification results concisely.

## Training efficiency

- Treat rule correctness and efficient training as joint design requirements.
  Design engine, search and neural-input interfaces for repeated self-play and
  simulated actions from the start; passing functional tests alone does not
  establish that an implementation is practical for reinforcement learning.
- Reuse legal actions and observations for an unchanged complete decision state
  instead of regenerating them separately for selection, neural input and action
  validation. Retain an authoritative legality check for external or stale
  actions. Bound caches and invalidate them when relevant state, pending choices,
  declaration offers, acting faction or rules change; board positions alone are
  not sufficient cache identities. Model-derived results also require a matching
  model version and invalidation after weight updates.
- Avoid repeated serialization, parsing, graph construction and Python/C++
  transfers in frequently executed search steps. Reuse immutable scenario data,
  batch neural evaluations where useful, and choose compact interfaces. Move
  measured bottlenecks into compiled code when justified; changing languages
  without measuring is not an optimization plan.
- Measure representative search positions and completed self-play games before
  larger runs, including intended search budgets, later phases and model sizes.
  Compare matched workloads, wall time, completed-game throughput and peak memory;
  evaluate learning strength under equal compute budgets. Do not infer training
  feasibility from a tiny smoke run or from CPU utilization alone.
- Preserve every legal choice, game rule and dice distribution when optimizing.
  Do not silently reduce search budgets, model size or game horizons to report a
  speedup, or score unfinished games as terminal. Distinguish algorithm changes
  from implementation optimizations and verify each with appropriate correctness
  checks and before/after measurements.
- All runs so far are experiments, not production. New methods need not
  reproduce earlier runs, resume earlier checkpoints or keep superseded modes;
  replace them rather than maintaining compatibility. Match game behavior (legal
  choices and resulting states for the same position and dice), never internal
  byte formats. Identical results are a cheap check for speed-only changes, not
  a design constraint; a faster method may change float rounding or randomness.
- Respect the current user allowance of at most 8 CPU cores and 20,000,000,000
  bytes of memory, including worker/coordinator overhead, until the user changes
  it: "I just want to give it like 8 cores and 16gbs of memory" (the user, 21
  November 2026; on 25 November the user said again that it is 8 cores), and
  "Let's give the alloance to 20gb" (25 November 2026). The Mac's M4 Max has 10
  performance cores and 36 GB. A run's median CPU cores, in its half-minute or
  one-minute windows, may go a little over 8 but stays below 9: "a bit over 8 is
  fine, as along as it doesn't go to 9" (25 November 2026). Count its memory by
  the processes' physical footprints, as Activity Monitor does.
  Efficient code does not by itself establish that AlphaZero-style search is the
  best learning method or that this campaign can train to useful strength on the
  available hardware; keep those claims subject to measured evaluation.

## Documentation

- Keep every page lean. The owner, 9 December 2026: "Whenever writing
  something pay attention to writing bloating". Write the least that lets the
  reader understand or decide. Words follow weight: something not built or a
  side issue gets a paragraph, not a section. Say each thing once, in its place,
  and link to it elsewhere; a page cites a record for numbers instead of
  copying them. Prefer cutting and replacing to adding, and before committing
  compare the words a change adds with what it needs. Lean is not missing
  steps: every step a reader needs stays.
- The documentation describes the program as it is now. `docs/README.md` is its
  starting point and says what to read for each purpose: `docs/design/` for how
  learning works, `docs/engine/` for how the rules engine works, by subject,
  `docs/rules/` for which rules are implemented and where the data comes from,
  `docs/questions.md` for what is waiting for the user's decision, and the
  guides beside the code they describe.
- When a change alters what a page describes, update that page in the same
  commit. Never describe a change in a new page instead. The reason for a
  choice that still holds belongs in the page that describes it; how the change
  came about belongs in the commit message.
- History lives in git and in `docs/archive/`. No current page may need the
  archive to be understood. Write a dated record in `docs/archive/records/` only
  for a measurement or an experiment someone may want to check again, such as a
  speed comparison or a training result: one short page with the setup, the
  numbers and what they do and do not show, beside its data file, plus a line in
  the archive's index. A current page cites a record as evidence for a number,
  never as the explanation of how something works.
- A finding that needs the user's decision goes in `docs/questions.md`, in the
  commit of the work that found it: a printed rule that can be read two ways, a
  choice between two designs, a problem found and not fixed. Never leave it only
  in a chat reply, a commit message or a file outside the repository. Write it
  so that it can be decided from the page alone: what the program does now,
  with a real case; why it matters; the choices and what each would change; and
  a recommendation. Its numbers come from a dated record. When the user
  answers, carry the answer out, state it in the page of the thing it changes,
  and shrink the question to one line in the answered list of
  `docs/questions.md`.
- Test counts, random-game tallies and other check results go in the commit
  message, not in a document. A settled rules question goes in
  `game_content/rules/clarifications.md` and in the page of the rule it changes.
- Name things by what they are. Outside `docs/archive/`, no file, folder,
  identifier or data field is named after a date, a milestone or a build stage,
  and no page or data string refers to one by its label (M0 to M11, Stage A):
  say "the scenario contract" or "the movement module". A stage label says
  when a thing was built, not what it is. `tests/test_documentation.py` checks
  the file names and the pages, every relative link, and every document the
  data or the code cites.
- One word means one thing, in every page and in chat. Use the standard term
  of machine learning or reinforcement learning where one exists (state,
  action, feature, embedding, forward pass, inference batch, minibatch,
  training step) and define it where it is first used; the design document's
  glossary lists every term, with the names the code and the dated records use
  instead. A word with more than one meaning in common use (step, batch, round,
  update, evaluation, depth, score, value, unit, move) always carries the word
  that says which: a training step or an Adam step, never a bare step; a game
  round, never the inference server's inference batch. A plain word may explain
  a term where it is introduced (a state is the game's position at one moment),
  but it is not used for that thing afterwards.
- `docs/design/README.md` is the central design document of the learning
  system: the game interface, search, the network's input, the network,
  training, runs, evaluation and their data structures. It builds the design up
  from its bricks, in plain words for a reader who knows basic reinforcement
  learning but not this project: every part is defined, with a diagram or a real
  example from the engine (decision 612 is the running one), before any later
  part uses it, and the last sections assemble the whole training loop. A
  mention of a later part must point ahead explicitly. Details a first reading
  can skip go in a section's closing "More detail" part.
- When the user asks how or why something works, put the explanation in the
  page that covers it (the design document for learning, the engine pages for
  the rules engine), then answer in chat briefly with a link to the section. Do
  not leave an explanation only in chat.
- When a question digs into a detail of an existing explanation, revise that
  section in place: rewrite, merge or reorganize it so the document stays
  layered and readable, instead of appending another layer of explanation.
- Verify statements against the code and say what is measured, what is inferred
  and what is open.
- Name the source of every statement, where it is made: a printed rule by its
  section and page of the rulebook or of a national reference sheet, read from
  the page itself and not from memory or from another page of the project; the
  program by its function and file; a scenario choice by the page or data file
  that records it; a number by the record that measured it. Look the source up
  before writing the statement: it often says more than was remembered.
- Never draw a diagram, table or formula in plain text, in any document. Draw
  diagrams as SVG figures in the `figures/` folder beside the page
  (`docs/design/figures/`, `docs/engine/figures/`; tracked despite the image
  ignore rule), with a title, a description and alt text, and look at them
  rendered before committing. Write tables as Markdown tables and formulas as
  math. Code blocks are for commands and code only.
- GitHub reads Markdown before maths: `\,` and other backslash-punctuation lose
  their backslash, `&` is mangled, and a formula line starting with `+`, `-` or
  `=` becomes a list or heading. Avoid them, and check new formulas through
  GitHub's Markdown API (`gh api markdown`, mode `gfm`) before committing.

## References

For STEM questions, especially mathematics and physics, first look for references
in `/Users/home/Documents/Education/Library/Books/Textbooks`. If those are insufficient,
then look online for papers and notes.
