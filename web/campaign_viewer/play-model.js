/** A person's decision as a list to choose from. No DOM, no engine, no rules.
 *
 * The play server sends every legal action with its description
 * (studies/campaign/action_text.py). `buildMenu` arranges them for a person:
 * groups, in each group the stacks or items that act (subjects), and under a
 * subject one row for each thing it can do. A row holds every legal action
 * that reads the same: the same action for each unit of a stack, and its
 * variants, such as the routes to one destination. Nothing is left out: every
 * legal action is in exactly one row. In a movement phase the server also
 * names the units that cannot act, each stack with why (`held`): they join
 * their group as entries of their own, after the stacks that can act.
 *
 * An attack on a land zone is one order for all its units. The server sends
 * the groups of units that can go, each as an action with `order`, which names
 * the attack and the group, and `count`, how many can go. A row of such an
 * action sends units of one stack; `menu.attacks` holds each attack whole. */

const key = (...parts) => parts.map((part) => part ?? '').join('|');

/** The decision's legal actions as groups of entries, in the server's order. */
export function buildMenu(decision) {
  const titles = new Map((decision?.groups || []).map(([id, title]) => [id, title]));
  const groups = new Map();
  const subjects = new Map();
  const rows = new Map();
  const menu = { groups: [], rows: [], subjects: [], held: [], attacks: [], endPhase: null, pass: null, byId: new Map(),
    count: 0 };
  const groupOf = (id) => {
    if (!groups.has(id)) {
      const group = { key: id, title: titles.get(id) || id, entries: [] };
      groups.set(id, group);
      menu.groups.push(group);
    }
    return groups.get(id);
  };
  for (const action of decision?.actions || []) {
    menu.byId.set(action.id, action);
    menu.count += 1;
    if (action.role === 'end_phase') { menu.endPhase = action; continue; }
    if (action.role === 'pass') menu.pass = action;
    if (action.order) {
      const { nation, zone } = action.order;
      let attack = menu.attacks.find((item) => item.nation === nation && item.zone === zone);
      if (!attack) {
        attack = { nation, zone, open: decision.attack === zone, groups: [] };
        menu.attacks.push(attack);
      }
      attack.groups.push(action);
      // Aircraft that can only support an attack go with its land units, never alone.
      if (action.later) continue;
    }
    const group = groupOf(action.group);
    let holder = group.entries;
    let subject = null;
    if (action.subject) {
      const subjectKey = key(action.group, action.subject);
      subject = subjects.get(subjectKey);
      if (!subject) {
        subject = { type: 'subject', key: subjectKey, group: action.group, label: action.subject_label,
          from: action.from ?? null, units: new Set(), rows: [] };
        subjects.set(subjectKey, subject);
        menu.subjects.push(subject);
        group.entries.push(subject);
      }
      for (const unit of action.members || [action.unit || action.item]) if (unit) subject.units.add(unit);
      holder = subject.rows;
    }
    const rowKey = key(action.group, action.subject, action.to, action.text);
    let row = rows.get(rowKey);
    if (!row) {
      row = { type: 'row', key: rowKey, group: action.group, subject, text: action.text, to: action.to ?? null,
        sites: action.sites || [], secondary: Boolean(action.secondary), tone: action.tone || 'plain',
        variants: [], actions: [] };
      rows.set(rowKey, row);
      menu.rows.push(row);
      holder.push(row);
    }
    let variant = row.variants.find((item) => item.detail === (action.detail || ''));
    if (!variant) {
      variant = { detail: action.detail || '', actions: [] };
      row.variants.push(variant);
    }
    variant.actions.push(action);
    row.actions.push(action);
  }
  for (const stack of decision?.held || []) {
    const entry = { type: 'held', key: `held|${stack.key}`, group: stack.group, label: stack.label,
      from: stack.from ?? null, units: new Set(stack.units || []), why: stack.why, text: stack.text };
    menu.held.push(entry);
    groupOf(stack.group).entries.push(entry);
  }
  // A group of units that cannot act alone takes its place among the others, in the server's order of headings.
  const order = new Map((decision?.groups || []).map(([id], index) => [id, index]));
  menu.groups.sort((a, b) => (order.get(a.key) ?? order.size) - (order.get(b.key) ?? order.size));
  return menu;
}

/** The action a click on a row plays: its first variant, for the first unit. */
export const firstAction = (row) => row.variants[0].actions[0];

/** How many units of a stack, or items of a kind, can do what the row's first
 * variant says. Actions that differ in something else, such as the shipyard
 * one ship is placed at, are ways for one unit, not units. */
export function unitCount(row) {
  const { actions } = row.variants[0];
  if (actions[0].order) return actions.reduce((sum, action) => sum + action.count, 0);
  const who = new Set(actions.map((action) => action.unit || action.item).filter(Boolean));
  return Math.max(1, who.size);
}

/** How many of each group go when `count` units of a row's stack attack the same way: first of the
 * group the action names, then of the others that read the same. */
export function unitsToSend(menu, action, count) {
  const alike = menu.rows.flatMap((row) => row.variants).find((variant) => variant.actions.includes(action)).actions;
  const send = {};
  let left = count;
  for (const group of [action, ...alike.filter((other) => other !== action)]) {
    const number = Math.min(left, group.count);
    if (number) send[group.order.group] = number;
    left -= number;
  }
  return send;
}

/** The attacks on a zone that can be ordered. */
export const attacksOn = (menu, zone) => menu.attacks.filter((attack) => attack.zone === zone);

/** The zones that can be attacked, each with the rows that attack it, as `targetsOf` gives a stack's. */
export function attackTargets(menu) {
  const targets = new Map();
  for (const row of menu.rows) {
    if (!firstAction(row).order) continue;
    targets.set(row.to, [...(targets.get(row.to) || []), row]);
  }
  return targets;
}

/** What a row is called in a list, with the note of its first variant when it has only one. */
export function rowLabel(row) {
  const only = row.variants.length === 1 ? row.variants[0].detail : '';
  return only ? `${row.text} (${only})` : row.text;
}

/** Every action id a person can reach through the menu's rows, its two buttons and, for the aircraft
 * that go only in support, the orders of whole attacks. */
export function reachableIds(menu) {
  const ids = menu.rows.flatMap((row) => row.actions.map((action) => action.id));
  if (menu.endPhase) ids.push(menu.endPhase.id);
  for (const attack of menu.attacks) ids.push(...attack.groups.filter((group) => group.later).map((group) => group.id));
  return ids;
}

/** Zones where a stack with something to do stands: where a person can start from. */
export function sourceZones(menu) {
  return new Set(menu.subjects.map((subject) => subject.from).filter(Boolean));
}

/** The zones the subject's rows aim at, each with its rows. */
export function targetsOf(subject) {
  const targets = new Map();
  for (const row of subject?.rows || []) {
    if (!row.to) continue;
    if (!targets.has(row.to)) targets.set(row.to, []);
    targets.get(row.to).push(row);
  }
  return targets;
}

/** Of the rows that aim at one zone, the one a click on that zone plays: the
 * only one that is not a lesser way there, such as the landing beside a flight
 * that does not land. Null when the person has to choose in the list: among
 * several ways, or to take a lesser way on purpose. */
export function rowFor(rows) {
  const main = (rows || []).filter((row) => !row.secondary);
  return main.length === 1 ? main[0] : null;
}

/** Whether a zone can be reached only by lesser ways: an aircraft sent there would stay in the air. */
export const lesserOnly = (rows) => Boolean(rows?.length) && rows.every((row) => row.secondary);

/** How the board colours a zone that rows aim at: by what the row a click there plays does (its
 * tone: an attack, a move, ...), and as air where the zone can be reached only without landing. */
export function targetTone(rows) {
  if (lesserOnly(rows)) return 'air';
  return (rowFor(rows) || rows?.[0])?.tone || 'go';
}

/** A stack's rows as a person reads them. Rows that say the same but for the zone they aim at,
 * such as "Land in Korea" and "Land in Rehe", become one sentence with a blank, "Land in …",
 * followed by their zones; every other row stands alone. Only `least` or more zones are worth a
 * blank. `nameOf` gives a zone's name as the sentences write it. */
export function sentenceGroups(rows, nameOf, least = 3) {
  const groups = [];
  const byTemplate = new Map();
  for (const row of rows) {
    const name = row.to ? nameOf(row.to) : '';
    const at = name ? row.text.indexOf(name) : -1;
    const template = at >= 0 ? `${row.text.slice(0, at)}…${row.text.slice(at + name.length)}` : null;
    const key = template && `${row.tone}|${template}`;
    if (key && byTemplate.has(key)) { byTemplate.get(key).rows.push(row); continue; }
    const group = { template, tone: row.tone, rows: [row] };
    if (key) byTemplate.set(key, group);
    groups.push(group);
  }
  return groups.flatMap((group) => (group.template && group.rows.length >= least ? [group]
    : group.rows.map((row) => ({ template: null, tone: row.tone, rows: [row] }))));
}

/** Zones where something waits to be done before any stack is chosen: those
 * that rows outside any subject aim at, such as the battles to fight, and those
 * where a thing that stands nowhere yet can be put, such as a finished unit to place. */
export function looseTargets(menu) {
  const targets = new Map();
  for (const row of menu.rows) {
    if (!row.to || (row.subject && (row.subject.from || !row.subject.units.size))) continue;
    if (!targets.has(row.to)) targets.set(row.to, []);
    targets.get(row.to).push(row);
  }
  return targets;
}

/** Whether a row belongs to no zone: it starts from none and aims at none,
 * as the purchase of a unit does, which is placed only later. */
const untied = (row) => !row.to && !row.subject?.from;

/** Zones with a factory or a shipyard that can take a unit now offered for no place. */
export function buildZones(menu) {
  return new Set(menu.rows.filter(untied).flatMap((row) => row.sites));
}

/** The subjects standing in a zone, the attacks on it, the rows of other entries
 * aimed at it, the units offered for no place that the zone's factory or
 * shipyard can take, and the person's units in the zone that cannot act. */
export function zoneEntries(menu, zone) {
  return { subjects: menu.subjects.filter((subject) => subject.from === zone), attacks: attacksOn(menu, zone),
    rows: menu.rows.filter((row) => row.to === zone && (!row.subject || row.subject.from !== zone) && !firstAction(row).order),
    builds: menu.rows.filter((row) => untied(row) && row.sites.includes(zone)),
    held: (menu.held || []).filter((entry) => entry.from === zone) };
}

/** Whether a zone view of `zone` has anything to show. */
export const zoneHasEntries = (here) => Boolean(here.subjects.length || here.attacks.length || here.rows.length
  || here.builds.length || here.held.length);

/** The rows that belong to no zone and that a view of `zone` therefore leaves out. */
export function leftOut(menu, zone) {
  return menu.rows.filter((row) => untied(row) && !row.sites.includes(zone));
}

/** Whether a row or a subject matches what a person typed into the filter box. */
export function matches(entry, words) {
  const needle = words.trim().toLowerCase();
  if (!needle) return true;
  let text;
  if (entry.type === 'held') text = [entry.label, entry.text];
  else if (entry.type === 'subject') {
    text = [entry.label, ...entry.rows.flatMap((row) => [row.text, ...row.variants.map((variant) => variant.detail)])];
  } else text = [entry.subject?.label, entry.text, ...entry.variants.map((variant) => variant.detail)];
  return text.filter(Boolean).join(' ').toLowerCase().includes(needle);
}

/** In a new decision, the action that reads exactly as `played` did: what
 * "the same again for the next unit of the stack" plays. Null when the new
 * decision offers no such action. */
export function sameAgain(decision, played) {
  if (!played) return null;
  return (decision?.actions || []).find((action) => action.group === played.group
    && action.subject === played.subject && action.to === played.to && action.text === played.text
    && (action.detail || '') === (played.detail || '') && action.kind === played.kind) || null;
}

const PLAYERS = ['axis', 'allies', 'comintern'];

/** Each alliance's wealth and its score as things stand: its own wealth minus
 * the other two alliances' wealth, the game's final score if it ended now. */
export function standings(state) {
  const wealth = PLAYERS.map((player) => {
    const value = state?.wealth?.[player];
    return Number(value && typeof value === 'object' ? value.wealth : value) || 0;
  });
  const total = wealth.reduce((sum, value) => sum + value, 0);
  return PLAYERS.map((player, index) => ({ player, wealth: wealth[index], score: 2 * wealth[index] - total }));
}

/** A score with its sign, to one decimal. */
export function signed(value) {
  const number = Number(value);
  if (!Number.isFinite(number)) return '—';
  const text = Math.abs(number).toFixed(1);
  return `${number < 0 ? '−' : '+'}${text}`;
}

/** The most visited actions of a recorded search, most visited first. */
export function topAlternatives(search, limit = 4) {
  return [...(search?.actions || [])].sort((a, b) => (b.visits ?? 0) - (a.visits ?? 0)).slice(0, limit);
}

/** Names in a sentence: "a", "a and b", "a, b and c". */
export const listed = (items) => (items.length < 2 ? items.join('') : `${items.slice(0, -1).join(', ')} and ${items.at(-1)}`);

const partOf = (step) => step?.action?.action?.kind;

/** Recorded events, each with its number, as a journal lists them: an attack in one entry, the event
 * that names the zone with those after it that send units; what it says of them is `sent`. */
export function joinAttacks(entries) {
  const joined = [];
  for (const entry of entries) {
    const last = joined.at(-1);
    if (partOf(entry.step) === 'attack_send' && last?.sent) {
      if (entry.step.sent) last.sent.push(entry.step.sent);
      last.parts.push(entry);
      last.number = entry.number;
      continue;
    }
    joined.push({ ...entry, parts: [entry], sent: partOf(entry.step) === 'attack_zone' ? [] : null });
  }
  return joined;
}

/** The index of the last event before `position` that carries a searched decision, or -1. */
export function lastSearched(steps, position) {
  for (let index = Math.min(position, steps.length) - 1; index >= 0; index -= 1) {
    if (steps[index]?.search?.values) return index;
  }
  return -1;
}

/** The events a person has not acted since: from just after their last own
 * choice (not one played for them) to `position`. */
export function sinceOwnMove(steps, position) {
  let start = 0;
  for (let index = Math.min(position, steps.length) - 1; index >= 0; index -= 1) {
    if (steps[index]?.by === 'human' && !steps[index]?.automatic) { start = index + 1; break; }
  }
  return start;
}
