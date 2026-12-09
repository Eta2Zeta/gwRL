# How gwRL learns

This is the central design document of the learning system: how the program
learns to play the 1936–1941 Japan–China campaign. It builds the system up from
its bricks. Each section defines its parts, with a picture or a real example,
before any later section uses them, and the last sections put the whole training
loop together. One real decision, called decision 612 and introduced in
[section 2](#23-legal-actions-and-the-running-example), is the example throughout.
A section's last part, headed "More detail", can be skipped on a first reading.

**Words.** The document uses the standard terms of reinforcement learning and
machine learning, such as *state*, *action*, *feature*, *embedding*, *forward
pass* and *training step*, and each word means one thing only. A word that has
more than one meaning in common use always carries the word that says which one:
a *training step* or an *Adam step*, never a bare step; a *game round*, never a
bare round. Every term is defined where it is first used and listed in the
[glossary](#12-glossary).

The document is revised whenever a question digs into part of the design (see
`AGENTS.md`). The measurements behind its numbers are in the dated
[records of the archive](../archive/README.md#dated-records), which it links to
as evidence. The page
[The network's input](network_input.md) goes deeper into how a decision becomes
numbers.

## Contents

1. [In brief](#1-in-brief)
2. [The game, as the learner sees it](#2-the-game-as-the-learner-sees-it)
3. [What a network gives at a decision](#3-what-a-network-gives-at-a-decision)
4. [Choosing an action: search](#4-choosing-an-action-search)
   - [4.1 Why search](#41-why-search) · [4.2 One simulation](#42-one-simulation) ·
     [4.3 The PUCT score](#43-the-puct-score-of-an-action) ·
     [4.4 A toy search](#44-a-toy-search) ·
     [4.5 After the simulations](#45-after-the-simulations-visit-shares-and-the-move-played) ·
     [4.6 A real search](#46-a-real-search-decision-612) ·
     [4.7 More detail](#47-more-detail-on-the-search)
5. [How a decision becomes numbers](#5-how-a-decision-becomes-numbers)
   - [5.1 Features and feature values](#51-features-and-feature-values) ·
     [5.2 Three parts](#52-three-parts-zone-features-global-features-and-action-features) ·
     [5.3 Feature matrices](#53-the-input-as-feature-matrices) ·
     [5.4 An action's features](#54-an-actions-features-and-its-zones) ·
     [5.5 Static features](#55-static-features) ·
     [5.6 More detail](#56-more-detail-how-the-encoder-builds-the-input)
6. [Inside a network, brick by brick](#6-inside-a-network-brick-by-brick)
   - [6.1 Vectors](#61-vectors) · [6.2 Linear layers](#62-linear-layers) ·
     [6.3 The embedding layer](#63-the-embedding-layer-embeddings-and-embedding-tables) ·
     [6.4 A zone's vector](#64-a-zones-vector) ·
     [6.5 Global and action vectors](#65-the-global-vector-and-the-action-vectors) ·
     [6.6 Message-passing layers](#66-message-passing-layers-messages-along-the-borders) ·
     [6.7 The values](#67-the-values) ·
     [6.8 The action probabilities](#68-the-action-probabilities) ·
     [6.9 The whole network](#69-the-whole-network) ·
     [6.10 More detail](#610-more-detail-how-other-game-networks-read-their-input)
7. [Self-play and training samples](#7-self-play-and-training-samples)
8. [Training the network](#8-training-the-network)
   - [8.1 The loss](#81-the-loss) · [8.2 The gradient](#82-the-gradient) ·
     [8.3 Adam](#83-adam) ·
     [8.4 Training steps and network updates](#84-one-training-step-and-one-network-update) ·
     [8.5 Which numbers a training step moves](#85-which-numbers-a-training-step-moves) ·
     [8.6 Why small random minibatches](#86-why-small-random-minibatches) ·
     [8.7 How often a training sample is drawn](#87-how-often-a-training-sample-is-drawn)
9. [The whole loop, and running it](#9-the-whole-loop-and-running-it)
10. [Measuring strength](#10-measuring-strength)
11. [Known gaps and open questions](#11-known-gaps-and-open-questions)
12. [Glossary](#12-glossary)

## 1. In brief

Three agents, one per alliance (Axis, Allies and Comintern), learn the campaign
by playing it against each other many thousands of times, in the manner of
AlphaZero. They share one neural network, which is told which alliance is
choosing:

- **They look ahead before they act.** At every decision the agent whose turn
  it is plays possible continuations on copies of the game, a *search*
  (section 4), guided by the network (sections 3, 5 and 6).
- **They keep some of their decisions** as *training samples*: each with what
  the search preferred there and how the game ended (section 7).
- **They learn from them, while they play.** Self-play never stops: after every
  20 or so games that end, a *network update* adjusts the network to propose
  what the search preferred and to predict how games end (section 8), while the
  games go on, and every game takes up the new network as soon as it is ready. Those
  games and their network update make one *training iteration*. A better
  network makes the next searches better, and the loop repeats (section 9).

Whether that works for this game on this hardware is unproven: no training run
has yet shown robust playing strength ([section 10](#10-measuring-strength)).

## 2. The game, as the learner sees it

The rules are written in C++ (`src/`, `include/game/`) and reach Python as
`gwrl_cpp.CampaignEnv`, wrapped by `studies/shared/campaign_adapter.py`.

### 2.1 Alliances and nations

Each alliance plays for its nations: the Axis for Japan, the Allies for the KMT,
and the Comintern for the CCP and Mongolia. The eight Chinese warlords start
under nobody's control; some rules can later hand one to an alliance.

### 2.2 States: decisions, chance events and the end

A *state* is everything about the game at one moment: in a board game's words,
its position. A game is a chain of states, and each state is one of three kinds:

- **a decision:** one alliance chooses one *action* from a list of *legal
  actions*, the actions the rules allow there;
- **a chance event:** the engine rolls dice;
- **the end** of the game, the *terminal state*, after the eleventh game round
  (1941).

Reactions are decisions too: the defender picks casualties, an attacker chooses
whether to retreat, and so on. A full eleven-round game holds well over a
thousand decisions.

![A row of five states joined by arrows: a decision, where one alliance chooses one legal action; an action leads to the next decision, often by the same alliance; an action leads to a chance event, where the engine rolls dice, say for a battle; the dice lead to further decisions, over a thousand of them; the chain ends after game round 11 with the final scores. Below: one real game, played on 5 November with the networks after one network update (seed 1105), had 1,349 decisions and 183 chance events; its 612th decision is the running example, in game round 5 the Comintern choosing the CCP's Combat Movement from 5 legal actions; it ended Axis +49.0, Allies −63.8, Comintern −106.2.](figures/game_states.svg)

### 2.3 Legal actions, and the running example

**A legal action is a small data structure:** a kind plus labelled details. The
running example of this document is decision 612 of a game the networks played
on 5 November, after their first network update
([record](../archive/records/training_sample_2026_11_05.md)). That run kept a
network for each alliance, the setting before 18 November (`--networks three`,
section 8.4), so the examples speak of the Comintern's network, the one that
chose at decision 612; today one network serves all three alliances and gives
the same kinds of output at every decision. In game round 5,
during the CCP's Combat Movement, the Comintern chooses for the CCP. The CCP's
mountain infantry in Shensi has one movement point left and may attack one of
four neighbouring zones the KMT holds, Hopeh, Suiyuan, Szechwan or Tsinghai, or
the CCP may end its Combat Movement. So the decision has 5 legal actions. The
attack on Hopeh, as the engine writes it:

| Detail | Value |
| --- | --- |
| `kind` | `movement_route` |
| `unit` | `setup_ccp_land_china_shensi_mountain_infantry_1` |
| `path` | `[land_china_shensi, land_china_hopeh]` |
| `combat` | `true` |
| `mode` | `ordinary` |

The other three attacks differ only in the path's second zone. The fifth action,
ending the phase, has the kind `end_phase` and no details. Long orders, such as a
fleet's, are built one part at a time, each part a decision of its own with a
bounded list of legal actions: see
[the rules engine, section 3](../engine/README.md#3-states-and-actions).

### 2.4 The final score

Only the end of the game is scored; there is no reward along the way. Each
alliance's wealth is the number of land zones it holds, plus its income, plus a
twentieth of what its units, its infrastructure, its treasury and its paid
construction are worth. Its *final score* is its own wealth minus the other two
alliances' wealth combined (`src/campaign_objective.cpp`). These weights are the
owner's of 22 November 2026; until then a land zone counted only through its
income, and units and the rest a tenth of their worth.

Wealth is counted in IPP, the game's money (industrial production points). A
nation's income is the IPP that the land zones it holds yield each turn,
counted for Japan, the KMT and the CCP only, and for Japan 1 more for each of
six Chinese zones it holds: Beiping, Hopeh, Shantung, Nanking, Hunan and
Kwangtung (`evaluateIncome` in `src/economy.cpp`; Wartime Bonus Income on page 2
of Japan's national reference sheet). The KMT's bonus for an open Burma Road and
the CCP's for a railroad to Soviet land cannot occur here, since Burma and the
Soviet Union are outside the scenario. Every land zone that an alliance's
nations hold counts 1, whether or not it yields IPP; an unaligned warlord's
zones count for nobody. A unit counts at its price: a militia 2 IPP, an
infantry or a cavalry 3, an artillery or a light armor 4, a fighter 10. Units,
infrastructure, treasury and paid construction share one weight, so that
buying, building and repairing leave wealth unchanged. A land zone is thus
worth as much as 20 IPP of units, and each IPP it yields 20 more, and taking a
zone from another alliance raises the taker's final score by twice its worth.
At the start of every game (`CampaignAdapter.wealth`):

| Alliance | Land zones | Income | Units: price, and a twentieth | Infrastructure, a twentieth | Treasury and paid construction, a twentieth | Wealth |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Axis: Japan | 11 | 15 | 329, 16.45 | 7.8 | 1.25 | 51.5 |
| Allies: the KMT | 5 | 6 | 33, 1.65 | 1.25 | 0.3 | 14.2 |
| Comintern: the CCP and Mongolia | 5 | 2 | 20, 1.0 | 0.1 | 0.1 | 8.2 |
| All three | 21 | 23 | 382, 19.1 | 9.15 | 1.65 | 73.9 |

So land, 44 points, outweighs units, 19.1. The land Japan could take is 20
zones yielding 18 IPP a turn: the KMT's 5 zones and 6 IPP, the CCP's 1 and 2,
Mongolia's 4 and 2, which Mongolia does not collect, and the warlords' 10 and
8, which count for no alliance until a warlord joins one with its land and its
83 IPP of units (`incorporateNation` in `src/politics.cpp`). Held at the game's
end, with Japan's six bonuses, all of it would raise Japan's final score by 62
to 80 points, four to five times what Japan's units at the start are worth.
Nanking, taken from the KMT, is worth 7 points, as much as 140 IPP of units,
about 47 infantry; Kweichow, which yields nothing, 2 points, about 13 infantry.
In the owner's first game against a network, on 2 to 8 December 2026, the
owner's Japan took all of it, and the Axis's score rose from +29.1 at the start
to +110.95 at the end
([record](../archive/records/owner_game_axis_2026_12_08.md)). Whether a trained
network's Japan attacks is an
[open design question](#is-the-final-wealth-gap-the-right-goal).

The three final scores form one list,
`[Axis, Allies, Comintern]`. The game of decision 612, played under the earlier
weights, ended Axis +49.0, Allies −63.8 and Comintern −106.2.

### 2.5 What the learner asks of the engine

The legal actions, apply an action, roll the dice, is the game over, the final
scores, the game round being played, a copy of the game for search, and the
state's *planning key*, a digest that identifies a state exactly.

## 3. What a network gives at a decision

In reinforcement-learning terms an agent needs a *policy*, how likely it is to
choose each legal action, and a *value function*, how good a state is for it.
Here one neural network gives both, for any decision of any alliance, which its
input names (`CampaignPolicyValueNet` in `studies/campaign/neural.py`; with
`--networks three` each alliance has a network of its own, section 8.4). Given
a decision, it returns:

- **three values:** its estimates of the three alliances' final scores. Inside,
  the network works in hundreds of points: it outputs 0.251 for a final score of
  +25.1.
- **a probability for every legal action,** adding up to 1: its first guess at
  which action to play. The search (section 4) uses these probabilities as the
  actions' *priors*.

This is what the Comintern's network gave at decision 612:

![Left: decision 612, what the network is given: the state (the board, game round 5, Combat Movement, the CCP's turn) and the 5 legal actions: 1 to 4, the mountain infantry in Shensi attacking Hopeh, Suiyuan, Szechwan or Tsinghai, and 5, ending Combat Movement. Middle: the Comintern's network, 4.1 million parameters. Right, what it gives: values, its estimate of each alliance's final score: Axis +25.1, Allies −42.4, Comintern −102.4; and action probabilities, its first guess, which the search uses as priors: 0.10, 0.10, 0.09, 0.18 and 0.53 for actions 1 to 5.](figures/network_outputs.svg)

The network gives values for all three alliances, not only its own, because a
search (section 4) needs to know how each state it reaches looks to whichever
alliance chooses there.

Until section 6 the network is a closed box: what goes in and what comes out is
all the next section needs. Inside are 3.3 million learned numbers, its
*parameters*; training (section 8) adjusts them. Section 5 shows how a decision
is turned into numbers the network can read, and section 6 how it turns them into
values and probabilities.

The first guess is not the last word. At decision 612 the network favoured
ending the phase, 0.53, over the attack on Hopeh, 0.10. The search, looking
ahead, preferred the attack ([section 4.6](#46-a-real-search-decision-612)), and
the game ended with the Comintern at −106.2 where the network had predicted
−102.4.

## 4. Choosing an action: search

### 4.1 Why search

The network answers in one look. A search looks ahead: it plays actions on copies
of the game, asks the network about the states it reaches, and combines the
network's outputs. Where looking ahead finds something the one look missed, the
search chooses better than the network alone. The search is Monte Carlo tree
search in AlphaZero's style, made of many *simulations*: in the Mac training
command, 256 at a decision kept as a training sample and 16 at any other
([section 7.1](#71-a-training-iterations-games)). Self-play runs it in C++ (`searchDecision` in `src/search.cpp`).
The same search in Python (`VectorMCTS` in `studies/shared/multiplayer_mcts.py`)
serves held-out evaluation (section 10) and tools, and the C++ search is checked
against it choice by choice
([section 4.7](#47-more-detail-on-the-search)).

### 4.2 One simulation

**Every simulation starts from the same place: the current state,** the *root* of
the search. It plays on its own copy of the game, so the real game does not
change. It does not play to the end of the game: it plays forward, one action or
dice roll at a time, only until it reaches a state that no earlier simulation
has asked the network about, asks about that one, and stops. The states it
passes through and the actions it plays on the way, from the root to the state
where it stops, are the simulation's *path*. So the first simulations look one
action ahead, and later ones look further along the continuations that earlier
ones found promising.

**What the simulations find is kept in a tree,** the *search tree*, which the
next simulation reads. Each state the search has met is a *node* of the tree. For
every node, the tree holds the actions tried there, each with its *visit count*,
how many simulations played it, and the total of the values those simulations
found. A game reuses its tree from one decision to the next
([section 4.7](#47-more-detail-on-the-search)), so the next search starts with
what these simulations found below the action played.

**One simulation, in order:**

1. Copy the game at the current state (`Engine::cloneForSearch`).
2. At a decision the search has already asked the network about, give every
   legal action a PUCT score (section 4.3) and play the action with the highest
   score on the copy; a tie is broken at random.
3. At a chance event, roll the dice on the copy.
4. At a decision no simulation has asked the network about yet, ask the
   network, told which alliance decides there, for the state's values for all
   three alliances and a prior for each legal action, and stop. With a network
   for each alliance, the deciding alliance's network is asked. A new decision
   with only one legal action is not asked about: the simulation plays that
   action and goes on. The network rates such a state only when a simulation
   has to stop there, at the depth limit or on returning to it.
5. Stop also at the end of the game, using the true final scores; on returning to
   a state already on this simulation's path; or after 16 actions and dice
   rolls, the depth limit. The last two use an estimate of the state reached
   ([section 4.7](#47-more-detail-on-the-search)).
6. Add the three values found, the simulation's *result*, to every state and
   action on the path, with one more visit each: this is *backing up* the
   result.

**How a search asks the network.** In self-play the search does not run the
network itself. One process, the *inference server*, runs it for every game
being played: when a simulation stops at a state the network has not rated, its
game sends that state to the inference server with a request for the state's
priors and values, an *inference request*, and waits for the reply. The
network's output for one state, its priors and values, is a *network
evaluation*. The inference server evaluates the states of many games' inference
requests together, in one run of the network, which costs far less per state
than a run for each ([section 9.2](#92-running-training-on-the-mac)). The next
simulation starts only once the reply has come and the result is backed up,
because it chooses its path by scores that include that result (section 4.3).

### 4.3 The PUCT score of an action

In item 2 above, the search gives each legal action a *PUCT score*, the selection
rule of AlphaZero ("predictor plus upper confidence bound applied to trees"). It
is the sum of two terms:

$$
\text{PUCT score} = \underbrace{\frac{\bar v - v_{\min}}{v_{\max} - v_{\min}}}_{\text{value term}} + \underbrace{c_{\text{puct}} \times P \times \frac{\sqrt{N + 1}}{n + 1}}_{\text{exploration term}}
$$

- **The value term, what earlier simulations found.** $\bar v$ is the action's
  average result so far for the alliance that is choosing. A simulation's result
  is the network's value of the state where it stopped, or the true final
  scores at the end of the game. $v_{\min}$ and $v_{\max}$ are the lowest and
  highest averages, for that alliance, that any action anywhere in this search's
  tree has had so far; the range only widens. So the value term places the
  action's average on a scale from 0, the worst seen, to 1, the best. Until the
  search has seen two different averages the scale has no width, and every
  tried action's value term is 0.5. An action no simulation has tried yet gets 1,
  as good as the best, so untried actions usually come first.
- **The exploration term, what the network expected.** $P$ is the action's prior,
  $n$ how many simulations have played this action here, $N$ how many have
  played any action here, and $c_{\text{puct}}$ is 1.5. It is large for an
  action the network likes that has been tried little, and it shrinks each time
  the action is tried.

Each alliance judges actions by its own value: this is Max-N search, not a search
for an equilibrium. Values are rescaled per alliance before they enter the
PUCT score.

### 4.4 A toy search

The current state R has three legal actions, A, B and C. Before the first
simulation the search asks the network about R, which gives priors for A, B and
C: say 0.40, 0.36 and 0.24.

![The search tree after four simulations. Simulations 1, 2 and 3 each try one untried action from R and add the nodes RA, RB and RC at depth 1, asking the network about each. Simulation 4 plays A again, then x, the action with the highest prior at RA, and adds RAx at depth 2.](figures/search_tree.svg)

Simulations 1 to 3 each try an action nobody has tried, and simulation 4 goes one
action deeper. Before each simulation the search scores the three actions, value
term plus exploration term:

| Before simulation | A | B | C | Plays |
| ---: | ---: | ---: | ---: | --- |
| 1 | 1 + 0.60 = 1.60 | 1 + 0.54 = 1.54 | 1 + 0.36 = 1.36 | A |
| 2 | 0.5 + 0.42 = 0.92 | 1 + 0.76 = 1.76 | 1 + 0.51 = 1.51 | B |
| 3 | 1 + 0.52 = 1.52 | 0 + 0.47 = 0.47 | 1 + 0.62 = 1.62 | C |
| 4 | 1 + 0.60 = 1.60 | 0 + 0.54 = 0.54 | 0.5 + 0.36 = 0.86 | A |

- **Before simulation 1** nothing has been tried, so every value term is 1 and
  the priors decide.
- **Before simulation 2** A has the only result seen, so its value term is 0.5.
- **Before simulation 3** say A's simulation ended better than B's: A's average
  rescales to 1 and B's to 0. C, untried, still gets 1, and its larger
  exploration term wins.
- **Before simulation 4** say C's result lay halfway between A's and B's, so it
  rescales to 0.5. Each action has one visit of three, so its exploration term is
  $1.5 \times P \times \sqrt{3 + 1} \div (1 + 1)$, 0.60 for A.

So simulation 4 plays A. At RA no action has been tried, so every value term is 1
and the action with the highest prior, x, wins. RAx is new, so the simulation
stops there.

So a simulation chooses its path one action at a time, by these scores, at every
state it passes. It does not look for the deepest branch: it goes deep only
where the scores keep sending it. Each simulation adds one new node to the tree,
so the continuations the scores keep choosing are explored deeper and deeper.

### 4.5 After the simulations: visit shares and the move played

**Visit counts and visit shares.** After all the simulations, the number of times
each action at the root was tried, its visit count, shows the search's
preference. An action's *visit share* is its visit count divided by the number of
simulations; AlphaZero names the visit shares the *search probabilities*. The
visit shares become part of a training sample, as the target for the network's
action probabilities (section 7). In the toy search of section 4.4, after its
four simulations, A has 2 visits and B and C one each: visit shares of 0.5, 0.25
and 0.25.

**How the visit shares come to differ from the priors.** An action whose
simulations keep scoring better than the others' is chosen again and again,
until its exploration term has shrunk enough for the others to catch up. Actions
whose results are about the same share the remaining simulations roughly in
proportion to their priors, since only the exploration term tells them apart.
So the visit shares end up far from the network's priors mainly where the search
found an action better than the rest: that action gains, and every other action
gives up simulations in proportion to its prior.

**Exploration noise.** In self-play, random noise (Dirichlet, alpha 0.3, mixed
in at 25%) is added to the network's priors at the root of a decision that is
kept as a training sample (section 7.1), so the search sometimes tries actions
the network dislikes, and the training sample's visit shares show what the
search found about them. A decision that is not kept is searched without noise,
only to choose the move. Held-out evaluation, which measures playing strength
(section 10), turns the noise off.

**The move played.** Self-play and held-out evaluation choose the move played
from the same visit counts, in two ways:

| Games | How the move played is chosen from the visit counts | At the toy search's root R |
| --- | --- | --- |
| Self-play, in game round 1 | Drawn at random: each legal action's chance of being played is its visit share (`_decide` in `studies/campaign/learning.py`) | A with chance 0.5, B with 0.25 and C with 0.25 |
| Self-play from game round 2 on, and held-out evaluation, which measures playing strength (section 10) | The most visited action (`most_visited_index` in `studies/shared/multiplayer_mcts.py`) | A, every time |

So in game round 1 self-play would play B at R one time in four, although B's
one simulation ended worst. AlphaGo Zero calls the setting that decides between
these two ways the *temperature*: at temperature 1 each legal action's chance of
being played is its visit share; as the temperature falls toward 0, the most
visited action becomes certain. Self-play draws at temperature 1 in the first
game rounds, as many as `--sampling-game-rounds` says, 1 in the Mac training
command, and plays the most visited action after them (`temperature` and
`sampling_game_rounds` in `LearningConfig`, `studies/campaign/learning.py`).

**When several actions have the most visits.** With few simulations among many
legal actions, several actions often share the most visits, often one each. The
most visited action is then the one of them whose simulations' average result is
best for the alliance choosing, which is what the search found about them; if
that ties too, the one with the higher prior. Actions still tied are taken in
the order of their identifiers: self-play draws one of them at random, held-out
evaluation takes the first. A fresh network gives every state the same values
(section 6.9), so its searches split their simulations by the priors alone, and
actions with equal priors tie; without the draw its self-play would play, after
game round 1, whichever of them has the identifier that comes first.

**Why self-play draws in the first game round.** Drawing spreads self-play's
games over more states. AlphaGo Zero drew its moves in proportion to the visit
counts for the first 30 moves of each game of Go, so that its games met a varied
set of positions, and played the most visited move for the rest of each game and
in all its evaluation games (Silver et al. 2017,
[*Mastering the game of Go without human knowledge*](https://discovery.ucl.ac.uk/id/eprint/10045895/1/agz_unformatted_nature.pdf),
Methods, "Self-Play" and "Evaluator"). Go has no dice, so two games that play
the same moves reach the same positions. Here every game rolls its own dice, and
its searches' exploration noise and simulations' dice differ from other games'
too, so games keep differing after game round 1 without the draw; by how much
has not been measured. The draw does not change the training sample of the
decision where it is made: the policy target of that training sample is the
decision's visit shares, whichever action is played. The draw changes what comes
after the decision: the states the game goes on to, where its later training
samples are kept, and the game's final scores, from which every training sample
of the game takes its value target (section 7.2).

**Why only the first game round.** Drawing at every decision, as the training run of 19 to 21 November 2026 did, played an action other than the most visited one at most decisions. Where
the simulations spread over many legal actions, the most visited action often
has a small visit share, and the draw then usually plays another action. At the
KMT's Combat Movement with 28 legal actions, in the
[open question on many legal actions](#are-the-simulations-enough-when-there-are-many-legal-actions)
(section 11), the most visited attack had 16 of the 64 visits, so the draw had a
chance of 0.25 to play it, and a chance of 0.27 to play one of the 17 attacks
that the search tried once and not again. In the fourth part of the training run of 19 to 21 November, the chance that the draw played none of the most visited actions was 63% on average over
the searched decisions, about 800 of a game's 1,260 searched decisions, and 36%
at decisions with two to four legal actions
([record](../archive/records/long_run_samples_2026_11_21.md#what-the-search-leaves-as-policy-targets)).
So every training sample's value target came from a game in which most moves
were not the most visited action. Playing the most visited action from game round 2 on is the owner's answer to Q-016
([answered](../questions.md#answered)). The training run started on 22 November
2026 is the first to play this way, from a fresh network, and its first games were
narrow: its first 80 games had a median of 502 decisions, against 1,048 in the first
games of the training run of 19 to 21 November, which drew every move; 39% of their
actions ended a phase, against 18%; and they began 7.8 land battles a game, against
44.2. At a decision searched with 16 simulations the simulations mostly visit each
legal action once, so the rules for ties above choose the move, and a fresh
network's values and priors are the same in every game
([section 6.9](#69-the-whole-network)), so its choices repeat from game to game
(inferred). The run's play widened as its network trained: in network updates
56 to 69 its games had a median of 694 decisions, 28% of their actions ended a
phase, and they moved a land unit 201 times a game (`movement_route`), more than
the 160 of the first games of the training run of 19 to 21 November, though they still began only about 10 land
battles a game ([record](../archive/records/fresh_network_games_2026_11_22.md)).
Not measured: whether games explore enough when, after game round 1, only the
kept decisions, 1 in 100, are searched with exploration noise, and the dice, the
noise and game round 1 are what make one game differ from another.

**A decision with only one legal action** is played at once, with no search and
without asking the network.

### 4.6 A real search: decision 612

At decision 612 the noise changed the five priors of [section
3](#3-what-a-network-gives-at-a-decision): it lowered the attack on Hopeh from
0.10 to 0.085 and ending the phase from 0.53 to 0.40, and raised the attacks on
Szechwan and Tsinghai to 0.177 and 0.268. The simulations ran one after another,
numbered 1 to 64 in the order they ran. Each began by scoring the five actions
and playing the action with the highest PUCT score. The figure shows the action
each began with
([trace](../archive/records/training_sample_2026_11_05.md#how-the-64-simulations-were-spent)).

![The 64 simulations of the search at decision 612, numbered in the order they ran, in two rows of 32, each marked with the action it began with. Simulations 1 to 14 tried every action; the two that began with the attack on Hopeh, 6 and 11, stopped before its battle. Simulation 15 was the first to play through the battle, in which the CCP takes Hopeh, at a state rated −101.42. From 15 to 51 the attack on Hopeh was chosen 32 times out of 37; simulation 33's PUCT scores are in the table below. Simulation 53 stopped at the depth limit at a state rated −106.02, and simulations 54 to 64 all began with the other actions.](figures/simulations_at_decision_612.svg)

**Simulations 1 to 14** tried every action. The attack's two, simulations 6 and
11, stopped before its battle, with Hopeh still the KMT's, and scored like every
other action: about −102.2 for the Comintern.

**Simulation 15** was the first to play on through the end of Combat Movement and
the battle, which the CCP won. The network rated the state it reached, with the
CCP holding Hopeh, −101.42: better than any result before it.

**Simulations 15 to 51** began with the attack 32 times out of 37. From 15 on,
all 34 of its simulations stopped at states where the CCP held Hopeh, and the
network rated 24 of them between −101.43 and −101.16; no simulation of another
action did better than −102.16. The table gives the five PUCT scores just before
simulation 33, after 32 simulations:

| Action | Simulations so far ($n$) | Average result for the Comintern ($\bar v$) | Value term | Prior after noise ($P$) | Exploration term | PUCT score |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Shensi → Hopeh | 18 | −101.50 | 0.77 | 0.085 | 0.04 | **0.81** |
| Shensi → Suiyuan | 1 | −102.40 | 0.16 | 0.072 | 0.31 | 0.47 |
| Shensi → Szechwan | 1 | −102.63 | 0.00 | 0.177 | 0.76 | 0.76 |
| Shensi → Tsinghai | 7 | −102.26 | 0.25 | 0.268 | 0.29 | 0.54 |
| End Combat Movement | 5 | −102.39 | 0.17 | 0.399 | 0.57 | 0.74 |

**The value term** places an action's average on a scale that runs from the
worst average the search had met so far, which counts as 0, to the best, which
counts as 1. Before simulation 33 these were −102.63, the result of the Szechwan
attack's one simulation, and −101.16, the result of simulation 20, deep in the
attack's continuation. (An action that only one simulation has tried has that
simulation's result as its average.) The attack's average sat 77% of the way up:

$$
\frac{-101.50 - (-102.63)}{-101.16 - (-102.63)} = \frac{1.13}{1.47} \approx 0.77
$$

The other actions' averages lay 0 to 0.37 points above the worst, 0 to 25% of the
way up. The attack's lead over the next best action, Tsinghai, was 0.76 points:
small next to final scores in the tens or hundreds, but the results this search
had seen spanned only 1.47 points, so on its scale the lead was large.

**The exploration term** was small for the attack, because it had already been
tried 18 times:

$$
1.5 \times 0.085 \times \frac{\sqrt{32 + 1}}{18 + 1} \approx 0.04
$$

Szechwan's was 0.76: it had been tried once, and the noise had raised its prior
to 0.177. The attack's PUCT score, 0.81, still beat Szechwan's 0.76, so
simulation 33 began with the attack. Five of simulations 15 to 51, numbers 16,
32, 38, 42 and 51, began with another action, whose exploration term outweighed
the attack's lead at that moment.

**Simulation 53**, one of the attack's, played 16 actions and dice rolls, to the
depth limit, and reached a new state where Japan decides. So the Axis network
rated it, the only one of the search's 64 stops rated by that network alone, and
it put the Comintern at −106.02, far below anything before. Five of the attack's
simulations reached the depth limit: 44, 49, 50, 52 and 53. The low value says
more about the network than the state: simulations 49 and 50 stopped at chance
events, which that run's three networks rated together
([section 4.7](#47-more-detail-on-the-search)), and there the Axis network gave
the Comintern about 5 points less than the Comintern's own network did
([record](../archive/records/depth_limit_2026_11_09.md#simulation-53-at-decision-612)).
The bottom of the scale, at −102.64 since simulation 38 tried Szechwan again,
moved to −106.02, so all five value terms crowded between 0.70 and 0.90, and the
exploration terms decided: 0.025 for the attack after 36 simulations, 0.37 to
0.65 for the others. Simulations 54 to 64 all began with the other actions. So
the attack ended with 36 of the 64, although the exploration noise had lowered
its prior from 0.10 to 0.085.

**The other actions shared what was left, by prior.** Their simulations scored
about the same, −102.3 to −102.5 on average, so only the exploration term told
them apart. That term grows with the prior, so the remaining 28 simulations went
to them roughly in proportion to their priors after the noise, which left each
with a visit share of about half that prior:

| Action | Network's probability | Prior after noise | Visits if the 28 went exactly by that prior | Visits | Visit share |
| --- | ---: | ---: | ---: | ---: | ---: |
| Shensi → Suiyuan | 0.10 | 0.07 | 2.2 | 2 | 0.03 |
| Shensi → Szechwan | 0.09 | 0.18 | 5.4 | 5 | 0.08 |
| Shensi → Tsinghai | 0.18 | 0.27 | 8.2 | 9 | 0.14 |
| End Combat Movement | 0.53 | 0.40 | 12.2 | 12 | 0.19 |

Ending Combat Movement had by far the largest prior, so it lost the most: the
noise cut 0.53 to 0.40, and halving left 0.19. The other three started small.
The noise had raised Szechwan's and Tsinghai's priors, and halving brought them
back near the network's numbers; Suiyuan's fell to a third, but only from 0.10
to 0.03. Their agreement is a coincidence of small numbers, not the search
confirming the network: it found no difference among them.

The attack on Hopeh ended with a visit share of 0.56. In that run self-play drew
its move from the visit shares at every decision, so the draw played the attack
with chance 0.56 and one of the other four actions with chance 0.44; it played
the attack. Self-play now plays the most visited action from game round 2 on
(section 4.5), here the attack.

### 4.7 More detail on the search

**Simulation depth** is how many actions and dice rolls a simulation played from
the root before it stopped. The *depth limit* is the greatest simulation depth
allowed: 16 in current runs (`--max-depth 16` in the training command,
`MctsConfig.max_depth` in the code; held-out evaluation, section 10, takes its
own, 4 unless set). After its 16th action or dice roll a simulation stops wherever
it is, even at a state the tree already holds, and uses an estimate of that
state:

| What the 16th action or dice roll reached | What the simulation uses |
| --- | --- |
| A decision no simulation has asked the network about | The network's value, as at any new state, so the limit changes nothing |
| A decision asked about before | The value the network gave it then; nothing new joins the tree |
| A chance event | The network's value; with a network for each alliance, the average of the three networks' values, since no alliance decides there |

**Why there is a limit.** It is as old as the search (commit `6480d5b`, 23
October). That first version had nothing else to end a simulation caught in a
loop: some sequences of actions could bring the game back to exactly a state
already on the simulation's path, and on such a loop every state is already in
the tree, so the rule to stop at a new state never fires. Two hours later the
search began to stop at such a repetition (item 5 of the list in section 4.2,
commit `47eb3d6`). Since then a simulation ends without the limit too: it never
repeats a state, it stops at the first decision no simulation has asked the
network about, and each simulation adds at most one such decision to the tree, so
no simulation can outrun what earlier simulations added. What the limit does now is cap
how far ahead a search can look along one continuation. Like the other learning
settings, 16 is the value of the 2 November speed test (section 9.2), not a tuned
one.

**How much it matters** ([record](../archive/records/depth_limit_2026_11_09.md)). A
replay of the game of decision 612, with the networks after one network update,
ran 68,800 simulations in 1,075 searches: 41% stopped at depth 1, 90% within
depth 5 and 18 at the limit, in 10 searches, all at decisions with two to five
legal actions, where the simulations crowd into few continuations; none returned
to a state already on its path. Nine of the 18 had reached a new state and would
have stopped there anyway; eight stopped at a chance event and one at a known
decision. Searched again without the limit, those ten states' deepest
simulations reached depths of 16 to 19; at five of them 1 to 6 of the 64 visits
moved to other actions, and the most-visited action stayed the same at all ten.
So in this game the limit hardly mattered. At the eight chance events, though,
the three networks' values for the same state differed by 2.5 to 17 points, more
than a search's actions usually differ. One network for all three alliances, the
setting since 18 November, gives a search one network's values everywhere
([section 8.4](#84-one-training-step-and-one-network-update)).
Better-trained networks may crowd the simulations into fewer continuations and
meet the limit more often; that has not been measured.

**What the search remembers.** The tree holds, for every node, identified by its
state's planning key, the actions tried there with their visit counts, value
totals and priors (`Node` and `Edge` in `src/search.cpp`), and a saved copy of
the game at that state (`Node::game`). A simulation follows its path through the
tree on these saved states. Following an action already played from a state
needs only the tree: the engine rolls no dice inside an action, so an action
from a state always reaches the same state. The simulation copies a saved state only to play an action no
simulation has played from there yet, or to roll dice. In the toy example,
simulation 4 follows A to RA in the tree alone, copies the saved RA and plays
only x. Passing on an offer of declarations changes nothing in the game, so the
state after a pass shares the saved copy of the state before it.

**The dice.** Each simulation rolls its own dice, from a stream seeded per
simulation, so one action can lead to different outcomes in different
simulations, and the tree keeps a branch per outcome; the real game's dice are
untouched. Each copy a simulation makes starts its dice where the simulation's
last roll left the stream (`Engine::searchStream` and
`Engine::cloneForSearchFrom` in `include/game/campaign.hpp`), so the dice come
out exactly as if the simulation had played its whole path on one copy.

**A search at a larger decision**
([measurements](../archive/records/search_replays_2026_11_04.md)). At a game-round-5
Japanese Combat Movement decision with 24 legal actions, the network was asked 65
times: once for the root and once per simulation. 24 simulations, all among the
first 31, each tried a different one of the 24 actions and stopped at depth 1.
The other 40 went deeper, 37 of them through two actions, which ended with 27 and
12 of the 64 visits: 21 stopped at depth 2 and the rest at depths of three to
nine. The deepest, at depth nine, chose to end Combat Movement and followed
states earlier simulations had evaluated: the start of a battle, a retreat, a
retreating unit and the next battle, with four dice rolls on the way. The 64
simulations together played 57 actions and 38 dice rolls, and the tree held 77
nodes. At a decision with 104 legal actions, 55 of the 64 simulations stopped at
depth 1.

**What the copies cost and save.** Every state the search reaches still comes
from the real rules, played by the engine. A saved copy takes 93 to 124 KB
([record](../archive/records/run_memory_2026_12_06.md)), so that tree holds
about 8 MB. Until 4 November the tree held no saved states, and
every simulation copied the root and played its whole path again: 123 actions
instead of 57 in the example, and about half of the time the game threads
(section 9.2) spent not waiting for the network
([measurements](../archive/records/search_replays_2026_11_04.md)). Saving copies
gave identical search results on 151 real states and played 59% fewer actions.
In a matched training iteration it raised games per hour while playing from 152
to 184, for 0.5 GB more peak memory
([record](../archive/records/search_copies_2026_11_04.md)).

**Tree reuse: the tree from one decision to the next.** A game reuses its
search tree from decision to decision (`SearchTree` in
`studies/campaign/native_search.py`), as AlphaGo Zero did
([Silver et al. 2017](https://discovery.ucl.ac.uk/id/eprint/10045895/1/agz_unformatted_nature.pdf),
Methods, "Search Algorithm", under "Play"). The next search starts from the node
of the state the game has reached, with every node below it, their visit
counts, values and saved copies, and drops the rest of the tree. The part
carried over is the *reused tree*. Its visits count in the new root's visit
counts: before its first new simulation, the root already holds a visit for
every earlier simulation that took one of its actions, and the search's visit
shares rest on those and on its own simulations. A full search, the search at
a decision kept as a training sample (section 7.1), runs its whole budget of new
simulations on top of them. A fast search, at any other decision, counts them
toward its budget: it runs only as many new simulations as bring its root's
actions to the budget's visits, and none when they already hold that many
(`SearchSettings::countReusedVisits` in `include/game/search.hpp`), as the owner
chose on 25 November 2026 ([Q-023](../questions.md#answered)). Along two games
searched with the training run's settings and a stand-in network, a fast search
then asked for 82 network evaluations on average instead of 150, a fifth of
them none, and the searches together for about 14% fewer
([record](../archive/records/reused_visits_counted_2026_11_25.md)). A fast
search only chooses the move, so the training targets stay as they were.
The dice rolled in the real game between two decisions pick one of the outcomes
the simulations rolled, if they rolled it; a state the tree never reached
starts a new tree. The exploration
noise goes on the new root's actions alone, and the value bounds of the PUCT
score (section 4.3) start from the reused actions' values. A tree also starts
anew when other networks answer: its nodes hold network outputs, so in
self-play that never stops it is dropped once the inference server names a new
network version (section 9.1).

**States with one legal action inside a search.** A new state with one legal
action, such as a battle whose only move is to go on, tells the search nothing
to choose. A simulation that reaches one plays the action and goes on, without
asking the network, and stops at the next new state that has a choice. The
network rates the forced state only if a simulation stops there, at the depth
limit or on returning to it, and the tree keeps that value. In the profile of
19 November, before this change, 15.6% of the network evaluations were of such
states ([record](../archive/records/game_processes_gpu_2026_11_19.md#a-game-threads-cpu-per-network-evaluation));
they now go to states with a choice, deeper along the same simulations. The
root with one legal action is still played at once, without a search (section
4.5). Keeping the tree and passing over forced states are the usual practice of
AlphaZero-style programs; whether they make the learned play stronger here has
not been measured.

**The search in C++.** Self-play runs a decision's whole search in one call into
the engine (`search_decision` in `studies/campaign/native_search.py`, which calls
`gwrl_cpp.search_campaign`). The simulations, the offers of declarations to the
alliances in turn, as the adapter makes them (`CampaignAdapter` in
`studies/shared/campaign_adapter.py`), and the inference requests all run in C++
without Python's lock ([section 9.2](#92-running-training-on-the-mac)). The game
thread comes back to Python once a decision, to choose the action from the visit
counts, keep the training sample and play the action. The Python search did the
same work through about 27 calls into the engine for each network evaluation
([record](../archive/records/game_processes_gpu_2026_11_19.md)). The C++ search
draws its random numbers exactly as Python's `random` module does (`PythonRandom`
in `include/game/python_random.hpp`): each simulation's seed, the Dirichlet noise
and the draws that break ties. It multiplies and adds in the Python search's
order, without fusing a multiplication and an addition into one rounding, and it
sums the priors as Python's `sum` does. So given the same network outputs, the
two searches make the same choices and return the same visit counts, priors and
values, which `tests/test_campaign_native_search.py` checks along real games,
with fresh trees and with reused trees.
The Python search still serves held-out evaluation, whose fixed opponents
(section 10) the C++ search does not play, the batching of several searches'
network evaluations in one process (`studies/campaign/batching.py`), and tools.

**Several simulations in one inference request.** As section 4.2 describes it,
a search asks for one network evaluation at a time: each simulation sends one
inference request and waits for the reply before the next simulation chooses
its path. With `--simulations-per-request N`
(`SearchSettings::simulationsPerRequest` in `include/game/search.hpp`), the C++
search instead chooses the paths of N simulations, one after another, before it
asks about any of the states where they stopped, and then asks about all N
states in one inference request. The reply brings a network evaluation for each
of them, and the search backs up each simulation's result in turn. A game then
sends the inference server N states at a time, so the inference server
evaluates N times as many states together for the same number of games
([section 9.2](#92-running-training-on-the-mac)).

Without their replies, the N simulations would all choose the same path, since
nothing would change the PUCT scores between them. So while a simulation waits
for its reply, every action on its path counts it as a visit that lost, a
*virtual loss*: the visit raises the action's visit count $n$ in the PUCT score
(section 4.3), which lowers its exploration term, and it counts as a result at
the bottom of the value term's scale, 0. When the reply comes, the simulation
takes its virtual losses back and backs up its real result. AlphaGo Zero
searched this way: it ran its simulations on parallel threads with a virtual
loss and evaluated their states in batches of 8
([Silver et al. 2017](https://discovery.ucl.ac.uk/id/eprint/10045895/1/agz_unformatted_nature.pdf),
Methods, "Search Algorithm", under "Expand and evaluate" and "Backup").

In the toy search of section 4.4, with 4 simulations a request, simulation 1
plays A, stops at the new state RA and waits. Its virtual loss drops A's value
term from 1 to 0, so simulation 2 plays B, which scores 1.76 against A's 0.42,
and with virtual losses on A and B, simulation 3 plays C. Simulation 4, with
virtual losses on all three, plays A again, the action with the highest prior,
and stops at RA once more, a state already in this request: it is dropped and
does not count. Nothing has changed, so the next try takes the same path and is
dropped too, and after 4 drops the request goes as it is, with RA, RB and RC.
In section 4.4, where each simulation waits for its reply, simulation 4 had A's
result and went one action deeper, to RAx; here that step waits for the next
request. A simulation that stops where the result is already known, at the end
of the game or at a state rated before, backs up at once and asks nothing.

So the simulations of one request choose their paths without each other's
results, and a search of the same number of simulations explores a little
differently. On 70 positions with a stand-in network, 8 a request changed a
search's visit shares by a total variation distance of 0.05 on average, which
means that 5% of the visits would have to move from some actions to others to
turn one search's visit shares into the other's. That held both after 800
simulations with exploration noise, where another noise seed changed them by
0.17, and after 150 without, where another seed changed them by 0.02
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)). With N = 1,
the default, the search is the one of sections 4.2 to 4.6, simulation by
simulation, which the Python search plays too and
`tests/test_campaign_native_search.py` compares; the Python search refuses N
above 1. Training runs search with 8 a request (`--simulations-per-request 8`),
as the owner chose on 25 November 2026 ([Q-022](../questions.md#answered)).

## 5. How a decision becomes numbers

A network computes with numbers, so every decision it is asked about is first
turned into numbers: the network's *input*. The engine's encoder
(`src/zone_encoding.cpp`) builds it once per decision. Search copies of the same
state share it, and a training sample stores it (section 7).

### 5.1 Features and feature values

**A feature** is a numbered input slot with one fixed meaning, such as "how many
CCP mountain infantry are in this zone?". Its name, here
`units:ccp:mountain_infantry`, is a readable label for that meaning; the network
only sees the number. A name is built as `family:part:part`. The *feature
family* says what kind of fact it is, `units` being how many units of a nation
and type are somewhere, and the parts say which nation, which unit type, which
zone and so on. The code names a feature a *column* (`zone_columns`), from the
feature matrices of section 5.3.

**A feature value** is a whole number: a count ("how many?"), 1 for "yes", or a
number such as the game round. Almost every feature value is 0, so only the
non-zero feature values are stored.

These are all the non-zero feature values of the zone Shensi at decision 612:

| Feature | Feature value | Meaning |
| --- | ---: | --- |
| `possessor:ccp` | 1 | the CCP holds Shensi |
| `turn_start_possessor:ccp` | 1 | and held it when the turn began |
| `units:ccp:militia` | 1 | one CCP militia is here |
| `units:ccp:mountain_infantry` | 1 | one CCP mountain infantry |
| `unit_stat:comintern:militia:count` | 1 | one Comintern militia |
| `unit_stat:comintern:militia:move_0` | 1 | ... with no movement points left |
| `unit_stat:comintern:mountain_infantry:count` | 1 | one Comintern mountain infantry |
| `unit_stat:comintern:mountain_infantry:move_1` | 1 | ... with 1 movement point left |
| `rail_to:land_china_hopeh` | 1 | a railroad runs from here to Hopeh |

Shensi's other 35,333 zone features have the value 0. Hopeh, next door, has 28
non-zero feature values: the KMT holds it and is building a fortification and a
major shipyard there, and none of its features says a unit is there.

### 5.2 Three parts: zone features, global features and action features

The input for one decision has three parts:

1. **The zones:** each of the 37 zones of the board (31 land, 6 sea) gives values
   to the same list of 35,342 *zone features*, such as
   `units:ccp:mountain_infantry`.
2. **The state as a whole:** one list of 2,779 *global features*, such as the
   game round, the phase, whose turn it is, treasuries and wars.
3. **Each legal action:** every legal action gives values to the same list of
   11,046 *action features* about itself, such as which kind of action it is,
   which unit it moves and which zones it names.

At decision 612 the zones have 840 non-zero feature values, from 2 in Szechwan to
86 in sea zone P14, the global features 131, and the legal actions 80: 19 for
each attack and 4 for ending the phase.

### 5.3 The input as feature matrices

Picture each part as a *feature matrix*: the zones' as one row per zone and one
column per zone feature, the global features' as a single row, and the actions'
as one row per legal action. One row of a feature matrix, all the feature values
of one zone, of the state as a whole or of one legal action, is a *feature
vector*. Almost every entry is 0, and only the non-zero entries are stored.

![Two feature matrices of real feature values from decision 612. The zone features: one row per zone, one column per zone feature; shown are Shensi, Hopeh, Suiyuan, Szechwan and Tsinghai, and 8 of the 35,342 columns. Shensi has the value 1 for possessor:ccp, units:ccp:militia, units:ccp:mountain_infantry and rail_to:land_china_hopeh; Hopeh 1 for possessor:kmt and project:kmt:fortification; Suiyuan 1 for possessor:kmt and 3 for units:kmt:militia; Szechwan 1 for possessor:kmt; Tsinghai 1 for possessor:kmt, 1 for units:kmt:militia and 2 for units:kmt:infantry; every other entry shown is 0. In all, Shensi has 9 non-zero feature values, Hopeh 28, Suiyuan 12, Szechwan 2 and Tsinghai 13, and the 37 zones 840. The global features: one row of 2,779 features, with round 5, completed_rounds 4, rounds_left 7, phase:combat_movement 1, turn_nation:ccp 1, turn_nation:japan 0 and phase:noncombat_movement 0; 131 non-zero feature values in all.](figures/feature_matrices.svg)

A feature vector holds one zone's, the state's global or one legal action's
feature values. In the usual picture of a neural network, the feature vectors
are its input layer, which the network's embedding layer reads
([section 6.3](#63-the-embedding-layer-embeddings-and-embedding-tables)).
A feature vector is input; it is not what section 6 names an embedding, which
holds learned numbers.

### 5.4 An action's features, and its zones

![A feature matrix of real feature values from decision 612's five legal actions, one row per action, with 10 of the 11,046 action-feature columns. Each of the four attacks has the value 1 for kind:movement_route, unit:0_source:ccp:mountain_infantry, unit_stat:0_source:move_1, zone:1_path:land_china_shensi, the path column of its own destination and true:combat, and has 19 non-zero feature values in all; ending the phase has the value 1 for kind:end_phase and has 4. On the right, the action's zones: each attack has Shensi as its source zone and its destination as its target zone; ending the phase names no zone. In all 80 non-zero feature values.](figures/action_features.svg)

These are all 19 feature values of the attack on Hopeh:

| Feature | Feature value | Meaning |
| --- | ---: | --- |
| `schedule:play`, `player:comintern`, `nation:ccp` | 1 each | an ordinary action in play, the Comintern choosing for the CCP |
| `kind:movement_route` | 1 | a movement |
| `parameter:combat`, `parameter:mode`, `parameter:path`, `parameter:unit` | 1 each | it has these four details |
| `unit:0_source:ccp:mountain_infantry` | 1 | the unit that acts is a CCP mountain infantry |
| `unit_stat:0_source:count` | 1 | one unit |
| `unit_stat:0_source:move_1` | 1 | with 1 movement point left |
| `unit_zone:0_source:land_china_shensi` | 1 | standing in Shensi |
| `unit_turn_origin:0_source:land_china_shensi` | 1 | where it started the turn |
| `unit_rank:0_source:0` | 1 | the first of the identical mountain infantry there |
| `zone:1_path:land_china_shensi`, `zone:1_path:land_china_hopeh` | 1 each | its path goes through Shensi and Hopeh |
| `list_length:path` | 2 | the path has 2 zones |
| `value:mode:ordinary` | 1 | ordinary movement |
| `true:combat` | 1 | it starts a combat |

Ending the phase has only the four feature values every action has:
`schedule:play`, `player:comintern`, `nation:ccp` and `kind:end_phase`.

**Zones in an action's features.** A zone feature belongs to its zone's feature
vector, so a zone feature never names its zone. An action involves several
zones, so an action feature about a zone names it inside the feature, as in
`zone:1_path:land_china_hopeh`. The parts `0_source` and `1_path` are *roles*:
they say whether a detail names what acts, the route, or what the action acts on
([details](network_input.md#roles)).

**An action's zones.** Each action also names up to three places on the board:
its *source zone*, the zone it starts from; its *target zone*, the zone it acts
on; and its *path zones* (`action_source`, `action_target` and `path_zone` in the
code). The attack on Hopeh has Shensi as its source zone, Hopeh as its target
zone and Shensi and Hopeh as its path zones; ending the phase names no zone.
Through its zones the network reads those zones' descriptions together with the
action's own feature values
([section 6.8](#68-the-action-probabilities)).

### 5.5 Static features

Some facts never change during a game, so they come with the input layout once,
not with each decision. They are the *static features*:

- **39 static features per zone,** such as terrain, production value, capitals,
  victory cities, original owners and home countries. Shensi's: it is land, worth
  2 IPP, mountainous, originally the CCP's, and part of the CCP's and the KMT's
  home countries; its other 33 static features are 0.
- **22 static features per border.** The map has 80 borders, each counted in both
  directions: 160 *directed borders*. The border from Shensi to Hopeh is land to
  land, crosses a river, carries a railway connection and is passable.

The *layout version*, now `campaign-zone-v1-0c67ec4e4810ee0f`, is a hash of every
feature name and every static feature. A network refuses inputs of another
layout, and a training run cannot resume across a layout change.

### 5.6 More detail: how the encoder builds the input

The encoder reads the engine's memory directly; no text is written or parsed.
The engine holds zones, nations, unit types, facility types and technologies
as numbers, and each one's number is its index in the encoder's list of its
kind ([names held as numbers](../engine/names.md)). Marks are numbered too, but
the encoder asks about them through its own lists of their names. Everything
else it identifies by name (battle notes, an action's details), so the encoder
translates those names into feature numbers through fixed lists. Encoding costs
about 0.17 ms per decision, about 4% of a game process's work.

[The network's input](network_input.md) explains the feature families, the roles,
how each kind of detail becomes feature values, how the lists of names are kept
complete, which features were removed as impossible, and why the engine works
with names.

## 6. Inside a network, brick by brick

This section opens the box of [section 3](#3-what-a-network-gives-at-a-decision):
a network is a function that takes one state and gives its three values, the
estimates of the alliances' final scores, and a probability for each legal
action. This section builds that function from small parts and shows each on
decision 612, with the Comintern's network after its first network update, the
network that faced that decision. A network's size is written width × number of
message-passing layers, both explained below: 64×2 here and in the Mac profile's
measurements (section 9.2), 256×8 in the night run of 2 November.
Which plays better, and how big a network this game needs, is
[open](#how-big-should-the-network-and-the-search-be).

In the usual picture of a neural network, the feature vectors of section 5 are
its *input layer*, and linear layers follow. Section 6.2 defines a linear layer,
and section 6.3 shows the first one, the *embedding layer*, which reads the
feature values. Nothing else stands between the feature values and the network.
Sections 6.3 to 6.7 then follow the numbers from the feature values to the
values: the embedding layer turns each feature vector into a vector of its own
(6.3), the vectors of the zones and of the state as a whole are completed (6.4,
6.5), message-passing layers mix them along the borders (6.6), and a summary
vector of the state gives the three values (6.7), whose figure draws that whole
path with decision 612's numbers. Section 6.8 adds the action probabilities, and
section 6.9 draws the whole network.

### 6.1 Vectors

A *vector* is a list of numbers. Inside the network, every zone, the state as a
whole and every legal action is described by a vector of 64 numbers, the
network's *width*. At decision 612, Shensi's vector begins −0.294, 1.957,
−1.422, −0.203, and goes on to 64 numbers ([section 6.4](#64-a-zones-vector)
derives them).

A vector is the network's own description of its zone, of the state or of its
action: no number in it has a meaning chosen by hand. The network computes every
vector from the feature values of section 5 and its parameters, and training
(section 8) adjusts the parameters until the vectors are useful for predicting
values and good actions.

### 6.2 Linear layers

A *linear layer* turns a vector of inputs into a vector of outputs: it
multiplies the inputs by a learned matrix with one row for each output and one
column for each input, its *weights*, adds a learned vector with one number for
each output, its *bias*, and most linear layers are then followed by a fixed
*activation function*, GELU, which bends each result. A toy
layer with 3 inputs, 1, 2 and 3, and 2 outputs, $y_1$ and $y_2$, whose weights
are 0.5, 0.2 and 0.1, with bias 0.1, for the first output, and 0.1, 0.3 and
−0.4, with bias 0, for the second:

$$
y_1 = \operatorname{GELU}(0.5 \times 1 + 0.2 \times 2 + 0.1 \times 3 + 0.1) = \operatorname{GELU}(1.3) \approx 1.17
$$

$$
y_2 = \operatorname{GELU}(0.1 \times 1 + 0.3 \times 2 - 0.4 \times 3 + 0) = \operatorname{GELU}(-0.5) \approx -0.15
$$

The figure draws this layer the usual way, as Sutton and Barto do in
*Reinforcement Learning: An Introduction* (2nd edition, section 9.7): each input
and each output is a *neuron* (the book names it a unit), every input neuron has a
*connection* to every output neuron, and every connection carries one weight.

![The toy layer drawn as neurons and connections. Left: three input neurons hold 1, 2 and 3, and two output neurons are y1 and y2. Every input is connected to every output, and each connection carries one learned weight: from input 1, 0.5 to y1 and 0.1 to y2; from input 2, 0.2 and 0.3; from input 3, 0.1 and −0.4. With the biases 0.1 and 0, y1 adds up to 1.3, which GELU turns into 1.17, and y2 to −0.5, which becomes −0.15. Right: the same layer read input by input. The weights that leave one input are its embedding: input 1's embedding is (0.5, 0.1), input 2's (0.2, 0.3) and input 3's (0.1, −0.4). 1 × (0.5, 0.1) + 2 × (0.2, 0.3) + 3 × (0.1, −0.4) + (0.1, 0) = (1.3, −0.5) before the activation function. An input of 0 adds nothing, so its embedding can be skipped.](figures/linear_layer.svg)

**An embedding: the weights that leave one input.** Read by input instead of by
output, the layer is a sum of vectors, one per input. The weights on the
connections that leave one input neuron, one for each output, form that input's
*embedding*: input 1's embedding is (0.5, 0.1). (The name is the usual one where
the inputs are features that are mostly 0, as in section 6.3.) Before the
activation function, the outputs are each input times its embedding, added up,
plus the bias:

$$
(1.3, -0.5) = 1 \times (0.5, 0.1) + 2 \times (0.2, 0.3) + 3 \times (0.1, -0.4) + (0.1, 0)
$$

An input of 0 adds nothing, so a layer can skip the embeddings of its zero
inputs. The network's embedding layer, in section 6.3, has almost only such
inputs.

**The activation function.** GELU multiplies a number $r$ by $\Phi(r)$, the
chance that a standard normal variable falls below $r$:
$\operatorname{GELU}(r) = r \Phi(r)$. Large positive numbers pass almost
unchanged and negative ones are squashed toward 0. Without such functions any
stack of linear layers would amount to a single multiplication and could only add
effects up.

A layer's weights and biases are parameters, adjusted by training (section 8).
When a layer reads several vectors, they are first joined end to end into one:
three vectors of 64 numbers make one of 192.

**Layer normalization** rescales a vector's numbers to an average of 0 and a
spread (standard deviation) of 1, then multiplies each by a learned number and
adds another. It keeps vectors on a common scale, whatever went into them.

### 6.3 The embedding layer: embeddings and embedding tables

**The input layer.** Every zone has a value for each of the same 35,342 zone
features (section 5.2), so every zone has an input layer of its own: 35,342
input neurons, one for each zone feature, holding that zone's feature values.
Shensi's input neuron 83 holds Shensi's value of `units:ccp:mountain_infantry`,
and Hopeh's input neuron 83 holds Hopeh's value of the same feature. A zone's
input layer is its feature
vector, one row of the zone feature matrix of section 5.3. An input neuron holds
its feature value after a fixed scaling, explained below, which turns a feature
value of 1 into 0.69 and leaves 0 at 0. The *embedding layer*, the network's
first linear layer, connects every input neuron of a zone to each of that zone's
64 output neurons, the 64 places of a vector; as the code computes it, it has no
bias and no activation function. Its 64 outputs are the first part of the zone's
vector, to which section 6.4 adds two more. The figure draws Shensi's input layer
and embedding layer:

![Decision 612, the Comintern's network after one network update. Left, the input layer: Shensi's feature vector, one input neuron per zone feature, 35,342 in all, each holding its feature value after a fixed scaling, 0.69 for a feature value of 1 and 0 for a feature value of 0. Shown are features 0 possessor:ccp (0.69), 1 possessor:dadao (0), 14 turn_start_possessor:ccp (0.69), 81 units:ccp:militia (0.69), 83 units:ccp:mountain_infantry (0.69), 199 units:kmt:fighter (0), 8,752 and 8,753, the Comintern militia's count and movement points left (0.69 each), 8,884 and 8,886, the Comintern mountain infantry's count and movement points left (0.69 each), 22,119 rail_to:land_china_hopeh (0.69) and the last, 35,328 battle_order (0). Right, the embedding layer: 64 output neurons, of which outputs 1 to 4 and 64 are shown, with −0.001, 0.137, −0.118, −0.104 and −0.073. Every input neuron has a connection to every output neuron. The connections that leave units:ccp:mountain_infantry carry its embedding, row 83 of the zone embedding table, beginning 0.019, 0.001, −0.030, 0.021. Each output adds up input times weight over its 35,342 connections; the inputs of 0 add nothing, so the output is 0.69 times embedding 0 plus 0.69 times embedding 14 and so on to embedding 22,119, and only 9 embeddings are fetched. In all 35,342 × 64 = 2,261,888 connections, whose weights make up the zone embedding table. Every other zone has its own 35,342 input neurons and its own 64 outputs, connected with these same weights: one zone embedding table for all zones.](figures/embedding_layer.svg)

**Embeddings and embedding tables.** As in the toy layer, the 64 weights on the
connections that leave one input neuron are that input neuron's embedding. Input
neuron 83 stands for the same feature, `units:ccp:mountain_infantry`, in every
zone's input layer, and in every zone the connections that leave input neuron
83 carry the same 64 weights.
So the network keeps one embedding for each feature, the feature's *embedding*,
and not one for each zone: the connections of Shensi's embedding layer carry the
embeddings of all 35,342 zone features, and those of every other zone's
embedding layer carry the same 35,342 embeddings. Using the same weights in
several places of a network is called *weight sharing*; a convolutional network
shares its weights in the same way across the points of a grid
([section 6.10](#610-more-detail-how-other-game-networks-read-their-input)). The
embeddings of one part of the input, stored as a matrix with one row per
feature, in feature order, are an *embedding table*: row $q$ of the table is the
embedding of feature $q$, so row 83 of the zone embedding table is the embedding
of `units:ccp:mountain_infantry`. A network has three embedding tables, one for
each of the three parts of the input of section 5.2:

| Embedding table | Embeddings: one for each | The feature vectors that go through it at decision 612 |
| --- | --- | --- |
| Zone embedding table | 35,342: one for each zone feature | all 37 zones' feature vectors |
| Global embedding table | 2,779: one for each global feature | the one global feature vector |
| Action embedding table | 11,046: one for each action feature | all 5 legal actions' feature vectors |

In the picture of section 5.3, where the zone features form a matrix with one
row per zone and one column per zone feature, the zone embedding table has one
embedding for each column, used by every row:

![Decision 612's zone features as a matrix: one row per zone, each row that zone's input layer of 35,342 input neurons, one per zone feature, holding the zone's feature value after feature scaling; one column per zone feature. Shown are 8 columns, 0 possessor:ccp, 3 possessor:kmt, 81 units:ccp:militia, 83 units:ccp:mountain_infantry, 207 units:kmt:infantry, 216 units:kmt:militia, 20,621 project:kmt:fortification, 22,119 rail_to:land_china_hopeh, and 5 of the 37 rows. Shensi: 0.69 for possessor:ccp, 0.69 for units:ccp:militia, 0.69 for units:ccp:mountain_infantry, 0.69 for rail_to:land_china_hopeh; Hopeh: 0.69 for possessor:kmt, 0.69 for project:kmt:fortification; Suiyuan: 0.69 for possessor:kmt, 1.39 for units:kmt:militia; Szechwan: 0.69 for possessor:kmt; Tsinghai: 0.69 for possessor:kmt, 1.10 for units:kmt:infantry, 0.69 for units:kmt:militia; every other entry shown is 0. To the right, each zone's row gives its own 64 outputs. Below the matrix, the zone embedding table: one embedding of 64 learned numbers under each column, 35,342 in all, the same for every row. Column 3, possessor:kmt, is outlined: Hopeh, Suiyuan, Szechwan and Tsinghai each hold 0.69 in it, and each adds 0.69 times embedding 3 to its own outputs, one embedding used in four zones. Column 216, units:kmt:militia: Suiyuan adds 1.39 times embedding 216 for its 3 militia, Tsinghai 0.69 times embedding 216 for its 1. A zone's outputs add up, along its row, each input times the embedding under its column. The board has 37 rows of 35,342 input neurons, 37 × 35,342 = 1,307,654 in all, and the table has 35,342 embeddings, one per column, not one per zone.](figures/shared_embedding_table.svg)

Multiplying the zone feature matrix, 37 rows of 35,342 inputs, by the zone
embedding table, 35,342 rows of 64 numbers, gives 37 rows of 64 numbers, one
output vector for each zone. The table's rows match the feature matrix's
columns, the zone features, and not its rows, the zones: the 37 × 35,342 =
1,307,654 input neurons of decision 612's zones share 35,342 embeddings.

**One vector per feature vector.** Sharing one embedding table does not merge
the feature vectors that go through it: an embedding layer reads one feature
vector at a time and gives each its own 64 outputs, its own vector. At decision
612 the input has 43 feature vectors, 37 for the zones, one for the global
features and 5 for the legal actions, so the embedding layers give 43 vectors of
64 numbers: one for each zone, one for the state as a whole and one for each
legal action, not one vector for the whole decision. In the
neurons-and-connections picture, the Shensi figure above is drawn once for every
zone, each time with the same connections, whose weights are the zone embedding
table. No embedding layer adds one feature vector's values to
another's (`_bag` in `studies/campaign/neural.py` makes one sum per feature
vector): the vectors meet only in the layers after it, as the plan at the end of
this section shows.

![Decision 612 of the game of 5 November. Left, the input layer: 43 feature vectors, each drawn as a bar with a tick for every non-zero feature value at its column. The zones have 37 feature vectors of 35,342 inputs each, 840 non-zero feature values in all: shown are Shensi with 9, Hopeh 28, Suiyuan 12, Szechwan 2, Tsinghai 13, 31 more zones, and sea zone P14 with 86. The global features are 1 feature vector of 2,779 inputs with 131 non-zero feature values. The legal actions have 5 feature vectors of 11,046 inputs each, 80 non-zero feature values in all: the attacks on Hopeh, Suiyuan, Szechwan and Tsinghai with 19 each, and ending the phase with 4. Middle, the embedding layers: every zone feature vector goes through the zone embedding table, 35,342 embeddings of 64, the same weights for all 37 zones; the global feature vector through the global embedding table, 2,779 embeddings of 64; every action feature vector through the action embedding table, 11,046 embeddings of 64, the same weights for all 5 legal actions. Each feature vector goes through on its own. Right, the outputs: one vector of 64 numbers per feature vector, 43 in all: 37 zone vectors, 1 global vector and 5 action vectors. No embedding layer adds one feature vector to another; the vectors meet only in the layers after it.](figures/embedding_layers.svg)

**Skipping the zeros: an embedding lookup.** Each output adds up all 35,342
inputs, each times its weight, so the 64 outputs together are the sum of every
input times its embedding. An input of 0 adds nothing, and 35,333 of Shensi's
35,342 inputs are 0. So the network fetches only the embeddings of the 9 non-zero
inputs, multiplies each by its input and adds them up. With $x_{zq}$ for zone
$z$'s input of feature $q$ and $e_q$ for the embedding of feature $q$, zone $z$'s
output of the embedding layer is

$$
y_z = \sum_{q} x_{zq} e_q
$$

where only the features with $x_{zq} \neq 0$ count. The input $x_{zq}$ belongs
to zone $z$; the embedding $e_q$ carries no zone, because every zone uses the
same zone embedding table. Multiplying Shensi's whole
feature vector of 35,342 inputs by the zone embedding table, as a matrix
multiplication, gives the same 64 numbers (checked: equal to within
$3 \times 10^{-8}$, float rounding), but it would multiply 35,333 zeros. Fetching
only the embeddings of the non-zero features is an *embedding lookup*. The
network's numbers live in PyTorch, a library that keeps them in arrays and does
their arithmetic, and the network's code works by *PyTorch calls*, each applying
one function to whole arrays at once
([section 9.2](#92-running-training-on-the-mac) lists the PyTorch calls of a
message-passing layer and what they cost). One PyTorch call, `embedding_bag`,
does the embedding lookup for every zone at once: it fetches each embedding of a
non-zero feature, multiplies it by its input and adds it to its zone's sum,
without first copying the fetched embeddings into a temporary array (`_bag` in
`studies/campaign/neural.py`, since 12 November;
[record](../archive/records/coordinator_lookups_2026_11_12.md)). The embedding
table's view of the same layer, with real embeddings:

![Top: one embedding, the 64 learned numbers the Comintern's network keeps for the zone feature units:ccp:mountain_infantry, row 83 of its zone embedding table after one network update, drawn as 64 coloured cells, blue for negative and red for positive numbers up to ±0.15; its first numbers are 0.019, 0.001, −0.030, 0.021, −0.007, 0.018, −0.015 and −0.028. Left: the zone embedding table, the network's one table for all 37 zones, one row per zone feature, 35,342 embeddings of 64 numbers; shown with their row numbers are rows 0 to 3 (possessor:ccp, possessor:dadao, possessor:japan, possessor:kmt), 14 (turn_start_possessor:ccp), 81 and 83 (units:ccp:militia and units:ccp:mountain_infantry), 199 (units:kmt:fighter, still all zeros because no kept training sample had a KMT fighter), 8,752, 8,753, 8,884 and 8,886 (Comintern militia and mountain infantry counts and movement points left), 22,119 (rail_to:land_china_hopeh) and the last, 35,328 (battle_order). The 9 embeddings Shensi's feature values pick are highlighted. A fresh network's embeddings are all zeros; after one network update 1,840 have moved. Right: Shensi's 9 feature values, each 1, enter as ln 2 ≈ 0.69 each, so Shensi's vector starts as 0.69 times embedding 0 plus 0.69 times embedding 14 and so on to embedding 22,119; the sum's first numbers are −0.001, 0.137, −0.118 and −0.104. The network fetches only these 9 embeddings: Shensi's other 35,333 feature values are 0.](figures/embedding_table.svg)

**Feature scaling.** An input neuron holds not its feature value $a$ but a fixed
formula of it, written by hand, not learned (`_signed_log` in
`studies/campaign/features.py`):

$$
x = \operatorname{sign}(a) \ln(1 + |a|)
$$

where $\ln$ is the natural logarithm. Feature values are counts and yes-or-no
flags, so in practice $a \ge 0$ and the input is $\ln(1 + a)$; no feature value
was negative in 60 decisions drawn at random from a game, and the sign only keeps
the formula defined for negative numbers:

| Feature value $a$ | Input $x$ | Compared with a feature value of 1 |
| ---: | ---: | ---: |
| 1 | $\ln 2 \approx 0.69$ | 1 |
| 2 | $\ln 3 \approx 1.10$ | 1.58 |
| 3 | $\ln 4 \approx 1.39$ | 2 |
| 10 | $\ln 11 \approx 2.40$ | 3.46 |
| 100 | $\ln 101 \approx 4.62$ | 6.66 |

Larger counts matter more but not in proportion: ten militia add their embedding
3.46 times as strongly as one, not ten times, so a big stack does not drown out
everything else in its zone. That a feature value of 1 counts 0.69 rather than 1
makes no difference, because the embedding it multiplies is learned and training
can make it as large as it needs; the formula fixes only how counts compare with
one another. Scaling inputs to comparable sizes before a network is common
practice; this formula was chosen, not compared with others
([open question](#how-should-a-count-count)).

**Shensi's sum, in numbers.** Each of Shensi's feature values is 1, so each input
is 0.69. The first 4 of the 64 numbers of each embedding, from the Comintern's
network after one network update:

| Feature | Its embedding's first 4 numbers | × 0.69 |
| --- | --- | --- |
| `possessor:ccp` | −0.006, −0.002, −0.028, −0.010 | −0.004, −0.002, −0.020, −0.007 |
| `turn_start_possessor:ccp` | −0.006, −0.003, −0.027, −0.009 | −0.004, −0.002, −0.019, −0.007 |
| `units:ccp:militia` | −0.016, 0.058, −0.030, −0.042 | −0.011, 0.040, −0.021, −0.029 |
| `units:ccp:mountain_infantry` | 0.019, 0.001, −0.030, 0.021 | 0.013, 0.001, −0.021, 0.014 |
| `unit_stat:comintern:militia:count` | −0.016, 0.047, −0.028, −0.048 | −0.011, 0.033, −0.019, −0.034 |
| `unit_stat:comintern:militia:move_0` | −0.016, 0.047, −0.028, −0.048 | −0.011, 0.033, −0.019, −0.034 |
| `unit_stat:comintern:mountain_infantry:count` | 0.019, 0.001, −0.030, 0.021 | 0.013, 0.001, −0.021, 0.014 |
| `unit_stat:comintern:mountain_infantry:move_1` | 0.012, 0.066, 0.004, −0.038 | 0.008, 0.046, 0.003, −0.027 |
| `rail_to:land_china_hopeh` | 0.008, −0.017, 0.025, 0.005 | 0.006, −0.012, 0.018, 0.003 |
| **Sum** | | **−0.001, 0.137, −0.118, −0.104** |

Two pairs of embeddings are identical, the militia's count and movement points left, and
the mountain infantry's `units` and `count` features: in every training sample so
far these features had non-zero values together, so training moved them alike
([section 8.5](#85-which-numbers-a-training-step-moves)).

**An embedding belongs to a feature, not to a zone.** `units:ccp:mountain_infantry`
has one embedding, row 83 of the zone embedding table: the network's own
description, in 64 numbers, of "a CCP mountain infantry is here", added in
whichever zone that is true, so what the network learns about mountain infantry
in Shensi applies in Hopeh too. It does not carry across combinations: KMT
infantry has a separate embedding
([open question](#one-embedding-per-combination-or-embeddings-built-from-parts)).
No number in an embedding has a meaning chosen by hand. Nor is an embedding
computed from the feature value: it stays the same from state to state until
training changes it, and the feature value only sets how strongly it is added.

**The embedding tables' parameters.** Each of an embedding's 64 numbers is one
parameter. The zone embedding table is one table for all 37 zones, so its 35,342
embeddings hold 35,342 × 64 = 2,261,888 parameters in the whole network, not
2,261,888 for each zone. The global embedding table holds 2,779 × 64 = 177,856
parameters, and the action embedding table, which all legal actions share in the
same way, holds 11,046 × 64 = 706,944. The three embedding tables together hold
3,146,688 parameters, 96% of a 64×2 network's 3,280,072; the identity embeddings
and the layers of sections 6.4 to 6.8 hold the other 133,384 (counted from
`CampaignPolicyValueNet` in `studies/campaign/neural.py`).

**Embeddings start at zero** (since 3 November 2026), and training moves an
embedding only when it trains on training samples in which the embedding's
feature has a non-zero value
([section 8.5](#85-which-numbers-a-training-step-moves)). After the first network
update of the 5 November run, 1,840 of the zone embedding table's 35,342
embeddings had moved; the embedding of `units:kmt:fighter` was still all zeros,
because no kept training sample had a KMT fighter. Starting at zero means a
feature that training has never reached adds nothing, instead of a random
embedding added at full strength. In a test on a fixed set of saved training
samples it gave a slightly lower value error on training samples held out of
training (0.0076 against 0.0081) and the same policy loss
([section 8.1](#81-the-loss)): no harm shown, not a strength gain.

Computing an embedding layer by adding up the embeddings of its non-zero inputs
is common wherever inputs are mostly 0; chess programs compute their first layer
the same way
([section 6.10](#610-more-detail-how-other-game-networks-read-their-input)).

**What the 43 vectors become.** Each of the 43 vectors so far describes one zone,
the state as a whole or one legal action, from that feature vector alone. The
layers after the embedding layer bring them together, in this order (`_forward`
in `studies/campaign/neural.py`):

| Part of the network | What it reads | What it gives at decision 612 | Section |
| --- | --- | --- | --- |
| Zone vectors | each zone's embedding-layer output, its identity embedding and its static features | 37 zone vectors, one per zone | [6.4](#64-a-zones-vector) |
| Global and action vectors | the global features' and each legal action's embedding-layer output | 1 global vector and 5 action vectors | [6.5](#65-the-global-vector-and-the-action-vectors) |
| Two message-passing layers | each zone's vector, its neighbours' vectors along the borders and the global vector; for the global vector, itself and the average zone vector | 37 zone vectors and 1 global vector, each now informed by the others | [6.6](#66-message-passing-layers-messages-along-the-borders) |
| Summary and values | the global vector, and the average and the largest of the 37 zone vectors | 1 summary vector, then 3 values | [6.7](#67-the-values) |
| Action probabilities | each action vector, the vectors of the action's zones, and the summary | 5 logits, then 5 probabilities | [6.8](#68-the-action-probabilities) |

The action vectors take no part in the message-passing layers or the values: an
action meets the board only in the last part, through its zones, so the values do
not depend on which actions are legal. Section 6.9 draws the whole plan in one
figure.

### 6.4 A zone's vector

A zone's vector, before the borders come in, adds three things and normalizes
the result:

1. **the embedding layer's output:** the embeddings of the zone's non-zero
   feature values, each times its input (section 6.3);
2. **the zone's identity embedding:** 64 learned numbers for each of the 37
   zones, so the network can tell zones apart. These 37 × 64 = 2,368 numbers are
   the only parameters of the network that each belong to one zone: the zone
   embedding table, the static features' linear layer and all the later layers
   use the same parameters for every zone. Unlike the embedding tables'
   embeddings, the identity embeddings start random;
3. **its 39 static features** (section 5.5), turned into 64 numbers by a linear
   layer without an activation function.

Then layer normalization rescales the sum. For Shensi at decision 612, the first 4
of the 64 numbers ([record](../archive/records/value_path_2026_11_18.md)):

| Part | First 4 numbers |
| --- | --- |
| 1. The embedding layer: 9 embeddings, each times 0.69 | −0.001, 0.137, −0.118, −0.104 |
| 2. Shensi's identity embedding | 0.204, 1.874, −1.609, 0.437 |
| 3. Its static features, through a linear layer | −0.449, −0.205, 0.425, −0.504 |
| Total | −0.246, 1.807, −1.302, −0.171 |
| After layer normalization: Shensi's vector | −0.294, 1.957, −1.422, −0.203 |

**Still one layer, in the usual picture.** The identity embedding is the
embedding of one more kind of input: 37 input neurons that say which zone this
is, 1 for Shensi and 0 for the other 36. The static features' layer adds 39 input
neurons, one per static feature, and a bias. So everything before the layer
normalization is one linear layer with 35,342 + 37 + 39 = 35,418 inputs, which
the code computes in three pieces.

After one network update the feature values are still a small part of it:
measured over all 64 numbers, the embedding layer's output is about a sixth the
size of Shensi's identity embedding (1.3 against 8.0, root of the sum of squares)
and smaller than its static features' part (2.1). So this early network's
description of Shensi still says mostly "this is Shensi", whatever stands there.
Inferred: that is part of why young networks rate different states much alike.

Layer normalization also keeps a busy zone from dominating: sea zone P14, with 86
non-zero feature values at decision 612, does not get a vector many times larger
than Szechwan, with 2.

### 6.5 The global vector and the action vectors

**The global vector** is built the same way from the global feature values and
the global embedding table: its embedding layer adds up the embeddings of its 131
non-zero feature values at decision 612, each times its input, then layer
normalization. It has no identity embedding and no static features.

**An action vector** is built the same way from the action's own feature values
and the action embedding table: 19 embeddings for each attack at decision 612 and
4 for ending the phase, then layer normalization.

The forward pass of each inference batch (section 9.2) does these embedding
lookups for every zone of every state, every state's global features and every
legal action at once: about 6,000 embeddings for an inference batch of four
states ([record](../archive/records/coordinator_lookups_2026_11_04.md)).

### 6.6 Message-passing layers: messages along the borders

A zone vector so far describes only its own zone. *Message-passing layers* let
each zone hear from its neighbours along the 160 directed borders, as in a graph
neural network whose nodes are the zones and whose edges are the borders. In each
message-passing layer:

1. every zone sends a message along each border leaving it: its own vector
   through a linear layer, plus the border's 22 static features, such as a river,
   a railway or a narrow crossing, through another, the sum passed through the
   activation function;
2. every zone averages the messages it receives;
3. every zone adds a *zone correction* to its vector, computed by a linear layer
   (with its activation function and a layer normalization) from its old vector,
   that average and the global vector; then the global vector adds a *global
   correction* computed the same way from itself and the average zone vector.

With $h_z$ for zone $z$'s vector, $u$ for the global vector and $f_{z \to z'}$
for the static features of the border from zone $z$ to zone $z'$, the message
along that border is

$$
\text{message}_{z \to z'} = \operatorname{GELU}\big(\text{layer}_1(h_z) + \text{layer}_2(f_{z \to z'})\big)
$$

where $\text{layer}_1$ is the linear layer of item 1 that reads the sending
zone's vector and $\text{layer}_2$ the one that reads the border's static
features. Then every zone $z'$, and after them the global vector, change by

$$
h_{z'} \leftarrow h_{z'} + \text{layer}_3\big(h_{z'},\ \text{average of the messages into } z',\ u\big)
$$

$$
u \leftarrow u + \text{layer}_4\big(u,\ \text{average of all } h_z\big)
$$

where $\text{layer}_3$ computes the zone correction of item 3 and
$\text{layer}_4$ the global correction, and the arrow means that the vector on
its left is replaced by the sum on its right.

Every zone sends at the same time, so information spreads one border per layer:

![Two panels of a schematic map around Shensi. Message-passing layer 1: every zone hears from its neighbours at the same time: arrows run into Shensi from its four neighbours, Hopeh, Suiyuan, Szechwan and Tsinghai, and into those four from the 12 zones beyond them. After it, Shensi's vector reflects its 4 neighbours. Message-passing layer 2: Shensi hears its neighbours again, and their vectors now carry what they heard from the zones beyond, so after it Shensi's vector also reflects those 12 zones. Every zone sends along all its borders at once, so 2 layers reach zones up to 2 borders away.](figures/message_layers.svg)

After the first message-passing layer Shensi's vector reflects what its four
neighbours hold; after the second, also the 12 zones two borders away, such as
Beiping beyond Hopeh. Each message-passing layer has its own linear layers, and
the number of message-passing layers is the *network depth* $d$: a 64×2 network
has $d = 2$. After $d$ message-passing layers a zone's vector reflects zones up
to $d$ borders away, and through the global vector, from the second
message-passing layer on, the average of all zones.

### 6.7 The values

The values are where the numbers of sections 6.3 to 6.6 end up. In the terms of
section 3 the network is a value function: from one state, here decision 612, it
estimates each alliance's final score. The figure follows decision 612's numbers
along the whole path, in the Comintern's network after one network update
([record](../archive/records/value_path_2026_11_18.md)):

![Decision 612, the Comintern's network after one network update, width 64; each vector shown by its first 4 of 64 numbers. Left, every zone, Shensi shown, all 37 the same way: Shensi's feature vector, 9 non-zero feature values of 35,342, goes through the embedding layer, gets its identity embedding and static features added and is layer-normalized into Shensi's zone vector, −0.294, 1.957, −1.422, −0.203, …. Right, the state as a whole: the global feature vector, 131 non-zero feature values of 2,779, goes through the embedding layer and layer normalization into the global vector, −1.063, −1.073, −1.086, 0.935, …. Two message-passing layers follow: each adds to Shensi's vector what its 4 neighbours send and the global vector, and to the global vector the average of the 37 zone vectors. After them Shensi's vector is 0.027, 1.158, −0.829, 1.170, …, and the global vector −1.064, −0.207, −2.095, −0.117, …. For each of the 64 numbers, the average of the 37 zone vectors, 0.159, −1.371, 0.093, 0.126, …, and their largest value, 1.995, 1.158, 2.248, 3.327, …, are joined with the global vector into 3 × 64 = 192 numbers, which a linear layer, GELU and layer normalization turn into the summary vector of the state, −0.597, 3.316, 1.445, −0.710, …. The value head's first linear layer and GELU turn it into 64 numbers, −0.154, −0.154, −0.155, 0.395, …; its second linear layer, with no activation function, into 3 numbers: Axis 0.251, Allies −0.424, Comintern −1.024. Times 100, from hundreds of points to points, these are the values: Axis +25.1, Allies −42.4, Comintern −102.4. The values read the board only through the summary vector, and never read the legal actions; training moves them toward the final scores.](figures/value_path.svg)

1. **A vector for every zone and one for the state as a whole** (sections 6.3
   to 6.5). Shensi's zone vector begins −0.294, 1.957, −1.422, −0.203, and the
   global vector begins −1.063, −1.073, −1.086, 0.935.
2. **Two message-passing layers** (section 6.6) add to every zone vector what
   its neighbours send and the global vector, and to the global vector the
   average of the 37 zone vectors. After them Shensi's vector begins 0.027,
   1.158, −0.829, 1.170, and the global vector begins −1.064, −0.207, −2.095,
   −0.117.
3. **The summary vector.** For each of the 64 numbers, the network takes the
   average of the 37 zone vectors and the largest value among them. The average
   describes the board as a whole; the largest keeps what stands out in a single
   zone, which an average over 37 zones would dilute. At decision 612 the
   largest first number is Eastern Manchuria's, and the largest second number is
   Shensi's own 1.158. The average, the largest and the global vector, joined
   into 3 × 64 = 192 numbers, go through a linear layer, GELU and layer
   normalization into the 64 numbers of the *summary vector* of the state,
   which begins −0.597, 3.316, 1.445, −0.710.
4. **The value head**, two linear layers. The first, followed by GELU, turns the
   summary vector into 64 numbers. The second turns those into 3 numbers,
   without an activation function, so that a value can have any size and sign:
   the predicted final scores of the Axis, the Allies and the Comintern in
   hundreds of points, 0.251, −0.424 and −1.024 at decision 612. Times 100 they
   are the values of section 3: +25.1 for the Axis, −42.4 for the Allies and
   −102.4 for the Comintern.

The board reaches the values only through the summary vector. The values never
read the legal actions: the action vectors join only for the action
probabilities (section 6.8), so the values of a state do not depend on which
actions are legal in it.

**What the values approximate.** In reinforcement learning a value function
gives one agent's expected return; this game has three players, so the network
gives one value for each alliance: the final score that alliance can expect from
the state, when the game goes on as in self-play. Training moves the values
toward the final scores that self-play games reached (the value loss of
[section 8.1](#81-the-loss)): decision 612's game ended with the Comintern
at −106.2, where the network had predicted −102.4.

### 6.8 The action probabilities

**A logit for each action.** Each action vector is joined with three zone
vectors, taken after the message-passing layers, through the action's zones
(section 5.4): its source zone, its target zone and the average of its path
zones. An action that names no zone, such as ending the phase, gets a learned "no
zone" vector for the first two and zeros for the path. A linear layer turns these
4 × 64 numbers into one combined vector of the action, and two more, the *policy
head*, turn that, together with the summary vector, into one number, the action's
*logit*: a raw preference, which a softmax turns into a probability. So the
attack on Hopeh reads its own 19 feature values ("a CCP mountain infantry with 1
movement point left, in Shensi, attacking along Shensi–Hopeh") together with
Shensi's vector as its source zone, Hopeh's as its target zone, and the average
of both as its path.

**From logits to probabilities: softmax.** A list of logits becomes probabilities
that add up to 1 by a *softmax*. With $\ell_i$ for the logit of the list's
$i$-th item, that item's probability is

$$
p_i = \frac{\exp(\ell_i)}{\sum_j \exp(\ell_j)}
$$

where $\exp$ is the exponential function and the sum runs over every item $j$
of the list. So a higher logit means a higher probability, and only differences
between logits matter.

**A hierarchical softmax.** The softmax is not taken over all legal actions at
once. The legal actions are grouped four times over, in four *levels*: by kind,
then within a kind by what acts, then by how it travels, then by what it acts on.
At each level a small learned head gives every group a logit, from the summary
vector and the average combined vector of the group's actions, and a softmax over
the groups under one parent turns those logits into probabilities that add up to
1. Last, a softmax over the actions' own logits, among the actions of one final
group, picks the exact action. An action's probability is the product of the
probabilities along its branch of the tree of groups (`_readout` in
`studies/campaign/neural.py`):

![A tree of groups from decision 612 through the levels kind, what acts, how it travels, what it acts on and the action. Kind: a movement with probability 0.469, or ending the phase with 0.531. Under a movement, what acts: the mountain infantry, probability 1, the only unit that can move. How it travels: to Hopeh 0.219, to Suiyuan 0.204, to Szechwan 0.184, to Tsinghai 0.394. What it acts on: no split, probability 1. The actions' probabilities, the products along their paths: 0.102, 0.096, 0.086 and 0.185 for the four attacks, and 0.531 for ending the phase, whose later levels have one branch each.](figures/hierarchical_softmax.svg)

These four attacks name their destination only as the last zone of their path,
not in a detail of their own, so "what it acts on" does not split them, and
their destinations separate them at "how it travels". The action's target zone
(section 5.4) does use the path's last zone, so the network still reads Hopeh's
vector as the zone the attack acts on ([details](network_input.md#roles)).

At a larger decision the levels split more: at the CCP's first Combat Movement
decision of one game, with 13 legal actions, three units could each move to four
zones, so "what acts" had three branches under "a movement"
([the input page](network_input.md#2-three-parts) describes that decision).
Every legal action gets a probability; none is padded, merged or dropped. Which
details count as "what acts" and so on comes from the roles explained in
[The network's input](network_input.md#roles).

### 6.9 The whole network

All the bricks together, for decision 612:

![For decision 612 at width 64: the 37 zone feature vectors, one per zone, with 840 non-zero feature values in all, go through the zone embedding table of 35,342 embeddings, the embedding layer, each on its own, to 37 zone vectors; the global feature vector, with 131 non-zero feature values, through the global embedding table of 2,779 embeddings to one global vector; the 5 action feature vectors, with 80 non-zero feature values in all, through the action embedding table of 11,046 embeddings to 5 action vectors, one per legal action. Two message-passing layers update every zone vector from its neighbours along the 160 directed borders and from the global vector, and the global vector from the average zone. A linear layer turns the global vector and the zones' mean and maximum into a summary vector, and the value head turns that into three values, one per alliance. Each action vector is joined with the vectors of its source zone, its target zone and its path zones; with the summary vector, the policy head turns it into the action's logit, giving 5 logits and 5 probabilities, built by a hierarchical softmax.](figures/network_structure.svg)

**Its size.** A 64×2 network has 3,280,072 parameters. Most, 3.15 million or 96%,
are the embeddings of the three embedding tables; the other layers hold the rest.
At 256×8 there are 17.00 million, 74% of them embeddings, since wider layers
weigh more. A decision reads only the embeddings of its non-zero features: at
decision 612, 1,051 embedding lookups (840 + 131 + 80) of 536 different
embeddings, out of 49,167.

**A fresh network gives every state the same values.** Its embeddings are all
zero, so every feature value adds nothing: each zone's vector is only its identity
embedding and its static features, the same in every state, and so are the global
vector, the summary vector and the values. On 5 November a fresh 64×2 network
gave the same three values at four different states of a game
([record](../archive/records/training_sample_2026_11_05.md#a-fresh-network-gives-every-position-the-same-values)).
Its action probabilities still differ between actions, because an action's
combined vector also carries the vectors of its zones.

Measurements of this network are in the
[zone network record](../archive/records/zone_network_2026_11_02.md).

### 6.10 More detail: how other game networks read their input

Reading a decision through an embedding layer is the usual way to read sparse
inputs. The shape of the network after it follows published networks for games
played on maps rather than AlphaZero's grids:

| Network | Its input | Its first linear layer | Its action output |
| --- | --- | --- | --- |
| AlphaGo Zero, for Go | 17 grids of 19 × 19 numbers, each 0 or 1 | a convolution: at every point, the same learned numbers for the facts at and around that point | a fixed list of 362: one per point and one for passing |
| Stockfish's NNUE, for chess | for each side's view, 40,960 numbers, at most 30 of them 1 (HalfKP) | adds up the weights that leave its non-zero inputs | none: it gives a value only |
| DipNet, for Diplomacy | the features of each of the board's 81 locations | a graph convolution along the map's adjacency | one order per location in turn, invalid orders masked |
| This network | 35,342 zone features per zone, 2,779 global features and 11,046 action features per legal action, almost all 0 | adds up the embeddings of its non-zero inputs, with one zone embedding table that all zones share | one logit per legal action, from the action's own vector |

**The embedding layer is the usual first layer.** Adding up the weights of the
few non-zero inputs, instead of multiplying them all, is how a layer is computed
wherever inputs are mostly 0. Sutton and Barto describe it for linear value
functions over binary features, such as tile coding (section 9.5.4). Stockfish's
NNUE computes its first layer this way and, after a move, adds and subtracts
only the weights of the inputs that changed
([nnue-pytorch documentation](https://github.com/official-stockfish/nnue-pytorch/blob/master/docs/nnue.md)).
AlphaGo Zero's first convolution does the same on a grid: its inputs are 0 or 1,
so at each point it adds up learned numbers for the facts at and around that
point, with the same numbers at every point, as one embedding table serves every
zone here (Sutton and Barto, section 16.6.2, describe its input).

**Why not a grid.** The 37 zones are not a grid: each has its own neighbours,
along 160 directed borders, so messages travel along borders (section 6.6)
rather than across a grid. A zone can have values for any of 35,342 features,
where a point of a Go board has 17. And the legal actions are no fixed list:
decision 612 has 5, others over a hundred (section 4.7), and their kinds change
with the phase. So the network gives every legal action a logit from its own
vector (section 6.8) instead of keeping one output for each possible action.

**Networks for games on maps.** Networks for games on an irregular map, with many
kinds of unit and a changing list of orders, are built like this one: a vector
for each place or unit, layers that mix the vectors along the map's connections
or by attention, and a score for each order from vectors of its own. DipNet, a
network for the board game Diplomacy, is a published example
([Paquette et al. 2019](https://arxiv.org/abs/1909.02128)): its 16
graph-convolution layers mix the locations' vectors along the map, and it writes
the orders one location at a time. Layers like the message-passing layers of
section 6.6 make a *graph neural network*, in which the global vector plays the
part of a vector shared by the whole graph
([Battaglia et al. 2018](https://arxiv.org/abs/1806.01261)).

**This project's own choices.** Three choices are this project's own and have not
been compared with alternatives: one embedding per named combination of facts,
such as one for CCP mountain infantry and another for KMT infantry
([open question](#one-embedding-per-combination-or-embeddings-built-from-parts));
the logarithm that scales a feature value
([open question](#how-should-a-count-count)); and the grouping of legal actions
into the levels of section 6.8.

## 7. Self-play and training samples

### 7.1 A training iteration's games

Training learns from self-play in *training iterations*. In the Mac profile
self-play never stops: 20 games are in play at a time, in 5 game processes of 4
games each ([section 9.2](#92-running-training-on-the-mac)), and a game thread
that finishes a game starts the next at once. After every 20 games that end, a
network update trains the network on their training samples and older ones
(section 8.4), beside the games, which go on; when it is done, every game takes
up the new network at once ([section 9.1](#91-the-training-loop)). A training
iteration is those 20 games and their network update. At every decision the
alliance to act searches (section 4) and plays the move that section 4.5
describes: in game round 1 one drawn at random from the visit shares, after it
the most visited action. Training can also alternate between playing and
learning, as the Windows profile does: a training iteration's 20 games then
start together with the network held fixed, and the network update runs when the
last of them has ended. The code and the dated records name a training
iteration's games a *batch* (as in the flag `--transitions-per-batch`); this
document keeps "batch" for the inference batches of section 9.2.

The settings in sections 7 and 8 are those of the Mac training command in the
[campaign learning guide](../../studies/campaign/README.md#training-on-the-mac),
which names them the speed test's settings, not tuned values. The worked
examples come from the 5 November run, when a training iteration played 32
games, in 8 game processes, and a network update was 700 training steps. Today a
network update is 525 training steps, chosen for the 24 games of 6 game
processes, the Mac profile's until 25 November 2026; with its 20 games now, it
draws each kept training sample about a fifth more often (section 8.7).

**Which decisions are kept.** A random 5% of each game's decisions, because a
game's thousand-odd states are close to one another. Whether a decision is kept
is drawn before its search (`play_episode` in `studies/campaign/learning.py`):
a kept decision is searched with 256 simulations (`--kept-simulations`) and
exploration noise, so that its visit shares, the training sample's policy
target, say more; any other is searched with 16 (`--simulations`) and no noise,
only to choose the move. KataGo, which split its searches this way, calls the
first a *full search* and the second a *fast search*
([Wu 2019](https://arxiv.org/abs/1902.10565), section 3.1), and so does this
document. A full search's budget counts only its own new simulations, on top
of the visits a reused tree already brings to its root; a fast search's budget
counts those visits too, and it runs only the new simulations its root lacks of
it (section 4.7). In the fourth
part of the training run of 19 to 21 November, which kept 1% of the decisions
and searched every one with 64 simulations, 99 of every 100 searches kept no
training sample, and the inference server's forward passes set the run's speed
([record](../archive/records/long_run_samples_2026_11_21.md)). With 1% kept, a
searched decision now has on average

$$
0.99 \times 16 + 0.01 \times 256 \approx 18.4
$$

simulations instead of 64, so a game asks for about 0.29 times as many network
evaluations; with the 5% of the Mac training command, about 0.44 times as many.
This is an estimate: no run has measured it yet. A decision with only one
legal action, played without a search, can be kept too: its visit share is 1, so
it teaches only the values. Every game is played to its end. A guard,
`--transitions-per-batch`, stops a game that runs far too long, 20,000 states in
the Mac command against about 1,500 in a normal game. Then the run stops, to be
resumed with a higher guard (`--extend-episode-budget`), and the game is
discarded without training samples. In self-play that never stops, the other
games then in play are lost too, and the resumed run starts new ones; in
alternating training iterations, the training iteration's games are discarded
and played again from the same seeds.

### 7.2 What a training sample stores

A *training sample* is one decision of a self-play game, saved so that training
can show it to the network again and compare its outputs with better ones. It
stores four things (`_decide` and `play_episode` in `studies/campaign/learning.py`):

| Part | What it stores | What training does with it |
| --- | --- | --- |
| 1. What the network read | The decision's input (section 5): the non-zero zone, global and action feature values, and each legal action's zones. It is not a copy of the game. | Shows the decision to the network again. |
| 2. Who chose | The alliance to act. | The input names it already; with a network for each alliance, only that alliance's network learns action probabilities from the training sample, and all three learn values from it. |
| 3. How the search split its simulations | Each legal action's visit share (section 4.5). | The *policy target*: the action probabilities the network should give. |
| 4. How the game ended | The three alliances' final scores, written into every training sample of the game when it ends. | The *value target*: the values the network should predict, the final scores divided by 100. |

**Decision 612, as a training sample.** The game of decision 612 was played for
this example and kept every decision
([record](../archive/records/training_sample_2026_11_05.md)); this is its training
sample:

![One real training sample, from game round 5 of a self-play game: the Comintern chooses the CCP's Combat Movement. 1, what the network read: 840 non-zero zone feature values from all 37 zones, 131 global feature values, 80 action feature values for the five legal actions, and each action's zones, 12 KB in all; in Hopeh, for example, possessor:kmt = 1 and project:kmt:major_shipyard = 1. 2, who chose: the Comintern, for the CCP. 3, how the search split its 64 simulations, stored as visit shares: the mountain infantry in Shensi attacking Hopeh 36 visits, visit share 0.56, the network's own probability 0.10, the action played; attacking Suiyuan 2, 0.03, 0.10; attacking Szechwan 5, 0.08, 0.09; attacking Tsinghai 9, 0.14, 0.18; ending Combat Movement 12, 0.19, 0.53. 4, how the game ended, stored as the value target: Axis +49.0, the network predicted +25.1; Allies −63.8, predicted −42.4; Comintern −106.2, predicted −102.4.](figures/training_sample.svg)

Part 1 is the input of section 5, 12 KB in all. Part 3 is the search of
[section 4.6](#46-a-real-search-decision-612): its visit shares differ most from
the network's probabilities for the attack on Hopeh and for ending Combat
Movement, both because the search found the attack better than the rest. Part 4
is the game's end: Axis +49.0, Allies −63.8 and Comintern −106.2, which every
training sample of the game stores. The record counts 191 non-zero global feature
values, not 131: when it was made, 60 more said things true of every state,
features since removed. Twelve said that a nation's income had been worked out,
three that Japan, the KMT and the CCP keep a treasury, and 45 stated a fact that
never changes, such as `power_status:japan:major`, or a nation's player, which
repeats its alliance.

### 7.3 Why these targets

**The visit shares.** The network answers in one look. The search also asks it
about every state its simulations reach, and returns most often to the
actions whose continuations score best for the alliance choosing (section 4). At
decision 612, the one look did not see that the attack would take Hopeh; the
simulations that played through the battle did. Where the search finds a
difference, its split is therefore a better judgment than the network's first
guess. Training moves the network's probabilities toward the split, so the
network's next first guesses come closer to what a search would conclude, and
the searches after the next network update start from them.

**The final scores** are what really happened after the decision, so they teach
the network to predict how a state will end.

**In a run's first training iteration** the visit shares carry little. A fresh
network gives every state the same values ([section 6.9](#69-the-whole-network)),
so a search in the first training iteration splits its simulations by the
network's arbitrary first guesses, the exploration noise and the rare game ends
it reaches; only the final scores carry information. From the second training
iteration on, the values differ between states.

## 8. Training the network

Training changes a network's parameters so that, on the saved training samples,
its action probabilities come closer to the visit shares and its values closer
to the final scores. This section builds that from its parts: a number that
measures how far off the network is, the *loss*; the direction that lowers it,
the *gradient*; the rule that changes the parameters once, an *Adam step*; and
the schedule of those changes, the *training steps* of a *network update*.

### 8.1 The loss

The loss has two parts, the value loss and the policy loss, and is computed on
one training sample at a time. A training sample (section 7.2) holds one
decision's input, the final scores of the game the decision came from, and the
visit shares of the search at that decision. The symbols, with decision 612's
training sample as the example:

- $k$ numbers the three alliances: $k = 1$ is the Axis, $k = 2$ the Allies and
  $k = 3$ the Comintern.
- $v_k$ is the network's value for alliance $k$ at the sample's decision: its
  estimate of alliance $k$'s final score, in hundreds of points
  ([section 6.7](#67-the-values)). At decision 612 the Comintern's value is
  $v_3 = -1.024$.
- $s_k$ is the final score that alliance $k$ had at the end of the sample's
  game, divided by 100 to be in hundreds of points too: the *value target*.
  Decision 612's game ended with the Comintern at −106.2, so $s_3 = -1.062$.
- $m$ numbers the legal actions of the sample's decision. At decision 612,
  $m = 1$ to 4 are the attacks on Hopeh, Suiyuan, Szechwan and Tsinghai, and
  $m = 5$ is ending Combat Movement.
- $\pi_m$ is the visit share of legal action $m$: the number of the search's
  simulations at that decision that tried action $m$ at the root, divided by
  the number of simulations
  ([section 4.5](#45-after-the-simulations-visit-shares-and-the-move-played)). The
  visit shares of a decision add up to 1.
- $p_m$ is the network's probability for legal action $m$ at that decision
  ([section 6.8](#68-the-action-probabilities)). The probabilities of a decision
  add up to 1 too.

With these symbols:

- **the value loss** is the average, over the three alliances, of the squared
  difference between the network's value and the value target:

$$
L_{\text{value}} = \frac{1}{3} \sum_{k=1}^{3} \left( v_k - s_k \right)^2
$$

- **the policy loss** is the *cross-entropy* of the network's probabilities
  against the visit shares: each legal action's visit share times minus the
  natural logarithm of the network's probability for that action, added up
  over the legal actions:

$$
L_{\text{policy}} = -\sum_{m} \pi_m \ln p_m
$$

The policy loss is small when the network gives high probabilities to the
actions the search tried most, and large when the network gives a low
probability to an action the search tried often, since $-\ln p_m$ grows without
bound as $p_m$ falls toward 0.

On decision 612's training sample, for the Comintern's network:

| Alliance | Value $v_k$ | Target $s_k$ | Error | Squared |
| --- | ---: | ---: | ---: | ---: |
| Axis | 0.251 | 0.490 | −0.239 | 0.057 |
| Allies | −0.424 | −0.638 | 0.214 | 0.046 |
| Comintern | −1.024 | −1.062 | 0.038 | 0.001 |
| **Value loss, the average** | | | | **0.035** |

A hundred times the square root of a value loss is the typical size of the
network's miss, in points of final score: here about 19 points, the root mean
square of the three misses of 23.9, 21.4 and 3.8 points.

| Action | Visit share $\pi_m$ | Probability $p_m$ | Visit share × (−ln probability) |
| --- | ---: | ---: | ---: |
| Shensi → Hopeh | 0.5625 | 0.102 | 1.282 |
| Shensi → Suiyuan | 0.0313 | 0.096 | 0.073 |
| Shensi → Szechwan | 0.0781 | 0.086 | 0.192 |
| Shensi → Tsinghai | 0.1406 | 0.185 | 0.238 |
| End Combat Movement | 0.1875 | 0.531 | 0.119 |
| **Policy loss, the sum** | | | **1.903** |

The cross-entropy is lowest when the probabilities equal the visit shares,
$p_m = \pi_m$ for every legal action $m$. Its value then is the *entropy* of the
visit shares,

$$
\text{entropy of the visit shares} = -\sum_{m} \pi_m \ln \pi_m
$$

which is 1.221 at decision 612. The gap between the policy loss and that lowest
value, 1.903 − 1.221, which is 0.682, is the *Kullback–Leibler divergence* (KL
divergence) of the probabilities from the visit shares: the part of the policy
loss that training can remove on this training sample. Most of the policy loss,
1.282 of 1.903, comes from the attack on Hopeh, to which the search gave a visit
share of 0.56 and the network a probability of 0.10.

In a training step the two losses are averaged over the training samples of the
training step's minibatch: the value loss over all of them, and the policy loss
over all of them too, since the network serves all three alliances; with a
network for each alliance, a network's policy loss is averaged over those where
its own alliance chose (section 8.4). The training step lowers their sum.
In the training run of 19 to 21 November the value loss on the minibatches was about
0.005 to 0.02 and the policy loss about 2.1
([record](../archive/records/replay_buffer_fit_2026_11_20.md)), so the value
loss was under 1% of the sum. Weighting it 10, 50 or 200 times as much did not
help: trained on 1,324 of the games the same training run saved, a network predicted 330
others no better at any of those weights than at 1, and fit its training games
faster ([record](../archive/records/value_loss_weights_2026_11_21.md)). So the
two losses count equally (Q-015, [answered](../questions.md#answered)).

### 8.2 The gradient

A training step nudges each of the network's 3.28 million parameters the way that
lowers the loss. For that, training first works out every parameter's *gradient*
(`loss.backward()`): how fast the loss on the training step's minibatch would
change if that one number were raised a little. A positive gradient means that
raising the number would raise the loss, so it should go down; a negative one,
that it should go up. The larger the gradient, the more the loss responds to that
number.

**An example.** The value head's last layer adds a learned bias to every
Comintern value the network predicts. In the first training step of the
5 November network update, the fresh network predicted the Comintern's final
scores 109 points too high on average on that training step's minibatch, so
raising that bias would have raised the loss further: its gradient was positive,
0.728, and the training step lowered it
([record](../archive/records/adam_steps_2026_11_09.md)).

### 8.3 Adam

The plainest rule, gradient descent, moves every parameter against its
gradient by a fixed multiple of it, the *learning rate*. Its changes then follow
the gradients' sizes, which differ enormously: in the first training step of the
5 November network update, the Comintern network's nonzero gradients ranged from
$4 \times 10^{-17}$ to 171. And a gradient from 32 random training samples is
noisy: it points a little differently in every training step. Training uses Adam
instead (`torch.optim.Adam` in `CampaignLearner._optimizer`), a standard
optimizer built for both problems (Kingma and Ba, *Adam: A Method for Stochastic
Optimization*, 2015). For every parameter it keeps two running averages, both
starting at zero:

- $\bar g$, the average of the parameter's recent gradients: each Adam step keeps
  90% of it and adds 10% of the new gradient $g$, so it mostly reflects the last
  ten or so training steps;
- $\overline{g^2}$, the average of its recent squared gradients: each Adam step
  keeps 99.9% of it and adds 0.1% of the new gradient squared, so its square
  root is the gradient's typical size over roughly the last thousand training
  steps.

At Adam step number $t$, counted over the whole run, Adam changes the parameter
by $\Delta$:

$$
\Delta = -\eta \times \frac{\hat g}{\sqrt{\widehat{g^2}} + \epsilon},
\qquad
\hat g = \frac{\bar g}{1 - 0.9^{t}},
\qquad
\widehat{g^2} = \frac{\overline{g^2}}{1 - 0.999^{t}}
$$

where $\eta$ is the learning rate, 0.001, and $\hat g$ and $\widehat{g^2}$ are
the two averages corrected for having started at zero: without the divisions by
$1 - 0.9^{t}$ and $1 - 0.999^{t}$ they would be too small in the first Adam
steps. $\epsilon = 10^{-8}$ only keeps the division safe. Apart from the
learning rate, these are PyTorch's defaults.

The fraction cancels the gradient's size and keeps how steadily it points one
way. A parameter whose gradients keep their sign moves about 0.001 per Adam step,
whether they are large or small; one whose gradients keep changing sign has a
small average beside its typical size and moves much less. In the very first
Adam step the corrected averages are the gradient and its size, so every
parameter moves by exactly the learning rate, unless its gradient is so small
that $\epsilon$ counts. **An Adam step**, the optimizer step, is this rule applied
once to every parameter of one network, by `optimizer.step()`. The network has
its own Adam, whose averages carry over from one network update to the next and
are saved in checkpoints, the full saves from which a run can resume; with a
network for each alliance, each of the three networks has its own.

**A real network update, run again**
([record](../archive/records/adam_steps_2026_11_09.md)). Re-running the
5 November network update from that run's fresh networks and its 1,611 training
samples gave exactly the networks that network update had produced. In the first
Adam step, 211,741 of the Comintern network's 221,675 parameters with a nonzero
gradient moved by 0.001, to within 0.00001; the rest had gradients below about
$10^{-6}$, where $\epsilon$ shrinks the change. The bias of section 8.2 shows how
the Adam steps change after that:

| Adam step $t$ | Gradient $g$ | Average gradient, corrected ($\hat g$) | Typical size, corrected ($\sqrt{\widehat{g^2}}$) | Change $\Delta$ |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 0.728 | 0.728 | 0.728 | −0.001000 |
| 2 | 0.322 | 0.514 | 0.563 | −0.000914 |
| 3 | 0.099 | 0.361 | 0.463 | −0.000780 |
| 4 | −0.004 | 0.255 | 0.401 | −0.000635 |
| 5 | −0.066 | 0.176 | 0.360 | −0.000490 |
| 10 | 0.027 | 0.046 | 0.257 | −0.000178 |
| 50 | −0.00006 | 0.003 | 0.115 | −0.000026 |
| 700 | −0.016 | −0.0013 | 0.030 | +0.000044 |

From Adam step 4 on, the gradients pointed now one way, now the other (356 of the
700 were negative), so their average shrank, while the typical size still
remembered the large first gradients: at Adam step 700 the first gradient still
made up 60% of the average squared gradient. The changes shrank accordingly. The
average still leaned the first way, so the bias kept falling until Adam step 39;
over all 700 Adam steps it moved by 0.78 points of predicted final score. The
network's other parameters did most of the correcting: in the first Adam step
each of them with a gradient also moved by 0.001, the way that lowered the loss.
The network's value loss was 0.62 on the first training step's minibatch and
0.0065 on the fourth training step's, after three Adam steps: an error of about
79 points per value, then 8 (root mean square). These are training samples it is
trained on, so this measures fit, not foresight.

### 8.4 One training step, and one network update

**Where training samples wait: the replay buffer.** Think of the *replay
buffer* as a fixed-size study deck of flash cards held in memory by the main
training process (`self.replay` in `CampaignLearner`,
`studies/campaign/learning.py`). Each card is one kept decision (section 7.2):
the board state as numbers, which alliance was choosing, the search's visit
shares (the policy target), and the game's final scores for all three alliances
(the value target).

1. **Made during play, labeled at game end.** While a game process plays a game
   (`play_episode` in `studies/campaign/learning.py`), each decision flips a
   random coin (`--sample-fraction`, e.g. 25% in the 256×16 run). Every kept
   decision waits in a temporary `pending` list because the game's final scores
   are not known yet. The moment the game reaches its end, every card in
   `pending` is stamped with the game's true final scores.
2. **First in, first out (FIFO).** The finished game hands its stamped cards to
   the main training process, which appends them to the back of `self.replay`
   (`CampaignLearner.accept_episode`, `studies/campaign/learning.py`; in
   alternating training iterations, `finish_batch` appends the whole batch at
   once). Whenever the list grows past its maximum length (`--replay-capacity`),
   the oldest cards at the front are dropped immediately
   (`self.replay[-replay_capacity:]`).
3. **Why keep a deck instead of training on each finished game immediately?**
   Decisions from one game are tightly correlated—consecutive positions look
   nearly identical and all share the exact same final scores. Training directly
   on just the latest few games pushes the network to memorize those few games
   and forget earlier ones. Shuffling random minibatches from a deck spanning
   hundreds of past games breaks that correlation and keeps older patterns alive
   while newer games arrive.

A replay buffer's capacity is set in *training samples*, not games: how many
games stay in the deck is `replay_capacity` divided by the average number of
kept decisions per game. On 5 November, with `--replay-capacity 8000` and 5% of
decisions kept, one training iteration of 32 games kept 1,611 training samples
from 33,062 decisions, so a full buffer held about five training iterations
([record](../archive/records/training_sample_2026_11_05.md#the-update-after-the-batch)).
In the 256×16 training run (`3-four-games`), with `--replay-capacity 100000`
and `--sample-fraction 0.25`, each game keeps about 322 to 372 decisions on
average, so the full deck holds only about **270 to 310 recent games** (about
14 to 15 network updates, roughly four hours of play).

**A network update** follows each training iteration's games. It runs in the main
training process, on the CPU: beside the games, which go on, in self-play that
never stops, as in the Mac profile (section 9.1); while the game processes wait,
in alternating training iterations. It is many *training steps* one after
another, 700 in the 5 November run and 525 today. Each training step does four
things (`CampaignLearner.update` in `studies/campaign/learning.py`):

1. **Draw a minibatch.** It picks 32 different training samples at random from
   the whole replay buffer, the training step's *minibatch*, so one training step
   mixes decisions of many games and of all three alliances. Nothing is played: a
   training step only reads stored decisions.
2. **Read.** The network reads the 32 decisions at once. For every decision it
   gives its three values and its action probabilities, those of the alliance
   that was choosing there, which its input names.
3. **Compare.** It computes its losses (section 8.1), averaged over the 32
   training samples. On 5 November a minibatch held 16 of the Axis's decisions on
   average, and 8 each of the Allies' and the Comintern's.
4. **Adam step.** The network takes one Adam step (section 8.3) to lower the sum
   of its two losses.

The next training step draws a new minibatch of 32. After the last, every game
takes up the new network at once (section 9.1). After every 24th network update
the network is also saved to a file, a *model export* (`--model-export-every`
sets another number), as it is at the start of a run and whenever the run
stops, so a run's last export is the network it ended with.
The network after one network update is *generation* 1, after two network
updates generation 2, and so on; a fresh network is generation 0. Playing takes
minutes and the training steps under a minute: on 5 November the 32 games took
851 seconds and the 700 training steps 49, on 15 November a training iteration
of the 24 games the Mac profile then played took 499 seconds, also 64×2, and on
17 November a
network update's 525 training steps took 13.7 seconds beside the games
([record](../archive/records/one_network_comparison_2026_11_17.md#speed)).

![Where a training step's minibatch of 32 training samples comes from. 1: self-play plays 20 games at a time, in 5 game processes of 4 games each, and a game that ends is replaced at once; at each decision a random draw keeps it as a training sample with chance 5%, and when a game ends its final scores are added to its training samples; on 5 November 32 games kept 1,611 training samples from 33,062 decisions. 2: when a game ends, its training samples join the replay buffer in the main training process, the latest 8,000 training samples, about five network updates' worth of games, drawn as five bars from the oldest games, whose training samples leave first, to the newest; purple dots spread over all five bars mark one training step's minibatch of 32, drawn at random. 3: one training step, 525 per network update, each with a new minibatch: draw 32 different training samples at random from the whole replay buffer; the network reads all 32 at once; it compares its values with the final scores and its action probabilities with the visit shares, on all 32; its input names who chose each; the network takes one Adam step. 4: after the last training step every game takes up the new network at once. On 17 November, with a 64×2 network on the CPU and 24 games in play, 24 games finished about every 5 minutes, and a network update's 525 training steps took about 14 seconds beside the games, which went on.](figures/training_update.svg)

**One network for all three alliances.** The network's input tells it which
alliance is choosing, in the global feature `deciding_player`
(`src/zone_encoding.cpp`), and the inference server evaluates every state with
it, a chance state once, in one forward pass of one network (section 9.2). The
owner chose one network on 18 November
([Q-010](../questions.md#answered)), from matched runs of the Mac profile on
17 November, 3.7 hours of training each
([record](../archive/records/one_network_comparison_2026_11_17.md)):

- **It is faster.** One network played 21.6% more decisions an hour than a
  network for each alliance. The inference server sets the pace of self-play on
  the Mac (section 9.2), and with one network the inference server's forward
  pass took 20% less time per network evaluation, and a network update 61%
  less. On the Mac's GPU
  the same states through one network took 15% to 38% less time (section 9.3).
- **It learned the values as well.** On each game before training on it, the
  one network's value head explained 15.4% of the variance of those games' final
  scores, and the three networks' value heads 13.1% of theirs (section 10); the
  two runs' held-out evaluation games scored alike.
- **A search compares one network's values.** With a network for each alliance a
  search compares values that different networks gave. On 9 November, with
  networks after one network update, their values for one alliance differed by
  2.5 to 17 points at the same state (section 4.7), while the best and worst
  actions' average results in a search lay a median 1.45 points apart, and in one
  game 9.3% of the simulations stopped at states rated by another alliance's
  network than the choosing one's
  ([record](../archive/records/depth_limit_2026_11_09.md#positions-rated-by-another-alliances-network)).
- **Its action probabilities fit its searches less well:** the one network's
  KL divergence from its searches' visit shares was 0.273, against 0.252 for the
  three networks, most of the gap at Axis decisions; the gap's cause is open
  ([known gaps](#known-gaps)).

**A network for each alliance.** `--networks three` keeps three networks
instead, the setting before 18 November. In a training step each of them reads
the minibatch, gives its values for all 32 decisions and its action
probabilities for those where its own alliance chose, and takes its own Adam
step. The inference server evaluates each state with the deciding alliance's
network and a chance state with all three, averaging their values
(section 9.2).

In the training command the minibatch size, 32, is `--batch-size` and the number
of training steps per network update is `--epochs`. The second name misleads: a
training step does not go through the whole replay buffer, as an epoch would.

### 8.5 Which numbers a training step moves

Every training sample passes through the linear layers, so nearly all of their
parameters change in every training step. An embedding is different: like any
weight whose input is 0, its gradient is zero unless its feature has a non-zero
value in one of the minibatch's training samples, because the embedding of a
feature with value 0 was never added in. So a training step changes the
embeddings of the features those training samples have, and Adam's average
gradient $\bar g$, which loses a tenth each Adam step without a new gradient,
keeps moving a recently used embedding for a few dozen training steps more. An
embedding whose feature has never had a non-zero value in a trained training
sample stays at zero. Checked with a test loss on two real decisions: the first
training step gave a gradient to exactly the 150 embeddings its decision uses
and changed only those; the second training step also moved the 59 embeddings
that only the first decision used.

**After the first network update of the 5 November run:**

| Embedding table | Embeddings moved, Axis network | Allies | Comintern | Embeddings in the embedding table |
| --- | ---: | ---: | ---: | ---: |
| Zone embedding table | 1,840 | 1,840 | 1,840 | 35,342 |
| Global embedding table | 670 | 670 | 670 | 2,779 |
| Action embedding table | 948 | 430 | 242 | 11,046 |

The embedding tables of that run had 12,880 more embeddings than today's. Of the
embeddings removed since, only 76 had moved, all of them global and among the
670: twelve said that a nation's income had been worked out and three that Japan,
the KMT or the CCP keeps a treasury, removed on 14 November 2026; 33 stated a
fact that never changes, such as `power_status:japan:major`, and 26 a nation's
player, a copy of its alliance, removed on 18 November 2026; and two said that
Mongolia and the CCP were at war, each way round, removed on 19 November 2026.
Those two had values in that run's games because the engine then let Mongolia's
attack on land that was Chinese at the start put it at war with the CCP of its
own alliance, which, as the game's developers answered, it does not
([RCL-022](../../game_content/rules/clarifications.md#rcl-022-an-attack-on-land-that-was-chinese-at-the-start)). No other removed embedding had moved, in any of the three
networks: each feature asked about something that cannot happen
([list](network_input.md#8-features-removed-as-impossible)).

That run kept a network for each alliance. Its three networks moved the same
zone and global embeddings, because every network learns values from every
training sample. Action embeddings feed only the action probabilities, which
each of those networks learned from its own alliance's decisions alone, so each
moved the embeddings of the action features its own decisions used. One network,
the setting since 18 November, learns its action probabilities from every
decision, so it moves the action embeddings of all three alliances' decisions.

**Features that always have non-zero values together get identical embeddings.**
Of the Comintern network's 1,840 moved zone embeddings, only 1,480 were different
from one another. Two features with the same values in every training sample get
the same gradient in every training step and stay identical, such as
`units:ccp:mountain_infantry` and `unit_stat:comintern:mountain_infantry:count` in
section 6.3. The network cannot tell them apart until some training sample has
one without the other.

### 8.6 Why small random minibatches

One training sample's gradient points the way that one decision would move the
parameters. The average over a minibatch of 32 different decisions comes nearer
to the way the game's decisions in general would: the random error of an average
of $b$ independent training samples shrinks like $1/\sqrt{b}$. And one training
step on 32 decisions costs far less than 32 training steps on one: in a separate
timing on a busy machine it took 78 ms, and a training step on a single training
sample 21 ms (the network update's own training steps took 70 ms each)
([record](../archive/records/training_sample_2026_11_05.md#the-update-after-the-batch)).
Averaging all 8,000 in every training step would read 250 times as many
decisions per training step but shrink that error only about 16 times,
$\sqrt{250}$. So for the same time, many cheap training steps with a little noise
make more progress than a few exact ones; that is the usual reasoning behind
small minibatches, not something measured here. Drawing at random keeps a
minibatch from being 32 neighbouring states of one game, which would push the
network 32 times in nearly the same direction; keeping only 5% of decisions
serves the same purpose. Both choices are standard. DQN, which learned Atari
games, took minibatches of 32 experiences drawn at random from a replay memory;
AlphaGo trained its value network on one state from each self-play game;
AlphaGo Zero took minibatches of 2,048 states drawn at random from its latest
500,000 games (Sutton and Barto, *Reinforcement Learning: An Introduction*, 2nd
edition, sections 16.5, 16.6.1 and 16.6.2). Whether minibatches of 32 and these
numbers of training steps suit this game has not been tested.

### 8.7 How often a training sample is drawn

During each network update (`CampaignLearner.update` in
`studies/campaign/learning.py`), each training step draws a fresh random
minibatch without replacement from the whole replay buffer
(`self.replay_random.sample(self.replay, min(batch_size, len(self.replay)))`).
Once the buffer is full, a sample's expected lifetime in network updates is
`replay_capacity / new_samples_per_update`, while its chance of being picked in
one network update is `(training_steps × minibatch_size) / replay_capacity`.
Multiplying the two cancels `replay_capacity`:

$$
\text{draws per training sample} \approx \underbrace{\frac{\text{training steps} \times \text{minibatch size}}{\text{replay capacity}}}_{\text{per network update}} \times \underbrace{\frac{\text{replay capacity}}{\text{new samples per network update}}}_{\text{network updates in the buffer}} = \frac{\text{training steps} \times \text{minibatch size}}{\text{new samples per network update}}
$$

So once the replay buffer holds at least one network update's worth of new
samples, **buffer capacity does not control how many times a sample is trained
on—it controls how far back in time the training deck reaches** (and how many
distinct games are mixed into every minibatch):

| Setting | Kept share | Replay capacity | Games per update | New samples per update | Games held in full buffer | Network updates held | Draws per sample |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 5 November run | 5% | 8,000 | 32 | ~1,611 | ~160 | ~5 | ~14 |
| 19–21 Nov run (part 4, Q-013) | 1% | 25,000 | 252 | ~3,700 | ~1,700 | ~7 | ~4.6 |
| 256×16 run (`3-four-games`) | 25% | 100,000 | 20 | ~6,440–7,450 | ~270–310 | ~14–15 | ~1.4–1.6 |

- **Too short a window causes forgetting and overfitting.** In the first three
  parts of the 19 to 21 November run, 252 games at 5% kept ~18,300 samples per
  update—more than twice the 8,000-sample buffer—so over half the samples left
  before ever being drawn, and all 16,800 draws fell on only the latest ~110
  games, which the network fit 3.3 times better by value loss than the next games
  ([record](../archive/records/replay_buffer_fit_2026_11_20.md)). Switching to
  1% kept and 25,000 samples (Q-013, [answered](../questions.md#answered))
  stretched the buffer to ~1,700 games and lowered that buffer-to-fresh gap from
  3.3× to 1.3×
  ([record](../archive/records/long_run_progress_2026_11_21.md)). In the 256×16
  run (`3-four-games`), keeping 25% of decisions puts ~322–372 correlated cards
  from each game into a 100,000-sample buffer, so only ~270–310 games (~14–15
  updates) fit at once; whenever self-play Japan stops invading China for a
  couple of dozen updates, China-invasion games are flushed out completely
  ([update-230 record](../archive/records/training_256x16_update_230_2026_11_28.md)).
- **Too long a window feeds stale targets.** Cards from hundreds of updates ago
  carry search visit shares and game outcomes generated by a much weaker past
  network, so an overly old buffer slows down adapting to stronger play.
- **Two levers widen the game window, with different costs.** Each training
  sample takes about 16 KB as saved, 133 MB for 8,000 on 18 November
  ([record](../archive/records/memory_in_training_2026_11_18.md)) and 2.3 GB
  for 150,000 on 5 December
  ([record](../archive/records/replay_memory_2026_12_05.md)), and about 24 KB
  in memory, 3.6 GB for 150,000 on 6 December
  ([record](../archive/records/run_memory_2026_12_06.md)).
  Checkpoints (`studies/campaign/run.py`, `_save` and `load_checkpoint`) store
  the replay buffer as streamed 2,000-sample chunks in an uncompressed ZIP64
  container with flat-bytes `CampaignZoneInput` payloads
  (`src/python_bindings.cpp`), so saving and resuming do not buffer the whole
  replay buffer twice in memory or fragment the allocator heap.
  Raising `--replay-capacity` (for example to 150,000 samples) widens
  the window directly at the cost of RAM; lowering `--sample-fraction` (for
  example from 0.25 to 0.12) keeps fewer correlated cards from each game so the
  *same* byte budget holds more games—and also requires fewer
  800-simulation full searches per game—at the cost of keeping fewer training
  samples per game.
- **Early updates while the buffer fills.** Until `replay_capacity` is reached,
  the earliest samples share all draws and are trained on more often (on 5
  November, the first 1,611 samples shared all 22,400 draws—14 each in the very
  first update). Longer games keep more samples per update and are drawn fewer
  times each (8 times on 31 October,
  [record](../archive/records/training_sample_2026_11_05.md#draws-per-kept-sample-in-recorded-runs)).

A game's training samples all share its final scores, so a network can fit a few
games by recognizing which game a position came from rather than how positions
lead to final scores. AlphaGo's value network was trained on 30 million
positions, each from a different self-play game, to avoid overfitting to
within-game correlations (Sutton and Barto, *Reinforcement Learning: An
Introduction*, 2nd edition, section 16.6.1, page 446).

## 9. The whole loop, and running it

### 9.1 The training loop

With all the bricks in place, training runs self-play and network updates side
by side, in a loop of four steps:

1. **Self-play, game after game** (section 7.1). At every decision, the alliance
   to act runs a search (section 4), guided by the network (sections 3, 5
   and 6), and picks an action. A game thread that finishes a game starts the
   next at once.
2. **Keep some decisions as training samples** (section 7.2): what the network
   read, how the search split its simulations and, added when the game ends, the
   final scores. A finished game's training samples join the replay buffer at
   once.
3. **Train the network** in a network update after every N games that end, N
   being the number of games in play at once (`--parallel-envs`): 20 in the Mac
   profile, 25 in the training run at 256×16 of 25 November. A network update is
   a fixed number of training steps (`--epochs`) on the replay buffer's training
   samples (section 8), so that the network's action probabilities come closer to
   the search's visit shares and its values closer to the final scores. It runs
   beside self-play, which goes on with the network it has.
4. **Take up the new network.** When the network update is done, the inference
   server answers every game with the new network from its next inference batch
   on, and the run saves it.

![The training loop of self-play that never stops. 1: self-play plays game after game with the newest network; at every decision the alliance to act searches, asking the network many times, and a random 5% of decisions are kept as training samples. When a game ends, its final scores are added to its training samples. 2: the training samples join a replay buffer of recent training samples; a training sample records what the network read, how many simulations began with each action and, once the game ends, the final scores. 3: after every 20 finished games, as many as are in play, a network update's training steps train the network, one for all three alliances, beside self-play: its action probabilities shift toward the search's visit shares and its predicted final scores toward the real ones. 4: when the network update is done, every game takes up the new network at once.](figures/training_loop.svg)

A *training iteration* is one turn of this loop: N games that ended and the
network update that trains on them. A game may so be played by more than one
version of the network. Each training sample records the version that answered
its search's last evaluation, and each game the decisions at which its version
changed (`network_versions` in `play_episode`, `studies/campaign/learning.py`).

**What never stops, and what changes in steps.** It is the games that never
stop: they never wait for the network, and they go on while a network update
trains. The network itself changes in steps. Between two network updates it
stays the same, and a network update trains it only once N more games have
ended, for a fixed number of training steps, so that each game played brings
the same amount of training. When a run starts or resumes, its N games all
begin together, so its first network update waits until N of them have ended,
about the time one game takes. In the training run at 256×16 of 25 November,
whose games then took about 2,000 decisions, the first network update after the
restart at 11:26 came at 11:47. From then on the games end at different times,
and a network update came after every 25 more, about every 25 minutes, and
took about half a minute of its 50 training steps
([list of runs](../archive/runs.md), `training-256x16-2026-11-25`). AlphaZero's
self-play did not wait either, but its network was trained all the time, on 16
TPUs of its own, while 5,000 others played with the latest parameters
([preprint](https://storage.googleapis.com/deepmind-media/DeepMind.com/Blog/alphazero-shedding-new-light-on-chess-shogi-and-go/alphazero_preprint.pdf),
pages 3 and 4). Here training shares the Mac with self-play: the network update
runs on a thread of the inference server's process, on the inference server's
device, the CPU or the GPU (`self_play_never_stops` in
`studies/campaign/run.py`, run with `--continuous`; section 9.2).

Training can also alternate between playing and learning, as the Windows profile
does, whose inference server runs on the GPU. A training iteration's games, 24
in the Windows profile, then start together with the network held fixed, and
the network update runs
when the last of them has ended, so self-play stands still while the last games
finish and while the network updates (section 9.2).

The idea comes from AlphaZero. The search chooses better than the bare network,
the network learns to imitate the search and to predict outcomes, and a better
network makes the next searches better. Whether that works for this game on this
hardware is unproven: no training run has yet shown robust playing strength.

### 9.2 Running training on the Mac

**Layout.** The Mac profile (`studies/campaign/profiles/mac.json`) runs 5 game
processes of 4 games each. One *inference server*, the main training process,
runs the network for all their states together, on the CPU: for this small
network the GPU's cost per forward pass outweighs its speed. In self-play that
never stops, the same process runs the network updates, on a thread of their own
(section 9.1). Training stays within the owner's allowance of 8 of the Mac's
10 performance cores and 20 GB of its 36 GB of memory: "like 8 cores and 16gbs
of memory" in the owner's words of 21 November 2026, and 20 GB since 25
November, its memory counted by the processes' physical footprints, as Activity
Monitor counts it.
`tools/supervise_campaign_training.py` handles the time budget, restarts and
memory stops. It counts one core for each game process, one for the inference
server, one for the network updates in self-play that never stops and one for
itself, which leaves five game processes, but a game process keeps 1.2 to 1.5
cores busy, because its game threads can compute at once (below). So layouts are
chosen by the load they put on the Mac, which the supervisor measures while a
run plays: the median of the cores used in the last ten one-minute windows, in
its status file. A median a little over the 8 cores is fine, as long as it stays
below 9, in the owner's words of 25 November 2026, and the supervisor warns,
never stops, when it reaches 9
([long unattended runs](../../studies/campaign/README.md#long-unattended-runs)).
On 15 November, under the allowance of 9
cores then, 6 processes kept about 9 cores busy, and 7, which also fit the count
then, about 10 ([record](../archive/records/nine_core_layouts_2026_11_15.md));
after the engine work of 16 November the 6 kept only about 7 busy, because the
inference server set the pace
([record](../archive/records/engine_speed_in_training_2026_11_16.md)). The
profile has run 5 since 25 November 2026, when the supervisor's count came down
to the 8 cores.
How to start, stop and resume a training run is in the
[campaign learning guide](../../studies/campaign/README.md).

**When the program changes.** A training run resumes from its checkpoint only
with the program it started with: the checkpoint records a digest of every
source file of the engine and of the campaign learner (`source_hashes` in
`studies/campaign/run.py`), and `--resume` refuses a checkpoint whose digest
differs from the current sources'. A
change to the engine's rules therefore ends a run, and the next run starts with
a new replay buffer and new Adam averages. It does not have to start from new
networks: `--initial-models` copies the learned numbers of an earlier run's
networks and nothing else (`load_initial_weights` in
`studies/campaign/model_export.py`), provided the networks have the same size
and the input the same layout (section 5.5), since each learned row of the input
belongs to one feature. What those networks learned stays valid where the game
is unchanged; a rule that changes only rare positions leaves most of it, and
further training adjusts the rest. The training run of 19 to 21 November 2026 went
on in five parts this way, each after the first starting from the previous part's
newest networks ([record](../archive/records/long_run_progress_2026_11_21.md)).

**The inference server.** Game threads do not run the network themselves; the
inference server (section 4.2), which the tools and the dated records name the
*coordinator*, does it for all of them (`SharedEvaluatorServer` in
`studies/campaign/shared_evaluator.py`), because a forward pass over the states
of many games costs far less per state than a forward pass for each (below,
under how the states enter). When a game thread's search needs a network
evaluation (section 4.2), the thread writes the state's input, a few arrays of whole
numbers, into its own block of *shared memory*, memory that its game process and
the inference server can both read. Then it sends a short note of where those
arrays lie, its *inference request*, through its own *pipe*, a channel the
operating system keeps between two processes, and waits.

The inference server works in *inference batches*. Each time it is free, it takes
every inference request waiting at that moment as one inference batch: it reads
their notes, collates their states, evaluates them all in one forward pass of the
network, and sends each state's priors and values back through
the pipe its inference request came by, as lists of numbers. The number of states
in an inference batch is its *inference batch size*. *Collating* the inference
batch joins the arrays of all its states end to end, one array of each kind for
the whole forward pass, and shifts each state's indices to point into the joined
arrays (`pack_zone_arrays` in `studies/campaign/features.py`). The states keep
the order in which their inference requests were taken, and a chance state
appears once. If decision 612 came seventh in an inference batch of 8 states,
after three of the Axis and three of the Allies, its 37 zone vectors would be
numbers 222 to 258 of the forward pass's 296 zone vectors, counting from 0, and
every index in its arrays that names one of its zones would grow by 222 (figure
below). With a network for each alliance (`--networks three`) the forward pass
puts each network's states together, the Axis's first, then the Allies' and the
Comintern's; each network's linear layers read only its own alliance's states,
so every output is that network's own, up to floating-point rounding; and a
chance state, which all three networks rate, appears once for each
(`NetworkStack` in `studies/campaign/neural.py`). The forward pass gives every
legal action of every state the logarithm of its probability (section 6.8). The
inference server turns each state's logarithms into its priors on the CPU, one
state at a time, after copying them back from the GPU's memory when the forward
pass ran there (`collect` in `studies/campaign/shared_evaluator.py`).

An inference request holds one state, or, when the search gathers several
simulations before asking ([section 4.7](#47-more-detail-on-the-search)), the
states of all of them, their arrays one after another in the thread's shared
memory, and the reply carries each state's priors and values in the same order
(`InferenceClient::evaluateMany` in `include/game/inference_client.hpp`,
`read_positions` in `studies/campaign/shared_evaluator.py`). An inference batch
then holds every state of every request taken.

**Overlapped inference batches.** When the forward pass runs on the GPU, the
inference server does not wait for one inference batch to come back before it
collates the next. It collates an inference batch and hands its forward pass to
the GPU, with the copy of its outputs back to the CPU queued right behind it; it
then reads the previous inference batch's outputs, which the GPU finished
first, turns them into priors and sends their replies, while the GPU computes
the new one (`submit` and `finish` of `SharedEvaluatorServer`). So the CPU's
part of an inference batch, reading the requests, collating them, handing the
forward pass over and sending the replies, no longer stands between two of the
GPU's forward passes. While a network update trains beside self-play, the
inference server finishes each inference batch before it collates the next: on
PyTorch 2.14 a wait for all the GPU's work while the training thread hands it
work aborted the process (below, under self-play that never stops), and whether
the wait for one inference batch's outputs is safe then has not been checked. On
the CPU a forward pass computes as it is handed over, so there the inference
batches go one after another.

**What a forward pass looks like.** A *forward pass* runs the network over the
states of one inference batch, collated. Each state keeps its own vectors through
the whole network of section 6: its 37 zone vectors, its global vector and an
action vector for each of its legal actions. But the vectors of all the inference
batch's states lie in the same arrays: in an inference batch of 8 states, the
forward pass's zone vectors are one array of 8 × 37 = 296 vectors of 64 numbers
each. Every layer of section 6, the embedding layer, the message-passing layers,
the summary and the heads, works on such whole arrays, so on all the inference
batch's states at once. The figure shows the forward pass of an inference batch
of 8 states, three of the Axis, three of the Allies and two of the Comintern,
decision 612 among them; its PyTorch calls are those the record cited below
counted:

![The forward pass of an inference batch of 8 states with one network for all three alliances: 3 states of the Axis, 3 of the Allies and 2 of the Comintern, decision 612 among them. Part 1: each state brings 37 zone vectors, a global vector and an action vector for each of its legal actions; collated, the forward pass's zone vectors are one array of 296 vectors of 64 numbers, in the order of their inference requests: the Axis's zone vectors 0 to 110, the Allies' 111 to 221, the Comintern's 222 to 295, decision 612's 222 to 258. Part 2: the forward pass is a list of PyTorch calls, each one for all 8 states: the embedding layer, message-passing layer 1, message-passing layer 2, then the summary, the heads and the outputs. Message-passing layer 1 is 21 PyTorch calls: every zone's message 1, every border's message with its border's own term 4, each zone's average of the messages it receives 3, a zone's inputs side by side 3, the zone correction 3, adding it 1, the average zone beside the global vector 2, the global correction 3, adding it 1. Message-passing layer 2 is the same 21; the embedding layer, summary, heads and outputs are 96; 138 in all, for 1 state as for 8. A network for each alliance calls each network's linear layers on its own states, between a split and a join: 247 PyTorch calls for these 8. Part 3: one PyTorch call, the network's linear for every zone's message, multiplies all 296 zone vectors by its 64 × 64 message weights: 296 × 64 output numbers of 64 multiply-adds each, 1,212,416 multiply-adds or 2,424,832 FLOPs, an eighth of them for decision 612. One output number, the first of Shensi's message at decision 612 by the Comintern's network of 5 November, is −0.294 × w1 + 1.957 × w2 − 1.422 × w3 − 0.203 × w4 and so on to w64, plus a bias: 64 multiply-adds, each two FLOPs. A PyTorch call's time is its call overhead, the same for 1 state or 8, then its FLOPs, which grow with the states.](figures/inference_batch_forward_pass.svg)

**What a forward pass is made of: PyTorch calls.** A forward pass is a list of
PyTorch calls (section 6.3), each applying one function to whole arrays, for all
the inference batch's states at once. PyTorch's documentation names such a
function an *operator*. With one network, a message-passing layer (section 6.6)
is the 21 PyTorch calls below, however many states the inference batch holds and
whichever alliances choose at them. The forward pass keeps each state's zone
vectors together, an array of states by 37 zones by the width, and every state
has the same map, so its borders are fixed indices along the zones
(`_state_layers` in `studies/campaign/neural.py`). For decision 612's zones, as
for any state's:

| PyTorch calls | What they do |
| --- | --- |
| `linear` | every zone's message: the 37 zone vectors times the layer's message weights |
| `select`, `index_select`, `add`, `gelu` | each of the 160 directed borders takes its source zone's message, adds the border's own term, which `select` picks from the network's, and passes the sum through the GELU activation function |
| `new_zeros`, `index_add_`, `div` | each zone adds up the messages arriving at it and divides by their number |
| `unsqueeze`, `expand`, `cat` | each zone's vector, the messages it received and the global vector, side by side |
| `linear`, `gelu`, `layer_norm`, `add` | the zone correction, added to each zone's vector |
| `mean`, `cat` | the average zone vector beside the global vector |
| `linear`, `gelu`, `layer_norm`, `add` | the global correction, added to the global vector |

On a GPU `index_add_` adds the messages with atomic additions, which PyTorch's
compiler could not build there. The compiled zone and position layers (section
9.3) therefore average with a fixed matrix instead: 37 rows and 160 columns,
holding 1 divided by the zone's number of incoming borders where a border ends at
the zone, times the messages, one `matmul`. It does more arithmetic, 5,920
multiply-adds per state and number of the width against 160 additions, and in
forward passes as written it was 5% to 10% slower on the Mac's GPU, so those
keep the additions
([record](../archive/records/compiled_forward_2026_11_18.md)).

**What a PyTorch call computes: FLOPs.** A *floating-point operation*, or *FLOP*,
is one multiplication or one addition of two numbers. Each output number of a
linear layer is a sum of products, one for each input: the input times its
weight, added to the sum. A *multiply-add* like that is two FLOPs. The toy layer
of section 6.2, with 3 inputs and 2 outputs, does 6 multiply-adds, 12 FLOPs. In
the messages' `linear` PyTorch call at decision 612, the first number of Shensi's
message adds up Shensi's 64 numbers, −0.294, 1.957, −1.422, −0.203 and so on
(section 6.4), each times its weight: 64 multiply-adds. Shensi's whole message is
64 such numbers, 4,096 multiply-adds, and the PyTorch call does the same for all
37 zones: 151,552 multiply-adds, 303,104 FLOPs, for one state. Only the three
`linear` PyTorch calls of a message-passing layer do much arithmetic: at 64×2
about 614,000 multiply-adds for one state. Each other PyTorch call goes over at
most about ten thousand numbers for each state, adding, dividing or passing each
through the GELU activation function, or does no arithmetic at all: `view`, for
one, only reads the same numbers as an array of another shape. Counting only the
multiply-adds of its linear layers, a whole forward pass of the 64×2 network does
about 3.4 million FLOPs for each state with 14 legal actions (section 9.3).

**How the states enter.** How many PyTorch calls a forward pass makes does not
depend on how many states the inference batch holds; how many FLOPs those calls
do grows in proportion to them. A forward pass of the 64×2 network on one CPU
core is 138 PyTorch calls, for 1 state as for 8, as in the figure: 42 for the two
message-passing layers and 96 for the rest, the embedding layer's embedding
lookups, the summary, the value and policy heads and the outputs. With a network
for each alliance and states of all three alliances it is 247 PyTorch calls:
each network's linear layers, with their activation functions and layer
normalizations, are called on that network's own states, between a split of the
forward pass's vectors by network and a join, which adds 20 PyTorch calls to each
message-passing layer and 69 elsewhere. On the GPU 24 or 25 more PyTorch calls
carry the states' arrays over, and at 512×16 a forward pass is 432 to 456
PyTorch calls with one network, 821 to 846 with a network for each alliance
([record](../archive/records/compiled_forward_2026_11_18.md#pytorch-calls)).
The FLOPs, by contrast, follow the states: in the figure's forward pass, the
network's `linear` PyTorch call for the messages multiplies the zone vectors of
all 8 states, 296 of them, in one PyTorch call, eight times decision 612's
303,104 FLOPs.

A PyTorch call costs a fixed *call overhead*, whatever the size of its arrays:
Python's and PyTorch's own work to check the arrays, choose a routine and make
room for the result, and on the GPU, handing the PyTorch call over. Then it costs
its FLOPs, which grow with the states. A forward pass of the 64×2 network over
one state takes one core 0.45 ms, 3.1 µs a PyTorch call, of which at most about
2.1 µs is the call overhead, since the same core does a state's 3.4 million FLOPs
in about 0.14 ms in large inference batches. An inference batch of 8 states pays
the same 138 call overheads as an inference batch of one (with a network for each
alliance, 247 when its states belong to all three), so its time per state is much
lower: on one core a forward pass of 8 states took 1.67 ms, about 0.21 ms a state
([record](../archive/records/pass_calls_2026_11_17.md#what-the-calls-cost)). A
PyTorch call is not a training step either: a training step (section 8.4) reads a
minibatch of 32 training samples and changes the network's weights once, and each
of its parts is itself many PyTorch calls.

On one core the call overhead is in fact well below the bound of 2.1 µs. A
forward pass of 8 states of all three alliances made with 82 fewer PyTorch calls
was only about 0.05 ms faster, about 0.7 µs a PyTorch call. And an 8-state
forward pass of the 64×2 network spends about 1.1 ms of its 1.4 ms on FLOPs, at
the rate one core reaches in large inference batches (worked out;
[record](../archive/records/grouped_layers_2026_11_17.md#what-this-does-and-does-not-show)).

**What a forward pass costs.** A forward pass costs much more than its
arithmetic alone. In a training iteration timed with the profiler on 17 November,
a forward pass of the 64×2 network on one core took 0.40 ms for one state,
0.82 ms for four and 1.41 ms for eight: about 0.27 ms plus 0.14 ms a state
([record](../archive/records/coordinator_rounds_2026_11_17.md#the-training-batch)).
Native samples of the inference server in that training iteration put about 43%
of its busy time in arithmetic, the GELU activation function (section 6.2) alone
14%, mostly in the border messages (section 6.6). About 31% went to Python's and
PyTorch's own work around the PyTorch calls, where their call overheads lie, and
12% to allocating and copying memory. At about 0.7 µs each, the call overheads
come to some 0.1 to 0.18 ms for that day's 146 to 258 PyTorch calls, part of the forward
pass's fixed cost of about 0.27 ms; the rest is the forward pass's own Python
work and turning the inference batch's arrays into tensors (inferred). That
training iteration kept a network for each alliance; in training with one
network, that night, a forward pass took 20% less time per network evaluation,
154 µs against 192 µs
([record](../archive/records/one_network_comparison_2026_11_17.md#speed)).

**What an inference batch costs.** An inference batch costs its forward pass and
the *request handling* around it, the inference server's work outside the forward
pass. In the same training iteration the inference server spent two thirds of its
time in forward passes, 13% collating, 6% reading the inference requests from the
pipes and shared memory, turning the outputs into priors and sending the replies,
and 9% waiting for inference requests
([record](../archive/records/coordinator_rounds_2026_11_17.md#the-training-batch)).
In training iterations of the Mac profile on 16 November, whose 6 game processes
of 4 games then kept 24 *concurrent games*, games being played at the same
moment, an inference batch
held about 8 states and took the inference server about 0.62 ms plus 0.13 ms for
each state, from reading the inference requests' arrays to the outputs, about
0.21 ms a state in all, and the inference server was busy about 96% of the time
([record](../archive/records/engine_speed_in_training_2026_11_16.md#what-limits-training-now)).
So the more states wait for an inference batch, the less each costs. While all 24
games played, an inference batch held about 10 states, fewer as the training
iteration's games ended, and one when its last game played alone
([record](../archive/records/coordinator_rounds_2026_11_17.md#the-batchs-tail); below).

**What the cores and the GPU do.** In the Mac profile the GPU does nothing, and
all the cores work at the same time. A game thread searches each decision in C++
([section 4.7](#47-more-detail-on-the-search)): it lists legal actions, applies
them on copies of the game and builds the network's input, until a state needs a
network evaluation. Then it writes the state's input into its shared memory,
sends the inference server an inference request through its pipe and waits for
the reply. *Python's lock*, CPython's global interpreter lock, lets only one
thread of a process run Python at a time. The search runs without it, and a game
thread takes it only once a decision, to choose and play its action and keep the
training sample. So the game threads of a process compute at once, and a thread
that waits leaves its core to the others. That is why each process plays several
games: in a 15 November training iteration a game thread computed about a third
of the time, yet the 24 game threads and the inference server kept about 9 cores
busy, and since the engine work of 16 November about 7; both were measured
before the search ran in C++. The inference server, on a core of its own,
answers inference batch after inference batch.

The M4 Max has 10 performance cores and 4 efficiency cores. An efficiency core
runs at 2.6 GHz instead of 3.8 and, in the game processes, does about 42% of a
performance core's work in a second. The allowance leaves two performance cores
for the Mac's other work. When that work needs more, the training no longer fits on
the performance cores. In two training iterations timed with the profiler on
16 November other work kept about 4 cores busy. macOS then ran 27% to 29% of the
game processes' CPU time on the efficiency cores. The game processes waited for a
free core half to three quarters as long as they computed, and the inference
server a tenth to a fifth as long
([record](../archive/records/self_play_limits_2026_11_16.md#the-two-batches)).

![A schematic timeline. The four game threads of one game process take turns: each works in the engine, listing legal actions, applying an action on a copy of the game and building the network's input, then sends an inference request and waits until the inference server answers it in its next inference batch, then works again. While one thread waits, others work. Five more game processes do the same. The inference server, on one core, runs inference batch after inference batch: one forward pass on the CPU for all waiting inference requests. The GPU is idle.](figures/self_play_timeline.svg)

**Why the network runs on the CPU.** A forward pass on the Mac's GPU has a larger
fixed cost than a forward pass on one CPU core. A forward pass of the 64×2 network
over one state takes 2.1 ms on the GPU and 0.46 ms on one core, and over 16 states
4.7 ms and 2.7 ms
([record](../archive/records/network_and_search_cost_2026_11_14.md#the-network)).
An inference batch holds about 8 states (above), so one core answers it sooner.
The GPU is faster only for larger networks and larger inference batches
([section 9.3](#93-what-a-larger-network-and-a-longer-search-cost)). The GPU has
never limited self-play. When the inference server ran its forward passes there,
up to the night of 2 November, a network with five times the parameters played
about as many decisions per hour as the small one on the CPU (table below): the
engine and each forward pass's fixed costs set the pace, not the GPU's arithmetic.

**The Windows PC.** The owner's second machine is a PC with an 8-core Intel
i7-9700K, 16 GB of memory and an NVIDIA RTX 3060 Ti GPU. Its profile
(`studies/campaign/profiles/windows.json`; [training on
Windows](../../studies/campaign/README.md#training-on-windows)) runs 6 game
processes of 4 games, as the Mac's does, but the inference server's forward passes
run on the GPU, through *CUDA*, NVIDIA's software for computing on its GPUs. There
too the inference server probably set the pace. On the night of 14 November, in
three-round games with the 64×2 network, an inference batch held about 10 states
and its forward pass took 7.6 ms, collating included, and the inference server
waited for inference requests only 5.6% of the time
([record](../archive/records/three_round_training_2026_11_14.md#training)).

**The game processes** do most of the CPU work: about 65 ms per decision in the
Mac profile since the engine work of 16 November, against 110 to 117 ms just
before it ([record](../archive/records/engine_speed_in_training_2026_11_16.md)),
both measured while the search ran in Python. A training iteration at 256×8 on
the GPU with 126 concurrent games in 7 game processes of 18, timed with the
profiler on 19 November, shows where their time goes with the search in C++
(section 4.7). A network evaluation costs a game thread 1.00 ms of CPU, 51 ms a
decision, against 1.71 ms and 87 ms while the search ran in Python. Nearly all
of it is the search's one call into the engine. Worked out from stack samples,
listing a state's legal actions takes about 0.38 ms of a network evaluation,
encoding the state for the network 0.17 ms, playing an action 0.17 ms, copying
the game for the search 0.10 ms and rolling dice 0.06 ms; the search's own work
on its tree takes about 0.03 ms and the inference requests 0.01 ms
([record](../archive/records/search_in_cpp_2026_11_19.md#where-a-game-threads-time-goes-now)).
At 256×16 with KataGo's search of 800 and 150 simulations and no depth limit, a
network evaluation cost the game processes about 1.5 ms of CPU with 48
concurrent games, their time on efficiency cores included, and 1.13 ms with 24,
whose threads ran on performance cores 91% of their time; listing legal actions
took half the engine's time or more, since nearly every simulation lists the
actions of a new state
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)).
The Python search's code, the adapter's and the inference requests' Python had
taken 0.59 ms
([record](../archive/records/game_processes_gpu_2026_11_19.md#a-game-threads-cpu-per-network-evaluation)).
Inside the engine a few rule checks take the most. Listing legal actions spends
about a seventh of its time finding which naval orders can still be completed,
a seventh enumerating and checking the routes a naval force could sail, and
about a ninth each on movement allowances and Supply Paths. Playing an action
spends a fifth on naval routes and a sixth on the planning key of the state it
reaches. By kind of work, only about 31% of the engine's time goes to the rules'
own logic, and 65% to allocating memory, building, copying and comparing
strings, copying memory and looking up maps
([record](../archive/records/search_in_cpp_2026_11_19.md#where-a-game-threads-time-goes-now)).
The engine now holds zones, nations, unit types, facility types, technologies
and the bases of marks as numbers, and keeps units and facilities in slot maps
found through a hash table, which together took 23.9% of the instructions out
of a searched game with play unchanged
([zones](../archive/records/zone_numbers_2026_11_16.md),
[nations](../archive/records/nation_numbers_2026_11_16.md),
[unit types](../archive/records/unit_type_numbers_2026_11_16.md),
[marks](../archive/records/mark_numbers_2026_11_16.md),
[facility types](../archive/records/facility_type_numbers_2026_11_16.md),
[slot maps](../archive/records/slot_maps_2026_11_16.md)); the rules still refer
to units and facilities by name ([names held as numbers](../engine/names.md)).
While the engine lists a state's legal actions, it keeps a cache of facts about
that state, such as whether a zone is in supply for a nation, so that each is
worked out once (`PositionScope` in `include/game/position_facts.hpp`). Applying
an action opens the same cache for the checks it makes while the state is still
unchanged, such as whether a fleet's chosen route is legal, and closes it before
the action changes anything. The supply search also works out only once per
search which naval facilities it may use. Since these two changes, applying an
action takes about 0.6 ms in random play instead of 1.1 ms
([record](../archive/records/supply_cache_2026_11_14.md)). An action is also
checked only once. The engine looks the chosen action up in the state's list of
legal actions, and the economy, which used to list all its legal actions again to
check an economy action, skips that check for an action the engine has found
(`MenuCheckedAction` in `include/game/campaign.hpp`). The check of the whole state
after every action reads the map's index and builds an error message only when it
fails. In random play these make applying an action take 29% fewer instructions,
and in training iterations the game processes ran 10.6% fewer instructions per
decision ([record](../archive/records/move_checks_2026_11_16.md)).

**What limits self-play** is the inference server. In the Mac profile as it runs
now, with one network and self-play that never stops, the inference server waited
for inference requests less than 2% of the time through the night of
17 November, with inference batches of about 10 states, and the run played about
395,000 decisions an hour
([record](../archive/records/one_network_comparison_2026_11_17.md#speed)). The
CPU cores are not far behind. The six game processes kept 6.7 CPU cores busy and
the main training process 1.0, so even an inference server that cost nothing
would let the game processes use only about a fifth more CPU time, up to the
allowance of 9 CPU cores then, before the CPU cores limited instead (inferred). Less
engine work per decision buys decisions per hour only by filling the inference
server's inference batches: the game threads ask sooner, more states wait for
each inference batch, and each costs less. That is how the engine work of
16 November raised decisions per hour by 26%, with inference batches of about
5 states before and 8 after
([record](../archive/records/engine_speed_in_training_2026_11_16.md)).
Otherwise the inference server's own cost has to fall, each inference batch's
fixed part and the network's arithmetic, or part of its work move elsewhere
([section 9.3](#93-what-a-larger-network-and-a-longer-search-cost)). Before the
engine work of 16 November, which of the inference server and the CPU cores set
the pace depended on the Mac's other work
([record](../archive/records/move_checks_2026_11_16.md#training-batches)).

**Self-play that never stops.** Alternating training iterations pay for their
end twice: self-play stands still while a training iteration's last games finish,
and again while the network updates. In a training iteration timed with the
profiler on 17 November, 23 games ended between 231 and 299 seconds and the
longest, 1,445 decisions, played alone until 332 seconds: for the last tenth of
the playing time the inference batches held one state each and the other game
threads waited, which cost about 9% of the decisions an hour (worked out from
each game's decisions and time;
[record](../archive/records/coordinator_rounds_2026_11_17.md#the-batchs-tail)).
With the inference server on the GPU, training iterations of 63 concurrent games
at 256×8 lost 10% to 14% of their decisions an hour the same way on 18 November
([record](../archive/records/gpu_training_compiled_2026_11_18.md#the-games-uneven-ends)),
and one of 126 concurrent games 9.7%
([record](../archive/records/concurrent_games_gpu_2026_11_18.md#results)).
The network update after the profiled training iteration of 17 November took
about 22 seconds. Self-play that never stops
(section 9.1) plays through both. In two matched pairs of runs of four network
updates the same day, it played 6.5% and 12.5% more decisions per wall-clock hour
in steady play, its inference batches held about 10.5 states against 8.5, and the
cores the run kept busy no longer fell to about 2 at each training iteration's
end ([record](../archive/records/self_play_never_stops_2026_11_17.md)). Its
network updates take longer, 34 to 48 seconds, because the trainer thread runs
in the inference server's process and the two take turns at Python's lock: while
a network update runs, the inference server answers about 29% fewer network
evaluations a second, which costs about 3% of the decisions an hour (worked out;
[record](../archive/records/self_play_never_stops_2026_11_17.md#the-inference-server-while-a-network-update-runs)).

With the inference server on the GPU, the network update trains on the GPU too,
beside it. At 256×8, with 126 concurrent games in 6 game processes of 21 and the
compiled layers, self-play that never stops answered 8.7% more network
evaluations per wall-clock second than alternating training iterations at the
same layout, 4,085 against 3,759, about 286,000 decisions an hour against
263,000; the alternating training iterations differed from each other by 8%
([record](../archive/records/never_stops_gpu_2026_11_18.md)). Its network
updates took about 115 seconds beside self-play against 35 alone, and while one
ran, the inference server answered about 36% fewer network evaluations a second.
Two things go differently while a network update trains beside the inference
server, because on the Mac's GPU, with PyTorch 2.14, each stopped the process in
a test on 18 November when a training thread worked beside it
([record](../archive/records/never_stops_gpu_2026_11_18.md#training-beside-the-inference-server-on-the-macs-gpu)).
The first is releasing the GPU's caches, which the training process does after
every 2,048 forward passes and training steps: a release starts by waiting for
all the GPU's work, and that wait, made while the other thread was handing work
to the GPU, aborted the process. So the releases that fall due during a network
update wait until it has ended (`hold` and `release` of `MPSGraphCachePolicy` in
`studies/campaign/device_runtime.py`), and instead, every 5 training steps, the
training thread asks the inference server's thread for a release and waits until
it is done; the inference server makes it between two of its inference batches,
while no other thread hands the GPU work (`release_between_steps` of
`SharedEvaluatorServer` in `studies/campaign/shared_evaluator.py`). These
releases keep the memory down: the GPU keeps a compiled graph for every shape of
array it meets, and nearly every minibatch brings new shapes. At 256×16 a network
update of 300 training steps of 256 training samples grew the training process
from 2.1 GB to 15.4 GB without them, and from 1.9 GB to at most 6.4 GB with
them every 20 training steps, the network update taking 124 seconds against 117
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)). In the
training run at 256×16 of 25 November, its replay buffer full at 100,000
training samples, the run's processes still reached the supervisor's stop line
at the start of some network updates, 19.2 GB of the 20, so since then a release
comes every 5 training steps ([list of runs](../archive/runs.md),
`training-256x16-2026-11-25`). The second
is the compiled layers (section 9.3): a compiled kernel waits for its turn on the
GPU while it holds Python's lock, and the training thread's work, already in
line, needed that lock to finish, so neither went on. While a network update
runs, the inference server therefore answers with the layers as written
(`answer_as_written` in `studies/campaign/shared_evaluator.py`).

**When a game process dies.** A game process runs native code, the engine and
the search, and a defect there can end it: on 20 November 2026 one aborted after
5.13 hours of the training run of 19 to 21 November, on memory being freed that had not been
allocated. That run's code stopped the whole run with it, and the next network
update came about 51 minutes late
([record](../archive/records/game_process_crash_2026_11_20.md)). A run loses
only the games of the process that died. Each game process is given its games
through a pipe of its own, numbered, and sends each finished game's record back
through another pipe of its own, with its game's number. So the training
process knows which games each game process holds, and a process that dies
leaves no pipe half written that the others need (`play_shared_games` in
`studies/campaign/shared_evaluator.py`). When a game process dies, the
inference server stops answering that process's game threads and closes their
pipes; each game the dead process was given and had not reported becomes a
failed game, which names that process and the signal or exit code that ended it
(`_lost_game` in `studies/campaign/episode_workers.py`); and a new game process
takes the same game slots while the others play on. A crash leaves these behind
for its diagnosis:

- **Each game's moves.** A game writes its moves to the run's `game-moves/`
  folder as it plays them, one line each, and before each search the search's
  seed and the size of the search tree the game kept (`write_move` in
  `studies/campaign/learning.py`). It removes the log when it finishes or a stop
  ends it, so a log that stays belongs to a failed game or to a game whose
  process died, and the failed game's record names it. With the game's seed the
  log rebuilds the game's position exactly, since the game's own random stream
  rolls its dice; `tools/replay_game_moves.py` replays it, and can search the
  last decisions again with their logged seeds, in a build with memory checks
  for example.
- **The crash report.** The training process copies macOS's crash report of a
  game process that a signal ended, every thread's native stack, into the run's
  `crash-reports/` folder (`keep_crash_report` in
  `studies/campaign/shared_evaluator.py`).
- **The Python stacks and the allocator's message.** A game process that
  crashes writes every game thread's Python stack to standard error
  (`faulthandler`), which the supervisor keeps in the attempt's log. The
  supervisor also sets `MallocDebugReport=stderr`, without which macOS's
  allocator writes its report of a damaged heap, such as "pointer being freed
  was not allocated" with the address, nowhere the run keeps.
- **A run with memory checks in the game processes alone.** `GWRL_GAME_PYTHON`
  names the interpreter that the game processes start with
  (`play_shared_games`), such as a script that loads AddressSanitizer's runtime
  and an engine built with it, while the inference server keeps the ordinary
  build: AddressSanitizer in the inference server's process stalls PyTorch's
  work on the Mac's GPU. AddressSanitizer stops a game process at the first
  write to freed memory and names the code that made it.

In the layout of the training run of 19 to 21 November, six game processes of
42 games, a crash costs the games in play in one process: when
a second process aborted the same way later that day, the run lost 44 games,
about 7 minutes of its play (inferred), and went on
([record](../archive/records/second_game_process_crash_2026_11_20.md)), and
when a third did, it lost 42 games, about 6 minutes
([record](../archive/records/third_game_process_crash_2026_11_20.md)), as did a
fourth and a fifth on 21 November, about 5 and 4 minutes
([fourth record](../archive/records/fourth_game_process_crash_2026_11_21.md),
[fifth record](../archive/records/fifth_game_process_crash_2026_11_21.md)). A
process that dies before it has reported any game stops the run, since a new
one would most likely die the same way, as a sixth did that day, 3.6 minutes
after its run started
([sixth record](../archive/records/sixth_game_process_crash_2026_11_21.md));
the training process then waits for the crash report's copy before it exits.
The defect behind these crashes is not
found, also not by the sanitizer runs of 21 November 2026
([record](../archive/records/crash_diagnosis_2026_11_21.md)) nor by 21.2 hours
of training play, 1.28 million decisions, whose game processes ran under
AddressSanitizer ([record](../archive/records/memory_check_2026_11_21.md)),
though at the rate at which the training run of 19 to 21 November crashed, once in about
2.37 million decisions, 1.28 million decisions would have met a defect as frequent
with a probability of only 0.42; the training build
keeps two checks that would stop it where it happens if it is an out-of-bounds
index or a stale SlotMap iterator (`setup.py`).

**Throughput** is counted as decisions searched per hour, with learning settings
under which each kept training sample was drawn 8 to 12 times
([section 8.7](#87-how-often-a-training-sample-is-drawn)). Decisions per hour is
the speed of one setup, a network and a search;
[section 9.3](#93-what-a-larger-network-and-a-longer-search-cost) shows how it
changes with the network's size and the search's budget. Measured on the Mac,
all with eleven-round games and 64 simulations per decision:

| Setup | Network | CPU cores allowed | Decisions per hour |
| --- | --- | ---: | ---: |
| 28 October: graph input, ten processes each playing one game and running its own network on the CPU, no learning | older graph network, 64 wide | 12 | about 19,000 |
| 31 October: graph input, network on the GPU | older graph network, 64 wide | 12 | about 54,000 |
| 2 November, best: zone input, network on the CPU | 64×2 | 12 | about 144,000 |
| Night of 2 November, training iterations 1–2: inference batches on the GPU | 256×8 | 12 | about 151,000 |
| 17 November: the Mac profile, one network, self-play that never stops | 64×2 | 9 | about 395,000 |
| 18 November: 126 concurrent games, compiled layers, inference batches on the GPU | 256×8 | 9 | about 286,000 |

Graph input was the network input until 2 November, replaced then by the zone
input of section 5. The rate of 28 October is worked out from its record's ten
games, 1,310 decisions each on average, which took 41 minutes each on average
([record](../archive/README.md#stage-a-learning-and-speed-on-the-old-pipeline)).
The others come from the records cited below and in section 9.3; the rate of
17 November counts the network updates' time, which self-play that never stops
plays through, and that of 18 November is while playing.
So at the same width of 64, decisions per hour rose about twenty times from
28 October to 17 November, within fewer CPU cores; network evaluations a second
rose about seventeen times, from 345 to about 5,900, since a decision now needs
about 54 network evaluations instead of 65. At 256×8 on the GPU, decisions per
hour rose about 1.9 times from 2 to 18 November.

On 2 November the Mac profile played 124 eleven-round games per hour with learning
(64×2, network evaluations on the CPU). The night run's network had about five
times the parameters at no cost in throughput. In its 467 games it did not make
the agents stronger, but so few games cannot show whether a larger network helps
([open question](#how-big-should-the-network-and-the-search-be)).

On 4 November the search began keeping a copy of the game at each tree node
([section 4.7](#47-more-detail-on-the-search)). In a matched training iteration of
the Mac profile, with little training, that raised decisions per hour while
playing by 15.5%, from about 162,000 to 188,000. Games per hour rose more, from
152 to 184, because that training iteration's games were shorter
([record](../archive/records/search_copies_2026_11_04.md)).

On 12 November the fused embedding lookup cut the inference server's time per
network evaluation by 18%. In two matched pairs of Mac-profile training
iterations, decisions per hour while playing rose by 17.6%, from about 192,700 to
226,600, and games per hour from 182 to 211
([record](../archive/records/coordinator_lookups_2026_11_12.md)).

On 14 November applying an action began to use the state's cache (above). In
matched Mac-profile training iterations the game processes used 16% less CPU per
decision, but decisions per hour while playing rose only about 3%, from about
246,200 to 254,200, a smaller difference than between runs of the same code: the
inference server limited the layout
([record](../archive/records/supply_cache_2026_11_14.md#training-batches)).

The same day the inference server began answering each inference batch in one
forward pass of the three networks instead of one forward pass per alliance
(above), which made an inference batch about a third cheaper. In matched
Mac-profile training iterations, on a Mac whose other work used about 2.3 cores,
decisions per hour while playing rose by 13%, from about 222,500 to 252,200, and
the training used 9.9 cores instead of 8.9
([record](../archive/records/coordinator_one_pass_2026_11_14.md#matched-training-batches)).

On 15 November the owner lowered the allowance from 12 cores to 9, and the
profile went from 8 game processes to 6, which kept about 9 cores busy. In one
training iteration each, 7 processes played about 229,000 decisions an hour while
playing, 6 about 192,000 and 5 about 201,000; one training iteration each cannot
separate 6 from 5. Against the 252,200 of 8 processes the change costs about a
quarter of the decisions an hour, on slightly different code and not in matched
training iterations ([record](../archive/records/nine_core_layouts_2026_11_15.md)).
On 21 November the owner lowered the allowance again, to 8 cores and 16 GB. On
25 November the supervisor's count followed it and the profile went from 6 game
processes to 5, and the owner raised the memory to 20 GB.

On 16 November the engine came to hold its names as numbers, to keep units and
facilities in slot maps and to digest a binary writing of the state for its
planning key ([names held as numbers](../engine/names.md),
[planning key](../archive/records/planning_key_2026_11_16.md)). In two matched
pairs of Mac-profile training iterations against the engine before that work,
decisions per hour while playing rose 26%, from about 239,000 to 301,000, and
games per hour from 222 to 288; the game processes used 43% less CPU per decision
([record](../archive/records/engine_speed_in_training_2026_11_16.md)).

**Failures.** A game that fails costs only that game. The run records its seed,
its play time and its error's text. The seed alone cannot rebuild the failure:
with the shared inference server it need not replay the game, since the
network's outputs for a position change in their last digits with the inference
batch it shares, and every game takes up each new network as it comes
(`studies/campaign/episode_workers.py`). So two kinds of failure keep their
position, in a file named after the game in the training run's
`failed-positions/` folder, even when only the search imagined that position:

- a rules dead end, a decision with no legal action, keeps its state
  (`NoLegalActionError` in `studies/shared/multiplayer_mcts.py`);
- a move that the engine accepted and then failed on, such as a move after
  which the state fails the engine's check (`State::validate` in
  `src/campaign_state.cpp`), keeps the position before the move and the move,
  and in the search also where its dice stood (`FailedMoveError` in
  `studies/shared/campaign_adapter.py`, `SearchMoveFailed` in `src/search.cpp`).

The game process writes the file itself at once, since it can abort while it
frees the failed game, before the training process hears of the failure, as one
did on 20 November 2026 (`_keep_failed_position` in
`studies/campaign/episode_workers.py`). A failed game also keeps its move log
(above). `tools/replay_failed_move.py` loads a
kept move's position in a fresh process and plays the move again. If the move
fails the same way, the failure follows from the position and the move, a
defect of the rules. If the position already fails the check as it loads, it
was damaged before the move; if the move succeeds, the failure did not follow
from the position and the move. Either points outside the rules, most likely
to damaged memory ([crash search](../archive/records/crash_diagnosis_2026_11_21.md)). Two random-play
checks run before long training runs: the fuzzer
(`tools/fuzz_campaign_dead_ends.py`) looks for dead ends and for actions that
leave the game unchanged, and `tools/check_zone_names.py` for names the
network's input does not list.

### 9.3 What a larger network and a longer search cost

Training has so far used the 64×2 network and 64 simulations per decision, far
less than published game-playing systems used
([open question](#how-big-should-the-network-and-the-search-be)). A larger
system costs in three places: the network's arithmetic, on the CPU or the GPU;
the engine's work for each simulation, on the CPU; and the search trees, in
memory. Each was measured on 14 November, on states from two scripted
eleven-round games
([record](../archive/records/network_and_search_cost_2026_11_14.md)).

**The network.** Most of a forward pass's arithmetic is the message-passing
layers' linear layers, applied to each of the 37 zones (section 6.6), so it grows
with the width squared times the number of message-passing layers. It is counted
below in FLOPs (section 9.2), two for each multiply-add of the linear layers, for
a state with 14 legal actions
([record](../archive/records/network_and_search_cost_2026_11_14.md#the-network)).
Most of the parameters, by contrast, are embeddings of the embedding tables, of
which a decision reads only a few hundred (section 6.9), so the parameter count
says little about the cost.

A forward pass costs two parts (section 9.2): the call overheads of its PyTorch
calls, which hardly depend on the inference batch size, and the arithmetic, which
grows with it. On one CPU core the first part is small and the arithmetic slow.
On the GPU the first part is larger, since the inference server's core hands
every PyTorch call to the GPU and the forward pass ends only when the GPU has
finished and its outputs are copied back, and the arithmetic is fast. So a forward
pass of the 64×2 network over an inference batch of 64 states takes one core
10.3 ms, 22 times its 0.46 ms for one state, but the GPU 6.5 ms, about three times
its 2.1 ms for one. The GPU pays only with large inference batches. States
evaluated per second through the inference server's own code, which collates the
inference batch, runs the forward pass and copies the outputs back
([record](../archive/records/network_and_search_cost_2026_11_14.md#the-network)):

![Three line charts side by side, for networks of 64×2, 256×8 and 512×16, of states evaluated per second against the inference batch size, 1, 4, 16, 64 and 256 states, on logarithmic scales. On the GPU the rate rises with the inference batch size: at 64×2 from 485 to 20,916, at 256×8 from 217 to 6,552, at 512×16 from 178 to 1,903. On one CPU core it rises at most 40% beyond 16 states: at 64×2 from 2,198 to about 6,000, at 256×8 from 360 to 658, at 512×16 from 87 to 166. One core is faster in small inference batches up to 256×8, the GPU in large ones, and at 512×16 in every inference batch size. A shaded band from 8 to 24 states marks today's layout.](figures/inference_batch_rates.svg)

Beyond 16 states an inference batch on one core gains at most 40%: its arithmetic
is already most of the cost. The GPU's rate keeps rising until its arithmetic
fills it, the sooner the larger the network: from inference batches of 64 states
to 256 it doubles at 64×2 but rises only 16% at 512×16, where the GPU then does
about 2.5 trillion FLOPs a second, against about 0.2 trillion for one core. In
inference batches of one state one core is faster up to 256×8; in inference
batches of 64 the GPU is 7 to 9 times as fast as one core for the three larger
networks. On the GPU the inference server's core takes about 5.6 µs to make each
PyTorch call of a forward pass, and its own work, collating the inference batch
and making the PyTorch calls, is about two thirds of every 64×2 forward pass,
40% to 60% of a 256×8 forward pass of 8 to 64 states, and only a tenth of a
512×16 forward pass of 256, where the GPU's arithmetic takes the rest
([record](../archive/records/pass_calls_2026_11_17.md#what-the-calls-cost)).
Real inference batches saved from a training iteration, replayed through the
inference server's code, divide the same way. In the inference batches as saved,
7.4 states on average, making the PyTorch calls took 1.6 ms of a 2.75 ms
inference batch at 64×2 and 5.4 ms of 11.7 ms at 512×16, and the GPU was slower
than one core at 64×2 but 1.7 and 3.7 times as fast at 256×8 and 512×16. Merged
16 at a time, 119 states an inference batch, a 512×16 inference batch waited 84%
of its time for the GPU's arithmetic, a 64×2 inference batch only 30%
([record](../archive/records/coordinator_rounds_2026_11_17.md#replayed-rounds-on-the-gpu)).
Half precision, and the forward pass compiled whole as written (below), were
tried on those inference batches and did not pay. Fewer PyTorch calls do let the
GPU do more: the same states through
one network instead of three took 15% to 38% less time an inference batch
([record](../archive/records/network_split_2026_11_17.md#inference-batches-on-the-gpu)),
which is one reason one network serves all three alliances since 18 November
(section 8.4). The rates below were measured on 14 November with a network for
each alliance, the three stacked as the inference server stacks them, so one
network's forward pass is somewhat faster; they are in states evaluated per
second
([record](../archive/records/network_and_search_cost_2026_11_14.md#the-network)):

| Network | Arithmetic per state | One CPU core, inference batches of 16 | GPU, inference batches of 64 | GPU, inference batches of 256 |
| --- | ---: | ---: | ---: | ---: |
| 64×2 | 3.4 million FLOPs | 5,850 | 9,840 | 20,900 |
| 128×4 | 23 million | 2,210 | 7,970 | 13,500 |
| 256×8 | 173 million | 577 | 4,500 | 6,550 |
| 384×12 | 565 million | 267 | 2,620 | 3,350 |
| 512×16 | 1,320 million | 125 | 1,640 | 1,900 |

Four threads on one forward pass are at most about twice as fast as one core, and
slower than one core on inference batches of a few states. Training adds little:
with 5% of decisions kept and each drawn about ten times, the network trains on
about half a training sample per decision, against 50 or more network evaluations
per decision in self-play.

**The search.** A simulation costs the game process about the same CPU whatever
the network and however many simulations a search runs: 1.23 ms of a core at 64
simulations, 1.26 ms at 256 and 1.29 ms at 1,024, measured alone on the Mac with
the engine of 14 November. In the 14 November training iterations the same work
cost about twice as much, about 2.4 ms per network evaluation (120 ms per
decision, about 50 network evaluations), with every core busy and four games to a
process; the gap has not been broken down. With the engine of 16 November it
costs about 1.3 ms per network evaluation in training (65 ms per decision, about
51 network evaluations)
([record](../archive/records/engine_speed_in_training_2026_11_16.md)).
A search keeps a copy of the game at each node of its tree
([section 4.7](#47-more-detail-on-the-search)), about 160 to 230 KB each, so a
search tree holds about 11 MB at 64 simulations, 56 MB at 256 and 250 MB at 1,024
until its action is chosen. Each concurrent game (section 9.2) holds one search
tree.

**Which part limits.** Count both parts in network evaluations. A search asks for
roughly one network evaluation per simulation (section 4.2), and decisions with a
single legal action are not searched, so a decision uses about 50 network
evaluations at 64 simulations, 197 at 256 and 612 at 800. Each network evaluation
needs engine work from a core for games, about 1.3 ms in training, and part of
a forward pass. So the 6 cores for games that the 8-core allowance leaves can
feed the network about 4,600 network evaluations a second, whatever its size, and
the network can evaluate as many states a second as the table above gives for its
size and device. Self-play runs at the lower of the two rates:

$$\text{decisions per hour} = \frac{3600}{\text{network evaluations per decision}} \times \min\left(\frac{\text{cores for games}}{\text{core seconds per network evaluation}}, \text{states the network evaluates per second}\right)$$

![A line chart on a logarithmic scale of network evaluations per second for networks of 64×2, 128×4, 256×8, 384×12 and 512×16 on the Mac. A flat line at about 4,600 a second is what the engine work of the 6 cores for games can feed, the same for every network. The network on the GPU, in inference batches of 64 states, evaluates 9,840 states a second at 64×2 falling to 1,640 at 512×16, and crosses the flat line just before 256×8. The network on one CPU core, in inference batches of 16, evaluates 5,850 at 64×2, just above the flat line, falling to 125 at 512×16. Self-play gets the lower rate: the cores' up to 128×4, the GPU's from 256×8 on.](figures/evaluation_supply.svg)

**How decisions per hour changes with the network and the search.** The
network's size changes only the second rate, and the search's budget divides
both. Worked out for the Mac, with 6 cores for games, one for the inference server
and one for the supervisor, the network on whichever is faster of one core, in
inference batches of 16 states, and the GPU, in inference batches of 64, and
20 GB, decisions per hour are:

| Network | 64 simulations | 256 simulations | 800 simulations | Limited by |
| --- | ---: | ---: | ---: | --- |
| 64×2 | 332,000 | 84,000 | 27,000 | the cores |
| 128×4 | 332,000 | 84,000 | 27,000 | the cores |
| 256×8 | 324,000 | 82,000 | 25,000 | the GPU |
| 384×12 | 188,000 | 48,000 | 14,500 | the GPU |
| 512×16 | 118,000 | 30,000 | 9,200 | the GPU |

Down a column of the table, decisions per hour stays the same while the cores limit. Up to
128×4, a network with about 7 times the arithmetic of 64×2, the engine sets the
pace and the larger network costs nothing. From 256×8 on the GPU limits, and
decisions per hour falls, but much less than the arithmetic grows: 512×16 has
about 390 times the arithmetic of 64×2 and plays about a third as many decisions
an hour, because the GPU's rate falls only six times over that range; a forward
pass of a small network costs it mostly fixed overhead. Before the engine work of
16 November, with the cores' rate about half as high, the engine set the pace up
to 256×8: on the night of 2 November a 256×8 network on the GPU played about as
many decisions an hour as the 64×2 network on the CPU (section 9.2). With the
network on one CPU core, as in today's profile, the inference server already
limits at 64×2 (section 9.2), and the network's arithmetic alone would limit from
128×4 on, so every larger network needs the GPU.

Along a row of the table, decisions per hour falls in proportion to the simulations, whatever
limits: four times the simulations, about a quarter of the decisions. So which
part limits depends on the network, not on the search. A game has about 1,000
decisions (the 14 November training iterations averaged about 940), so 100,000
games take about 11 days at 386,000 decisions an hour, 44 days at 94,000 and 453
days at 9,200.

The table is worked out from the measurements above, not measured in training
runs, by the method of the 14 November study with the engine's cost of 16
November: 0.065 s of CPU per decision at 64 simulations, scaled to larger
searches as the study scaled 0.120
([record](../archive/records/network_and_search_cost_2026_11_14.md#which-part-limits-worked-out);
[engine cost](../archive/records/engine_speed_in_training_2026_11_16.md)). Today's
setup, the 64×2 network on one CPU core, is not in the table: there the inference
server limits, at about 301,000 decisions an hour measured, where the cores could
feed about 386,000. With the engine of 14 November the table gave 210,000 for the
cores where a 15 November training iteration measured about 192,000
([record](../archive/records/nine_core_layouts_2026_11_15.md)), so read every
rate as an upper bound, about a tenth too high, and every number of days as a
lower bound.

Training runs have since measured the 256×8 row at 64 simulations, on the Mac's
GPU: about 205,000 decisions an hour while playing with 63 concurrent games and
273,000 with 126, and about 228,000 and 302,000 while all the games played
([record](../archive/records/concurrent_games_gpu_2026_11_18.md)). The table's
324,000 assumes inference batches of 64 states. Those runs' inference batches
held about 25 and 48 states, and the inference server, busy 98% of the time,
set the pace. With 126 concurrent games the CPU cores came close behind: at the
game processes' CPU time per network evaluation, 1.6 ms, the allowance of 9
cores then could feed only about a fifth more network evaluations a second
(inferred). With the
compiled layers (below) the same layout played about 286,000 decisions an hour
while playing and 326,000 while all the games played, and the CPU cores were
about an eighth behind
([record](../archive/records/compiled_layers_126_games_2026_11_18.md)). Once the
policy readout stopped making the GPU compile a graph for nearly every
inference batch (below, fewer graph compiles), a profiled run of that layout
played about 358,000 decisions an hour while playing, and the CPU cores were no
longer behind: the run kept a median of 9.5 of them busy, over the allowance of
9 ([record](../archive/records/readout_without_repeat_2026_11_18.md)). Since the
search runs in C++ (section 4.7), the same layout plays about 406,000 to 411,000
decisions an hour while playing, 12.5% to 16.8% more than the code before it in
matched runs, and keeps a median of 6.5 CPU cores busy. The inference server,
busy about 97% of the time before and after, now sets the pace alone. It
answered more network evaluations a second because each cost it less: its
inference batches grew from about 43 states to about 47, and its process ran
more of its time on performance cores
([record](../archive/records/search_in_cpp_2026_11_19.md)). More concurrent
games make the inference batches larger still and each state cheaper: with 189
and 252 concurrent games the same setup played 527,401 and 556,581 decisions an
hour while all the games played, against about 470,000 with 126, and kept a
median of 7.4 and 7.85 CPU cores busy. With 378 the Mac ran short of memory
beside its other programs, and the games played more slowly
([record](../archive/records/concurrent_games_cpp_search_2026_11_19.md); below,
when memory would limit).

**Where an inference batch's states come from.** An inference batch holds the
inference requests waiting when it starts, and a game asks for one network
evaluation at a time: its search plays one simulation after another, and a
simulation that reaches a new state waits for its network evaluation before the
next begins (`Searcher::expand` in `src/search.cpp`). So an inference
batch holds at most one state for each concurrent game, and in steady play at
most about half. The inference server starts the next inference batch as soon as
it has sent its replies, with the inference requests already waiting (`serve` in
`studies/campaign/shared_evaluator.py`). The game threads it has just answered
are back in the engine then, so they can join only the inference batch after
that: the concurrent games take turns in two groups. A game thread that takes
longer in the engine than an inference batch takes misses its turn and waits for
the next one. On the Mac's GPU at 256×8, an inference batch of 60 states takes
the inference server about 14 ms, while a game thread's engine work for a
network evaluation takes about 1.6 ms of a CPU core, so the game threads come
back in time: half of all states were answered in inference batches of at least
31 states with 63 concurrent games, and of at least 60 with 126
([record](../archive/records/concurrent_games_gpu_2026_11_18.md#results)). The
averages over a whole training iteration, 25.5 and 48 states, are lower, because
fewer games are left at its end. So an inference batch of 64 states needs about
128 concurrent games, each holding its search tree in memory. At 800 simulations
20 GB hold only about 65 concurrent games, each with its search tree and its
other working memory, so inference batches hold about 30 states (below, when
memory would limit). The Mac profile had 24 concurrent games until 25 November
2026, 20 since, and its inference batches on one CPU core held about 10 states
(section 9.2). There an inference batch takes about 1.5 ms and a game thread's
engine work for a network evaluation about 1.1 ms of a CPU core, not much less
(both worked out from the
[record](../archive/records/one_network_comparison_2026_11_17.md#speed)), so some
game threads miss their turn. That layout could never fill an inference batch of
64, and in inference batches of 4 and of 16 states the GPU gives 11% and 35% of
its rate in inference batches of 64 at 64×2, and 25% and 56% at 512×16. So moving
the network to the GPU means more concurrent games as well. A search could instead ask for
several network evaluations at once: choose a few new states before asking,
steering each later choice away from the paths already chosen, and wait for all
of them together. That would fill inference batches with fewer games and less
memory, but it changes which states a search explores, so it is a change of the
search, to be checked like one; it has not been tried.

**Comparing setups.** Decisions per hour is the speed of one setup, a network and
a search. It compares two versions of the code on the same setup, as the matched
training iterations of section 9.2 do, but not two setups: a larger network or a
longer search plays fewer decisions an hour, and whether its better searches
teach more per hour is unmeasured
([open question](#how-big-should-the-network-and-the-search-be)). To judge a
change of the code at a size not yet trained, measure the rate it changes and
work out the rest with the formula.

**Which changes pay now.** A change to the engine or the search changes the CPU
cores' rate, the network evaluations a second that the game processes can feed,
which is the same for every network. A change to the inference server changes
the network's rate. Each change pays only while its own part limits, and only
until the other part limits instead. Where the CPU cores limit, a cheaper engine
pays directly, until the CPU cores' line in the figure reaches the network's line
above it: with the GPU in inference batches of 64, up to about 1.8 times at 64×2
and 1.5 times at 128×4 (worked out). In the Mac profile the inference server
limits instead, with the CPU cores about a fifth behind, as measured while the
search ran in Python, and at 256×8 on the GPU the inference server limits alone
since the search runs in C++:

| Setup | What limits | The CPU cores could feed | What pays |
| --- | --- | --- | --- |
| 64×2 on one CPU core, 24 concurrent games (the Mac profile) | the inference server, busy 98% | about a fifth more with the Python search; not measured with the C++ search | a cheaper inference server; a cheaper engine little |
| 256×8 on the GPU, 126 concurrent games, compiled layers | the inference server, busy 97%; the CPU cores a median of 6.5 busy | about 1.5 times as much | a cheaper inference server; more concurrent games, for larger inference batches, 18% more decisions an hour with 252 while all the games played (measured); self-play that never stops, about 9% measured with the Python search |
| 512×16 on the GPU, not trained yet | the GPU's forward pass, about 2,000 states a second as written and 2,700 compiled, in inference batches of about 60 | three to four times as much | a cheaper forward pass on the GPU; the engine not at all |
| 256×16 on the GPU with KataGo's search (800 simulations on a quarter of the decisions, 150 on the rest), 48 concurrent games, one simulation a request (24 November) | the inference server, busy 95%, in inference batches of 24 states, 2,761 network evaluations a second; the CPU cores about 4.5 busy | about twice as much (measured below) | larger inference batches: several simulations a request |
| The same with 8 simulations a request and overlapped inference batches (24 November) | the CPU cores, a median of 9.4 busy, at about 6,100 network evaluations a second; the inference server busy about 73% in inference batches of about 125 states | they limit | a cheaper engine, in full, until the inference server limits again, about a third more |
| The same with 24 concurrent games and the lighter engine bookkeeping (24 November) | the inference server, busy 94%, in inference batches of about 54 states, at about 6,700 network evaluations a second; the CPU cores a median of 7.7 busy | about a sixth more | larger inference batches, from more concurrent games or more simulations a request, as far as memory allows |
| The same with 30 concurrent games and network updates of 50 training steps (24 November) | the inference server, busy 94%, in inference batches of about 71 states, at about 7,600 network evaluations a second between network updates and 7,300 with them; the CPU cores a median of 8.4 busy | about as much, about 7,700 | a cheaper inference server and a cheaper engine together; fewer network evaluations a game, as the fast searches that count a reused tree's visits ask for since 25 November ([Q-023](../questions.md#answered)) |
| The same with 25 concurrent games in 5 game processes, under the allowance of 8 cores (25 November, the training run at 256×16) | the inference server, busy about 93%, in inference batches of about 57 states, at about 6,800 network evaluations a second between network updates; the CPU cores a median of 7.8 busy | about as much | a cheaper inference server and a cheaper engine together; fewer network evaluations a game |

The CPU cores' rates are inferred: the CPU cores of the allowance then, 9 until
25 November 2026, less the inference server's process, divided by the game
processes' CPU time per network
evaluation, against the network evaluations a second measured in training or,
at 512×16, in replayed forward passes
([64×2](../archive/records/one_network_comparison_2026_11_17.md#speed),
[256×8](../archive/records/search_in_cpp_2026_11_19.md#the-matched-runs),
[512×16](../archive/records/compiled_forward_2026_11_18.md#speed)). At 256×8 and
512×16 that CPU time is the C++ search's, 0.98 ms a network evaluation.

The 256×16 rows were measured in self-play at the sizes taken from AlphaZero and
KataGo, 25 minutes each with 48 concurrent games
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)). With one
simulation a request an inference batch held about half the games' states, 24,
and the game threads waited for the inference server 81% of their time. With
8 simulations a request the same games filled inference batches of about 125
states, which the GPU answers for about half the cost a state, and the
inference server hands each one to the GPU while it sends the last one's
replies (section 9.2). Then the CPU cores, at the allowance, set the pace, and
a network evaluation cost the game processes about 1.5 ms of CPU: at the
search's 800 simulations and no depth limit a simulation lists the legal
actions of a new state each time, and listing took about half the engine's
time in a game process's stack samples. With 24 concurrent games and the
engine's lighter bookkeeping (below), the inference server answered as many
network evaluations a second as with 48, in inference batches of about 54
states, and limited again: a network evaluation cost the game processes
1.13 ms of CPU, a quarter less, as their threads ran on performance cores 91%
of their time against 79% with 48. With 30, in inference batches of about 71
states, the inference server answered about an eighth more, busy 94%, and the
CPU cores, a median of 8.4 of the 9 busy, could have fed only a little more:
under the allowance of 9 cores then, the Mac's GPU and the CPU cores limited
self-play together, at about 7,600 network evaluations a second. Under the
allowance of 8 cores, 30 concurrent games in 6 game processes kept a median of
8.3 cores busy in the first 24 minutes of the training run of 25 November, too
many, and 25 in 5 processes a median of 7.8 in their first 14 minutes, at about
6,800 network evaluations a second between network updates. As its games grew
longer and heavier the load of those 25 rose to 9 cores by the afternoon, and at
17:34 the run went on with 20 games in 5 processes, at about 6,900 network
evaluations a second and a median of 7.7 cores in its first minutes
([list of runs](../archive/runs.md), `training-256x16-2026-11-25`). With the
inference server busy, fewer concurrent games lower the rate only a little, so
they lower the load less than in proportion (inferred).

A cheaper inference server pays until the CPU cores limit. At 256×8 the compiled
layers made it about a tenth cheaper in the inference batches of steady play
(below), and it had room in its own work beyond them: in training an inference
batch of 60 states took it about 14.0 ms as written and 12.5 ms compiled, while
the forward pass alone, replayed from saved inference batches, takes 9.4 ms as
written and 7.4 ms compiled, and reading the inference requests, replying and the
GPU cache clears took about 1 ms more
([as written](../archive/records/concurrent_games_gpu_2026_11_18.md#the-inference-servers-time-by-inference-batch-size),
[compiled](../archive/records/compiled_layers_126_games_2026_11_18.md#results)).
Most of the remaining 3.6 ms as written, and 4.1 ms compiled, is the GPU's graph
framework compiling: in a profiled training iteration with the compiled layers,
compiling graphs took about 23% of the inference server's time, about 2.6 ms of
an inference batch of 45 states, and the rest of the gap was slower work beside
the busy game processes
([record](../archive/records/inference_server_profile_gpu_2026_11_18.md)).
Without the operation that caused most of that compiling, an inference batch of
steady play took about 23% less time in training, and then the CPU cores
limited (below, fewer graph compiles).
Self-play that never stops does not make the inference server cheaper but keeps
its inference batches full: in a training iteration, fewer games are left to fill
them as games end, which cost the 126-game run 9.7% of its decisions an hour.
On the GPU at 256×8 it did 8.7% more self-play per wall-clock hour than
alternating training iterations, though its network updates ran three times as
long beside self-play (section 9.2).

A cheaper engine pays little by itself while the inference server limits. Its
game threads would come back from the engine sooner, but at 256×8 on the GPU they
already come back in time for their turn, every second inference batch (above,
where an inference batch's states come from), so the inference batches would not
grow. At 64×2 on one CPU core they come back late more often, and the inference
batches hold about 10 states of a possible 12; but there an inference batch's
cost is mostly the network's arithmetic, about 0.14 ms a state beside 0.27 ms for
the whole inference batch (section 9.2), so inference batches of 12 states would
cost only about 3% less a state (inferred). The engine work of 16 November raised
decisions per hour by 26% when inference batches held about 5 states of a
possible 12, far below the most they can hold (section 9.2). A cheaper engine
still pays in two ways. The CPU cores it frees can run more concurrent games,
which fill larger inference batches on the GPU. And once the inference server is
cheap enough, the CPU cores limit, and from there each cheaper simulation pays
in full: at 256×8 on the GPU that point has come, since the game processes keep
about 8 to 9 CPU cores busy with 126 concurrent games. On a faster GPU the
engine's cost sets how many CPU cores keep it busy (below).

**The inference server's levers.** The inference server has three levers, which
weigh differently on the two devices. Larger inference batches gain little on one
core beyond about 16 states, and much on the GPU: at least up to 256 states for
the small networks, and up to about 64 for 512×16. Fewer PyTorch calls, or
smaller call overheads, gain little on one core, where a call overhead is under
a microsecond and an inference batch is mostly FLOPs, and most on the GPU in
small inference batches of small networks, where the call overheads are most of
a forward pass's time.
Cheaper arithmetic gains on one core in any inference batch, but on the GPU only
in large inference batches of large networks, where the arithmetic fills it. From
256×8 on the network needs the GPU, so there the inference server's speed is the
GPU's, and these levers are what would raise it. The levers take the forms below,
beside two changes around the forward pass: leaner request handling and a second
inference server. The first, fewer PyTorch calls, came with one network for all
three alliances on 18 November; the second, compiling, is built for the zone and
position layers as a setting; and more concurrent games, for larger inference
batches, are a setting too. Since 24 November two more fill and feed the GPU:
several simulations in one inference request
([section 4.7](#47-more-detail-on-the-search)), which make inference batches
larger for the same concurrent games, and overlapped inference batches (section
9.2), which hand the GPU the next inference batch before the last one is read
back; at 256×16 with KataGo's search the two together took the inference server
from 2,761 network evaluations a second, busy 95%, to about 6,100, busy 73%
(above). The others are not built. Half precision was
tried on real inference batches saved from a training iteration and did not pay
as it stands; which of the others pay, and how much, is open:

- **Fewer PyTorch calls.** One network for all three alliances makes a forward
  pass's PyTorch calls one network's, 138 at 64×2 on one core. A network for
  each alliance makes 247 when an inference batch holds states of all three: 44%
  to 47% of its PyTorch calls, at sizes from 64×2 to 512×16, split the forward
  pass's vectors by network, call each network's linear layer on that network's
  part and join the results (`_by_network` in `studies/campaign/neural.py`;
  [record](../archive/records/compiled_forward_2026_11_18.md#pytorch-calls)).
  The same states through one network took 15% less time on one core and 15% to
  38% less on the GPU
  ([record](../archive/records/network_split_2026_11_17.md)), and in matched
  training runs on the Mac one network played 21.6% more decisions an hour
  ([record](../archive/records/one_network_comparison_2026_11_17.md#speed);
  section 8.4). Two ways to keep three networks with fewer PyTorch calls did not
  pay. A *grouped matrix product*, one PyTorch call that multiplies each
  network's states by that network's own weights, cut a three-alliance forward
  pass of the 64×2 network from 258 PyTorch calls to 176, but on one core real
  inference batches were no faster, and on the Mac's GPU PyTorch's grouped
  product, the private function `torch._grouped_mm`, is about twice as slow as
  the split ([record](../archive/records/grouped_layers_2026_11_17.md)). A
  *padded product*, one standard batched matrix product (`torch.baddbmm`) with
  each network's states padded with empty ones to the largest network's count,
  would double the states and the arithmetic, since the Axis decides at two
  thirds of the states; a stand-in for it was slower than the split from 60
  states on, by 12% to 66%
  ([record](../archive/records/network_split_2026_11_17.md)).
- **Smaller call overheads: compiling.** PyTorch's compiler, `torch.compile`,
  reads a set of PyTorch calls once, ahead of the forward passes it serves, and
  writes routines that each do the work of several PyTorch calls, such as a
  linear layer's matrix product, its GELU activation function and the addition
  after it. Compiled code pays fewer call overheads and moves its numbers through
  memory fewer times. Its routines work best for arrays of fixed sizes, while a
  forward pass's arrays change size with the inference batch size. With
  `--compiled-forward` the inference server compiles one network's zone and
  position layers, from the zone vectors through the message-passing layers to
  the state vectors and the values, for fixed numbers of states, the *state
  buckets* 1, 2, 3, 4, 6, 8, 10, 12, 16, 20 and so on up to 512, each at most a
  third more than the one below (`STATE_BUCKETS` and `compiled_state_layers` in
  `studies/campaign/neural.py`). An inference batch is padded to the next bucket
  with empty states, whose zone and position vectors start at zero, and each
  bucket is compiled when an inference batch first needs it. The parts whose
  sizes follow the legal actions, the embedding lookups, the actions' vectors and
  the policy readout, run as written, and a network for each alliance never
  compiles, since each network's count of states would set its own array sizes.
  On the saved inference batches, the compiled layers took 6% to 9% less time per
  inference batch on the Mac's GPU than the same layers as written, at 256×8 and
  512×16 as saved, about 9 states, and 21% to 24% less merged 8 at a time, about
  60 states. At 64×2, where the layers they compile are a smaller part of the
  time, they were 9% slower on the GPU and about as fast on one core
  ([record](../archive/records/compiled_forward_2026_11_18.md#speed)). In
  training at 256×8 on the Mac's GPU, with 63 concurrent games whose inference
  batches held about 24 states, two matched pairs of training iterations played
  4.6% more decisions an hour with the compiled layers on average, while two
  runs of one setting differed by 5% to 6%, so no gain was established there
  ([record](../archive/records/gpu_training_compiled_2026_11_18.md)). With 126
  concurrent games, whose inference batches hold about 60 states in steady
  play, the compiled layers pay: inference batches of 40 to 80 states took 8% to
  12% less time than in two runs with the layers as written, which differed by
  4% at those sizes, and the compiled run played 7.9% more decisions an hour
  while playing than the two runs' mean, 11.2% more while all the games played
  ([record](../archive/records/compiled_layers_126_games_2026_11_18.md)). Their
  outputs equal the uncompiled ones up to rounding. Compiling the buckets an inference
  batch first needs takes time: with PyTorch's compile cache empty, about 17
  seconds for the buckets of the inference batches as saved at 256×8, 36 seconds
  merged 8 at a time at 512×16, and a minute on one core at 64×2. PyTorch keeps
  the compiled code on disk, and a later run starts with it. The setting is off
  unless given. Fewer passes through memory matter most on the GPU, where the matrix
  products are only 41% to 45% of a forward pass's time at every size, and the
  rest is operations that each read and write whole arrays with little
  arithmetic, such as additions, GELU and joins of vectors side by side; at
  512×16 the per-border work of the message-passing layers alone, along each
  state's 160 borders, is 28% to 32%
  ([record](../archive/records/network_split_2026_11_17.md#where-the-gpus-time-goes)).
  Compiled whole and as it was written, the forward pass had never been faster:
  PyTorch compiled it again for each new mix of states, and larger inference
  batches made it write GPU code that did not build
  ([record](../archive/records/coordinator_rounds_2026_11_17.md#compiling)).
  The actions' vectors and the policy readout are not compiled yet. On an NVIDIA
  GPU, such as the Windows PC's (section 9.2), a *CUDA graph* goes further:
  PyTorch records a forward pass's PyTorch calls on the GPU once, and each later
  forward pass of the same inference batch size replays the record with a single
  call overhead; it has not been tried.
- **Fewer graph compiles on the Mac's GPU.** On the Mac's GPU PyTorch runs many
  operations as graphs of Apple's MPSGraph framework, which compiles a graph
  once for each shape of an operation's arrays and keeps it until the GPU's
  caches are released, every 2,048 forward passes and training steps, and every
  5 training steps of a network update (section 9.2). Some arrays of a forward
  pass have a row for each legal action of the inference batch, a number that
  changes with nearly every inference batch, so their operations compile again
  and again. In a profiled training
  iteration at 256×8 with 126 concurrent games, compiling took about 23% of the
  inference server's time; 71% to 79% of that was one `Tensor.repeat`, which
  copies the actions' vectors once for each level of the hierarchical softmax
  (`_readout` in `studies/campaign/neural.py`, section 6.8), and about a fifth
  the matrix products of the layers that read the actions' vectors
  ([record](../archive/records/inference_server_profile_gpu_2026_11_18.md)).
  Since 18 November the readout adds the actions' vectors to their groups one
  level at a time, with no copies, which gives the same priors, up to float
  rounding on the GPU. In profiled training iterations an inference batch of
  steady play then took about 23% less time, compiling fell to about 6% of the
  inference server's time, all of it the matrix products, and the run played
  about 29% more decisions an hour while playing
  ([record](../archive/records/readout_without_repeat_2026_11_18.md)). Padding
  the actions' arrays to fixed lengths, as the compiled layers pad the states,
  would avoid most of the rest; it is not built. On one CPU core these
  operations compile nothing.
- **Cheaper arithmetic: half precision.** The network computes with numbers of
  32 bits, which keep about 7 significant digits; that is the float rounding of
  section 6.3. *Half-precision* numbers take 16 bits and keep about 3. A forward
  pass in half precision moves half as many bytes, and many GPUs compute with such
  numbers faster, but its outputs differ from the 32-bit ones by much more than
  rounding, so it would be checked like a change of the network. Under PyTorch's
  automatic mixed precision, which does the matrix products in 16 bits and keeps
  sums and normalizations in 32, the saved inference batches ran 5% to 23% slower
  on the GPU, since the conversions add PyTorch calls, while priors moved by at
  most 0.00023 and values by at most 0.10; on one core bfloat16, another 16-bit
  format, made them 92% slower ([record](../archive/records/coordinator_rounds_2026_11_17.md#half-precision)).
- **Leaner request handling.** Outside the forward pass, the inference server
  reads the inference requests' notes from the pipes, collates the inference batch
  in Python, turns the outputs into priors one state at a time and sends the
  replies through the pipes as short binary messages: its request handling
  (section 9.2). In a
  training iteration timed with the profiler on 17 November collating took 13%
  of the inference server's time, and the rest of the request handling 6%
  ([record](../archive/records/coordinator_rounds_2026_11_17.md#the-training-batch)).
  Writing the replies into shared memory, turning all the states' outputs into
  priors at once, and collating in the engine's C++ with fewer copies would
  shorten that part of an inference batch.
- **Larger inference batches.** More concurrent games fill larger inference
  batches, each game with its search tree in memory, and so would a search that
  asks for several network evaluations at once (both above, where an inference
  batch's states come from). More concurrent games need only a setting,
  `--games-per-process`. At 256×8 on the Mac's GPU, 126 concurrent games instead
  of 63 doubled the inference batches, to 48 states on average, cut the
  inference server's time a state by a quarter, from 323 µs to 239 µs, and
  played 33% more decisions an hour. Memory at the sampled peak rose from 8.0 GB
  to 12.5 GB, and the game processes went from 4.4 CPU cores to 6.2 and waited
  for a free CPU core as long as they computed
  ([record](../archive/records/concurrent_games_gpu_2026_11_18.md)). On the GPU
  the inference server's CPU core could also collate the next inference batch
  while the GPU computes the current one; now it waits for each forward pass's
  outputs before its next inference batch. In
  alternating training iterations, a training iteration's end empties its
  inference batches too, since its last games play alone; self-play that never
  stops has no such end (section 9.2).
- **A second inference server**, serving half the game processes, would add
  capacity without making an inference batch cheaper: each inference server would
  find about half as many states waiting, and smaller inference batches cost more
  per state. It was not built on 14 November, when the cores were nearly all busy
  ([record](../archive/records/coordinator_one_pass_2026_11_14.md#other-ways-considered));
  since the engine work of 16 November about 2 of the 9 are idle (section 9.2).

Each form can be checked on real inference batches saved from a training
iteration (`tools/profile_coordinator.py --save-every`) and replayed through the
inference server's code on one core or on the GPU, with a network of any size, as
saved or merged into larger inference batches: the replay times each part of an
inference batch's handling and compares two versions' replies
(`tools/replay_coordinator_rounds.py`; with `--networks one`, one network
evaluates all the states). `tools/time_forward_operations.py` times each
operation of a forward pass on such inference batches, and
`tools/benchmark_network_sizes.py` times forward passes of sampled states, as
for the rates above.

**The engine's levers.** The game processes have levers of their own, which
act on the CPU time they spend for each network evaluation: 0.98 ms at 256×8 on
the GPU with 126 concurrent games since the search runs in C++
([record](../archive/records/search_in_cpp_2026_11_19.md#the-matched-runs)).
Inside the engine, about 65% of the time is allocating memory, building,
copying and comparing strings, copying memory and looking up maps (section 9.2),
much of it because units, facilities, battles, railroads, construction
projects, repair jobs and the details of actions are still held by name and as
JSON ([names held as numbers](../engine/names.md#what-is-still-a-name)), and
every copy of the game copies them. The levers, with the CPU each would take out
of a network evaluation, worked out from the stack samples' shares
([record](../archive/records/search_in_cpp_2026_11_19.md#where-a-game-threads-time-goes-now))
and not measured, except the first, which is built:

- **The search in C++, built** ([section 4.7](#47-more-detail-on-the-search)).
  An *engine call* is a call from Python into the engine, such as listing a
  state's legal actions; it gives up Python's lock while the engine works and
  takes it back to return (`NativeCampaignEnv::call` in
  `src/python_bindings.cpp`). The Python search made about 27 engine calls for
  each network evaluation, 12.5 of them for the state's planning key, and its
  game threads waited for Python's lock more than half their time; its Python
  took 0.59 ms of a network evaluation's 1.71 ms
  ([record](../archive/records/game_processes_gpu_2026_11_19.md#a-game-threads-cpu-per-network-evaluation)).
  The C++ search makes one engine call a decision. In matched training
  iterations it cut the game processes' CPU per network evaluation from
  1.62 ms to 0.97 ms, 40%, and their time in the operating system's kernel from
  11.9% of their CPU to 2.3%, and it played 12.5% to 16.8% more decisions an
  hour while playing, as many more as the inference server allowed
  ([record](../archive/records/search_in_cpp_2026_11_19.md)).
- **The rest of the names as numbers.** Units, facilities, battles, railroads,
  construction projects and repair jobs held by number, and the details of
  actions as typed fields instead of JSON, as zones, nations, unit types and
  marks already are. The names work of 16 November took 23.9% of the
  instructions out of a searched game
  ([names held as numbers](../engine/names.md#1-why-numbers)); taking half of
  today's allocation, string and map work out of the engine would save about
  0.3 ms, a third of the CPU. Play stays the same, which
  `tools/compare_engine_builds.py` checks.
- **Encoding without strings.** The encoder ranks units that look alike by a
  text signature built for every unit, and looks features up in hash tables
  keyed by strings (`unitSignature` and `rankUnits` in `src/zone_encoding.cpp`);
  the two took about a third of its time in the 19 November profile
  ([record](../archive/records/game_processes_gpu_2026_11_19.md)). Encoding
  takes about 0.17 ms, so numbers instead would save up to about 0.06 ms, 6% of
  the CPU, and leave the network's input exactly as it is.
- **Fewer and lighter copies.** The search copies the whole game at each new
  state of its tree, and the naval-route and landing checks copy the whole state
  for every stop they probe (`validateNavalRoute`, `engagementKeepsLanding` in
  `src/naval_movement.cpp`). Copying and destroying whole states take about
  0.17 ms, 17% of the CPU; copies that share the parts an action leaves
  unchanged, and checks that work on the state as it is, would take out part of
  that. One part is built: since 24 November a search copy leaves the game's
  event history behind but for its last event (`EventLog::LeftBehind` in
  `include/game/campaign.hpp`; no rule reads it), where a copy late in a game
  used to copy about 1,500 events' pointers, a sixth of the copy's memory.
- **Lighter bookkeeping per action, built on 24 November.** Listing legal
  actions wrote every legal action as canonical JSON, which playing an action
  compared with the action played: 5% to 7% of the engine's time in the stack
  samples of 24 November
  ([record](../archive/records/self_play_speed_256x16_2026_11_24.md)). Now an
  action that is one of the listed actions themselves, as the search plays
  them, is legal as it is, and only an action from elsewhere, from Python or a
  replay, is written out and compared with the listed action of its identity
  (`allowedBy` in `src/campaign_runtime.cpp`). With the history left out of
  search copies (above), 40 random games played the same with 8.2% fewer
  instructions in listing a state's legal actions, and 4 games searched as in
  training the same with 3.6% fewer instructions in all, their network
  evaluated in the same process.
- **Starting each game from a prepared copy** instead of reading the scenario
  again: 1.4 seconds a game, about 0.03 ms a network evaluation, 2.6% of the
  CPU.

What they pay depends on the inference server. At 256×8 on the GPU with 126
concurrent games it limits alone since the search runs in C++, busy about 97% of
the time, and the CPU cores keep a median of 6.5 busy (above), so these levers
would pay nothing there: they would only lower the CPU cores' load. More
concurrent games fill larger inference batches, which the GPU answers more
cheaply a state, until the CPU cores limit again: at 0.98 ms a network
evaluation the allowance of 8 cores feeds about 7,600 network evaluations a
second, about 1.3 times the 5,800 measured (inferred). Measured, 252 concurrent
games played
18% more decisions an hour than 126 while all the games played, with the CPU
cores at a median of 7.85, and 378 did not fit beside the Mac's other programs
(below). So at 256×8 the engine's levers pay again only
with more concurrent games; at 512×16, where the GPU's forward pass limits
(above), they pay nothing; on a faster GPU the engine's cost sets how many CPU
cores keep it busy.

**When memory would limit.** The allowance counts the run's processes by their
physical footprints, as Activity Monitor does, which count memory that macOS
has compressed at its full size. On 6 December 2026, its replay buffer full,
the training run at 256×16 held 12.2 GB in its part `6-air-landing-fix`, and at
the most 13.7 GB
([record](../archive/records/run_memory_2026_12_06.md)):

| Part | Memory | What it holds |
| --- | ---: | --- |
| The training process's GPU memory | 4.75 GB | the live network, its gradients and Adam's two running averages, the networks of the two opponent slots, and the blocks of memory the GPU's caches keep |
| The replay buffer | 3.60 GB | 150,000 training samples of about 24 KB each |
| The rest of the training process | 0.92 GB | Python, the run's manifest and the results of games not yet trained on |
| Five game processes | 2.95 GB | each the engine, its four games with their search trees, and PyTorch |

So the allowance had room. The Mac as a whole did not: its other programs, a
browser, web development servers and Claude's apps among them, held most of the
rest of its 36 GB, macOS held 21.1 GB of compressed memory in 11.1 GB, and
6.5 GB of its 8 GB of swap were in use. macOS compresses memory that is not
touched, and a network update touches a few percent of the replay buffer: more
than half of the training process's memory outside the GPU was compressed or in
swap, and almost none of the GPU's. So on macOS the supervisor watches the
memory of the whole Mac as well as the run's own: it asks the run to stop
safely when macOS's memory pressure stays critical for 10 seconds or when the
swap in use grows by 4 GB above its level when the training process started
(`machine_memory` and `supervise` in `tools/supervise_campaign_training.py`;
[long unattended runs](../../studies/campaign/README.md#long-unattended-runs)),
starts it again a few minutes later, and says why in its status file. It did so
five times in the part before, `5-opponent-pool`, from 30 November to
5 December.

**What could be given back,** measured on 6 December and left unbuilt on
7 December, since memory is not yet a constraint
([record](../archive/records/run_memory_2026_12_06.md); Q-031 in
[the answered questions](../questions.md#answered)):

- **About 1 to 2 GB of the GPU's memory.** At the end of a network update the
  training process releases the GPU's caches (`finish_update` in
  `studies/campaign/run.py`), but the gradients of the update's last training
  step stay until the next network update's first training step sets them to
  none (`CampaignLearner.update` in `studies/campaign/learning.py`), and the
  80 MB they hold keep the blocks of GPU memory around them from being given
  back. In a separate process with a network of the run's size and real
  training samples, the GPU's memory between network updates stayed at 2.5 to
  3.6 GB as the program does now, and at 1.4 GB with the gradients set to none
  before the release, which cost the training steps no time.
- **About 3 GB of the replay buffer.** A training sample's network input is 13
  arrays of 32-bit integers, 16.3 KB on average, and its search target a list
  of Python numbers; in memory a training sample takes about 24 KB. In the
  narrowest integer widths the network input takes 5.9 KB, and compressed alone
  with zlib 1.9 to 2.7 KB. Unpacking a minibatch of 256 compressed training
  samples took about 6 ms, against about 215 ms for its training step. As macOS
  compresses most of the replay buffer already, this would give back less of
  the Mac's memory than of the run's count.
- **About 0.7 GB in the game processes.** A game process imports the learning
  code to play its games (`_play_game` in `studies/campaign/episode_workers.py`),
  and with it PyTorch, which adds 144 MB to the process, though the inference
  server makes its network evaluations.
- **Not the peaks of network updates.** A training step on a minibatch of 256
  took the GPU's memory to about 4.9 GB. Forming its gradient from four
  quarters of the minibatch kept it at 2.7 GB, but left 2.4 GB between network
  updates instead of 1.4 GB and made the training steps about two thirds slower.

Together the first three would take the run from about 12 GB to about 7 GB by
the supervisor's count (inferred).

**How memory grows with the settings.** A concurrent game holds its search
tree and about 70 MB besides
([record](../archive/records/memory_in_training_2026_11_18.md)). Since search
copies left the game's history behind on 24 November, a search tree takes about
133 KB a node and about 1.25 nodes a simulation, about 1,000 nodes for 800
simulations ([record](../archive/records/self_play_speed_256x16_2026_11_24.md)).
The run's five game processes held about 150 MB for each of their 20 concurrent
games, more than one search of 150 simulations makes, since a game keeps its
tree from one decision to the next and searches 800 simulations at the
decisions kept as training samples. For searches of one length, beside a
training process of 9.3 GB as above, the 20 GB hold (inferred):

| Simulations per decision | Search tree | Memory per concurrent game | Concurrent games in the rest of 20 GB |
| ---: | ---: | ---: | ---: |
| 64 | about 11 MB | about 80 MB | about 130 |
| 150 | about 25 MB | about 95 MB | about 110 |
| 256 | about 43 MB | about 115 MB | about 95 |
| 800 | about 133 MB | about 200 MB | about 50 |
| 1,600 | about 270 MB | about 340 MB | about 30 |

With longer searches memory limits how many games play at once, and so how
full the inference batches are. Several simulations in one inference request,
built on 24 November (section 4.7), fill them from fewer games: at 256×16 with
KataGo's search, 24 concurrent games with 8 simulations a request played as
fast as 48 and held 4 to 6 GB while they played, where 48 peaked at 20.0 GB and
the Mac swapped
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)). A tree
could also keep fewer copies of the game: in nine searches of 800 simulations
on 6 December, 58% of a tree's nodes were reached by one simulation, whose
saved copy no later simulation of that search copied again, so a tree that
saved a copy only at a state a second simulation reaches would take about half
the memory, and play an action again where a later simulation does reach such a
state (inferred). The replay buffer grows with its capacity: a million training
samples would take about 24 GB as the program keeps them now. The network is
small beside them: 512×16 has about 55 million parameters with its embedding
tables, about 0.9 GB with their gradients and Adam's two running averages
(section 8.3), though on the GPU the blocks of memory around them can take more
(above). Two parts that grew with every game played were cut: the learner keeps
only the events of the current training iteration's games, which its progress
report reads (`action_history` in `studies/campaign/learning.py`, cleared by
`train` in `studies/campaign/run.py`), where at about 2 MB a game they would
fill the allowance within days
([record](../archive/records/memory_in_training_2026_11_18.md)); and the
training process takes each finished game's result off its list as it reads it
(`keep_playing` in `studies/campaign/run.py`), where keeping them grew it by
about 1.25 GB an hour
([record](../archive/records/training_process_memory_2026_11_20.md)). One part
still grows with every game played: the run's manifest keeps a summary of every
game (`runner` in `studies/campaign/run.py`), about 5.7 KB a game in
`manifest.json` ([record](../archive/records/replay_memory_2026_12_05.md)). On
the Windows PC, which allows 12 GB, memory limits about two and a half times
sooner.

Three things follow, inferred:

- **The engine is the main cost of a simulation.** A network evaluation takes
  about 1.3 ms of a core in the engine and 0.15 to 0.22 ms of the GPU at 256×8.
  Keeping the Mac's GPU busy, in inference batches of 64, takes about 13 cores for
  games at 64×2, 10 at 128×4, 6 at 256×8, 3 at 384×12 and 2 at 512×16: the 6 of
  the allowance keep it busy from 256×8 on, and all 10 performance cores would
  nearly keep it busy at 128×4.
- **Memory grows with the search.** A search tree holds about 0.17 MB per
  simulation, so at 800 simulations each concurrent game holds about 200 MB with
  its other working memory, and memory, not the GPU, sets how many games can fill
  an inference batch (above, when memory would limit).
- **What each part of a computer buys.** More cores, like a cheaper engine, raise
  the cores' line in the figure, and with it decisions per hour wherever the cores
  limit. A faster GPU raises its line and moves the crossing to larger networks,
  but helps only with enough cores to feed it, about one core for every 750
  network evaluations a second at the engine's cost of 16 November: a GPU ten
  times as fast as the Mac's would need about ten times the cores, unless the
  engine gets cheaper. Memory must hold a search tree for every concurrent game.

### 9.4 How the Campaign Observatory shows a game

The Campaign Observatory is a viewer for recorded games, apart from training. It
lets you stop a recorded game at any event and inspect both the board and the
decision facing the player there. Python prepares the recording.
The browser draws it with HTML, CSS, JavaScript and SVG.

**From play to replay.** On a fresh training run whose games are played inside
the training process (without `--episode-workers`), `--record-replay` writes a
`replay.jsonl` trace. It records the actual actions, resolved dice and search
statistics for the legal actions at each recorded decision. To turn the trace
into a viewable game, Python starts a separate copy of the C++ engine from the
recorded seed. It applies each action or dice event in order and checks the
resulting state against the trace. The exported JSON contains the scenario map,
the factions (nations and alliances), one initial state and a list of events.
Each event carries just the changes needed to advance the board, alongside its
action and search details or its dice record.
[Recorder](../../studies/campaign/learning.py) · [Replay
builder](../../studies/campaign/replay.py)

**From replay to screen.** A local Python server serves the selected recording and
the frontend files directly from `web/campaign_viewer/`. The browser loads the
JavaScript as native modules. The server can also follow a growing trace. With
*Follow latest* enabled, the browser checks every two seconds and the server
applies newly completed records. For offline viewing, the same Python module can
package the recording, board image, styles and scripts into one HTML file. [Server
and HTML export](../../studies/campaign/viewer.py) · [Launch
commands](../../web/campaign_viewer/README.md)

**How the browser draws a state.** The HTML defines the map, inspector,
timeline and analysis panels. The stylesheet arranges them. When you move the
timeline, `model.js` applies recorded changes from the current state or a
cached earlier one. In `app.js`, `seek()` compares the selected state with its
predecessor and redraws the panels. The SVG uses the pixel coordinates of the
China campaign board image. Each of the 31 land pins marks its printed territory
roundel, and each of the six sea pins sits inside its zone. Scenario connections
and recorded movement routes use the same pins. Zooming enlarges the board under
them. The labels keep a minimum screen size, adding location names, stacks by
nation and, zoomed in further, each nation's units by type as space allows.
Selecting a label opens its full location record at any
zoom. [Layout](../../web/campaign_viewer/index.html) · [Board
coordinates](../../web/campaign_viewer/map-layout.js) ·
[Styles](../../web/campaign_viewer/style.css) · [Replay
model](../../web/campaign_viewer/model.js) · [Rendering and
controls](../../web/campaign_viewer/app.js)

For example, at event 12 of the viewer's test game (seed 1951), its event journal
records Ma Clique joining KMT after the CCP attack, and the map's card for
Tsinghai now shows KMT possession. Going back one event restores Ma Clique. The
search panel looks forward from whichever board you select. If the next event is a
decision with saved search data, it shows the legal actions, the network's
priors, the simulations' visit counts and the action actually played. If the next
event is a dice roll, the combat and dice panel shows the outcome once you go
forward. [Replay example and checks](../../tools/verify_campaign_replay_viewer.mjs)

### 9.5 Playing a network yourself

A person can take one alliance and play a whole game against a network, in the
browser, on the Observatory's board. It trains nothing and measures nothing by
itself: it lets a person see how a network plays, and it saves each game in a
form later work can read, as the analysis of the owner's first game read it
([section 10](#games-against-a-person)). [Guide](../../web/campaign_viewer/play.md)

**One game, three alliances.** A local server holds one game, started from a
seed as a self-play game is (section 7.1). The person plays one alliance, and
the network of one model export (section 8.4) plays the other two. The server
goes through the game's states (section 2.2) one at a time: at a chance event
it has the engine roll the dice; at a decision of one of the network's
alliances it searches and plays the action; at a decision of the person's
alliance it waits for the person. [Server](../../studies/campaign/play.py)

**The same legal actions.** The person chooses from the list of legal actions
of section 2.3, through the adapter the search uses
(`studies/shared/campaign_adapter.py`), so nothing is open to a person that is
closed to a network, or the other way round. The page shows each legal action
as a sentence, grouped by the units that act, and marks on the board the zones
it touches; units a person cannot tell apart are shown as one stack, and a
choice is coloured by what it does, an attack red, a move yellow, a flight that
stays in the air blue, as the board colours the zone it aims at. Around the
list it shows what the game's state says of the person's turn: what the nation
has bought and is having built, the person's moves of the turn with the dice
and losses that followed, the battle a decision belongs to, which rolls pass a
research stage, why a phase cannot end yet, and why each of the person's units
that no legal action moves stays where it is
([guide](../../web/campaign_viewer/play.md#your-decision)).
It decides nothing about what is legal: the server plays an action only if the
engine lists it at that moment. A move of the person's can be taken back after
later ones: the server plays the game again from the last roll of the dice or
move of the network without it, and keeps of the later moves those the engine
still lists.
[Sentences](../../studies/campaign/action_text.py) ·
[The list](../../web/campaign_viewer/play-model.js) ·
[The page](../../web/campaign_viewer/play.js)

**The network's search.** The C++ search of section 4, set as a fast search of
self-play is (section 7.1): 150 simulations, counting the visits its reused
tree already holds, no exploration noise and no depth limit. It plays the most
visited action (section 4.5) in every game round, where self-play draws its
action from the visit shares in game round 1. The network runs in the server's
own process on the CPU, one state at a time, without an inference server
(section 9.2), so a game can be played beside a training run that has the GPU.
On one CPU thread of the Mac, beside a training run, a searched decision of the
256×16 network took 0.98 seconds on average in one game, and the longest wait
for the network, its actions of one game round, was 4 minutes
([record](../archive/records/play_server_2026_12_02.md)).

**What is saved.** After every action and every dice roll the server adds a
line to the game's move log, in the form a training run's game processes write
(`write_move` in `studies/campaign/learning.py`): the game's seed first, then
every action and every dice roll in order. With the seed they rebuild the game
exactly, because the game's own random stream rolls its dice. The log also says
which alliance the person played, for each action whether the person or the
network chose it, and at the end the three final scores (section 2.4). The
server saves the events too, as the Observatory draws them (section 9.4), with
the search behind each of the network's decisions, and at the end writes the
game as a replay. A game that was closed is rebuilt from its move log and goes
on from where it stopped.

For example, in the game with seed 19361941 in which the person's alliance was
the Axis, played on 2 December 2026 to check the page
([record](../archive/records/play_server_2026_12_02.md)), the 2nd event is the
network's decision for the Comintern, whether the CCP declares war on Japan: two
legal actions, declare or pass. Its search gave the declaration 119 of the 150
visits and the pass 31, and expected final scores of +23.5 for the Axis, −45.2
for the Allies and −76.7 for the Comintern; the server played the declaration.
The 59th event is the person's: an Infantry attacks Beiping from Rehe. The page
asked first, because the attack, tried on a copy of the game, put Japan at war
with the KMT and eight warlords (`PlayGame._new_wars`). In the move log the
network's action follows a line with its search's seed and settings, and the
person's action is marked `"by": "human"`.

## 10. Measuring strength

**What "held-out" means.** In machine learning, *held-out* means set aside from
training and reserved strictly for testing—like exam questions a student has
never seen while studying—so the test measures genuine skill rather than
memorizing training cases. **Held-out evaluation**
(`studies/campaign/evaluation.py`) holds three things out from training:

- **Held-out seeds (unseen dice).** A game's seed determines its random dice
  rolls. Training draws random 63-bit seeds; evaluation plays the fixed 24 prime
  seeds from 1009 to 1163 (`HELDOUT_SEEDS` in `studies/campaign/evaluation.py`),
  and `validate_heldout_seeds` refuses to run if any evaluation seed ever
  appeared in training. Reusing those same 24 seeds across checkpoints also lets
  us pair results seed by seed to cancel out dice luck; 24 games give half the
  standard error of 6.
- **Held-out opponents (unseen play style).** The tested network plays one
  alliance at a time against simple scripted opponents (`balanced` and
  `cautious`, `studies/campaign/baselines.py`) that training never plays
  against—even with historical opponent diversity ([Q-024](../questions.md#answered)),
  `balanced` stays strictly out of training so the network cannot overfit to
  exploits of the benchmark bot.
- **Frozen exam conditions.** The network's weights never update during
  evaluation, its searches have no exploration noise, and it plays the most
  visited action at every decision (section 4.5).

Held-out evaluation measures playing strength; it is not a network evaluation
(section 9.2). By contrast, [losses on fresh games](#losses-on-fresh-games)
below test each finished training game on new seeds *before* it enters the
replay buffer, but still against the training mix rather than an unseen
opponent.

**How the scripted `balanced` and `cautious` policies work.** Neither `balanced`
nor `cautious` came from training—both are short, hand-coded deterministic
heuristics (`baseline_distribution` and `scripted_policy` in
`studies/campaign/baselines.py`, version `campaign-active-baseline-v2`) with no
neural network and no lookahead search. At every decision, `baseline_distribution`
assigns each legal action a fixed priority score and picks the single highest
one (breaking ties by `action_key`):

- **Mandatory and routine steps first:** keeping captured land (130), placing or
  completing purchases (120), landing in-flight aircraft (110), beginning or
  progressing battles (100), recruitment rolls (90), advancing/repairing
  production (75), research (65), and influence rolls (60 plus up to 5 by spend).
- **Casualties:** always picks the cheapest legal unit (`100 − asset_value`).
- **Purchasing (`economy_purchase`):** fixed preference order—Infantry (60),
  Fighter (56), Artillery (52), Militia (45), everything else (15).
- **Land attacks and marching (`movement_route`):** moving into an enemy-held
  zone scores `80 + income − 5 × defenders` under `balanced` (or `− 15 ×
  defenders` under `cautious`); moving into friendly land runs a shortest-path
  search (`_distances`) toward the nearest non-friendly zone and scores
  `20 + 10 × steps_closer` (or `−10` if not closer). Because `end_phase` scores
  `0`, `balanced` attacks almost every adjacent enemy zone unless heavily
  garrisoned—which explains why scripted games average ~76–91 land battles.
- **Combat endurance, air/naval strikes, and interrupts:** `balanced` keeps
  fighting (`65`) through battle rounds 1–2 and retreats (`100`) only at round
  3+, takes interrupts (`+5`), scores air and amphibious attacks at `65`, and
  makes at most one sea sortie per ship per turn (`naval_start_move`, `30` with
  cargo / `10` empty, probing that an executable route exists). `cautious`
  retreats on round 1 (`100`), passes interrupts (`−5`), and scores air/naval
  attacks lower (`35`).

**How to read paired score comparisons (`+2.3 ± 2.0 (14/24)`).** Evaluation
records report checkpoint comparisons as three numbers computed over the same
24 held-out seeds (`uncertainty` in `studies/campaign/evaluation.py`, and
`mean_se` in the record scripts). For example, in the Axis seat against
`update-55` in the other two seats, `pool-189` minus `update-55` is
**`+2.3 ± 2.0 (14/24)`**
([head-to-head record](../archive/records/head_to_head_pool_189_vs_update_55_2026_12_01.md)):

- **How each pair is formed:** Both checkpoints play the same seat against the
  same opponents on each of the 24 held-out seeds, and we subtract the second
  checkpoint's final score from the first's on every seed—on seed 1009,
  `+26.30 − (+26.95) = −0.65`; on seed 1013, `+46.95 − (+37.25) = +9.70`; on
  seed 1019, `+31.25 − (+24.85) = +6.40`; and so on for all 24 seeds.
- **`+2.3` (mean difference in campaign points):** The average of those 24
  seed-by-seed differences. Positive means the first checkpoint scored higher on
  average; negative means the second did. One point is one point of the final
  wealth gap defined in section 1.2.
- **`± 2.0` (one standard error, the uncertainty on that average):** The spread
  of the 24 differences divided by √24 (`stdev / √24`). It tells you how much
  the 24-game average could wobble from dice and game-to-game noise alone; an
  approximate 95% confidence interval spans roughly two standard errors either
  side (`mean − 1.96 × SE` to `mean + 1.96 × SE`). As a quick rule of thumb:
  when the mean is about one standard error or smaller (`+2.3 ± 2.0`, ratio
  1.1×), the edge leans positive but 24 games alone cannot rule out luck; when
  the mean exceeds two standard errors (`+8.0 ± 2.8`, ratio 2.9×, or
  `+7.4 ± 1.6`, ratio 4.5×), the advantage is far above noise.
- **`(14/24)` (paired seed win count):** How many of the 24 seeds the first
  checkpoint beat the second on (here higher on 14 seeds, lower on 10). Reading
  the win count beside the mean guards against one freak blowout game
  masquerading as consistent improvement.

**Repeated-state guard.** Held-out evaluation stops a game after 20 visits to the
same full state and reports it as unfinished, with no final score.

**Held-out evaluation loops, night of 2 November.** In 3 of 26 games the trained
networks repeated one combat-phase action 20 times and were stopped; the
untrained networks never did in 39 games. The action was a patrol plane declaring
an attack it had already declared, which changed nothing: an engine loophole. A
search values an action that changes nothing exactly as the current state, so a
network that preferred the state to the likely battle chose it every time once
the noise was off. The engine stopped offering the duplicate (commit `68ebd15`),
and the fuzzer now flags any action that leaves the game unchanged (`b26511f`).
The lesson is general: search will find and use any action that does nothing, so
the engine must not offer one.

**Generation 0 is nearly passive with the noise off.** A fresh network, generation
0, gives every state the same values (section 6.9), so its search has little to go
on. On 14 November, the untrained networks playing one alliance against the
scripted opponents ended almost every phase at once. The Axis made 23 decisions a
game, against 338 for the scripted Axis. In self-play, with noise and the action
drawn from the visit shares, the same networks made 208 Axis decisions a game
([record](../archive/records/three_round_training_2026_11_14.md)). So comparing a
trained network with generation 0 compares it with a player that does almost
nothing. Over three game rounds, and over eleven on 18 November, it was the
best Axis player measured (see
[the objective](#is-the-final-wealth-gap-the-right-goal)); after 285
opponent-pool network updates the network of the training run at 256×16 scored
13.1 ± 3.0 points above its untrained network as the Axis
([record](../archive/records/training_256x16_pool_285_2026_12_02.md)).

A few games do not establish strength. The scripted opponents are simple
controls, not expert play.

### Games against a person

A person who plays a network on the play page (section 9.5) is a stronger
opponent than the scripted policies, and the game is saved whole, so it can be
read afterwards as a measurement: what the person did, what the network did in
reply, and what the network's action probabilities and values made of the
person's moves.

In the owner's first game, played from 2 to 8 December 2026 as the Axis against
the network after 333 opponent-pool network updates of the training run at
256×16, the owner's Japan prepared for three game rounds, invaded China from
game round 4, won all 23 land battles it began and took every land zone on the
map. The Axis ended at +110.95, where the network's own Axis ends self-play
games near +26, and ended at +29.25 when the same network played Japan from the
same seed. At the start of the game's
last Player Turn the network's values gave the Axis +45.1, where the wealth
then gave +111.0, and to 14 of the owner's 15 attacks from Rehe in game round
4 the network's action probabilities, asked as the Axis, gave less than a
choice at random would
([record](../archive/records/owner_game_axis_2026_12_08.md)). One
game says little about strength in general. It showed what the held-out
evaluations cannot, since no scripted policy prepares an invasion: how far one
outscores the network's Japan, and how little the network's Allies and values
make of it ([Q-033](../questions.md#open-questions)).

### Losses on fresh games

Between held-out evaluations, a run tracks how well its network predicts new
self-play games before learning from them. In self-play that never stops, each
game that ends is first scored by the network serving self-play on all of that
game's kept decisions—from game round 1 through game round 11—before those
training samples enter the replay buffer (`fresh_game_losses` in
`studies/campaign/learning.py`). Because the network has not trained on that
game yet, those games are *fresh*, separating genuine prediction from fitting
the replay buffer. Two numbers are kept, both defined in section 8.1 and both
lower when the network predicts better:

- **the value loss**, the mean over the three alliances of the squared
  difference between the network's values and the game's final scores divided
  by 100; a hundred times its square root is the typical miss in points of
  final score;
- **the KL divergence** of the network's action probabilities from the search's
  visit shares, zero only when the network already matches the search's split.

**Explained variance.** Raw value loss depends on how much the games' final
scores swing: a miss of 8 points is strong if games routinely vary by 20 points
and weak if nearly every game ends within 5 points of the same score. To put
value loss on a common scale, `summarize_games` in
`tools/compare_training_runs.py` compares it against the *variance* of those
same games' final scores (divided by 100, weighted by each game's kept
decisions and averaged across the three alliances), which is the exact value
loss of ignoring the board completely and always predicting the block's average
final score:

$$
\text{explained variance} = 1 - \frac{\text{value loss}}{\text{variance of the final scores}}
$$

- **1** means exact predictions of the final scores at every kept decision.
- **0** means no better than ignoring the board and always guessing the block's
  average final score.
- **Below 0** means *worse* than always guessing the average (for example, early
  in a run when the network's values are still biased or noisy).
- **Between 0 and 1** is the fraction of the final scores' squared spread that
  the network accounts for—for example, +0.50 means the network's squared value
  error is half that of always guessing the average. Because the average pools
  every kept decision from game round 1 onward, early game rounds—where later
  dice and choices have not happened yet—keep even a strong value head well
  below 1.

On 17 November one network's value loss was 18% higher than three networks',
but its games' final scores varied 21% more, so the two explained 15.4% and
13.1% of that variance
([record](../archive/records/one_network_comparison_2026_11_17.md#learning-on-each-game-before-training-on-it)).
`tools/compare_training_runs.py` reports both for each hour of a run.

**Why there is no "superhuman" target value for KL or loss.** Unlike supervised
learning on a fixed dataset, self-play targets move with the network, so no
threshold of policy cross-entropy, KL divergence or value loss proves strong
play:

- **Policy cross-entropy has a game-dependent entropy floor.** Because
  $H(\pi, p) = H(\pi) + D_{\text{KL}}(\pi \parallel p)$, even an optimal player
  has high target entropy $H(\pi)$ in wide movement or build phases (mean 65
  legal actions in this scenario,
  [game-size record](../archive/records/game_size_2026_11_24.md)) and under
  root exploration noise; in KataGo's superhuman Go runs, policy cross-entropy
  plateaus around ~1.8–2.3 nats rather than approaching zero, and playing
  strength keeps climbing long after the loss curves flatten. A low policy loss
  can just as easily reflect a collapsed, deterministic habit as strong play.
- **Search-to-prior KL divergence should stay small but non-zero while
  learning.** The logged KL divergence
  $D_{\text{KL}}(\pi_{\text{search}} \parallel p_{\text{net}})$ measures how
  much the 800-simulation search shifts the raw network's prior—not the
  update-to-update step-size KL penalized in policy-gradient methods such as PPO
  (which is typically kept around 0.01–0.05 nats). Very large search-to-prior KL
  (> 1 nat) means the prior is not guiding search well; KL collapsing toward 0
  early means search is no longer finding better moves than the prior (for
  example because the value head is flat or the prior is overconfident). During
  active learning, a non-zero band around ~0.15–0.40 nats indicates that the
  prior focuses search while search still supplies a real policy-improvement
  signal.
- **Value loss and explained variance are capped by dice and only test the
  current training distribution.** With hundreds of combat and recruitment dice
  rolls per game, even an exact value function has a nonzero error floor in
  early game rounds (high explained variance by late rounds, lower when pooled
  over rounds 1 to 11). A **buffer-to-fresh value loss ratio** near 1.0–1.7×
  signals that the network generalizes to unseen games from the same training
  mix rather than memorizing the replay buffer (compared with 3.3× when the
  buffer was too small, [record](../archive/records/replay_buffer_fit_2026_11_20.md)),
  but it does not guarantee strength or value calibration against outside
  opponents. In the 256×16 training run, fresh-game explained variance rose from
  near 0 around network update 55 to +0.41 around network update 138 and
  +0.50–+0.56 around network updates 139 to 230 while the Allies' held-out score
  against the scripted balanced policy fell by 33.2 points at update 138 and
  remained 25.7 points below update 55 at update 230, and the Comintern fell
  9.9 points below update 55 even as its self-play score climbed 7.2 points
  ([update-138 record](../archive/records/training_256x16_update_138_2026_11_27.md),
  [update-230 record](../archive/records/training_256x16_update_230_2026_11_28.md);
  similarly after 93 and 189 opponent-pool updates, where fresh policy KL fell
  monotonically from 0.333 to 0.282 nats and Axis rose to a new high of +24.3
  while Allies and Comintern remained −28.7 and −13.8 below update 55 against
  scripted `balanced`, even though a 192-game matched neural head-to-head showed
  `pool-189` beating `update-55` in all three seats (+3.8 Axis, +7.4 Allies,
  +2.1 Comintern), demonstrating that the scripted drop was opponent-style
  distribution shift rather than loss of neural skill
  ([pool-93 record](../archive/records/training_256x16_pool_93_2026_11_30.md),
  [pool-189 record](../archive/records/training_256x16_pool_189_2026_12_01.md),
  [head-to-head record](../archive/records/head_to_head_pool_189_vs_update_55_2026_12_01.md);
  by 285 opponent-pool updates fresh KL hit 0.278 nats, explained variance
  reached +0.411, and held-out Allies surged +16.2 ± 5.2 to −47.6 while Axis
  held +23.3 with all 24 seeds positive,
  [pool-285 record](../archive/records/training_256x16_pool_285_2026_12_02.md);
  and by 573 opponent-pool updates fresh KL reached 0.246 nats with value miss
  down to 6.75 points and explained variance +0.448, while held-out Comintern
  surged +15.5 ± 3.0 to −82.5 (+8.5 ± 3.4 above scripted, matching update 55
  with a record 1.92 CCP land zones), Axis held +20.1 with 45.1 air flights a
  game, and Allies swung back down −14.5 ± 5.0 to −62.1 as single-checkpoint
  off-policy war-declaration and interrupt habits flipped,
  [pool-573 record](../archive/records/training_256x16_pool_573_2026_12_04.md);
  and by 634 opponent-pool updates fresh KL dropped further to 0.235 nats with
  explained variance +0.451, and all three seats clicked together against
  scripted `balanced` — Axis hitting a new project record of +27.2 (+33.9 ± 5.1
  above scripted, 23/24 seeds; +5.8 ± 2.4 above update 55), Allies rebounding
  +9.9 ± 5.1 to −52.3 (23/24 single war declarations, record 9.58 artillery
  pairings/game), and Comintern holding −84.4 (+6.6 ± 3.5 above scripted, 19/24
  seeds),
  [pool-634 record](../archive/records/training_256x16_pool_634_2026_12_05.md)).

In practice, fresh-game losses, KL divergence and the buffer-to-fresh ratio are
**health checks** (showing that optimization is stable, not diverging and not
memorizing the replay buffer), while actual strength—and whether a network is
approaching superhuman play—can only be established by held-out matches against
strong outside opponents and tournament ladders across checkpoints.

## 11. Known gaps and open questions

Known gaps are parts of the system that are missing, broken or unmeasured. Open
design questions are choices the design made without testing the alternative;
each says what the design does now, what the alternative would be, what is
measured and what would settle it.

### Known gaps

- **Some details are summarized, not named.** Tests check the names the
  engine's source writes, and in 480 random games no name falls into an "other"
  feature. But a mark's argument other than a place or a nation, such as which
  railroad was damaged this turn, is counted for the whole state, and a battle
  note's numbers are added into one feature value. See
  [names the encoder doesn't know](network_input.md#keeping-the-lists-complete).
- **Heap corruption.** A defect in a game process's native code damages memory,
  and it is not found (Q-012 in [the answered questions](../questions.md#answered)).
  In about 35.8 hours of
  play of 252 concurrent games with the search in C++, from 19 to 21 November,
  six game processes aborted on memory being freed that had not been
  allocated, all while freeing the game copies of search tree nodes. Before the
  second abort, two games of that process failed the engine's state check with a
  zone number that names no zone; before the others, none had failed
  ([first record](../archive/records/game_process_crash_2026_11_20.md),
  [second record](../archive/records/second_game_process_crash_2026_11_20.md),
  [third record](../archive/records/third_game_process_crash_2026_11_20.md),
  [fourth record](../archive/records/fourth_game_process_crash_2026_11_21.md),
  [fifth record](../archive/records/fifth_game_process_crash_2026_11_21.md),
  [sixth record](../archive/records/sixth_game_process_crash_2026_11_21.md)).
  On 21 November training stopped for it to be looked for: about 8,000
  decisions under ThreadSanitizer and 21,000 under AddressSanitizer, with every
  position encoded and with the network choosing moves, found no data race and
  no memory error, so the defect is not on a path that every game reaches
  (inferred), while the crashes came about once every 2.9 million decisions
  ([record](../archive/records/crash_diagnosis_2026_11_21.md)). Since then the
  training build keeps libc++'s fast hardening and the SlotMap check, for 2.2%
  of a game thread's time, and a run keeps what the next crash leaves
  (section 9.2). The sixth crash came in such a build, with neither check
  firing; its 42 games, rebuilt from their move logs and searched again under
  AddressSanitizer with the network on the CPU, did not reproduce it. Training
  play with the game process on an engine built with AddressSanitizer found
  nothing either: 1.28 million decisions on 21 and 22 November
  ([record](../archive/records/memory_check_2026_11_21.md)), and under choice
  D's searches 2.16 million in the first part of the training run of 22
  November ([record](../archive/records/memory_check_2026_11_22.md)) and 8.72
  million in the first 35.4 hours of the training run under the land-weighted
  score
  ([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#the-memory-check)).
  Counted in network evaluations, which grow with the game copies the search
  makes and frees, the three checked about 222 million, against one crash in
  about 128 million in the training run of 19 to 21 November: had
  AddressSanitizer caught the defect as often as that run crashed, it would
  have reported it by then with a chance of 0.82 (inferred). On 24 November
  2026 the owner chose to stop looking
  ([Q-018, answered](../questions.md#answered)): training is to play at full
  speed and keep what each crash leaves (section 9.2).
  On the night of 2 November, before the search ran in C++, a game process
  crashed twice early in training iteration 3, and about 4.5 hours of replays in
  builds with memory checks did not reproduce it. A race between the game
  threads of one process, which run side by side without taking turns at
  Python's lock, is one possible cause, but that is unproven.
- **Two searches.** Self-play runs the C++ search (section 4.7). Held-out
  evaluation with fixed opponents, the batching of several searches' network
  evaluations in one process (`studies/campaign/batching.py`) and tools still
  run the Python search, which is also what the C++ search is checked against
  (`tests/test_campaign_native_search.py`). A change to the search must be made
  in both, or that check fails. Gathering several simulations into one
  inference request is the one exception: only the C++ search does it, the
  Python search refuses it, and the check compares the two with one simulation
  a request; with several, the C++ search is checked by its own tests.
- **No training run has yet made the agents stronger.** The training run of 19
  to 21 November 2026, 252 concurrent eleven-round games at 256×8 on the Mac's GPU
  in four parts, trained on 9,576 games in 38 network updates by 07:40 on
  21 November, far fewer games than published systems needed
  ([how big](#how-big-should-the-network-and-the-search-be);
  [record](../archive/records/long_run_progress_2026_11_21.md)). In the training run of 19 to 21 November:
  - The value head learned during the first night to predict final scores
    better than always predicting their average, and then, for about a day,
    explained 17% to 30% of the final scores' variance on new games, pooled over
    three network updates. Keeping 5% of each game's decisions in a replay
    buffer of 8,000 training samples, the network fit the latest 110 or so games
    in its replay buffer about 3.3 times better, by value loss, than the games
    it played next ([record](../archive/records/replay_buffer_fit_2026_11_20.md)).
    With 1% and 25,000 since the evening of 20 November
    ([section 8.7](#87-how-often-a-training-sample-is-drawn)) the ratio fell to
    about 1.3 once the replay buffer was full, and the value loss explained 36%
    in those four network updates, one block that may yet fall back. The
    policy's KL divergence from the search's visit shares stayed near 0.24.
  - Against the scripted balanced opponents, on six held-out seeds, the network
    after 38 network updates played no alliance better than the scripted
    balanced policy in the same seat: as the Allies 36.6 points worse (standard
    error 8.2), though some 10 to 16 points better than the untrained network;
    as the Axis 6.8 worse (7.3), and 36.5 below the untrained network, which
    plays almost passively; as the Comintern the same, near −92 whoever plays
    it. Since 21 November a training run's evaluations test all three
    alliances.

  Before the training run of 19 to 21 November, the most games a training run had
  played was 792
  three-round games, on the PC on the night of 14 November, in which no trained
  network beat the scripted policy in its seat by a clear margin
  ([record](../archive/records/three_round_training_2026_11_14.md)). Two design
  questions below may also be part of the reason: the
  [objective](#is-the-final-wealth-gap-the-right-goal) and
  [flat search targets](#are-the-simulations-enough-when-there-are-many-legal-actions).

  The 25,000 training samples that the fourth part of the training run of 19 to 21 November
  kept, each rated by
  the network that played its decision, point to three more parts of the reason
  ([record](../archive/records/long_run_samples_2026_11_21.md)):
  - **The values read less from the input than a linear model does.** In every
    game round a linear model of the same input, fitted on other games, explained
    more of the Axis's and the Allies' final scores than the network's values:
    for the Axis 83% against 68% in the last game round, and 20% against
    nothing in the third. Weighting the value loss more did not close the gap:
    trained on 1,324 of the saved games, a network predicted 330 others best
    after drawing each training sample once or twice, about as well as the
    linear model over all game rounds but worse in the last ones, and then fit
    its training games instead, whatever the weight
    ([record](../archive/records/value_loss_weights_2026_11_21.md)). The values
    are limited by the number of games
    ([the open question on what the values read](#should-the-values-read-what-the-zones-hold-in-total)).
  - **At half of the searched decisions the policy targets mostly say which
    actions were tried:** at those with 17 or more legal actions, 41% of the
    kept decisions, the search's 64 simulations visited 31 to 69 legal
    actions, most of them once
    ([the open question](#are-the-simulations-enough-when-there-are-many-legal-actions)).
  - **Self-play mostly played an action other than the most visited one,** at
    63% of its searched decisions, and 99 of every 100 of its searches kept no
    training sample. Self-play now draws its move only in game round 1
    ([section 4.5](#45-after-the-simulations-visit-shares-and-the-move-played))
    and searches with 256 simulations where it keeps a training sample and 16
    elsewhere ([section 7.1](#71-a-training-iterations-games)); no run has used
    this yet.
- **One network's action probabilities fit its searches less well** than a
  network for each alliance did. In the matched runs of 17 November, at 64×2,
  the one network's KL divergence from its searches' visit shares was 0.273,
  against 0.252 for the three networks, most of the gap at Axis decisions, 0.318
  against 0.289, while both runs' searches spread their visits alike
  ([record](../archive/records/one_network_comparison_2026_11_17.md#learning-on-each-game-before-training-on-it)).
  The cause is not measured: the one network holds three alliances' strategies
  in the parameters of one 64×2 network, where three networks have three times
  as many, and the comparison was one run of each. The same comparison at a
  larger network size would show whether size closes the gap; every run records
  the fit by alliance (`fresh_games` in `manifest.json`).
- **Input pruning left out two rules** it could not prove for the whole game:
  warlords never owning ships or planes, and which unit classes carry each unit
  mark. A mark is asked about on every kind of thing the rules put it on, for
  every nation or unit class of that kind
  ([features removed as impossible](network_input.md#8-features-removed-as-impossible)).
- **The inference server limits self-play on the Mac.** In the Mac profile on
  17 November it was busy about 98% of the time, while its 6 game processes kept
  about 6.7 of the 9 CPU cores of the allowance then busy
  ([record](../archive/records/one_network_comparison_2026_11_17.md#speed)), so a
  faster engine plays more decisions an hour only as far as it fills the
  inference server's inference batches (section 9.2). With the network on the GPU at
  256×8 and 126 concurrent games the inference server is busy 97% of the time.
  Since the search runs in C++ the run keeps a median of 6.5 CPU cores busy
  ([record](../archive/records/search_in_cpp_2026_11_19.md)); with the Python
  search it went a little over the allowance of 9 cores then, a median of 9.5,
  which the owner accepted (19 November); since 21 November the allowance is 8
  cores, a little over it fine as long as it stays below 9, the supervisor's
  count of cores allows 5 game processes, and the supervisor warns when a run's
  median load reaches 9 ([Q-005](../questions.md#answered)). The
  inference server's levers are listed in section 9.3: fewer PyTorch calls came
  with one network, compiling and more concurrent games are settings, and the
  others are not built. In
  self-play that never stops the network updates run on a thread of the
  inference server's process, and while one runs the inference server answers
  about 29% fewer network evaluations a second, about 3% of the decisions an
  hour; a trainer process of its own would avoid that, which is untested
  ([record](../archive/records/self_play_never_stops_2026_11_17.md#the-inference-server-while-a-network-update-runs)).
  With the network on the GPU, the inference server runs without the compiled
  layers while a network update trains beside it, and only its own thread
  releases the GPU's caches, every 5 training steps while the training thread
  waits, because of two faults of PyTorch 2.14 on the Mac's GPU (section 9.2); a
  trainer process of its own would avoid both. Since the search
  gathers 8 simulations a request, the CPU cores rather than the inference
  server limit self-play at 256×16 with 48 concurrent games, and the inference
  server and the CPU cores together with 30 (section 9.3); there a network
  update of 50 training steps cut the inference server's rate to under a third
  for about 24 seconds after every 30 finished games. Within the
  engine, listing a state's legal actions now
  costs the most each time, and checking a naval route copies the whole state and
  works out its carriers' reach and supply again with no cache
  ([record](../archive/records/naval_route_checks_2026_11_16.md)). When the
  Mac's other work needs more than one CPU core, part of the training runs on the
  efficiency cores
  ([record](../archive/records/self_play_limits_2026_11_16.md)).

### Open design questions

#### Why did training stop improving?

**Now.** In the training run under the land-weighted score the self-play final
scores rose for about 360 network updates and then stayed flat: the Axis's mean
went from +18.6 over the first 20 network updates to +24.6 over the 341st to
the 363rd, and stayed between +24.8 and +25.2 in every block of about 40 up to
the 595th, while the Allies' and the Comintern's moved by at most 1.6 points
([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#self-play)). Against the scripted balanced policy, on all 24
held-out seeds, the network's Axis scored +15.7, +15.7 and +14.3 after 288, 363
and 595 network updates, 5 to 7 points above the untrained network. After 595,
its Allies scored 72.0 ± 6.7 below the scripted Allies and 6.9 ± 3.0 below the
untrained network ([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#play-against-the-scripted-balanced-policy)).
Only the values still improved a little: from the 363rd to the 595th network
update they explained 46% to 61% of the variance of new games' final scores,
against 36% to 56% in the six hours before
([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#predicting-each-game-before-training-on-it)). The run was
stopped on 24 November after 637 network updates, 10,192 games and 94,036
training samples.

**What the loop needs to keep improving.** Training moves the network's action
probabilities toward the search's visit shares, and its values toward the final
scores of the games played (sections 7.3 and 8.1). So the network gets better
only where the search finds better actions than the network's own
probabilities, and only in the states that self-play reaches. AlphaZero, whose
loop this design follows, searched every move of its self-play games, learned
from all of them, and kept improving over millions of games
([paper](https://arxiv.org/abs/1712.01815),
[DeepMind](https://deepmind.google/blog/alphazero-shedding-new-light-on-chess-shogi-and-go/)).
This run stopped improving after 4,600 to 5,800 games, between its 288th and
363rd network updates, 7 points above its untrained network. Six things in it
hold back what its search can find, the states its self-play reaches, or both;
that they are why it stopped is inferred, from the measurements each names:

1. **Little search behind the moves played.** 99 decisions in 100 are searched
   with 16 simulations (section 7.1), and a search tries every legal action
   once before it tries any twice (section 4.3). Half of the searched decisions
   have 17 or more legal actions (measured on 21 November in the training run
   of 19 to 21 November,
   [record](../archive/records/long_run_samples_2026_11_21.md#what-the-search-leaves-as-policy-targets)).
   There the 16 simulations look one action ahead at the network's 16 likeliest
   actions, each tried once, and the move played is the one whose state after
   it the values rate best (section 4.5). Only the kept decision, 1 in 100,
   gets 256 simulations, and only it becomes a training sample: 9.2 a game.
2. **Little exploration.** From game round 2 every move is the most visited
   action, and exploration noise reaches only the kept decisions (section 7.1).
   So the games are much alike, and the network meets few states it would not
   play into itself. In the 31 self-play games that finished just after the
   595th network update Japan invaded no zone of China
   ([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#who-fought-in-the-self-play-games-that-finished-from-0742-to-0757)).
3. **A search shorter than a plan.** A simulation stops after 16 actions and
   dice rolls (section 4.2). An action moves one unit or ends a phase, and a
   fleet's order takes several (section 2.3), while an invasion takes dozens of
   actions over several Player Turns. So the search judges an invasion's first
   steps by the values alone, and the values have learned from games without
   invasions. The first steps also cost at once: at the end of the Combat Phase
   of the first invasion of China, every warlord not yet aligned joins a side,
   most often the KMT ([politics](../engine/politics.md#2-the-warlords)). In
   the 24 held-out games in which the scripted Japan invaded from game round 1,
   the Allies ended with 20.3 land zones, against 12.8 when the network played
   Japan ([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#what-japan-does-in-china-manchuria-and-mongolia)).
4. **Weak values.** On 21 November a linear model that adds up each zone
   feature over all the zones predicted the final scores of the last game
   rounds better than the network did
   ([below](#should-the-values-read-what-the-zones-hold-in-total)), and on the
   layers both heads read, the value loss's gradient was a sixth to a ninth the
   size of the policy loss's
   ([record](../archive/records/long_run_samples_2026_11_21.md#the-two-losses-gradients)).
   Every search rests on the values.
5. **One opponent.** One network plays all three alliances, so each alliance
   learns only against the others' current play
   ([below](#search-guided-self-play-or-direct-policy-learning-and-which-opponents)).
   Its Allies, which have rarely met an invading Japan, lose to the scripted
   one.
6. **Little data.** 94,036 training samples from 10,192 games in 38.4 hours.

**Is it the final score?** No, as far as one game can show. The score pays for
land held at the game's end, and nothing in it forbids an invasion; with the
warlords' rule an invasion that takes little at first costs the invader, and
any invasion pays only if its land is held to the end, the kind of plan that
the six things above make hardest to find. In the owner's first game against a
network, Japan prepared for three game rounds, invaded from game round 4 and
took every land zone, and the Axis ended at +110.95, where the network's Japan
ends self-play games near +26
([record](../archive/records/owner_game_axis_2026_12_08.md)). The scripted
policy, the only program that invades, attacks from game round 1 without
preparing, and scores 15.5 ± 4.9 below the untrained Japan, which never moves
([below](#is-the-final-wealth-gap-the-right-goal)).

**Would settle it:** changes compared with training as it was, at equal compute
on all 24 held-out seeds. On 24 November the owner chose to size training to
AlphaZero's and KataGo's scale ([Q-020, answered](../questions.md#answered)),
which addresses four of the six together: more search behind the moves played,
exploration noise at a quarter of the decisions instead of 1 in 100, simulations
that reach the end of a Combat Phase, and about 25 times the training samples a
game; the values and the one opponent stay open. See [how big the network and
the search should be](#how-big-should-the-network-and-the-search-be). After 55 network updates and 1,195 games, the network of the training run at
those sizes scored above this run's network after 595 network updates in all
three seats on the 24 held-out seeds, its Allies by 39.1 ± 7.4 points, with
about 2.4 times the network evaluations of a network twice as deep
([record](../archive/records/training_256x16_update_55_2026_11_26.md)). After 138 network updates, 2,855 games and 1.10 billion network evaluations,
however, it did not hold those gains against the scripted balanced policy: its
Allies fell 33.2 ± 7.1 points back to −68.2 (indistinguishable from its
untrained network's −69.1), its Comintern fell 6.8 ± 3.3 points to −88.8
(+2.2 ± 4.1 above the scripted policy), and its Axis stayed flat at +20.7
([record](../archive/records/training_256x16_update_138_2026_11_27.md)).
Another 24.4 hours and 92 network updates—to 230 network updates, 4,695 games
and 1.69 billion network evaluations—did not recover held-out strength: Allies
stood at −60.8 (−25.7 ± 6.7 below update 55), Comintern fell further to −92.0
(−9.9 ± 3.4 below update 55 and −1.0 ± 4.2 below scripted, with a value head
+25.6 points too optimistic on held-out play), and Axis remained flat at +20.4,
while self-play warlord alignment slid back to 26%–28%
([record](../archive/records/training_256x16_update_230_2026_11_28.md),
[Q-024](../questions.md#answered)). Switching to a historical self-play opponent pool (`4-opponent-pool` and
`5-opponent-pool`, ~31% mixed games, 150,000-sample replay buffer) kept
training games in the same 23–29-battle, ~10-influence-roll regime with a
65%–71% Axis sample share: by 93 opponent-pool updates Allies stood at −57.3,
Comintern at −94.3 and Axis at +19.5
([pool-93 record](../archive/records/training_256x16_pool_93_2026_11_30.md)),
and after 189 opponent-pool updates (3,780 games, 855.1 million evaluations)
Axis climbed to a new project-wide high of +24.3 (+31.0 ± 5.4 above scripted,
21 of 24 seeds) while Allies (−63.8, −28.7 ± 7.8 below update 55) and Comintern
(−95.8, −13.8 ± 2.7 below update 55) remained low against scripted `balanced`
([pool-189 record](../archive/records/training_256x16_pool_189_2026_12_01.md)).
A subsequent 192-game matched neural head-to-head across all 8 seatings of
`{pool-189, update-55}³` proved that `pool-189` in fact beats `update-55` in
**all three seats** inside neural play (Axis +3.8 ± 1.2, Allies +7.4 ± 1.6,
Comintern +2.1 ± 1.3; `(pool-189, pool-189, pool-189)` is the unique strict
pure-strategy Nash equilibrium), isolating the scripted Allies/Comintern gap as
pure opponent-style distribution shift
([head-to-head record](../archive/records/head_to_head_pool_189_vs_update_55_2026_12_01.md)).
By 285 opponent-pool updates (5,700 games, 1.25 billion evaluations), Allies
rebounded +16.2 ± 5.2 on the unseen scripted `balanced` policy (to −47.6,
18 of 24 seeds, 11.4 KMT zones, single war declaration on 23 of 24 seeds)
while Axis held +23.3 (+30.0 ± 5.5 above scripted, all 24 seeds positive) and
Comintern stayed at −98.0
([pool-285 record](../archive/records/training_256x16_pool_285_2026_12_02.md));
by 573 opponent-pool updates (11,460 games, 2.42 billion evaluations),
Comintern in turn surged +15.5 ± 3.0 to −82.5 (19 of 24 seeds, +8.5 ± 3.4 above
scripted, record 1.92 CCP land zones, value error down from +19.2 to +5.3)
while Axis held +20.1 (+26.8 ± 5.5 above scripted, 45.1 air flights/game) and
Allies swung back down −14.5 ± 5.0 to −62.1 on 2 war declarations and 18.2
`pass_interrupt` calls/game, showing single-checkpoint off-policy oscillation
even as fresh policy KL fell monotonically to 0.246 nats
([pool-573 record](../archive/records/training_256x16_pool_573_2026_12_04.md));
and by 634 opponent-pool updates (12,680 games, 2.70 billion evaluations, fresh
KL down to 0.235 nats), all three seats fired together for the first time —
Axis setting a project record of +27.2 (+33.9 ± 5.1 above scripted, 23 of 24
seeds; +5.8 ± 2.4 above update 55), Allies rebounding +9.9 ± 5.1 to −52.3
(23/24 single war declarations, record 9.58 artillery pairings/game), and
Comintern holding −84.4 (+13.6 ± 1.9 above `pool-285`, +6.6 ± 3.5 above
scripted on 19/24 seeds), lifting the 3-seat mean sum to a new opponent-pool
high of −109.5
([pool-634 record](../archive/records/training_256x16_pool_634_2026_12_05.md),
[Q-026](../questions.md#open-questions)).

#### One embedding per combination, or embeddings built from parts?

**Now.** Every feature names a full combination and has its own embedding
(section 6.3). `unit_stat:axis:infantry:move_1`, an Axis infantry with one
movement point left, and `unit_stat:allies:infantry:move_1`, the same for the
Allies, share nothing. What training learns about one does not carry over to the
other, and a combination that training rarely meets keeps an embedding near zero.

**Alternative.** Build each embedding from its parts: one embedding for the
alliance, one for the unit type, one for the property. Every part is trained
wherever it appears, and the embedding tables shrink about tenfold: unit
statistics would need 5 + 45 + 66 = 116 part embeddings instead of their 11,881
combination embeddings, and the three embedding tables about 5,000 embeddings
instead of 49,167.

**The catch.** Added parts lose which part went with which. With Axis infantry
with one movement point left and Axis tanks with two in one zone, a sum of parts
cannot tell whether the infantry or the tanks have the one movement point, and
the layers after the embedding lookup would have to learn what the current
embeddings give directly. Combining each feature's parts through a small learned
layer, or keeping a combination embedding alongside the parts, keeps that
distinction at some cost per feature.

**Measured:** nothing yet. **Would settle it:** both versions trained with equal
compute, compared on held-out value error and in held-out evaluation games.

#### How big should the network and the search be?

**Now.** The training runs since 19 November used a 256×8 network (section 6).
The training run under the land-weighted score searched 99 decisions in 100 with
16 simulations and the kept 1 in 100 with 256 (section 7.1); in 38.4 hours it
played 10,192 games and kept 94,036 training samples, and it stopped improving
after about 5,000 games ([above](#why-did-training-stop-improving)). On 24
November the owner judged that sizes like these cannot show what the method can
learn, and asked for the network and the search to be sized from AlphaZero's
and KataGo's by comparing this game with theirs. After $d$ message-passing
layers, a network depth of $d$, a zone's vector reflects zones up to $d$ borders
away (section 6.6). The map is 7 borders across, from Tokyo to Sinkiang, and two
zones are on average 3.2 borders apart, so 7 message-passing layers relate
every zone to every other, once.

**How this game differs from theirs.** Measured on 97 self-play games of the
training run under the land-weighted score
([record](../archive/records/game_size_2026_11_24.md)), beside the board
games' usual estimates, in which the game tree is the branching factor raised to
the game's length: Allis's for chess and Go
([Allis 1994](https://project.dke.maastrichtuniversity.nl/games/files/phd/SearchingForSolutions.pdf),
sections 6.3.9 and 6.3.12) and Iida, Sakuta and Rollason's for shogi, as the
[game-complexity table](https://en.wikipedia.org/wiki/Game_complexity) cites
them. That table now gives Go 211 plies and a game tree of $10^{505}$:

| | Chess | Shogi | Go, 19×19 | This campaign |
| --- | --- | --- | --- | --- |
| Sides | 2, one's gain the other's loss | 2, the same | 2, the same | 3 alliances, each scoring its wealth against the other two's, so one's gain need not be another's loss |
| Dice | none | none | none | 92 chance events a game |
| Places on the board | 64 squares | 81 squares | 361 points | 37 zones |
| Moves or decisions a game | about 80 | about 115 | about 150 | 883 decisions, 693 of them with a choice |
| Legal actions at a choice | about 35 | about 92 | about 250 | median 17, mean 65; in Japan's turns median 62, mean 99 |
| Decisions in one player's turn | 1 | 1 | 1 | median 12, mean 20.5; Japan's mean 42, at most 251 |
| Game tree, base-10 logarithm | 123 | 226 | 360 | 914 on average, counting the engine's action sequences and leaving the dice out |

Two of these differences set the sizes below. First, a move there is a whole
turn, and here a turn is a median of 12 decisions, each moving one unit, making
one purchase or ending a phase (section 2.3). A search there compares whole
turns several turns ahead; a search here, at one decision, compares that
decision's options a few decisions into the same turn, and an attack shows its
result only when the Combat Phase that follows resolves it. Second, a game here
is long and its only reward comes at its end: about 880 decisions, and three
alliances rather than two opponents, so self-play has no single winner to
settle on, and a network learns from fewer outcomes for each decision it
makes. In seven-player Diplomacy, self-play from scratch settled on strategies
incompatible with agents started from human games, and two runs with different
seeds on different equilibria ([Bakhtin et al. 2021](https://arxiv.org/abs/2110.02924),
section 5.2; see
[which opponents](#search-guided-self-play-or-direct-policy-learning-and-which-opponents)).

**How big published networks are.** AlphaZero's networks, and most that
followed them, are stacks of *residual blocks*. A residual block is two
convolutions (section 6.10), each a linear layer applied at every point of the
board to the vectors at and around that point, and the residual block adds their
result to its input. A message-passing layer here is two linear layers as well
(section 6.6), and where a convolution carries information one point further, a
message-passing layer carries it one border further. So residual blocks there
compare with message-passing layers here, and widths with widths. Parameters
compare too, since both kinds of network apply the same learned numbers at every
point or zone, but arithmetic grows also with the number of points: 361 in Go, 64
in chess, 37 zones here.

| Network | Game | Residual blocks or message-passing layers | Width | Parameters | FLOPs per network evaluation | Receptive field |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| [AlphaGo Zero](https://discovery.ucl.ac.uk/id/eprint/10045895/1/agz_unformatted_nature.pdf), first run | Go, 361 points | 20 | 256 | 23 million | 16 billion | 2.2 |
| AlphaGo Zero, second run | Go | 40 | 256 | 46 million | 33 billion | 4.4 |
| [AlphaZero](https://storage.googleapis.com/deepmind-media/DeepMind.com/Blog/alphazero-shedding-new-light-on-chess-shogi-and-go/alphazero_preprint.pdf) | chess, 64 squares | 20 | 256 | 23 million | 3 billion | 5.6 |
| [KataGo](https://arxiv.org/abs/1902.10565), 2019 run, four sizes in turn | Go | 6, 10, 15, 20 | 96, 128, 192, 256 | 1, 3, 10, 24 million | 0.8, 2.2, 7, 17 billion | 0.8 to 2.3 |
| [DORA](https://arxiv.org/abs/2110.02924), a transformer | Diplomacy, 81 locations | 5 or 10 | 192 or 224 | 9 to 25 million | not worked out | the whole map in every block |
| [AlphaZero.jl](https://jonathan-laurent.github.io/AlphaZero.jl/stable/tutorial/connect_four/) | Connect Four, 42 points | 5 | 128 | 1.5 million | 120 million | 1.8 |
| [TD-Gammon 2.1](https://www.bkgm.com/articles/tesauro/tdl.html) | backgammon | 1 | 80 | about 20,000 | about 40,000 | the whole board in its one layer |
| This project, 64×2 | this game, 37 zones | 2 | 64 | 0.13 million | 3.4 million | 0.3 |
| This project, 256×8 | this game | 8 | 256 | 4.4 million | 173 million | 1.1 |
| This project, 512×16 | this game | 16 | 512 | 30 million | 1.3 billion | 2.3 |
| This project, 256×16, not built | this game | 16 | 256 | about 8 million | about 340 million | 2.3 |
| This project, 384×20, not built | this game | 20 | 384 | about 22 million | about 940 million | 2.9 |

The published networks' parameters and FLOPs are worked out here from their
published sizes, counting the convolutions' parameters and two FLOPs per
multiply-add of each convolution at every point, as section 9.3 counts this
network's; their output layers add little. DORA's parameters are as published;
TD-Gammon's are estimated from its 198 board inputs and a few more input features
(Sutton and Barto, section 16.1). This project's counts are for one of its three
networks and leave out the embedding tables (section 6.3), which have no
counterpart in those networks: 3.1 million parameters at 64×2, 12.6 million at
256×8 and 25.1 million at 512×16. The *receptive field* here is how many points
or borders the layers carry information, divided by the largest distance on the
board: 18 king steps in Go, 7 in chess, 6 in Connect Four and 7 borders here.
KataGo's networks, like this one through its global vector, also hand every point
a summary of the whole board.

Against these, the 64×2 network is small in every measure: a quarter of the
usual width of 256; an eighth of the parameters of KataGo's first network and
about a 170th of AlphaZero's; about a 220th of the arithmetic of KataGo's first
network and a 900th of AlphaZero's; and a receptive field of a third of the map.
A 256×8 network is about as large as the smallest published ones: more parameters
than KataGo's first two networks or AlphaZero.jl's, less arithmetic than
KataGo's, since it has 37 zones to their 361 points, and a receptive field of the
whole map. A 512×16 network has a little more than AlphaZero's parameters, under
half its arithmetic and the receptive field of KataGo's final network. The two
sizes not built are worked out from the three measured ones, whose arithmetic
grows as the width squared times the number of layers, about 320 FLOPs for each
unit of that product, and whose parameters outside the tables about 7.5 times
it: 256×16 would have the receptive field of KataGo's final 2019 network with a
third of its parameters, and 384×20 about AlphaZero's parameters with a third of
its arithmetic.

**What those sizes were enough for.** TD-Gammon 2.1's 80 hidden neurons played
backgammon at a strong master level after 1.5 million games. KataGo's first
network reached strong amateur strength after 0.4 million games, its second
strong professional strength after 1.0 million and its third superhuman strength
after 2.5 million, at searches of 1,600 nodes (tables 6 and 7 of its paper). In
two-player Diplomacy, each larger transformer DORA tried played better, up to
25 million parameters, and a graph network of 47 million like earlier Diplomacy
networks played worse than all three (table 2 of its paper), so the kind of
network mattered as well as its size.

**How the size was chosen.** None of these sizes follows from a rule; each was
found by trying sizes. KataGo began small and grew its network three times
during the run: it trained the next size on the same games and switched when the
larger network's loss caught up with the smaller one's, at 0.75, 1.75 and 7.5
days. In a study of AlphaZero on Connect Four and Pentago
([Neumann and Gros 2022](https://arxiv.org/abs/2210.00849)), strength grew as a
power of the number of parameters while compute lasted, and the number of
parameters that did best for a given compute budget grew as a power of that
budget:

$$
\text{best number of parameters} \propto \left(\text{compute budget}\right)^{0.62}
$$

where $\propto$ means "proportional to", so ten times the compute called for
about four times the parameters. Larger networks also played better after the
same number of games. Extrapolated, the
trend puts AlphaGo Zero and AlphaZero well below the best size for their
compute, by up to a hundred times, but the study's networks were small
multilayer networks on two small games, and its authors leave open whether the
trend carries over.

**Their searches and games.** The same systems searched more and played many
more games:

| System | Simulations per decision | Self-play games | Hardware and time |
| --- | --- | ---: | --- |
| AlphaGo Zero, first run | 1,600 | 4.9 million | 3 days |
| AlphaGo Zero, second run | 1,600 | 29 million | about 40 days |
| AlphaZero, chess | 800 | 44 million | 9 hours, 5,000 TPUs playing |
| KataGo, 2019 run | 600 to 1,000 on a quarter of the decisions, 100 to 200 on the rest | 4.2 million | 19 days, at most 28 GPUs |
| [Gumbel MuZero](https://openreview.net/forum?id=bERaNdoegnO), 9×9 Go | from 2 to 200; it learned even with 2 | not stated | not stated |
| DORA, two-player Diplomacy | an equilibrium search each turn | not stated | 192 GPUs, about a week per training stage |
| AlphaZero.jl, Connect Four | 600 | 75,000 | one GPU, about a day |
| TD-Gammon 2.1 | none; a 2-ply lookahead in play | 1.5 million | not stated |
| This project, the training run of 19 to 21 November 2026 | 64 | 9,576 | the Mac, about 36 hours |
| This project, the training run under the land-weighted score, 22 to 24 November 2026 | 16 on 99 decisions in 100, 256 on the 1 kept | 10,192 | the Mac, 38 hours, its game process memory-checked |

A game here has about 880 decisions ([record](../archive/records/game_size_2026_11_24.md)), many more than a game
of chess or Go has moves, so it holds more decisions to learn from, but its
final score comes much later. Published work on war and strategy board games is small: an
AlphaZero-style agent for a hex-and-counter wargame was trained on a 5×5 map
with two kinds of unit and grew weaker on larger maps
([arXiv 2502.13918](https://arxiv.org/abs/2502.13918)).

**Their sizes, carried over.** Taken one measure at a time (inferred, not
measured):

- **The network.** The published networks carry information 0.8 to 5.6 times
  across their boards. Here 16 to 20 message-passing layers would carry it 2.3
  to 2.9 times across the map, at the published widths of 256 to 384. That is
  256×16 or 384×20 in the table above. But the network that learns best is sized
  to the compute it will get, not to the game: KataGo grew its network from 1 to
  24 million parameters within one run, and the best size grew with the compute
  in Neumann and Gros's study. So 384×20 is the size for AlphaZero's compute, and
  256×16 a size to start from on less.
- **The search at each decision.** AlphaZero searched every move with 800
  simulations: about 23 for each legal move in chess and about 3 in Go. Here 800
  simulations give about 12 for each legal action at the mean searched decision,
  47 at the median, and 8 at the mean of Japan's: between chess and Go. The 16
  simulations of the training run under the land-weighted score gave 0.25 for
  each legal action at the mean. AlphaZero's policy can fail to improve when its
  search does not try every action at the root, and on 9×9 Go MuZero,
  DeepMind's successor to AlphaZero, did not learn at all with 16 simulations or
  fewer, where Gumbel MuZero, which samples the actions it tries, learned with 2
  ([Danihelka et al. 2022](https://openreview.net/forum?id=bERaNdoegnO), section
  7; how its search works is the question
  [Should the search be Gumbel search?](#should-the-search-be-gumbel-search),
  below). KataGo spent full searches of 600 to 1,000
  simulations on a quarter of its moves, which alone became training samples, and
  searched the others with 100 to 200, so as to play them well for less: here
  800 on a quarter of the decisions and 150 on the rest would average about 310
  simulations a searched decision, 17 times the 18.4 of that run, and keep 25
  times as many training samples a game, about 173. KataGo's caps count the
  nodes of the search tree: a search stops "when the tree reaches a cap of N
  nodes" (section 3.1 of its paper). Its self-play seems to have started each
  search with a fresh tree: its gating games, which decide whether a new network
  replaces the old, turned tree reuse on as one of their changes from self-play
  (appendix E). Here a search reuses the tree below the state reached (section
  4.7): a full search runs its 800 new simulations on top of what that tree
  holds, and a fast search counts those visits toward its 150, so that it ends
  with 150 visits at its root unless the reused tree alone brings more
  ([Q-023](../questions.md#answered)).
- **The search's reach.** AlphaZero's simulations end where its network has not
  yet been asked, however deep. Here a simulation also stops after 16 actions and
  dice rolls (section 4.2), less than one of Japan's turns, which average 42
  decisions; to see an attack's result it would have to reach the end of the
  Combat Phase that resolves it.
- **The games.** KataGo's 2019 run played strong amateur Go after 0.4 million
  games, strong professional Go after 1.0 million and superhuman Go after 2.5
  million (tables 6 and 7 of its paper). At about 250 moves a game (inferred),
  that is 100, 250 and 625 million moves; at the 693 searched decisions of a game
  here, about 145,000, 360,000 and 900,000 games. Counted in training samples
  instead, 23, 55 and 140 million at those points (table 6), the same yardstick
  at about 173 training samples a game here gives about 133,000, 318,000 and
  809,000 games. Whether this game needs as many is not known: it is the only
  yardstick there is. It also carries over KataGo's learning from each game,
  which came with techniques this program lacks. KataGo measured each by
  training without it, in shorter runs of about two days
  ([Wu 2019](https://arxiv.org/abs/1902.10565), section 5.2 and table 2):
  without forced playouts and policy target pruning, which make its search try
  more actions without letting those tries into its policy target, it needed
  about 1.25 times the training to reach the same strength; without a second
  policy target, the opponent's next move, about 1.30 times; and without
  targets for who will own each point of the board at the end and for the
  final score, about 1.65 times. This program trains on the final scores
  (section 7.2) and has none of the rest, so it may need up to about 2.7 times
  as many games as the yardstick until it has them (inferred). Of the other
  three techniques KataGo measured, it has the like of two: full and fast
  searches, KataGo's playout cap randomization (section 7.1), and a global
  vector that every zone reads, KataGo's global pooling (section 6.6).

**What it would cost here.** With 800 simulations on a quarter of the decisions
and 150 on the rest, a game asks for about 217,000 network evaluations, 17 times
the training run under the land-weighted score's 12,750. Each network evaluation
takes about 1.3 ms of a CPU core in engine work and search (section 9.3), so
145,000 games take about 11,000 CPU-core hours, plus the network's arithmetic:
about $1.1 \times 10^{19}$ FLOPs at 256×16 and $3.0 \times 10^{19}$ at 384×20
(inferred). On the Mac, at the network rates of section 9.3 in inference
batches of 64 states, which are upper bounds:

| Network on the Mac | Network evaluations a second | Games a day | 145,000 games |
| --- | ---: | ---: | --- |
| 256×8 | about 4,500 | about 1,800 | about 81 days |
| 384×12 | about 2,600 | about 1,050 | about 138 days |
| 512×16 | about 1,600 | about 650 | about 221 days |

384×20 was not measured; by its arithmetic it falls between 384×12 and 512×16.
256×16 was measured on 24 November in self-play at this search, with a fresh
network ([record](../archive/records/self_play_speed_256x16_2026_11_24.md)): as
the program then was, about 2,800 network evaluations a second, about 1,100 games
a day of 217,000 network evaluations, and 145,000 games in about 132 days; with
8 simulations in each inference request
([Q-022](../questions.md#answered)) and
the inference batches overlapped on the GPU, about 6,100, 2,400 games a day and
about 60 days, with 48 concurrent games, more than the Mac's memory allowed
beside its other programs (below); and with 30 concurrent games and the
engine's lighter bookkeeping, about 7,300 with the network updates, about 2,900
games a day and about 50 days, the GPU and the 9 CPU cores of the allowance then
both near their limits (section 9.3). Under the allowance of 8 cores the
training run played 25 concurrent games, at about 6,800 network evaluations a
second between network updates and about 6,500 with them, and plays 20 since
the evening of 25 November, at about 6,900 in its first minutes (section 9.3).
Since 25
November the fast searches count the visits a reused tree brings toward their
150 simulations ([Q-023](../questions.md#answered)): along two games with a
stand-in network the searches then asked for about 14% fewer network evaluations
([record](../archive/records/reused_visits_counted_2026_11_25.md)), so that at
6,500 a second the 145,000 games would take about 48 days (inferred). Played at
800 simulations on
every decision, as AlphaZero played, every number of days above is 2.6 times as
large. A computer with 32 CPU cores for the games and a GPU that evaluates
23,000 states a second at the chosen size would play 145,000 games in about 16
days; with 64 cores and twice the GPU, in about 8 (inferred, from the 1.3 ms of
a CPU core and the 217,000 network evaluations a game). Memory grows with the
concurrent games, about 200 MB for each game's search tree and its other
working memory at 800 simulations (section 9.3), and with the replay buffer,
about 15.5 KB a training sample as saved: on 5 December 2026 the training run
at 256×16 of 25 November held its 150,000 training samples in 2.3 GB of its
checkpoint ([record](../archive/records/replay_memory_2026_12_05.md)). With 48
concurrent games at this search the run's processes peaked at 17 to 20 GB by
the supervisor's count, which counts the memory they share in each of them, and
the faster run was stopped after 22 minutes when the Mac's swap had grown by
4 GB, its other programs then holding about 24 GB of its 36 GB. With 30, the
run's processes held about 7 GB by their physical footprints, 11.5 GB at the
peak of a network update of 50 training steps, and played their 20 minutes out
([record](../archive/records/self_play_speed_256x16_2026_11_24.md)).

**What memory a run at the yardstick's scale needs.** If the replay buffer keeps
as wide a window of recent training samples as KataGo's, it outgrows everything
else. KataGo drew its training samples uniformly from a moving window of its
most recent ones, which grew from 250,000 to about 22 million over its main run
([Wu 2019](https://arxiv.org/abs/1902.10565), section 2), and AlphaGo Zero drew
from its latest 500,000 games (section 8.6). As the program keeps them now,
about 24 KB each in memory, 22 million training samples would take about
530 GB (inferred; [record](../archive/records/run_memory_2026_12_06.md)). They
compress well. Whole chunks of 2,000 training samples shrank about 14 times with
zlib ([record](../archive/records/replay_memory_2026_12_05.md)), but a
minibatch draws its training samples at random, so a replay buffer kept
compressed would keep them one by one: a training sample's network input
compressed alone took 1.9 to 2.7 KB
([record](../archive/records/run_memory_2026_12_06.md)), and the 22 million
would take about 45 to 65 GB (inferred). The search trees grow with the
concurrent games, not with the games played: about 20 GB for 100 concurrent
games, about three for each core of the computer with 32 CPU cores above, and
about half that with trees that saved a copy only at a state a second
simulation reaches (section 9.3; inferred). One part grows with every game
played: the run's manifest keeps a summary of each game, about 5.7 KB a game in
`manifest.json` ([record](../archive/records/replay_memory_2026_12_05.md)), and
is written out whole after every network update (`persist` in
`studies/campaign/run.py`), so at 900,000 games it would be about 5 GB
(inferred). The network itself is small beside these (section 9.3). So such a
run would need about 70 to 90 GB for its own processes with the replay buffer
compressed in memory and the manifest's game summaries kept out of it, or about
25 GB with the replay buffer on disk, from which a training step would read its
minibatch of 256 training samples, about 4 MB; and more than a desktop computer
holds with the replay buffer as it is now (inferred).
Neither a compressed replay buffer nor one kept on disk is built.

**What the whole game would cost.** Everything above is for the campaign, 37
zones cut out of the world map. The whole game plays every nation on the whole
map: 539 zones, 14.6 times as many, 17 borders across against 7; eleven nations
take turns each game round against the campaign's four, starting with 89 IPP of
income against 23; and a game lasts about 20 game rounds against 11, until a die
roll ends it from July 1944
([record](../archive/records/whole_game_size_2026_12_06.md)). The engine plays
only the campaign, so what a whole game costs is inferred. It would have about 7
to 17 times a campaign game's decisions, if a game round's decisions grow with
income. The network's arithmetic for one network evaluation would be 14.6 times
as large, since its layers work at every zone: 5.0 billion FLOPs at 256×16 and
13.7 billion at 384×20. The CPU time of the engine and the search for one
network evaluation, 1.17 ms of a CPU core in the training run at 256×16, grows
with the state that every saved copy in the search tree holds (section 4.7) and
with the forces of the nation acting; it is taken here as 5 to 15 times the
campaign's. Where the GPU can be chosen to match the CPU, the CPU stays the
limit: at 8 times, a computer with 16 CPU cores
would feed about 1,700 network evaluations a second, and a GPU with 3.3 times
the arithmetic the Mac's did at 256×16, or 9.1 times at 384×20, would keep up.
Such a computer would reach the campaign's yardstick above in 90 to 154 days,
if each of its cores did the work of one of the Mac's. The whole game, on the same
computer:

| CPU time a network evaluation, against the campaign's | As many decisions in all as the campaign | As many games as the campaign |
| --- | ---: | ---: |
| 5 times | 1.2 to 2.1 years | 9 to 36 years |
| 8 times | 2.0 to 3.4 years | 14 to 57 years |
| 15 times | 3.7 to 6.3 years | 26 to 107 years |

The first column holds if a network learns in proportion to the decisions it
is trained on, the second if it learns in proportion to the games: a game gives
one final score to all its decisions, and a whole game spreads it over 7 to 17
times as many. Which holds here is not known. The campaign's values hint at the
second: trained on 1,324 saved games, they predicted 330 held-out games best
after drawing each training sample once or twice, and then fitted their
training games instead ([Q-015](../questions.md#answered),
[record](../archive/records/value_loss_weights_2026_11_21.md)). Memory grows as
well: each saved copy in the search tree, about 110 KB now, would hold a state
some ten times larger, about 1 to 1.5 GB for a game's tree at 800 simulations,
about half that with trees that saved fewer copies (section 9.3), and each
training sample would be about 15 times larger, about 360 KB in memory as the
program keeps them now (inferred).

On a Mac, whose GPU is part of the same chip as its CPU, the GPU would set the
pace instead. A Mac Studio with the M5 Ultra, the largest Mac, has 36 CPU cores
that do about 2.6 times the work of the 14 of the Mac's M4 Max in Cinebench, the
work of 28 to 31 of the M4 Max's performance cores: enough to feed 3,000 to 3,300
network evaluations of the whole game a second at 8 times the campaign's CPU
time. Its 80-core GPU does about 2.1 to 2.9 times the work of the M4 Max's
32-core one, by benchmarks and by memory bandwidth, and so would evaluate only
1,080 to 1,820 states of the whole
game a second at 256×16, in the 32-bit arithmetic the network runs in, and 390
to 660 at 384×20 (inferred from published benchmarks; nothing was run on an M5
Ultra; [record](../archive/records/whole_game_m5_ultra_2026_12_07.md)). At
256×16 the whole game would then take 1.9 to 5.3 years if it needs as many
decisions in all as the campaign, and 13 to 91 years if as many games, about as
long as on the computer with 16 CPU cores above, whatever the engine's cost,
with about half of its cores waiting at 8 times; at 384×20, 5.2 to 14.8 and 36
to 251 years. Each core of its GPU has a matrix unit for the arithmetic of
neural networks, which Apple calls a Neural Accelerator, but PyTorch's GPU
backend for the Mac is not known to use it. Apple's MLX library does: on a
MacBook Pro with an M5 chip it produced a language model's first token about
3.6 times as fast as on one with an M4 chip, in 16-bit arithmetic
([Apple, 19 November 2025](https://machinelearning.apple.com/research/exploring-llms-mlx-m5)).
Only if the GPU kept up, for instance with the network served through MLX by an
inference server written for it, would the cores set the pace, at 0.6 to 3.7
and 4 to 62 years. It would need 256 GB of
memory, not 96: 20 to 100 games in play would keep its GPU busy at 256×16, and
their trees would take 20 to 150 GB and 150,000 training samples about 54 GB.

Three changes would shrink every number above, and none is built or measured.
The first is fewer simulations a decision, which Gumbel search, explained in
the question
[Should the search be Gumbel search?](#should-the-search-be-gumbel-search)
below, made possible
on 9×9 Go: it learned with 2 simulations a move where MuZero did not learn with
16 or fewer, and 16 simulations instead of 200 let its self-play feed training
about 11 times as fast ([Danihelka et al. 2022](https://openreview.net/forum?id=bERaNdoegnO),
section 7 and table 1). A decision of a campaign game now asks for about 135
network evaluations, 202,422 a game over a median of about 1,500 decisions
([record](../archive/records/whole_game_size_2026_12_06.md)). The second is an
engine whose work for one network evaluation grows with the nation acting
rather than with the whole state, and the third fewer decisions a game. KataGo's
targets besides the final score (*The games*, above) would only bring this
program's learning from each game up to what every number above assumes. But a
target for who holds each zone at the game's end would also give a game an end
result for every zone, not only the three final scores that all its decisions
share; those shared scores are why the second column may be the one that holds
(inferred).
What to do first is
[Q-032](../questions.md#open-questions).

**Unmeasured:** whether this game needs as many games as Go, whether a larger
network or a longer search learns faster here for the same compute, and whether
network depth or width matters more. In Hex, the strongest agents for each
amount of training compute gained about 500 Elo for every tenfold increase in
compute, the compute needed for perfect play grew sevenfold with each step up in
board size, and ten times the training compute replaced about fifteen times the
search at play time ([Jones 2021](https://arxiv.org/abs/2104.03113), section
IV). So steady gains are a straight line against the logarithm of the compute:
each doubling of training buys about the same gain, and so each later gain
takes about as long as all the training before it (inferred). Gumbel search learned with a
few simulations where plain search failed, so the search budget and the search
method are one question.

**Would settle it:** a learning curve: a training run at the search above, from
a 256×16 network, measured on all 24 held-out seeds for all three alliances at
regular intervals (section 10), and then the network grown or compared with a
larger one at equal compute, as KataGo did. The owner chose to run it on the
Mac (Q-021, [answered](../questions.md#answered) on 24 November 2026), once
self-play at these sizes was made as fast as the Mac allows
([section 9.3](#93-what-a-larger-network-and-a-longer-search-cost)). It started
on 25 November 2026 with 6 game processes of 5 games, which kept a median of 8.3
CPU cores busy, over the owner's allowance of 8, so after 24 minutes it started
again from a fresh network with 5 processes of 5 games and a network update of
50 training steps of 256 training samples after every 25 finished games, from a
replay buffer of 100,000. At 17:34, its load having reached 9 cores and its
memory the supervisor's stop line at network updates, it went on from its 19th
network update's network with 5 processes of 4 games and a network update of 40
training steps after every 20 finished games
([list of runs](../archive/runs.md), `training-256x16-2026-11-25`;
[record of its 19th network update](../archive/records/training_256x16_update_19_2026_11_25.md)).
Its first held-out evaluation, on 26 November after 55 network updates and
1,195 games, found its network above its untrained network and above the
network of the training run under the land-weighted score after 595 network
updates in all three seats, though not at equal compute
([record](../archive/records/training_256x16_update_55_2026_11_26.md)).
Held-out evaluations at regular intervals are not set up yet. Whether a network
is superhuman, though, only games against strong human players can tell, such
as the owner's games against a network on the play page (section 9.5).

#### How should a count count?

**Now.** A feature value $a$ adds its feature's embedding times
$\operatorname{sign}(a)\ln(1 + |a|)$
([section 6.3](#63-the-embedding-layer-embeddings-and-embedding-tables)): 1 counts
0.69, 2 counts 1.10 and 10 counts 2.40. The formula was chosen, not compared.

**Alternatives:** counts in proportion, or separate features for count ranges
(1, 2 to 3, 4 to 7, more), so each range learns its own effect. **Would settle
it:** held-out value error on fixed data first, which is cheap, then games.

#### Should the values read what the zones hold in total?

**Now.** Every zone's vector is layer-normalized when it is built
([section 6.4](#64-a-zones-vector)), and the values read the zones only through
the summary vector, made from the zone vectors' average and largest values and
the global vector ([section 6.7](#67-the-values)). Layer normalization keeps a
busy zone from dominating, but it also takes away the overall size of a zone's
vector, so how much a zone holds reaches the values only through the direction
of its vector.

**Measured** on 21 November, on the training samples saved by the training run of 19 to 21 November: a linear
model that adds up each zone feature's values over all the zones predicted the
final scores of the last game rounds better than any network trained on the same
games. In game round 11 it explained 80% of the variance of the Axis's final
scores on held-out games, the networks at most 71%; over all game rounds the two
did about as well
([record](../archive/records/value_loss_weights_2026_11_21.md#by-game-round)).
That layer normalization is part of the reason is inferred, not tested.

In the owner's first game against a network, on 2 to 8 December 2026, the
network after 333 opponent-pool network updates of the training run at 256×16
gave the Axis +45.1 at the start of the last Player Turn, when Japan held all 31
land zones and the wealth gave the Axis +111.0; the game ended at +110.95.
Through the game its prediction for the Axis stayed between +20 and +45, while
the score the wealth gave rose from +29 to +111
([record](../archive/records/owner_game_axis_2026_12_08.md#what-its-values-made-of-the-game)).
Self-play had not reached such positions, so the miss shows values that fall
back on self-play's usual result where they have not learned, as well as, or
instead of, values that cannot count (inferred).

**Alternatives:** a summary vector that also holds the sum of the zones' vectors
before layer normalization, global features that count each nation's units, or
values that predict only the change from the score the wealth gives at the
moment, which the engine computes exactly (`CampaignAdapter.wealth`), so that
at a position unlike self-play's the values start from its present score.
**Would settle it:** held-out value error on the saved training samples
(`tools/train_on_saved_samples.py`) for each variant, then games, and the
values along the owner's games.

#### Is the final wealth gap the right goal?

**Now.** Each alliance maximizes its wealth minus the other two alliances'
combined wealth after the July 1941 game round, the approved objective
([plan](../plans/japan_china_full_rules_plan.md#wealth-definition-and-approved-accounting-decisions)).
Since 22 November 2026 every land zone held counts 1 besides its income, and
units, infrastructure, treasury and paid construction a twentieth of their
worth (section 2.4). Until then a land zone counted only through its income and
the rest a tenth, and every measurement below but those of the training run
under the land-weighted score was made under those weights.

**Measured.** In the [decision
review](../archive/records/decision_review_2026_10_31.md#the-objective-rewards-a-passive-japan),
a Japan that never attacks beat the scripted attacking Japan in 4 of 4 three-round
seeds and 3 of 4 eleven-round seeds. Japan's first attack makes every warlord join
China at once, ends the KMT–CCP civil war and costs about 100 IPP of units. So the
goal itself may teach a passive Japan, however well the networks learn.

On 24 held-out three-round seeds on 14 November, an untrained Axis network that
ended almost every phase at once beat the scripted Axis by 10.5 ± 2.3 points,
scoring higher in 19 seeds. After 792 three-round games of training, the Axis
moved and fought far more and scored 12.9 ± 2.2 below the untrained network
([record](../archive/records/three_round_training_2026_11_14.md)). Over eleven
game rounds on 16 held-out seeds on 18 November, the untrained Axis networks of
two runs scored +39.7 and +42.2 with 86 and 73 decisions a game, against +26.0
for the scripted Axis with 1,118. After 3.7 hours of training the two runs' Axis
networks made 856 and 780 decisions a game and scored +6.5 and +8.3, 33.2 ± 5.2
and 33.9 ± 4.1 points below their untrained networks
([record](../archive/records/one_network_comparison_2026_11_17.md#held-out-evaluation)).
On 6 held-out seeds on 22 November, after 141 network updates under choice D of
Q-016, the Axis network made 240 decisions a game and scored +52.4, 4.3 ± 6.7
above its untrained network, which made 72 and scored +48.2, and 29.8 ± 10.1
above the scripted Axis, which made 1,129
([record](../archive/records/training_progress_2026_11_22.md#play-against-the-scripted-balanced-policy)).
That network's Japan did not fight China. It began 0.8 land battles a game
against 48.5 for the scripted Japan, took no zone of China from the KMT, the
CCP or a warlord, and lost 3.2 units a game against 47.3, while in three of the
six games the CCP or the KMT took zones of Manchuria from it. In self-play it
began land battles almost only in game round 1, whose moves are drawn from the
visit shares
([record](../archive/records/training_progress_2026_11_22.md#what-japan-does-in-china)).
Compared with the network's Japan, the attacking scripted Japan ended with as
much income from land, 14.7 against 15.0, because what it took in China it lost
in Manchuria, with 12.5 points less of units and infrastructure, and with the
Allies 17.8 points richer, most likely from the warlords who joined them when Japan invaded. Under
those weights a zone of land was worth many units, but only if it was held at
the game's end, and Japan's invasion first gave the warlords to China.

Under the land-weighted score the Axis network of the training run started on
the evening of 22 November was played on 23 November after 197, 288 and 363
network updates and on 24 November after 595: after 197 on the first six of
the 24 held-out seeds, after the others on all 24. On the 24 the untrained
network scored +8.8 with 70 decisions a game, and the new weights score the
scripted Axis's games −6.7; on the six, +7.4 and −2.7. The mean Axis final score of each network, its paired
differences from the untrained network and from the scripted Axis on the same
seeds, with standard errors in brackets, and what its Japan did in those games:

| Network updates | Seeds | Axis final score | Above the untrained network | Above the scripted Axis | The Axis's decisions a game | Zones of China taken from the KMT or the CCP and held at the end | Starting zones of Manchuria lost | Axis land zones at the end |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 197 | 6 | +14.8 (3.5) | +7.4 (5.8) | +17.5 (9.6) | 872 | 4, in 2 games | 6 | 11.2 |
| 288 | 24 | +15.7 (1.7) | +6.9 (2.9) | +22.4 (5.7) | 1,177 | 14, in 9 games | 16 | 11.4 |
| 363 | 24 | +15.7 (2.6) | +6.9 (3.5) | +22.4 (5.8) | 451 | 5, in 3 games | 16 | 11.1 |
| 595 | 24 | +14.3 (1.9) | +5.4 (3.7) | +21.0 (5.2) | 768 | 1, in 1 game | 9 | 11.2 |

([after 197](../archive/records/training_land_weighted_2026_11_23.md#play-against-the-scripted-balanced-policy),
[after 288 and 363](../archive/records/training_land_weighted_24_seeds_2026_11_23.md#the-axiss-final-scores),
[after 595](../archive/records/training_land_weighted_update_595_2026_11_24.md#play-against-the-scripted-balanced-policy)).
On the first six seeds alone the network after 363 network updates had scored
10.2 ± 5.6 below the one after 288, and on the other 18 it scored 3.3 ± 3.7
above; the network after 595 would have seemed 11.3 ± 4.4 above the one after
363, and on the other 18 it scored 5.7 ± 3.1 below. The Axis starts with 11
land zones; on the 24 seeds the scripted Axis ended with 8.9 and the untrained
one with 9.6. The land battles begun in Japan's turns, by Japan or by Dadao,
Japan's minor power, came mostly late: after 197 network updates all 24 of
them in game rounds 8 to 11, after 288, 363 and 595, 111 of 135, 69 of 93 and
14 of 19. Of the 14 zones of China that the network after 288
network updates held at the end, 10 had been taken in game rounds 10 and 11,
and one, Beiping, in game round 5
([after 197](../archive/records/training_land_weighted_2026_11_23.md#what-japan-does-in-china),
[after 288 and 363](../archive/records/training_land_weighted_24_seeds_2026_11_23.md#what-japan-does-in-china-and-manchuria)).
In self-play the Axis ended games holding about the 11 land zones it starts
with in every block of network updates up to the 595th. In the 36 self-play
games that finished just after the 288th network update neither Japan nor
Dadao began a land battle; in 3 of the 66 that finished just after the 363rd,
Japan invaded China from game round 1, whose moves self-play draws from the
visit shares, and in two of them held zones of China at the end
([record](../archive/records/training_land_weighted_update_363_2026_11_23.md#who-fought-in-the-self-play-games-that-finished-from-1931-to-1946));
in 3 of the 31 that finished just after the 595th, Japan attacked only
Mongolia, from game round 4 at the earliest, and held one to four of its zones
in game round 11
([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#who-fought-in-the-self-play-games-that-finished-from-0742-to-0757)).
So under these weights the network's Japan keeps most of its land and sometimes
takes some late in the game, when the final score counts it and few game
rounds are left to take it back. From the 288th to the 595th network update it
did not take more: on the 24 seeds it kept 14, then 5, then 1 zone of China
taken from the KMT or the CCP, with final scores within 1.5 points of each
other, and lost 16, 16 and then 9 of its starting zones of Manchuria. The scripted Japan, which attacks
from the first game round, still scores below the untrained Japan, which never
moves, by 15.5 ± 4.9 points on 20 of 24 seeds.

**A person's invasion pays under these weights.** In the owner's first game
against a network, played from 2 to 8 December 2026 as the Axis against the
network after 333 opponent-pool network updates of the training run at
256×16, Japan attacked nothing in game rounds 1 to 3. It spent its income on
Marines and Infantry, gathered 19 land units in Rehe and brought its fleet,
carriers and transports off China's coast, then began five land battles in
game round 4, two from Rehe and three landings from the sea, and attacked in
every game round after. It won all 23 land battles it began and held every land
zone at the end: the Axis scored +110.95, where the network's Axis scored +25.7
on average in the self-play games of the 48 network updates up to that network
([record](../archive/records/owner_game_axis_2026_12_08.md)). The warlords who
joined the KMT at the first attack added 4.8 points to the Allies' wealth,
while Japan's wealth gained 17.5 in the same Player Turn, and Japan took
their land by game round 9. So under these weights a prepared invasion beats
keeping still, at least against the network's Allies; that the network's Japan does not find one is a
matter of what it has learned ([above](#why-did-training-stop-improving),
[Q-033](../questions.md#open-questions)), not of the objective.

**Would settle it:** the same measurements, on all 24 held-out seeds, of a
training run under another objective, if the owner chooses one: under these
weights the network's Japan did not go on to take and keep more land in 595
network updates. The owner judged on 23 November that waiting and then taking
land late in the game is "something that I would do if I was a player", and
chose to keep training under these weights; in the owner's own game, Japan
waited three game rounds and took land from the fourth on. A score that
counted the land held at the end of every game round would pay more for an
earlier conquest than for a late one; it, or any other change of the
objective, is the owner's decision. Whether a prepared invasion also beats
stronger Allies than the network's, such as the scripted Allies or a person,
is not measured.

#### Are the simulations enough when there are many legal actions?

**Now.** A kept decision's search runs 256 simulations in the Mac training
command (section 7.1) and 800 in the training run at 256×16
([How big should the network and the search be?](#how-big-should-the-network-and-the-search-be)),
and the visit share each action at the root received becomes the policy target
(section 4.5), toward which training moves the network's probabilities (section
8.1). An
action no simulation has tried yet gets a value term of 1 (section 4.3), so the
search tries every legal action once before it tries any twice, as long as its
simulations last. Where there are many legal actions, most of the simulations go
to these first tries.

**A real case,** from the fourth part of the training run of 19 to 21 November, which searched every decision
with 64 simulations: the KMT's Combat Movement in game
round 11 of a game, with 28 legal actions, 27 attacks, each moving one unit into
an enemy zone, and ending Combat Movement
([record](../archive/records/long_run_samples_2026_11_21.md#at-decisions-with-many-legal-actions)):

| Legal action | Visits | Visit share, the policy target | The network's probability |
| --- | ---: | ---: | ---: |
| The cavalry in Kweichow attacks Hopeh, through Szechwan | 16 | 0.25 | 0.046 |
| The infantry in Beiping attacks Manchuria-Rehe | 10 | 0.16 | 0.049 |
| The cavalry in Szechwan attacks Hopeh | 4 | 0.06 | 0.058 |
| The infantry in Sikang attacks Tsinghai | 3 | 0.05 | 0.029 |
| Seven more, among them the infantry in Beiping attacking Hopeh, the network's likeliest action, and ending Combat Movement | 2 each | 0.03 each | 0.023 to 0.077 |
| The other 17 attacks | 1 each | 0.016 each | 0.011 to 0.046 |

The first 28 simulations tried each legal action once. The other 36 went mostly
to the two attacks whose simulations kept coming out best (section 4.5): their
visit shares, 0.25 and 0.16, carry what the search found. The 17 visit shares of
0.016, one visit in 64, say only that an attack was tried once and not again. An
attack whose one simulation went badly and one that looked merely no better
than the two leaders get the same policy target, and training moves the
network's probability of each toward it alike.

**Measured** on 31 October: at Japan's opening, with 308 legal actions, the
search tried 63 of them, almost all once, and in an eleven-round game 60% of
Japan's Combat Movement decisions had at least 64 legal actions
([decision review](../archive/records/decision_review_2026_10_31.md#training-findings)).
Such targets say little more than which actions were tried. Since then Combat
Movement decisions have shrunk to about a third as many legal actions
([record](../archive/records/combat_movement_combats_only_2026_11_01.md)).

**Measured** on the 25,000 training samples of the fourth part of the training run of 19 to 21 November: 41% of
the kept decisions, half of the searched ones, had 17 or more legal actions. At
those with 17 to 63, 31 on average, the search tried every legal action and 62%
of them only once; the most visited action had a median of 15 of the visits,
and it was among the network's three likeliest actions at 47% of these
decisions. At those with 64 or more, a median of 128, the search tried 56% of
the legal actions, 98% of those once, and the most visited action had a median
of 2 visits. Naval decisions were half of the searched training samples
([record](../archive/records/long_run_samples_2026_11_21.md#what-the-search-leaves-as-policy-targets)).

**Alternatives:** more simulations where there are many legal actions, fewer legal
actions per decision, or Gumbel search, which was designed for fewer simulations
than legal actions (the next question). The owner's answer to
Q-016 ([answered](../questions.md#answered)) took the first: a kept decision
gets 256 simulations in the Mac training command, four times the 64 of the
training run of 19 to 21 November, paid for by 16 at the decisions that keep
nothing, and the training run at 256×16 gives it 800 and the others 150.
Inferred, not measured: 800 simulations spread evenly would give each of 31
legal actions about 26, and each of 128 about 6. **Would settle it:** comparing
learning at equal compute.

#### Should the search be Gumbel search?

**Now.** The search of section 4 chooses every simulation's path by the PUCT
score, at the root as below it, stores the visit shares as the policy target
(section 4.5), and plays the most visited action from game round 2 on. Visit
shares carry what the search found only where actions have had many
simulations: in the question above, 17 of 28 legal actions had one simulation
each, and their visit shares said only that. So the training run at 256×16
searches a kept decision with 800 new simulations and exploration noise, and
every other decision with 150, counting the visits a reused tree brings, only to
choose the action played: about 135 network evaluations a decision
([record](../archive/records/whole_game_size_2026_12_06.md)).

**Gumbel search** ([Danihelka et al. 2022](https://openreview.net/forum?id=bERaNdoegnO))
was designed for searches with fewer simulations than legal actions, or with
few simulations at all. Its simulations are those of section 4.2: each plays
forward from the root on a copy of the game, asks the network about the state
where it stops, and backs up the result. It changes three things at the root.

**1. Which legal actions are tried: a draw from the network's probabilities.**
Each legal action $m$ gets a random number $G_m$, its *Gumbel noise*, made
from a random number $U_m$ drawn uniformly between 0 and 1:

$$
G_m = -\ln\left(-\ln U_m\right)
$$

Noise of this kind has one useful property: the legal action with the
highest log probability plus noise, $\ln p_m + G_m$, is action $m$ with
probability $p_m$ exactly, the network's probability for it, so that action
is a draw from the network's probabilities. The search tries the 16 legal
actions with the highest $\ln p_m + G_m$: a draw of 16 different actions,
the likelier ones more often. At a decision with 16 legal actions or fewer
it tries them all.

**2. How the simulations are shared: Sequential Halving.** The search spends
its simulations in *halving rounds*. In each, every action still in gets the
same number of simulations, and at its end the half of them with the lower
*halving score* drop out, down to two:

$$
\text{halving score of action } m = \ln p_m + G_m + \sigma_m
$$

$\sigma_m$ adds what action $m$'s simulations found:

$$
\sigma_m = \left(c_{\text{visit}} + n_{\max}\right) \times c_{\text{scale}} \times \hat v_m
$$

$\hat v_m$ is action $m$'s average result $\bar v_m$ (section 4.3) rescaled
from 0, the worst average among the root's actions, to 1, the best;
$n_{\max}$ is the most simulations any action at the root has had; and
$c_{\text{visit}} = 50$ and $c_{\text{scale}} = 0.1$ are the defaults of
DeepMind's code for the method, [`mctx`](https://github.com/google-deepmind/mctx).
So after one simulation each, the best action's halving score gains 5.1
over the worst's, and the gain grows with the simulations, until what they
found outweighs the noise and the network's first guess. With 64
simulations among 16 actions, the halving rounds give each of the 16 one
simulation, the best 8 two more each, the best 4 four more and the best 2
eight more. The action played is the one with the highest halving score
among those still in at the end.

**3. What the training sample stores: the improved policy.** The policy target
becomes the *improved policy*: each legal action's probability multiplied by
$\exp(\sigma_m)$, and the products scaled to add up to 1:

$$
\pi'_m = \frac{p_m \exp\left(\sigma_m\right)}{\sum_j p_j \exp\left(\sigma_j\right)}
$$

Training moves the network's probabilities toward $\pi'_m$ by the
cross-entropy of section 8.1, with $\pi'_m$ in place of the visit share
$\pi_m$. An action tried once gains or loses probability by how its
simulation came out. An action the search did not try is given, in place of
an average, a *stand-in average*, an estimate of the root's value
(*More detail*, below), so it gains or loses probability only against the
tried actions that did better or worse than that.

Below the root the simulations go on choosing by the PUCT score, as in the
paper's *Gumbel MuZero*, or by a rule that keeps their visits in step with the
improved policy (*More detail*). No exploration noise is added: the Gumbel noise
already makes different searches try different actions.

**Why fewer simulations can do.** For every draw of the noise, the action with
the highest halving score among those tried is at least as good, by the actions'
true values, as the action with the highest $\ln p_m + G_m$, a draw from the
network's probabilities: $\sigma_m$ adds more to a better action, never less.
So if the averages were the actions' true values, the action played would on
average be at least as good as one drawn from the network's probabilities,
whatever the number of simulations, and so would the improved policy (the
paper's sections 3 and 4, appendices B and C). The visit shares have no such
guarantee: an action tried once holds one simulation's share however its
simulation came out, and with exploration noise a search of AlphaZero's kind
can leave a policy worse than the network's own (appendix A). On 9×9 Go,
MuZero, DeepMind's successor to AlphaZero, did not learn with 16 simulations a
move or fewer, while Gumbel MuZero, the same program with Gumbel search, learned
with 2, and 16 simulations instead of 200 let its self-play feed training 11.3
times as fast (section 7, figure 2 and table 1). At 400 simulations a move it
did at least as well as MuZero on 19×19 Go (figure 4).

**Decision 612, searched with 16 simulations.** A search's simulations do not
depend on how many will follow, so the first 16 of the 64 simulations in section
4.6 are what a search of 16 would have done, with the same exploration noise and
dice. The Gumbel search of 16 below is worked out from the same results
([`tools/gumbel_search_on_trace.py`](../../tools/gumbel_search_on_trace.py),
on the trace in the
[record of 5 November](../archive/records/training_sample_2026_11_05.md#how-the-64-simulations-were-spent)).
Each action's first, second and later simulations are assumed to find what that
action's first, second and later simulations found in the real search, though
below the root they might take other paths. The search uses the network's own
probabilities, without exploration noise, and first leaves out the Gumbel noise
too: every $G_m = 0$.

![Two rows of 16 simulations at decision 612, numbered in the order they ran, each marked with the action it began with. A, by the PUCT score, the first 16 simulations of the search in section 4.6: ending Combat Movement, Tsinghai, Szechwan, Tsinghai, Tsinghai, Hopeh, Suiyuan, ending Combat Movement, Tsinghai, Tsinghai, Hopeh, Tsinghai, ending Combat Movement, Tsinghai, Hopeh, ending Combat Movement; most visited Tsinghai, 7 of the 16, the attack on Hopeh 3, whose third, simulation 15, is the first through its battle. B, Gumbel search worked out from the same results, without the noise: halving round 1, simulations 1 to 5, tries each action once; then the two highest halving scores, Tsinghai and the attack on Hopeh, share the other 11; the attack's third, simulation 9, is the first through its battle, at −101.42; it plays the attack, 7 of the 16, against 6 for Tsinghai.](figures/gumbel_search_at_decision_612.svg)

With 5 legal actions, all five are tried. The first halving round, simulations
1 to 5, gives each one simulation:

| Action | Network's probability $p_m$ | $\ln p_m$ | Result of its one simulation | $\hat v_m$ | $\sigma_m$ | Halving score without the noise |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Shensi → Hopeh | 0.102 | −2.28 | −102.22 | 0.86 | 4.40 | 2.13 |
| Shensi → Suiyuan | 0.096 | −2.35 | −102.40 | 0.50 | 2.54 | 0.19 |
| Shensi → Szechwan | 0.086 | −2.45 | −102.63 | 0 | 0 | −2.45 |
| Shensi → Tsinghai | 0.185 | −1.69 | −102.16 | 1 | 5.10 | 3.41 |
| End Combat Movement | 0.531 | −0.63 | −102.45 | 0.38 | 1.91 | 1.28 |

The attack's simulation stopped at the state the attack led to, before its
battle, as the real search's simulation 6 did, and still came out second best. The
two highest halving scores, Tsinghai's 3.41 and the attack's 2.13, share the
other 11 simulations, two at a time; ending Combat Movement, the network's
favourite at 0.53, drops out at 1.28. The attack's third simulation, simulation
9, is the first to play through the battle, at −101.42, as the attack's third
did in the real search, simulation 15. From then on the attack leads:

| Action | Simulations | Average result for the Comintern | $\sigma_m$ | Improved policy $\pi'_m$ |
| --- | ---: | ---: | ---: | ---: |
| Shensi → Hopeh | 7 | −101.60 | 5.70 | 0.900 |
| Shensi → Suiyuan | 1 | −102.40 | 1.32 | 0.010 |
| Shensi → Szechwan | 1 | −102.63 | 0 | 0.003 |
| Shensi → Tsinghai | 6 | −102.25 | 2.12 | 0.045 |
| End Combat Movement | 1 | −102.45 | 0.99 | 0.042 |

The search plays the attack. Its improved policy, beside the network's
probabilities and the visit shares of the search by the PUCT score after 16 and
after all 64 simulations:

| Action | Network's probability | Visit share after the first 16 simulations by the PUCT score | Improved policy after 16 simulations of Gumbel search | Visit share after all 64 by the PUCT score |
| --- | ---: | ---: | ---: | ---: |
| Shensi → Hopeh | 0.10 | 0.19 | 0.90 | 0.56 |
| Shensi → Suiyuan | 0.10 | 0.06 | 0.01 | 0.03 |
| Shensi → Szechwan | 0.09 | 0.06 | 0.003 | 0.08 |
| Shensi → Tsinghai | 0.18 | 0.44 | 0.05 | 0.14 |
| End Combat Movement | 0.53 | 0.25 | 0.04 | 0.19 |

The 16 simulations by the PUCT score went 7 times to Tsinghai, whose prior that
draw of the exploration noise had raised to 0.27, and 3 times to the attack:
their visit shares would teach the network Tsinghai, and Tsinghai would be
played. The 16 of Gumbel search reach the battle sooner, at simulation 9, and
their improved policy gives the attack 0.90, more than the 0.56 of all 64
simulations by the PUCT score. With the noise, over 200,000 draws of it, the
Gumbel search plays the attack in 64% of them, and its improved policy gives the
attack 0.72 on average.
In a third of the draws the attack is not among the two that go on after the
first halving round, so no simulation reaches its battle, and the search plays
Tsinghai or ends Combat Movement.

**Open here:**

- **Cost.** A search of 16 to 32 simulations asks for about 16 to 32 network
  evaluations, one a simulation, against about 135 a decision now: 4 to 8 times
  fewer (inferred). Whether its training samples teach as much is the question.
- **Dice.** One simulation of an attack plays one roll of its battle's dice, so
  an average after one or two simulations is one outcome. Go and chess, the
  paper's board games, have no dice.
- **Results a few actions deep.** The attack at decision 612 needed three
  simulations to reach its battle, in both searches. The first halving round
  gives each action one, and drops half of the actions on what one simulation
  found, as a third of the noise's draws did to the attack.
- **How the averages are rescaled.** Rescaled across the root's actions, the
  attack's lead of 1.03 points over the worst action counted as the whole scale,
  as any lead would. The paper used $c_{\text{scale}} = 1$ for Go and chess and
  0.1 for Atari's video games, and does not say how it brought Go's and chess's
  values to the range from 0 to 1. The PUCT score here uses the whole tree's
  range (section 4.3), which would make $\sigma_m$ differ less between the
  root's actions and the improved policy flatter (inferred).
- **Tree reuse.** A reused tree brings visits to the root's actions before the
  search begins (section 4.7), while Sequential Halving counts every action's
  simulations from zero. The paper and `mctx` begin every search with a fresh
  tree.
- **The action played in game round 1.** Self-play draws it from the visit
  shares (section 4.5). On 9×9 Go, Gumbel MuZero kept MuZero's draws in
  proportion to the visit counts in the first 30 moves of each game, and gained
  from them (figure 8b).
- **Full and fast searches.** Every Gumbel search leaves a policy target worth
  keeping, whatever its number of simulations; whether KataGo's split into full
  and fast searches (section 7.1) still pays is open.
- **Held-out evaluation** would search without the Gumbel noise, as the
  paper's evaluation did.

**Would settle it:** the first item of choice B of
[Q-032](../questions.md#open-questions): Gumbel search built into
`searchDecision` (`src/search.cpp`) and its policy target into the training
sample (`_decide` in `studies/campaign/learning.py`), then two training runs of
equal wall-clock time from the same network, one with each search, measured on
the 24 held-out seeds (section 10).

**More detail.** The stand-in average of an action no simulation has tried mixes
the network's value of the root for the alliance choosing, $v_k$ (section 8.1),
counted once, with the tried actions' averages, weighted by their probabilities
and counted once for each of the $N$ simulations at the root (the paper's
appendix D; `qtransform_completed_by_mix_value` in `mctx`):

$$
\bar v_{\text{stand-in}} = \frac{v_k + N \times \bar v_{\text{tried}}}{1 + N}
\quad \text{where} \quad
\bar v_{\text{tried}} = \frac{\sum_{\text{tried } j} p_j \bar v_j}{\sum_{\text{tried } j} p_j}
$$

Below the root, the paper's Full Gumbel MuZero chooses the action whose share
of the visits lags its improved policy the most, the action $m$ with the
highest

$$
\pi'_m - \frac{n_m}{1 + N}
$$

where $n_m$ and $N$ are counted at that node; on 9×9 Go it did a little better
than keeping the PUCT score below the root (appendix E, figure 7). With several
simulations a request (section 4.7), which actions a halving round's simulations
begin with is known before any of their results come back, so the root needs no
virtual loss to spread them (inferred).

#### Search-guided self-play or direct policy learning, and which opponents?

**Now.** AlphaZero-style search-guided self-play. With `--opponent-fraction 0`
(the default), all three alliances play with the live network. With
`--opponent-fraction F` in continuous self-play (adopted on 29 November 2026 in
[Q-024](../questions.md#answered)), that share of games mixes the live network
with frozen historical checkpoints from an archive (`OpponentPool` in
`studies/campaign/opponent_pool.py`), while the scripted balanced policy stays
strictly unseen for held-out evaluation.

**Open.** The [plan](../plans/japan_china_full_rules_plan.md#2-training-approach)
still keeps masked PPO, a policy trained without a search at every decision, as
a competing method. Whether historical self-play plus a wider replay buffer
beats pure self-play at equal compute is being measured next.

**Measured** on 21 November: as the Allies against the scripted policy on the
six held-out seeds, the network after the last network update of the training run of 19 to 21 November made 249
decisions a game against the scripted Allies' 483, and the KMT ended with 8.5
land territories against 18.5
([record](../archive/records/long_run_samples_2026_11_21.md#the-network-as-the-allies-against-the-scripted-policy)).
Playing only itself, the network had not met a Japan that attacks as the
scripted one does (inferred). Elsewhere, OpenAI Five played its newest network
against itself in 80% of its games and against older networks in 20%, to avoid
a strategy collapse in which the agent forgets how to play against other
opponents ([Berner et al. 2019](https://arxiv.org/abs/1912.06680), section
3.2); AlphaStar started from networks trained on human games and trained a
league of agents, because plain self-play forgot what it had learned and chased
its tail
([DeepMind](https://deepmind.google/blog/alphastar-grandmaster-level-in-starcraft-ii-using-multi-agent-reinforcement-learning/));
and in seven-player Diplomacy, self-play from scratch converged to strategies
incompatible with agents started from human games, which its authors take as
evidence that self-play from scratch may be insufficient there
([Bakhtin et al. 2021](https://arxiv.org/abs/2110.02924)). On 24 November, on all 24 held-out seeds, the
network after 595 network updates of the training run under the land-weighted
score scored −74.1 as the Allies, 72.0 ± 6.7 below the scripted Allies and
6.9 ± 3.0 below the untrained network; its Allies ended with 7.5 land zones
against the scripted Allies' 20.3, and the scripted Axis with 15.8 against 8.9.
In the 31 self-play games that finished just after the 595th network update,
Japan invaded no zone of China
([record](../archive/records/training_land_weighted_update_595_2026_11_24.md#play-against-the-scripted-balanced-policy)).
The same pattern repeated in the 256×16 training run: after peaking in all three
seats at network update 55 (+21.4 Axis, −35.1 Allies, −82.1 Comintern), pure
self-play regressed at update 138 (−68.2 Allies, −88.8 Comintern) and did not
recover by update 230 (−60.8 Allies, −92.0 Comintern, +20.4 Axis), even while
Comintern climbed to −69.6 in self-play and predicted its held-out outcome
+25.6 points too optimistically
([update-138 record](../archive/records/training_256x16_update_138_2026_11_27.md),
[update-230 record](../archive/records/training_256x16_update_230_2026_11_28.md),
[Q-024](../questions.md#answered)). Through 93 and 189 network updates with the historical self-play opponent pool
below (`4-opponent-pool` and `5-opponent-pool`, ~31% mixed games, 150,000-sample
replay buffer), Axis climbed to a new project-wide high of +24.3 (+31.0 ± 5.4
above scripted), while Allies (−57.3 at `pool-93`, −63.8 at `pool-189`) and
Comintern (−94.3, −95.8) remained low against scripted `balanced`
([pool-93 record](../archive/records/training_256x16_pool_93_2026_11_30.md),
[pool-189 record](../archive/records/training_256x16_pool_189_2026_12_01.md)).
A matched 192-game neural head-to-head of `pool-189` vs `update-55` across all
8 seatings showed that opponent-pool training **genuinely improved all three
seats** against neural opponents (Axis +3.8 ± 1.2, Allies +7.4 ± 1.6 with
Allies land battles up 38× from 0.5 to 19.0, Comintern +2.1 ± 1.3; `AAA` is the
unique strict pure-strategy Nash equilibrium), proving that the scripted
benchmark drop was pure opponent-style distribution shift against scripted
Japan's off-policy turn-1 land blitz rather than minority-seat regression
([head-to-head record](../archive/records/head_to_head_pool_189_vs_update_55_2026_12_01.md));
by 285 opponent-pool updates, Allies also broke out +16.2 ± 5.2 on the unseen
scripted policy (to −47.6, 18/24 seeds) while Axis held +23.3 (all 24 seeds
positive) and Comintern stayed at −98.0
([pool-285 record](../archive/records/training_256x16_pool_285_2026_12_02.md));
and by 573 opponent-pool updates (11,460 games, 2.42 billion evaluations),
Comintern broke out +15.5 ± 3.0 to −82.5 (+8.5 ± 3.4 above scripted, record
1.92 CCP zones) while Axis held +20.1 (record 45.1 air flights/game) and Allies
oscillated back to −62.1, beating 256×8 update 595 in all three seats
([pool-573 record](../archive/records/training_256x16_pool_573_2026_12_04.md));
and by 634 opponent-pool updates (12,680 games, 2.70 billion evaluations), all
three seats fired together — Axis hitting a project record of +27.2 (+33.9 ±
5.1 above scripted, +5.8 ± 2.4 above update 55), Allies rebounding +9.9 ± 5.1
to −52.3, and Comintern holding −84.4 (+6.6 ± 3.5 above scripted), sweeping
`untrained`, `update 138`, `update 230`, `pool-93`, `pool-189` and 256×8 update
595 in all three seats
([pool-634 record](../archive/records/training_256x16_pool_634_2026_12_05.md),
[Q-026](../questions.md#open-questions)). Against a person they did not hold:
in the owner's first game, played as the Axis from 2 to 8 December against the
network after 333 opponent-pool network updates, the owner's Japan prepared for
three game rounds, then invaded and took every land zone of the KMT, the CCP
and Mongolia, while the network's KMT bought Cavalry and began no battle
before game round 5
([record](../archive/records/owner_game_axis_2026_12_08.md),
[Q-033](../questions.md#open-questions)).

**How historical opponent diversity works in the code.** To run mixed-opponent
games on the Mac's GPU under the 8-core / 20 GB allowance without splitting
compiled inference batches across multiple networks, four pieces work together:

1. **Per-game seat assignments (`OpponentPool` in
   `studies/campaign/opponent_pool.py`, wired in `studies/campaign/run.py`).**
   Each new game in `feed()` receives a `seats` map naming whether `axis`,
   `allies` and `comintern` play on slot `0` (live learning network) or an
   active frozen opponent slot (`1..K`). Pure self-play games (`1 - F`) keep
   all three seats on slot `0`; mixed games (`F`) assign either one opponent
   seat and two live seats, or two opponent seats and one live seat
   (`--opponent-two-seat-fraction`). The archive starts from any seed exports
   passed via `--opponent-pool` (validated for matching architecture and zone
   input layout by `load_opponent_export` in `studies/campaign/model_export.py`,
   which accepts exports from older engine commits) plus every new export
   written by `export_model()`, after every `--model-export-every` network
   updates and at each stop, deduplicated by path and weights digest.
   Each game records its `seats` in `manifest.json` so live performance against
   every historical opponent can be tracked separately from pure self-play.
2. **Only live seats produce training samples (`play_episode` in
   `studies/campaign/learning.py`).** Decisions belonging to an opponent seat
   (`slot > 0`) never enter `pending` or `self.replay`, so the policy head
   never learns to imitate older or weaker moves. Live seats' kept decisions
   are stamped with the game's true final scores against that opponent mix,
   teaching the value head expected outcomes across diverse opponents rather
   than one self-play partner.
3. **Separate search trees and cheaper opponent searches (`play_episode`,
   `LearningConfig.opponent_search_simulations`).** `play_episode` keeps one
   `SearchTree` per distinct model slot used in the game so cached priors and
   values from different networks never mix. Opponent seats run fast searches
   only (`--opponent-simulations`, defaulting to `--simulations`, with no root
   noise and reused visits counted), never expensive kept searches.
4. **Single-network compiled passes per slot on the GPU
   (`InferenceClient::modelSlot` in `include/game/inference_client.hpp` and
   `SharedEvaluatorServer` in `studies/campaign/shared_evaluator.py`).**
   Requests carry the active `model_slot` byte (kind 2 byte 1 for batched
   `evaluateMany`, kind 3 for non-zero single-position `evaluate`). The server
   allocates one network per active opponent slot once on the device and copies
   weights in place on rotation (`set_opponent`), retiring a slot after
   `--opponent-games-per-slot` assignments and rotating it only once its
   in-flight game refcount reaches zero so no running search tree ever sees
   weights change mid-game. To preserve `--compiled-forward` throughput,
   `_next_slot_batch` dispatches one model slot per compiled GPU pass—picking
   the slot with the most waiting positions while guaranteeing no waiting slot
   waits more than two passes—so live positions and opponent positions coalesce
   into separate single-network compiled passes that share the same compiled
   kernels.

**Would settle it:** an equal-compute comparison against pure self-play on all
24 held-out seeds and head-to-head matches across saved checkpoints.

#### Should the engine leave out actions that are never better?

**Now.** Since 5 November the engine leaves out two actions that do what another
legal action of the same decision does, at greater cost, on the user's decision:
a strategic rail move to a zone the unit also reaches by an ordinary move, which
spends rail capacity and ends the unit's movement, and the printed price once
Improved Construction offers the discount (RB 8.2.1 offers the discount or the
condensed stages). In random games they were 3.0% of legal actions and, in 1 game
of 240, 1,930 legal actions. The engine still offers copies of one action for each
of several identical units, and lets a player skip the free recruitment roll.

**Alternative.** Leave those out too:

| Action | Why it is never better | In random games |
| --- | --- | ---: |
| The same action for another of several identical units | the states differ only in the units' names | 10.2% of legal actions |
| Ending the Place Units Phase without the recruitment roll | the roll is free and every result helps (RB 12.7) | skipped 472 times in 48 games |

**The catch.** An action may go only if it is never better in any state, and some
that look so are not. Cargo kept aboard a landed air transport cannot be
carpet-bombed, since carpet bombing attacks only land units, so taking every unit
off its transport before the Place Units Phase would change the game. The user
kept that choice; what the rules forbid is an upgrade that would leave a
transport with cargo it may not carry
([RCL-021](../../game_content/rules/source_answered_questions.md#rcl-021-upgrading-a-unit-aboard-a-transport)).
Merging identical units touches the list of legal actions, the network input and
the search, so it needs its own check.

**Measured:** the percentages above
([record](../archive/records/never_better_choices_2026_11_05.md)). Fewer legal
actions would also help the simulations of the question above. **Would settle
it:** the user's decision on the two left, then learning compared at equal
compute.

## 12. Glossary

Terms in the order the document introduces them. Each means one thing only; the
last three lists give the symbols of the formulas, the words that need a
qualifier, and the names the code and the dated records use instead.

**The game (section 2)**

- **Alliance (player):** Axis, Allies or Comintern; each chooses for its nations.
- **State:** everything about the game at one moment, its position in a board
  game's words.
- **Decision:** a state where one alliance must choose an action.
- **Action:** one choice at a decision. A **legal action** is an action the rules
  allow there.
- **Chance event:** a state where the engine rolls dice.
- **Terminal state:** the end of the game, after the eleventh game round.
- **Game round:** one of the game's eleven rounds, the last in July 1941.
- **Final score:** an alliance's wealth minus the other two alliances' combined
  wealth at the end of the game.
- **Planning key:** a digest that identifies a state exactly.
- **Decision 612:** the running example: game round 5 of a game played on
  5 November, the Comintern choosing the CCP's Combat Movement from 5 legal
  actions.

**What a network gives (section 3)**

- **Network:** it turns a decision into three values and a probability for
  every legal action; one network serves all three alliances, or, with
  `--networks three`, each alliance has its own.
- **Policy:** how likely an agent is to choose each legal action.
- **Value:** a network's estimate of an alliance's final score, in hundreds of
  points.
- **Prior:** a network's probability for an action, as the search uses it.
- **Parameters:** all the numbers training adjusts: the weights and biases of
  the linear layers, the embeddings among them, and the identity embeddings.

**Search (section 4)**

- **Search (MCTS):** the simulations that pick an action at a decision.
- **Simulation:** one look ahead from the root, on a copy of the game: it
  chooses a path by the PUCT scores, asks the network about the state where it
  stops and backs up the result.
- **Path:** the states a simulation passes through and the actions it plays,
  from the root to the state where it stops.
- **Backing up:** adding a simulation's result to every state and action on its
  path, with one more visit each.
- **Root:** the current state, where every simulation of a search starts.
- **Search tree:** what a search remembers between simulations; a game reuses it
  from one decision to the next, below the state reached.
- **Tree reuse, reused tree:** the next search of a game starts from the part of
  the last search's tree below the state the game reached, its visit counts
  included: the reused tree.
- **Node:** a state the search tree holds, with its planning key, the statistics
  of the actions tried there and a saved copy of the game at that state.
- **Visit count:** how many simulations played an action.
- **PUCT score:** an action's value term, its average result rescaled between the
  worst and best averages seen, plus its exploration term, a bonus from its prior
  that shrinks each time the action is tried.
- **Visit share:** an action's visit count divided by the number of simulations;
  AlphaZero's search probability.
- **Temperature:** how closely the move played follows the visit counts: at
  temperature 1 it is drawn in proportion to them, as in self-play's first game
  round; near 0 it is the most visited action, as in self-play after it and in
  held-out evaluation.
- **Most visited action:** the action at the root with the most visits; among
  several, the one whose simulations' average result is best for the alliance
  choosing, then the one with the higher prior; among those still tied, one at
  random in self-play and the first by identifier in held-out evaluation.
- **Exploration noise:** random noise mixed into the priors at the root, during
  training.
- **Simulation depth:** how many actions and dice rolls a simulation played from
  the root before it stopped.
- **Depth limit:** the greatest simulation depth allowed, 16 in current runs; a
  simulation that reaches it stops and uses an estimate of the state there.
- **Simulations per request:** how many simulations' paths a search chooses
  before it asks the inference server about the states where they stopped, all
  in one inference request; 1 by default, 8 in training runs.
- **Virtual loss:** a simulation waiting for its inference request's answer,
  counted meanwhile on every action of its path as a visit with the worst value,
  so that the other simulations of the same request choose other paths.

**The input (section 5)**

- **Input:** a decision turned into numbers: the non-zero zone, global and action
  feature values, and each legal action's zones.
- **Feature:** one numbered input slot with a fixed meaning. The code names it a
  column.
- **Feature value:** the whole number a decision gives a feature; only non-zero
  feature values are stored.
- **Feature family:** a group of features with one name pattern, such as `units`.
- **Zone features, global features, action features:** the three lists of
  features: 35,342 that every zone has, 2,779 about the state as a whole and
  11,046 that every legal action has.
- **Feature matrix:** one part of the input pictured as a matrix with one row per
  zone or per legal action, or a single row for the global features, and one
  column per feature.
- **Feature vector:** one row of a feature matrix: all the feature values of one
  zone, of the state as a whole or of one legal action.
- **Role:** the part of an action feature's name, such as `0_source`, that says
  how the action relates to the unit or zone a detail names.
- **An action's zones:** its source zone, the zone it starts from; its target
  zone, the zone it acts on; and its path zones.
- **Static features:** 39 per zone and 22 per directed border, the same in every
  state.
- **Layout version:** an identifier of the full set of features and static
  features; a network refuses inputs of another layout.

**The network (section 6)**

- **Vector:** a list of numbers. The vectors that describe a zone, the state as a
  whole or a legal action inside a network have as many numbers as the width.
- **Width:** how many numbers each of those vectors and each embedding has: 64 in
  a 64×2 network.
- **Linear layer:** a multiplication by a learned matrix, the layer's weights,
  plus a learned bias, usually followed by the GELU activation function.
- **Neuron and connection:** in the usual drawing of a layer, each input and
  output is a neuron, and each weight a connection from an input neuron to an
  output neuron.
- **Activation function:** a fixed function applied to each number a linear layer
  gives; here GELU, $r \Phi(r)$.
- **Layer normalization:** rescaling a vector to an average of 0 and a spread of
  1, then a learned scale and shift for each number.
- **Input layer:** the feature vectors as the network's input, one input neuron
  per feature.
- **Embedding:** the weights on the connections that leave one input neuron, one
  per output; for a feature, the learned vector added in wherever the feature has
  a non-zero value.
- **Embedding table:** an embedding layer's weights, a matrix with one row per
  feature. A network has three, the zone, global and action embedding tables:
  every zone's feature vector goes through the one zone embedding table, and
  every legal action's through the one action embedding table.
- **Weight sharing:** using the same weights in several places of a network:
  every zone's input neuron $q$ has the same embedding $e_q$, from the zone
  embedding table, and a convolutional network uses the same weights at every
  point of a grid.
- **Embedding layer:** the network's first linear layer, which reads one feature
  vector, without bias or activation function. A network has three: one for the
  zones, which reads every zone's feature vector, one for the global features and
  one for the legal actions, which reads every legal action's feature vector.
- **Feature scaling:** the fixed formula $\operatorname{sign}(a)\ln(1 + |a|)$
  that turns a feature value $a$ into its input neuron's value.
- **Embedding lookup:** computing an embedding layer by fetching only the
  embeddings of its non-zero inputs, each times its input, and adding them up.
- **Identity embedding:** a zone's own learned numbers, as many as the width,
  which let the network tell zones apart.
- **Zone vector, global vector, action vector:** the vectors that describe a
  zone, the state as a whole and a legal action.
- **Message-passing layer:** one layer in which every zone hears from its
  neighbours along the borders; a 64×2 network has 2.
- **Network depth:** the number of message-passing layers.
- **Summary vector:** one vector of the state, from the global vector and the
  zone vectors' average and maximum.
- **Value head:** the linear layers that turn the summary vector into three
  values.
- **Policy head:** the linear layers that turn an action's combined vector and the
  summary vector into the action's logit.
- **Logit:** an action's or a group's raw preference, which a softmax turns into
  a probability.
- **Softmax:** turning logits into probabilities that add up to 1.
- **Hierarchical softmax, level:** the softmaxes by which action probabilities are
  built, one level after another: kind, what acts, how it travels, what it acts
  on, and the action.

**Training samples and training (sections 7 and 8)**

- **Training iteration:** one turn of the training loop: as many games as are
  in play at once that ended (20 in the Mac profile, 25 in the training run at
  256×16) and the network update that trains on them. In self-play that
  never stops the games go on through the network update; in alternating
  training iterations they start together with the network held fixed, and the
  network update follows the last of them. The code and the dated records call a
  training iteration's games a batch.
- **Self-play that never stops:** training in which the game threads play one
  game after another while network updates run beside them, and every game takes
  up the new network at once (section 9.1; `--continuous`).
- **Training sample:** one saved decision: what the network read, who chose, how
  the search split its simulations among the legal actions and the final scores.
- **Kept decision:** a decision kept as a training sample. Whether it is kept is
  drawn before its search, which then runs 256 simulations with exploration
  noise instead of 16 without (section 7.1).
- **Full search, fast search:** KataGo's names for the search at a kept
  decision, with more simulations and exploration noise, and the search at any
  other decision, with fewer and no noise, only to choose the move. A fast
  search's budget counts the visits the reused tree brings to its root.
- **Policy target:** a training sample's visit shares, the action probabilities a
  network is trained toward.
- **Value target:** a training sample's final scores, divided by 100, the values
  a network is trained toward.
- **Loss:** a number that measures how far a network's outputs are from the
  training samples' targets: the value loss, a squared error, plus the policy
  loss, a cross-entropy. Training lowers it.
- **Cross-entropy:** the policy loss, lowest when the action probabilities equal
  the visit shares.
- **Entropy:** of a decision's visit shares, minus the sum over its legal
  actions of each visit share times the natural logarithm of that visit share:
  the lowest value the cross-entropy can take.
- **Kullback–Leibler divergence (KL divergence):** the cross-entropy less the
  visit shares' own entropy: zero only when the action probabilities equal the
  visit shares.
- **Gradient:** for one parameter, how fast the loss would change if that number
  were raised a little.
- **Learning rate:** how far Adam moves a parameter in one Adam step while its
  gradients keep their sign: 0.001.
- **Adam step:** one change of every parameter of a network by the Adam
  optimizer: against the average of its recent gradients, divided by their
  typical size, times the learning rate.
- **Replay buffer:** the latest training samples, at most 8,000, that training
  draws from.
- **Minibatch:** the 32 training samples one training step draws at random from
  the replay buffer; the training command's `--batch-size`.
- **Training step:** one minibatch, read by the network, and one Adam step. The
  training command names the number of training steps per network update
  `--epochs`.
- **Network update:** the training steps after a training iteration's games, 525
  in the Mac training command; in self-play that never stops they run beside the
  games.
- **Generation:** the network after a given number of network updates; a fresh
  network is generation 0.
- **Model export:** the network saved to a file, at the start of a run, after
  every 24th network update and whenever the run stops.
- **Checkpoint:** a full save of a training run, for resuming it.

**Running it (section 9)**

- **Game process:** an operating-system process that plays several games, one
  per game thread; the Mac profile runs 6 of 4.
- **Game thread:** a thread that plays one game, searching at every decision.
- **Adapter:** the Python layer around the engine
  (`studies/shared/campaign_adapter.py`) that the game loop and the Python search
  call; it also offers the alliances their declarations in turn, as the C++
  search does for itself (section 4.7).
- **Engine call:** a call from Python into the engine, such as listing a state's
  legal actions. The Python search made about 27 for each network evaluation;
  the C++ search runs a decision's whole search in one (section 9.3).
- **Python's lock:** CPython's global interpreter lock, which lets only one
  thread of a process run Python at a time; an engine call, the C++ search among
  them, gives it up while the engine works.
- **Concurrent games:** the games being played at the same moment, each holding
  its search tree in memory.
- **Inference server:** the process that runs the network for every game's
  states and sends each game thread its priors and values (sections 4.2 and
  9.2); the tools and the dated records name it the coordinator.
- **Network evaluation:** a network's output for one state, its priors and values;
  a search asks for about one per simulation.
- **Inference request:** a game thread's request for the network evaluation of
  one state, or of the states of several simulations of one search at once.
- **Shared memory:** memory that two processes can both read; a game thread
  writes each inference request's arrays into its own block of it.
- **Pipe:** a channel the operating system keeps between two processes; each
  game thread sends its inference requests' notes and receives its replies
  through its own, as short binary messages
  (`include/game/inference_client.hpp`).
- **Inference batch:** the states the inference server evaluates together: every
  inference request waiting when it starts, answered in one forward pass. Its
  number of states is the *inference batch size*. On the GPU the inference
  server collates the next inference batch while the GPU computes the last one
  (*overlapped inference batches*).
- **Collating:** joining the arrays of an inference batch's states end to end for
  one forward pass, with each state's indices shifted to point into the joined
  arrays; with a network for each alliance, each network's states together.
- **Forward pass:** one run of the network over all the states of an inference
  batch at once. Each state keeps its own vectors, but every PyTorch call works on
  the arrays that hold them all.
- **PyTorch call:** one instruction to PyTorch, the library that does the
  network's arithmetic, to apply one function, such as a matrix product or GELU,
  to whole arrays at once. A forward pass is a list of 138 to 846 PyTorch calls,
  however many states it holds; a PyTorch call is not a training step.
- **Call overhead:** what a PyTorch call costs whatever the size of its arrays:
  Python's and PyTorch's work to check them, choose a routine and make room for
  the result, and on the GPU, handing the PyTorch call over.
- **FLOP (floating-point operation):** one multiplication or one addition of two
  numbers.
- **Multiply-add:** one input times its weight, added to an output's sum: two
  FLOPs. A linear layer is made of them; the linear layers of a 64×2 forward pass
  do about 3.4 million FLOPs for each state with 14 legal actions.
- **Request handling:** the inference server's work for an inference batch outside
  the forward pass: reading the inference requests' notes from the pipes and
  their arrays from shared memory, collating, turning the outputs into priors and
  sending the replies through the pipes.
- **Decisions per hour:** decisions searched per hour across all concurrent games,
  the measure of self-play speed for one network and search. It falls in
  proportion to the search's simulations, and with the network's size only where
  the network, not the cores, limits (section 9.3).
- **Windows PC:** the owner's second training machine, with an NVIDIA GPU on
  which its inference server runs the forward passes (section 9.2).
- **CUDA:** NVIDIA's software for computing on its GPUs.

**The inference server's levers (section 9.3)**

- **Grouped matrix product:** one PyTorch call that multiplies each network's
  states by that network's own weights.
- **Padded product:** one batched matrix product of three networks, each
  network's states padded with empty ones to the largest network's count.
- **Compiling a forward pass:** having PyTorch's compiler, `torch.compile`, turn
  a forward pass's PyTorch calls, once and ahead of time, into fewer routines that
  each do the work of several PyTorch calls; built for one network's zone and
  position layers (`--compiled-forward`).
- **State bucket:** one of the fixed numbers of states the zone and position
  layers are compiled for; an inference batch is padded with empty states to the
  next one.
- **CUDA graph:** a forward pass's PyTorch calls recorded once on an NVIDIA GPU and
  replayed with a single call overhead.
- **Half precision:** numbers of 16 bits, with about 3 significant digits,
  instead of the 32 bits, with about 7, that the network computes with.
- **Second inference server:** a second inference server serving half the game
  processes.

**Measuring strength and size (sections 10 and 11)**

- **Held-out evaluation:** games of fixed networks, without exploration noise,
  against scripted opponents on seeds training never used; it measures playing
  strength.
- **Losses on fresh games:** the value loss and the KL divergence of a game's
  training samples, measured when the game ends, before it trains the network;
  `fresh_games` in a run's `manifest.json`.
- **Explained variance:** one minus a value loss divided by the variance of the
  same games' final scores: the share of the final scores' spread that the
  network's values account for, 0 for always predicting the mean and 1 for
  exact values.
- **Linear model:** a prediction of the final scores that multiplies each
  feature value, after feature scaling, by a learned number, the same for a zone
  feature in every zone, and adds them up; fitted by ridge regression, which
  keeps those numbers small, on other games than those it predicts. It is a
  yardstick for the values (`tools/rate_replay_samples.py`; section 11).
- **Residual block:** two convolutions whose result is added to their input;
  AlphaZero's networks are stacks of them, as this one is a stack of
  message-passing layers.
- **Receptive field:** how many points or borders a network's layers carry
  information, divided by the largest distance on its board: 0.3 for a 64×2
  network here.

**Gumbel search (section 11), not built**

- **Gumbel search:** a search that tries a draw of at most 16 legal actions at
  the root, shares its simulations among them by Sequential Halving, plays the
  one with the highest halving score at the end, and stores the improved policy
  as the policy target (Danihelka et al. 2022). **Gumbel MuZero** is MuZero,
  DeepMind's successor to AlphaZero, with this search at the root and the PUCT
  score below it.
- **Gumbel noise:** a random number added to each legal action's log
  probability, made so that the action with the highest sum is a draw from the
  network's probabilities.
- **Sequential Halving:** spending a search's simulations in halving rounds.
- **Halving round:** one part of Sequential Halving: every action still in gets
  the same number of simulations, and at its end the half with the lower
  halving scores drop out, down to two.
- **Halving score:** a legal action's log probability, plus its Gumbel noise,
  plus a bonus for what its simulations found.
- **Improved policy:** the network's probabilities, each multiplied by the
  exponential of that bonus and scaled to add up to 1: Gumbel search's policy
  target.
- **Stand-in average:** the average result an action that no simulation tried
  is given: the network's value of the root mixed with the tried actions'
  averages.

**Symbols in the formulas**

Each symbol means one thing in the whole document.

| Symbol | What it stands for | Section |
| --- | --- | --- |
| $\bar v$ | an action's average result so far in a search, for the alliance choosing | 4.3 |
| $v_{\min}$, $v_{\max}$ | the lowest and the highest such average in the search's tree so far | 4.3 |
| $P$ | an action's prior | 4.3 |
| $n$ | the number of simulations that have played an action at a state | 4.3 |
| $N$ | the number of simulations that have played any action at that state | 4.3 |
| $c_{\text{puct}}$ | the weight of the exploration term, 1.5 | 4.3 |
| $y_1$, $y_2$ | the outputs of the toy linear layer | 6.2 |
| $r$, $\Phi(r)$ | a number GELU acts on, and the chance that a standard normal variable falls below it | 6.2 |
| $q$ | a feature's number | 6.3 |
| $z$, $z'$ | zones | 6.3, 6.6 |
| $a$, $x$ | a feature value, and the input it becomes by feature scaling | 6.3 |
| $x_{zq}$ | zone $z$'s input for feature $q$ | 6.3 |
| $e_q$ | the embedding of feature $q$ | 6.3 |
| $y_z$ | zone $z$'s output of the embedding layer | 6.3 |
| $h_z$ | zone $z$'s vector | 6.6 |
| $u$ | the global vector | 6.6 |
| $f_{z \to z'}$ | the static features of the border from zone $z$ to zone $z'$ | 6.6 |
| $d$ | the network depth: the number of message-passing layers | 6.6 |
| $\ell_i$, $p_i$ | the logit and the probability of the $i$-th item of a list that a softmax turns into probabilities | 6.8 |
| $k$ | an alliance: 1 the Axis, 2 the Allies, 3 the Comintern | 8.1 |
| $v_k$ | the network's value for alliance $k$ | 8.1 |
| $s_k$ | the value target: alliance $k$'s final score divided by 100 | 8.1 |
| $m$ | a legal action of a decision | 8.1 |
| $\pi_m$ | the visit share of legal action $m$ | 8.1 |
| $p_m$ | the network's probability for legal action $m$ | 8.1 |
| $L_{\text{value}}$, $L_{\text{policy}}$ | the value loss and the policy loss | 8.1 |
| $g$ | a parameter's gradient in one training step | 8.3 |
| $\bar g$, $\overline{g^2}$ | Adam's running averages of a parameter's gradient and of its squared gradient | 8.3 |
| $\hat g$, $\widehat{g^2}$ | the same two averages, corrected for having started at zero | 8.3 |
| $t$ | the number of an Adam step, counted over the whole run | 8.3 |
| $\eta$ | the learning rate, 0.001 | 8.3 |
| $\epsilon$ | $10^{-8}$, which keeps Adam's division safe | 8.3 |
| $\Delta$ | the change an Adam step makes to a parameter | 8.3 |
| $b$ | a number of independent training samples whose gradients are averaged | 8.6 |
| $G_m$, $U_m$ | legal action $m$'s Gumbel noise, and the random number between 0 and 1 it is made from | 11 |
| $\bar v_m$, $n_m$ | $\bar v$ and $n$ for legal action $m$ | 11 |
| $\hat v_m$ | $\bar v_m$ rescaled from 0, the worst of the root's actions, to 1, the best | 11 |
| $n_{\max}$ | the most simulations any legal action at the root has had | 11 |
| $c_{\text{visit}}$, $c_{\text{scale}}$ | Gumbel search's constants, 50 and 0.1 | 11 |
| $\sigma_m$ | what legal action $m$'s simulations add to its halving score | 11 |
| $\pi'_m$ | the improved policy's probability for legal action $m$ | 11 |
| $\bar v_{\text{stand-in}}$, $\bar v_{\text{tried}}$ | the stand-in average, and the tried actions' averages weighted by their probabilities | 11 |

**Words that always carry a qualifier**

| Word | Its meanings here, each always written in full |
| --- | --- |
| step | a *training step* (section 8.4); an *Adam step* (section 8.3). A simulation's actions and dice rolls are counted as its *simulation depth*. |
| batch | a *minibatch* of training samples (section 8.4); an *inference batch* of states (section 9.2) |
| round | a *game round*, one of the game's eleven; a *halving round* of Gumbel search (section 11) |
| evaluation | a *network evaluation* (section 9.2); *held-out evaluation*, which measures strength (section 10) |
| update | a *network update* (section 8.4); a message-passing layer changes a zone vector or the global vector by a *correction* (section 6.6) |
| depth | *simulation depth* (section 4.7); *network depth* (section 6.6) |
| score | the *final score* (section 2.4); the *PUCT score* (section 4.3); the *halving score* of Gumbel search (section 11) |
| value | a network's *value* (section 3); a *feature value* (section 5.1) |
| unit | a game unit, such as mountain infantry; the network's units are called *neurons* (section 6.2) |
| move | a unit's movement in the game, as in Combat Movement or an ordinary move; a choice at a decision is an *action* |
| row | a row of a named matrix or table: a feature matrix's row is a *feature vector*, an embedding table's row an *embedding* |

**Names in the code and the dated records**

| Name there | This document's term |
| --- | --- |
| coordinator (`tools/profile_coordinator.py`, the dated records), `SharedEvaluatorServer` | inference server |
| round (`tools/replay_coordinator_rounds.py`, the dated records) | inference batch |
| pass, network pass | forward pass |
| batch, training batch (supervisor, `--transitions-per-batch`, the dated records) | a training iteration's games |
| position (`batch.positions`, `PositionScope`, `failed-positions/`, the dated records) | state |
| column (`zone_columns`, `global_columns`, `action_columns`) | feature |
| question, answer (the dated records) | feature, feature value |
| row (the dated records) | embedding |
| option (`option_table`, `option_encoder`) | legal action |
| `--batch-size` | minibatch size |
| `--epochs` | training steps per network update |
| `--max-depth` | depth limit |
