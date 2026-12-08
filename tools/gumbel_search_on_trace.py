#!/usr/bin/env python3
"""Work out what Gumbel search would do at a decision whose PUCT search was traced.

Gumbel search (Danihelka et al. 2022, "Policy improvement by planning with
Gumbel", https://openreview.net/forum?id=bERaNdoegnO) is not built into this
program. This tool replays it, as DeepMind's reference code `mctx` implements it
(`gumbel_muzero_policy` in `mctx/_src/policies.py`), on the trace of a real
search kept in a dated record, so that the design document can show it on the
running example, decision 612:

- the root considers at most 16 legal actions, those with the highest log
  probability plus Gumbel noise, all of them when there are 16 or fewer;
- Sequential Halving shares the simulations among them by mctx's schedule
  (`get_sequence_of_considered_visits`): each action still in gets the same
  number, and after each round the half with the lower score drops out; the
  score is the Gumbel noise plus the log probability plus sigma of the action's
  completed value;
- an action's completed value is its average result, or, if no simulation has
  tried it, the mixed value: the network's value of the root mixed with the
  prior-weighted average of the tried actions' averages;
- sigma is (50 + the most visits of any root action) times 0.1 times the
  completed value rescaled to [0, 1] across the root's actions
  (`qtransform_completed_by_mix_value` with its defaults);
- the move played is the action with the highest score among the most visited;
  the policy target is the improved policy, softmax(log probability + sigma).

The search below the root is not replayed. Each action's k-th simulation is
given the result of that action's k-th simulation in the traced search; an
action that needs more simulations than the trace holds repeats its recorded
results from the first. The network's probabilities are its own, without the
exploration noise of the traced search, which Gumbel search does not use.

    python3 tools/gumbel_search_on_trace.py [--simulations 16] [--draws 200000] [--output out.json]
"""

from __future__ import annotations

import argparse
import json
import math
import random
from pathlib import Path

RECORD = Path(__file__).resolve().parents[1] / "docs/archive/records/training_sample_2026_11_05.json"
TRACE_KEYS = [
    "shensi_to_hopeh",
    "shensi_to_suiyuan",
    "shensi_to_szechwan",
    "shensi_to_tsinghai",
    "end_phase",
]
NAMES = [
    "Shensi to Hopeh",
    "Shensi to Suiyuan",
    "Shensi to Szechwan",
    "Shensi to Tsinghai",
    "End Combat Movement",
]
MAX_CONSIDERED = 16
C_VISIT = 50.0
C_SCALE = 0.1


def considered_visits(considered: int, simulations: int) -> list[int]:
    """mctx's Sequential Halving schedule: the visit count each simulation tops up."""
    if considered <= 1:
        return list(range(simulations))
    rounds = int(math.ceil(math.log2(considered)))
    sequence: list[int] = []
    visits = [0] * considered
    still_in = considered
    while len(sequence) < simulations:
        extra = max(1, int(simulations / (rounds * still_in)))
        for _ in range(extra):
            sequence.extend(visits[:still_in])
            for i in range(still_in):
                visits[i] += 1
        still_in = max(2, still_in // 2)
    return sequence[:simulations]


class Decision:
    def __init__(self, record: dict) -> None:
        sample = record["sample"]
        self.probabilities = list(sample["network_probabilities"])
        self.log_probabilities = [math.log(p) for p in self.probabilities]
        # The Comintern chose at decision 612; the network's values are in hundreds of points.
        self.root_value = sample["network_values"][2] * 100.0
        results: dict[str, list[float]] = {key: [] for key in TRACE_KEYS}
        first_sixteen = []
        for simulation in record["search_trace"]["simulations"]:
            results[simulation["first_move"]].append(simulation["comintern_value"])
            if simulation["number"] <= 16:
                first_sixteen.append(TRACE_KEYS.index(simulation["first_move"]))
        self.results = [results[key] for key in TRACE_KEYS]
        self.puct_first_sixteen = first_sixteen

    def completed(self, totals: list[float], visits: list[int]) -> tuple[list[float], list[float], float]:
        tried = [i for i, n in enumerate(visits) if n > 0]
        simulations = sum(visits)
        if tried:
            weight = sum(self.probabilities[i] for i in tried)
            tried_average = sum(self.probabilities[i] * totals[i] / visits[i] for i in tried) / weight
        else:
            tried_average = 0.0
        mixed = (self.root_value + simulations * tried_average) / (simulations + 1)
        values = [totals[i] / visits[i] if visits[i] else mixed for i in range(len(visits))]
        low, high = min(values), max(values)
        scale = (C_VISIT + max(visits)) * C_SCALE
        sigma = [scale * (v - low) / max(high - low, 1e-8) for v in values]
        return values, sigma, mixed

    def search(self, noise: list[float], simulations: int) -> dict:
        actions = len(self.probabilities)
        visits = [0] * actions
        totals = [0.0] * actions
        schedule = considered_visits(min(MAX_CONSIDERED, actions), simulations)
        top = max(self.log_probabilities)
        order = []
        for index in range(simulations):
            _, sigma, _ = self.completed(totals, visits)
            best, chosen = -math.inf, None
            for a in range(actions):
                if visits[a] != schedule[index]:
                    continue
                score = noise[a] + self.log_probabilities[a] - top + sigma[a]
                if score > best:
                    best, chosen = score, a
            result = self.results[chosen][visits[chosen] % len(self.results[chosen])]
            visits[chosen] += 1
            totals[chosen] += result
            order.append({"simulation": index + 1, "action": chosen, "visit": visits[chosen], "result": result})
        values, sigma, mixed = self.completed(totals, visits)
        most = max(visits)
        best, played = -math.inf, None
        for a in range(actions):
            if visits[a] == most and noise[a] + self.log_probabilities[a] + sigma[a] > best:
                best, played = noise[a] + self.log_probabilities[a] + sigma[a], a
        logits = [self.log_probabilities[a] + sigma[a] for a in range(actions)]
        peak = max(logits)
        weights = [math.exp(x - peak) for x in logits]
        total = sum(weights)
        improved = [w / total for w in weights]
        return {
            "order": order,
            "visits": visits,
            "averages": values,
            "sigma": sigma,
            "played": played,
            "improved_policy": improved,
        }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--simulations", type=int, default=16)
    parser.add_argument("--draws", type=int, default=200_000)
    parser.add_argument("--seed", type=int, default=612)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    decision = Decision(json.loads(RECORD.read_text()))
    actions = len(decision.probabilities)

    puct_visits = [decision.puct_first_sixteen.count(a) for a in range(actions)]
    without_noise = decision.search([0.0] * actions, args.simulations)

    first_results = [decision.results[a][0] for a in range(actions)]
    low, high = min(first_results), max(first_results)
    after_round_one = {
        "averages": first_results,
        "rescaled": [(v - low) / (high - low) for v in first_results],
        "sigma": [(C_VISIT + 1) * C_SCALE * (v - low) / (high - low) for v in first_results],
    }
    after_round_one["log_probability_plus_sigma"] = [
        decision.log_probabilities[a] + after_round_one["sigma"][a] for a in range(actions)
    ]

    rng = random.Random(args.seed)
    played = [0] * actions
    finalist = [0] * actions
    mean_improved = [0.0] * actions
    for _ in range(args.draws):
        noise = [-math.log(-math.log(rng.random())) for _ in range(actions)]
        outcome = decision.search(noise, args.simulations)
        played[outcome["played"]] += 1
        for a in range(actions):
            if outcome["visits"][a] > 1:
                finalist[a] += 1
            mean_improved[a] += outcome["improved_policy"][a] / args.draws

    report = {
        "source": str(RECORD.relative_to(RECORD.parents[3])),
        "method": "mctx gumbel_muzero_policy at the root, replayed on the traced results; see this tool's docstring",
        "constants": {"max_considered": MAX_CONSIDERED, "c_visit": C_VISIT, "c_scale": C_SCALE},
        "simulations": args.simulations,
        "actions": NAMES,
        "network_probabilities": decision.probabilities,
        "root_value_comintern": decision.root_value,
        "schedule": considered_visits(min(MAX_CONSIDERED, actions), args.simulations),
        "puct_first_sixteen": {
            "first_actions": [NAMES[a] for a in decision.puct_first_sixteen],
            "visits": puct_visits,
            "visit_shares": [n / 16 for n in puct_visits],
        },
        "after_round_one_without_noise": after_round_one,
        "without_noise": {
            "simulations": [
                {**step, "action": NAMES[step["action"]]} for step in without_noise["order"]
            ],
            "visits": without_noise["visits"],
            "averages": without_noise["averages"],
            "sigma": without_noise["sigma"],
            "played": NAMES[without_noise["played"]],
            "improved_policy": without_noise["improved_policy"],
        },
        "over_the_noise": {
            "draws": args.draws,
            "seed": args.seed,
            "played_share": [n / args.draws for n in played],
            "finalist_share": [n / args.draws for n in finalist],
            "mean_improved_policy": mean_improved,
        },
    }
    text = json.dumps(report, indent=2)
    if args.output:
        args.output.write_text(text + "\n")
    print(text)


if __name__ == "__main__":
    main()
