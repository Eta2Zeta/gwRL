/** The play page: a person's game against a network, on the Observatory's board.
 *
 * The play server (studies/campaign/play.py) owns the game. This page shows it
 * with the Observatory's code (app.js), asks the server for the person's legal
 * actions, and sends back the one they choose. It knows no rule: every button
 * and every highlighted zone stands for an action the server listed. */
import { UI, $, element, svgElement, human, number, phaseText, positionFor, notice, loadReplay, seek, stop,
  extendReplay, truncateReplay, renderCombat, renderSearch } from './app.js';
import { activeBattles, diceReport, eventSummary, factionColor, ownerOf, possessionChanges, possessionChangeText,
  recordEntries, territoryIdentity, unitState } from './model.js';
import { buildMenu, firstAction, unitCount, rowLabel, sourceZones, targetsOf, rowFor, lesserOnly, looseTargets,
  targetTone, sentenceGroups, zoneEntries, zoneHasEntries, buildZones, leftOut, matches, unitsToSend, attacksOn,
  attackTargets, joinAttacks, listed, sameAgain, standings, signed, topAlternatives, lastSearched,
  sinceOwnMove } from './play-model.js';

const SEATS = { axis: 'Axis', allies: 'Allies', comintern: 'Comintern' };
const PHASE_NAMES = { production: 'Production', combat_movement: 'Combat Movement', combat: 'Combat',
  non_combat_movement: 'Noncombat Movement', place_units: 'Place Units' };
const OPEN_ROWS = 14;  // A list this short is shown with every stack opened.
const PLAY = { game: null, version: null, status: null, decision: null, menu: null, thinking: null, result: null,
  error: null, settings: {}, undo: false, armed: null, zone: null, words: '', opened: new Set(), queue: [],
  timer: null, polling: false, busy: false, repeat: null, options: null, hover: null, startOpen: false,
  choices: null, drawn: '', folds: {}, many: new Set(), window: null, history: null, numbers: {} };

const seat = (player) => SEATS[player] || human(player);
const known = () => (UI.replay ? UI.replay.steps.length : 0) + PLAY.queue.length;
const live = () => Boolean(UI.replay) && UI.position === UI.replay.steps.length;
const deciding = () => PLAY.status === 'human' && live() && !PLAY.queue.length && !PLAY.busy && Boolean(PLAY.menu);
const zoneName = (id) => {
  const name = UI.replay?.map?.nodes?.[id]?.name || human(id);
  return String(id).startsWith('sea_') ? `sea zone ${name}` : name;
};

// The server --------------------------------------------------------------------------------

async function request(path, body) {
  const options = body === undefined ? { cache: 'no-store' }
    : { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) };
  const response = await fetch(path, options);
  const data = await response.json();
  if (!response.ok) throw new Error(data?.error || `The play server answered ${response.status}.`);
  return data;
}

async function poll() {
  if (PLAY.polling) return;
  PLAY.polling = true;
  try {
    while (PLAY.game && ['network', 'starting'].includes(PLAY.status)) {
      const query = `game=${encodeURIComponent(PLAY.game.id)}&since=${known()}&history=${PLAY.history ?? 0}&version=${PLAY.version}&wait=20`;
      adopt(await request(`/api/play/state?${query}`));
    }
  } catch (error) {
    notice(`The play server does not answer (${error.message}). Your game is saved; start the server again and reload this page.`);
  } finally {
    PLAY.polling = false;
  }
}

/** Take in the server's answer: the game's status, new events, and the open decision. */
function adopt(data) {
  if (!data.game) { PLAY.game = null; showStart(); return; }
  const other = !PLAY.game || PLAY.game.id !== data.game.id;
  // A server started again counts the game's histories from none: read the game whole.
  const restarted = !other && !data.replay && typeof data.history === 'number' && data.history < PLAY.history;
  Object.assign(PLAY, { game: data.game, version: data.version, status: data.status, thinking: data.thinking,
    result: data.result, error: data.error, settings: data.settings || {}, undo: Boolean(data.undo),
    window: data.window ?? null, history: typeof data.history === 'number' ? data.history : PLAY.history });
  if (restarted) return reload();
  if (data.replay) {
    window.clearTimeout(PLAY.timer);
    Object.assign(PLAY, { timer: null, queue: [], armed: null, zone: null, words: '', repeat: null, numbers: {} });
    PLAY.opened.clear();
    $('start').hidden = true; $('game').hidden = false; PLAY.startOpen = false;
    loadReplay({ ...data.replay, steps: data.steps }, '', { tail: true });
    $('observatory-link').href = `./observatory?replay=${encodeURIComponent(data.game.id)}`;
  } else if (other) {
    return reload();
  } else {
    if (data.truncated) {  // From event `since` on, the game has gone another way.
      window.clearTimeout(PLAY.timer);
      PLAY.timer = null; PLAY.queue = [];
      truncateReplay(data.since);
    }
    if (data.steps?.length) PLAY.queue.push(...data.steps);
  }
  setDecision(data.decision);
  pump();
  renderGame();
  if (['network', 'starting'].includes(PLAY.status)) poll();
  return undefined;
}

function setDecision(decision) {
  const before = PLAY.decision;
  PLAY.decision = decision || null;
  PLAY.menu = decision ? buildMenu(decision) : null;
  if (!PLAY.menu) return;
  // Keep the person's place on the map while it still means something: within
  // one phase of one nation, not into a question asked in between.
  if (!before || before.kind !== decision.kind || before.nation !== decision.nation) {
    PLAY.armed = null; PLAY.zone = null; PLAY.words = ''; PLAY.numbers = {};
  }
  if (decision.attack) {  // An attack that something interrupted goes on: its order is the whole decision.
    PLAY.armed = null; PLAY.zone = decision.attack; PLAY.numbers = {};
    return;
  }
  if (PLAY.armed && !PLAY.menu.subjects.some((subject) => subject.key === PLAY.armed)) PLAY.armed = null;
  if (PLAY.zone && !zoneHasEntries(zoneEntries(PLAY.menu, PLAY.zone))) PLAY.zone = null;
  // One thing to send somewhere, such as a fleet under orders or a retreating
  // unit: its destinations are marked on the board at once.
  const aimed = PLAY.menu.subjects.filter((subject) => targetsOf(subject).size);
  if (!PLAY.armed && !PLAY.zone && aimed.length === 1 && PLAY.menu.subjects.length === 1) PLAY.armed = aimed[0].key;
}

async function reload() {
  try { adopt(await request('/api/play/state?since=0')); }
  catch (error) { notice(error.message); }
}

// Showing events one after another -------------------------------------------------------------

// A pass on a declaration offer, a move played for the person, the person's own
// move and a part of an attack that sends nobody need no pause: they change
// nothing a person watches for.
const quiet = (step) => step.by === 'human' || step.action?.kind === 'pass_interrupt'
  || (['attack_zone', 'attack_send'].includes(step.action?.action?.kind) && !step.sent);

function pump() {
  if (PLAY.timer || !PLAY.queue.length || !UI.replay) return;
  if (!live()) {  // The person is looking back: add the events without moving them.
    extendReplay(PLAY.queue.splice(0), false);
    return;
  }
  const pace = Number($('pace').value) || 0;
  let count = 1;
  if (pace === 0) count = PLAY.queue.length;
  else while (count < PLAY.queue.length && quiet(PLAY.queue[count - 1])) count += 1;
  const shown = PLAY.queue.splice(0, count);
  extendReplay(shown, true);
  if (PLAY.queue.length) {
    PLAY.timer = window.setTimeout(() => { PLAY.timer = null; pump(); renderGame(); },
      quiet(shown[shown.length - 1]) ? 0 : pace);
  }
}

function skipToPresent() {
  window.clearTimeout(PLAY.timer);
  PLAY.timer = null;
  stop();
  if (PLAY.queue.length) extendReplay(PLAY.queue.splice(0), true);
  else seek(UI.replay.steps.length);
  renderGame();
}

// Playing an action ------------------------------------------------------------------------------

function confirmed(text) {
  const dialog = $('confirm');
  if (!dialog?.showModal) return Promise.resolve(window.confirm(text));
  $('confirm-text').textContent = text;
  return new Promise((resolve) => {
    dialog.addEventListener('close', () => resolve(dialog.returnValue === 'confirm'), { once: true });
    dialog.returnValue = 'cancel';
    dialog.showModal();
  });
}

async function playAction(action, repeat = 0) {
  if (!deciding() || !action) return;
  if (action.order) { orderAttack(action.order, unitsToSend(PLAY.menu, action, 1 + repeat), action.confirm); return; }
  if (action.confirm && !(await confirmed(action.confirm))) return;
  if (!deciding()) return;
  PLAY.busy = true;
  PLAY.repeat = repeat > 0 ? { played: action, left: repeat } : null;
  // The list stays in place, dimmed, for the moment the server needs.
  $('decision-body').setAttribute('aria-busy', 'true');
  try {
    const data = await request('/api/play/act', { action: action.id, position: PLAY.decision.number,
      since: known(), history: PLAY.history, game: PLAY.game.id });
    PLAY.busy = false;
    notice();
    adopt(data);
  } catch (error) {
    PLAY.busy = false; PLAY.repeat = null;
    notice(error.message);
    await reload();
  }
}

/** Order an attack: the numbers of units of each group that go, in one order. Units that an attack
 * of this turn on the zone left at home join it, in its place; the server says first what of the
 * person's later moves that would undo, if anything. */
async function orderAttack({ nation, zone }, send, confirm = null, after = null) {
  if (!deciding()) return;
  if (confirm && !(await confirmed(confirm))) return;
  if (!deciding()) return;
  const order = { nation, zone, send, position: PLAY.decision.number, since: known(), history: PLAY.history, game: PLAY.game.id };
  PLAY.busy = true; PLAY.repeat = null;
  $('decision-body').setAttribute('aria-busy', 'true');
  try {
    let data = await request('/api/play/attack', order);
    if (data.plan) {
      const lines = [`With these units in the attack on ${zoneName(zone)}, other moves of yours no longer fit:`,
        ...undoneLines(data.plan)];
      data = await confirmed(lines.join('\n')) ? await request('/api/play/attack', { ...order, sure: true }) : null;
    }
    PLAY.busy = false;
    notice();
    if (!data) { renderGame(); return; }
    delete PLAY.numbers[attackKey({ nation, zone })];
    after?.();
    adopt(data);
  } catch (error) {
    PLAY.busy = false;
    notice(error.message);
    renderGame();
  }
}

/** The same again for the next unit of a stack, while the server offers it. */
function continueRepeat() {
  const repeat = PLAY.repeat;
  if (!repeat || !deciding()) return;
  const next = sameAgain(PLAY.decision, repeat.played);
  PLAY.repeat = null;
  if (!next || next.confirm) {
    notice(next ? 'The next of these moves needs your word: choose it yourself.'
      : 'No further unit can do the same: the rest were left as they are.');
    return;
  }
  playAction(next, repeat.left - 1);
}

async function command(path, body = {}) {
  if (PLAY.busy) return false;
  PLAY.busy = true;
  try {
    const data = await request(path, { ...body, since: known(), history: PLAY.history, game: PLAY.game?.id });
    PLAY.busy = false;
    adopt(data);
    return true;
  } catch (error) {
    PLAY.busy = false;
    notice(error.message);
    renderGame();
    return false;
  }
}

// The map ----------------------------------------------------------------------------------------

function mapNodes() {
  return Array.from($('map-overlays').childNodes || []).filter((node) => node.getAttribute?.('data-location'));
}

function armedSubject() {
  return PLAY.menu?.subjects.find((subject) => subject.key === PLAY.armed) || null;
}

/** Mark on the board where the person can act, and where the chosen stack can go. */
function decorate() {
  const active = deciding();
  // Where the person can start from: zones with units that can act, and zones
  // whose factory or shipyard can take a unit that is on offer.
  const builds = active ? buildZones(PLAY.menu) : new Set();
  const sources = active ? new Set([...sourceZones(PLAY.menu), ...builds]) : new Set();
  const subject = active ? armedSubject() : null;
  const targets = !active ? new Map() : subject ? targetsOf(subject)
    : new Map([...looseTargets(PLAY.menu), ...attackTargets(PLAY.menu)]);
  const hover = new Set(active && PLAY.hover ? PLAY.hover.zones : []);
  for (const node of mapNodes()) {
    const id = node.getAttribute('data-location');
    const base = (node.getAttribute('class') || '').split(/\s+/).filter((name) => name && !name.startsWith('play-'));
    if (sources.has(id)) base.push('play-source');
    if (targets.has(id)) {
      // A target is coloured by what a click on it does, as its row in the list is: an attack red,
      // a zone the chosen aircraft could only fly over without landing blue, any other target yellow.
      const tone = targetTone(targets.get(id));
      base.push('play-target');
      if (tone === 'attack') base.push('play-attack');
      if (tone === 'air') base.push('play-air');
    }
    if (subject?.from === id) base.push('play-from');
    if (PLAY.zone === id) base.push('play-zone');
    if (hover.has(id)) base.push('play-hover');
    node.setAttribute('class', base.join(' '));
  }
  drawPlan(active && PLAY.hover ? PLAY.hover.route : []);
  $('map-hint').textContent = !active ? 'Scroll or pinch to zoom in and list units by type · drag to pan'
    : subject ? `${subject.label}: choose one of the marked zones · Esc to choose something else`
      : builds.size ? 'Choose a marked zone to see what can be built there · zoom in to list units by type · drag to pan'
        : PLAY.menu.attacks.length ? 'Choose a red zone to attack it, or a green one to use the units there · zoom in to list units by type · drag to pan'
          : 'Choose a marked zone to see what can be done there · zoom in to list units by type · drag to pan';
}

function drawPlan(zones) {
  const layer = $('play-overlays');
  layer.replaceChildren();
  const nodes = UI.replay?.map?.nodes || {};
  const stops = zones.filter((zone) => nodes[zone]);
  if (stops.length < 2) return;
  const order = Object.keys(nodes);
  const points = stops.map((zone) => positionFor(zone, order.indexOf(zone)));
  const d = `M ${points.map(([x, y]) => `${x} ${y}`).join(' L ')}`;
  layer.append(svgElement('path', { d, class: 'plan-casing' }), svgElement('path', { d, class: 'plan-line' }));
}

/** A zone was chosen on the board. With a stack armed and the zone one of its
 * targets, that is the move; otherwise the attack on the zone, the zone's own units
 * and its actions are listed. */
function zoneChosen(id) {
  if (!deciding() || PLAY.decision.attack) return;  // An attack that goes on is all there is to decide.
  const subject = armedSubject();
  const rows = subject ? targetsOf(subject).get(id) : null;
  if (rows && id !== subject.from) {
    const row = rowFor(rows);
    if (row) {  // Its first way there, the shortest; the list holds the others.
      playAction(firstAction(row), repeats(subject, row));
      return;
    }
    PLAY.zone = id;  // Several things to do there: the list shows them.
    renderGame();
    return;
  }
  const here = zoneEntries(PLAY.menu, id);
  if (!zoneHasEntries(here)) {
    PLAY.zone = null; PLAY.armed = null;
    renderGame();
    return;
  }
  PLAY.zone = id;
  PLAY.armed = here.subjects.length === 1 && !here.attacks.length ? here.subjects[0].key : null;
  renderGame();
}

/** Who holds a zone and which units stand in it, in one line, each type with what its units are
 * doing as the board's label says it: aboard, landing, in the air, on patrol. */
function zoneSummary(id) {
  const sea = String(id).startsWith('sea_');
  const stacks = new Map();
  for (const [, unit] of recordEntries(UI.state?.units)) {
    if (unit.zone !== id) continue;
    const owner = ownerOf(unit);
    const state = unitState(unit);
    const type = `${unit.type}${state ? `|${state}` : ''}`;
    if (!stacks.has(owner)) stacks.set(owner, new Map());
    stacks.get(owner).set(type, (stacks.get(owner).get(type) || 0) + 1);
  }
  const named = (type) => {
    const [kind, state] = type.split('|');
    return `${human(kind)}${state ? ` ${state}` : ''}`;
  };
  const units = [...stacks].map(([owner, types]) => `${human(owner)}: ${[...types].map(([type, count]) => `${count} × ${named(type)}`).join(', ')}`);
  const holder = sea ? '' : `${territoryIdentity(id, UI.state, UI.replay).subtitle} · `;
  return `${holder}${units.length ? units.join(' · ') : 'no units'}`;
}

function clearChoice() {
  PLAY.zone = PLAY.decision?.attack || null; PLAY.armed = null; PLAY.words = '';
  renderGame();
}

// The decision panel -------------------------------------------------------------------------------

function button(className, text, onClick) {
  const node = element('button', className, text);
  node.type = 'button';
  node.addEventListener('click', onClick);
  return node;
}

/** While the pointer or the focus is on `node`, mark `zones` on the board and draw `route`. */
function hoverable(node, zones, route = []) {
  const on = () => { PLAY.hover = { zones, route }; decorate(); };
  const off = () => { PLAY.hover = null; decorate(); };
  node.addEventListener('mouseenter', on);
  node.addEventListener('mouseleave', off);
  node.addEventListener('focus', on);
  node.addEventListener('blur', off);
}

/** How many more units of the stack a click plays the same action for: none, or, with "all"
 * chosen for the stack, every other unit that can do it. */
function repeats(subject, row) {
  const first = firstAction(row);
  return subject && PLAY.many.has(subject.key) && first.repeat ? unitCount(row) - 1 : 0;
}

/** What the several actions of one row differ in, in a few words. */
function waysText(row, units) {
  if (row.variants.length > 1) {
    const routes = row.variants.every((variant) => !variant.detail || /\bvia\b|\bby rail\b/.test(variant.detail));
    return `${row.variants.length} ${routes ? 'routes' : 'ways'}`;
  }
  // The same unit with one of several others, such as the transport it boards.
  const others = new Set(row.actions.map((action) => (action.units || []).find((id) => id !== action.unit)).filter(Boolean));
  const types = new Set([...others].map((id) => UI.state?.units?.[id]?.type).filter(Boolean));
  const kind = types.size === 1 ? human([...types][0]) : '';
  if (kind && others.size > 1 && units * others.size === row.actions.length) {
    return units > 1 ? `which unit, and which of the ${others.size} ${kind}s` : `which of the ${others.size} ${kind}s`;
  }
  if (units === row.actions.length) return `choose which of the ${units}`;
  return `${row.actions.length} ways`;
}

/** One row: what it does, coloured by its tone, as the board colours the zone it aims at. A full
 * row also offers the same for every unit of the stack and each of its ways one by one. */
function rowView(row, { full = true, subject = null } = {}) {
  const item = element('div', 'choice');
  const first = firstAction(row);
  const main = button(`choice-main tone-${row.tone} kind-${first.kind}${row.secondary ? ' secondary' : ''}`, rowLabel(row),
    () => playAction(first, full ? 0 : repeats(subject, row)));
  if (first.confirm) main.append(element('span', 'choice-warning', first.war ? 'STARTS A WAR' : 'ASKS FIRST'));
  if (first.note && !row.subject) main.append(element('span', 'choice-note', first.note));
  if (first.about) {  // What a technology gives: two lines, the rest on pointing.
    const about = element('span', 'choice-about', first.about);
    about.title = first.about;
    main.append(about);
  }
  hoverable(main, first.zones || [], first.route || []);
  // Pointing at a row that goes to a zone says who holds the zone and what stands in it.
  if (row.to && UI.replay?.map?.nodes?.[row.to]) main.title = `${zoneName(row.to)}: ${zoneSummary(row.to)}`;
  item.append(main);
  if (!full) return item;
  const units = unitCount(row);
  if (units > 1 && first.repeat) {
    const all = button('choice-all', `all ${units}`, () => playAction(first, units - 1));
    all.title = `Do this with all ${units} of these units, one after another`;
    item.append(all);
  }
  if (row.actions.length > 1) {
    const more = element('details', 'choice-more');
    more.append(element('summary', '', waysText(row, units)));
    const list = element('div', 'choice-variants');
    for (const variant of row.variants) {
      variant.actions.forEach((action, index) => {
        const label = [variant.detail || row.text, variant.actions.length > 1 ? `no. ${index + 1}` : '']
          .filter(Boolean).join(' · ');
        const choice = button('choice-variant', label, () => playAction(action));
        choice.title = action.label;
        hoverable(choice, action.zones || [], action.route || []);
        list.append(choice);
      });
    }
    more.append(list);
    item.append(more);
  }
  return item;
}

/** A zone's name as its label on the board writes it: "P14", "Rehe". */
const shortName = (id) => UI.replay?.map?.nodes?.[id]?.name || human(id);

/** Rows that say the same but for their zone: the sentence with a blank, then a button for each
 * zone, coloured as the row would be. A button plays the row's first way there. */
function sentenceView(subject, group) {
  const box = element('div', `sentence tone-${group.tone}`);
  box.append(element('span', 'sentence-text', group.template));
  const zones = element('div', 'sentence-zones');
  for (const row of group.rows) {
    const first = firstAction(row);
    const chip = button(`zone-chip tone-${row.tone}`, shortName(row.to), () => playAction(first, repeats(subject, row)));
    // A detail that is no route, such as the factory a unit is placed at, is part of the choice.
    const detail = row.variants.length === 1 && row.variants[0].detail && !/\bvia\b/.test(row.variants[0].detail)
      ? row.variants[0].detail : '';
    if (detail) chip.append(element('small', '', detail));
    if (first.confirm) chip.append(element('span', 'chip-warning', first.war ? 'war' : 'asks'));
    chip.title = [rowLabel(row), row.actions.length > 1 ? `${waysText(row, unitCount(row))}: see “every way” below` : '',
      UI.replay?.map?.nodes?.[row.to] ? `${zoneName(row.to)}: ${zoneSummary(row.to)}` : ''].filter(Boolean).join('\n');
    hoverable(chip, first.zones || [], first.route || []);
    zones.append(chip);
  }
  box.append(zones);
  return box;
}

/** For a stack of several units: whether a click moves one of them or all that can. */
function countSwitch(subject) {
  const many = PLAY.many.has(subject.key);
  const box = element('div', 'count-switch');
  box.append(element('span', 'count-label', 'A click acts with'));
  box.append(button(`count-option${many ? '' : ' chosen'}`, 'one unit', () => { PLAY.many.delete(subject.key); renderChoices(); }),
    button(`count-option${many ? ' chosen' : ''}`, `all ${subject.units.size}`, () => { PLAY.many.add(subject.key); renderChoices(); }));
  return box;
}

/** A stack's choices: sentences with a button for each zone, single rows, and at the end every
 * way of every choice one by one, so that no legal action is out of reach. */
function subjectChoices(subject, rows) {
  const list = element('div', 'subject-list');
  const groups = sentenceGroups(rows, zoneName);
  const several = subject.units.size > 1 && rows.some((row) => firstAction(row).repeat && unitCount(row) > 1);
  if (several) list.append(countSwitch(subject));
  for (const group of groups) {
    if (!group.template) { list.append(rowView(group.rows[0], { full: false, subject })); continue; }
    // A flight that does not land is rarely wanted where a landing is offered: it waits folded.
    if (group.rows.every((row) => row.secondary) && groups.some((other) => other !== group && !other.rows.every((row) => row.secondary))) {
      const folded = element('details', `sentence-fold tone-${group.tone}`);
      folded.append(element('summary', '', `${group.template}: ${number(group.rows.length)} zones`), sentenceView(subject, group));
      list.append(folded);
      continue;
    }
    list.append(sentenceView(subject, group));
  }
  // What the buttons above leave out: the other routes, the other units, the other transports.
  const hidden = rows.reduce((sum, row) => sum + row.actions.length - 1, 0);
  if (hidden) {
    const every = element('details', 'choice-every');
    every.append(element('summary', '', `Every way, one by one: ${number(rows.reduce((sum, row) => sum + row.actions.length, 0))} choices`));
    for (const row of rows) every.append(rowView(row));
    list.append(every);
  }
  return list;
}

/** Units on offer for no place, as a table to compare them by: name, price and printed values.
 * A click on a line buys one. */
function purchaseTable(rows) {
  const box = element('div', 'purchases');
  const head = element('div', 'purchase-line purchase-head');
  for (const title of ['Unit', 'Price', 'Attack', 'Defence', 'Move']) head.append(element('span', '', title));
  box.append(head);
  for (const row of rows) {
    const first = firstAction(row);
    const { name, payments = [], stats = {} } = first.purchase;
    const line = button(`purchase-line tone-${row.tone}`, '', () => playAction(first));
    const extra = [stats.carries ? `carries ${stats.carries}` : '', stats.aircraft ? `takes ${stats.aircraft} aircraft` : '']
      .filter(Boolean).join(', ');
    const named = element('span', 'purchase-name', name);
    if (extra) named.append(element('small', '', extra));
    // One payment, or the first of the stages of construction and what all of them come to.
    const price = element('span', 'purchase-price', `${payments[0] ?? '?'} IPP${payments.length > 1 ? ' now' : ''}`);
    if (payments.length > 1) price.append(element('small', '', `${payments.reduce((sum, cost) => sum + cost, 0)} IPP in ${payments.length} payments`));
    line.append(named, price,
      ...['attack', 'defence', 'movement'].map((key) => element('span', 'purchase-stat', stats[key] ? String(stats[key]) : '–')));
    line.title = `${rowLabel(row)}${first.note ? ` · ${first.note}` : ''}`;
    hoverable(line, first.zones || []);
    box.append(line);
  }
  return box;
}

/** Whether a stack's units are in the air, as the game's state marks them: in
 * flight and yet to land, or on Maritime Air Patrol. The map marks the same. */
function airState(subject) {
  const units = [...subject.units].map((id) => UI.state?.units?.[id]).filter(Boolean);
  if (units.some((unit) => unit.turn_flags?.air_in_flight)) return 'flying';
  return units.some((unit) => unit.game_flags?.on_map) ? 'patrol' : '';
}

function subjectView(subject, open) {
  const air = airState(subject);
  // Units that stand in a zone carry the green of units that can act; a thing to buy or place does not.
  const box = element('div', `subject${subject.from ? ' stack-in-zone' : ''}${PLAY.armed === subject.key ? ' armed' : ''}${air ? ` air-${air}` : ''}`);
  const count = subject.units.size;
  const head = button('subject-head', '', () => {
    if (PLAY.armed === subject.key) { PLAY.armed = null; PLAY.opened.delete(subject.key); }
    else { PLAY.armed = subject.key; PLAY.opened.add(subject.key); }
    renderGame();
  });
  // Whose units, in the nation's colour as on the board's labels, where the decision's stacks
  // belong to more than one nation; one nation's colour on every stack would only look like a tone.
  const nation = firstAction(subject.rows[0])?.nation;
  if (nation && new Set(PLAY.menu.subjects.map((item) => firstAction(item.rows[0])?.nation)).size > 1) {
    const square = element('span', 'subject-nation');
    square.style.setProperty('--faction', factionColor(nation));
    square.title = human(nation);
    head.append(square);
  }
  if (air) {
    const mark = element('span', 'subject-air', '✈');
    mark.title = air === 'flying' ? 'In the air: it has yet to land' : 'On patrol over its sea zone';
    head.append(mark);
  }
  head.append(element('span', 'subject-name', subject.label));
  if (count > 1) head.append(element('span', 'subject-count', `×${count}`));
  if (subject.from) head.append(element('span', 'subject-place', zoneName(subject.from)));
  // With a zone chosen, a thing that stands nowhere shows only what it can do there.
  const rows = subject.rows.filter((row) => !PLAY.zone || PLAY.zone === subject.from || row.to === PLAY.zone);
  head.append(element('span', 'subject-rows', rows.length < subject.rows.length
    ? `${rows.length} of ${subject.rows.length} choices`
    : `${rows.length} ${rows.length === 1 ? 'choice' : 'choices'}`));
  head.setAttribute('aria-expanded', String(open));
  const values = subject.rows[0]?.actions[0]?.note;
  if (values && subject.from) head.title = `${subject.label}: ${values}`;
  hoverable(head, [subject.from, ...targetsOf(subject).keys()].filter(Boolean));
  box.append(head);
  if (open) box.append(subjectChoices(subject, rows));
  return box;
}

/** A stack of the person's units that cannot act now, under the heading where its kind of unit is
 * listed, with why, as the server reads it from the game's state. `places` names the zones of
 * stacks merged into one because they are held for the same reason. */
function heldView(entry, places = [entry.from]) {
  const box = element('div', 'subject held');
  const head = element('div', 'subject-head');
  head.append(element('span', 'subject-name', entry.label));
  if (entry.units.size > 1) head.append(element('span', 'subject-count', `×${entry.units.size}`));
  const where = places.filter(Boolean).map(zoneName).join(', ');
  if (where) head.append(element('span', 'subject-place', where));
  head.append(element('span', 'subject-rows', 'cannot act now'));
  // The server's sentence is for its own stack; merged stacks need it for their number of units.
  const text = places.length > 1 ? `${entry.units.size > 1 ? 'Each' : 'It'} ${entry.why}.` : entry.text;
  box.append(head, element('p', 'held-why', text));
  return box;
}

/** The units that cannot act, for the end of the whole list: stacks of one type held for the same
 * reason in several zones make one entry, which names its zones. */
function heldMerged(held) {
  const merged = new Map();
  for (const entry of held) {
    const key = `${entry.group}|${entry.label}|${entry.why}`;
    const same = merged.get(key);
    if (same) {
      entry.units.forEach((unit) => same.entry.units.add(unit));
      same.places.push(entry.from);
    } else merged.set(key, { entry: { ...entry, units: new Set(entry.units) }, places: [entry.from] });
  }
  return [...merged.values()];
}

// Attacks on land zones: whole orders ---------------------------------------------------------------

const attackKey = ({ nation, zone }) => `${nation}|${zone}`;

/** How many of each group the person has set to go; kept while they look around. An attack that goes
 * on after something interrupted it starts with the numbers still wanted. */
function numbersFor(attack) {
  const numbers = PLAY.numbers[attackKey(attack)] ||= Object.fromEntries(attack.groups
    .map((group) => [group.order.group, group.wanted || 0]));
  for (const group of attack.groups) {
    numbers[group.order.group] = Math.min(group.count, numbers[group.order.group] || 0);
  }
  return numbers;
}

/** An attack as one order: every stack that can go to the zone with a number to set, and one button
 * that sends them. */
function attackView(attack) {
  const numbers = numbersFor(attack);
  const box = element('div', 'attack-form');
  const title = element('h3', 'attack-title', `${attack.open ? 'The attack on' : 'Attack'} ${zoneName(attack.zone)}`);
  if (new Set(PLAY.menu.attacks.map((item) => item.nation)).size > 1) title.append(element('span', 'attack-nation', human(attack.nation)));
  const war = attack.groups.find((group) => group.confirm);
  if (war) title.append(element('span', 'choice-warning', 'STARTS A WAR'));
  box.append(title);
  const going = turnAttacks().filter((line) => line.nation === attack.nation && line.zone === attack.zone && line.sent.length);
  if (going.length) box.append(element('p', 'attack-going', `Going already: ${listed(going.flatMap((line) => line.sent))}.`));
  const updates = [];
  const update = () => updates.forEach((change) => change());
  const total = () => attack.groups.reduce((sum, group) => sum + (numbers[group.order.group] || 0), 0);
  for (const [domain, heading] of [['land', 'Land units'], ['air', 'Aircraft']]) {
    const groups = attack.groups.filter((group) => (group.group === 'air') === (domain === 'air'));
    if (!groups.length) continue;
    const support = 'only in support: a land unit has to go too';
    const allLater = groups.every((group) => group.later);
    box.append(element('h4', 'attack-heading', heading));
    if (allLater) box.append(element('p', 'attack-support', `They go ${support}.`));
    for (const group of groups) {
      const name = group.order.group;
      const line = element('div', 'attack-line');
      const who = element('span', 'attack-who');
      who.append(element('strong', '', group.subject_label), element('span', 'attack-place', zoneName(group.from)));
      const notes = [group.detail, group.later && !allLater ? support : ''].filter(Boolean).join(' · ');
      if (notes) who.append(element('small', '', notes));
      if (group.note) who.title = `${group.subject_label}: ${group.note}`;
      const set = (count) => { numbers[name] = Math.max(0, Math.min(group.count, count)); update(); };
      const less = button('attack-step', '−', () => set(numbers[name] - 1));
      less.setAttribute('aria-label', `One ${group.subject_label} from ${zoneName(group.from)} less`);
      const more = button('attack-step', '+', () => set(numbers[name] + 1));
      more.setAttribute('aria-label', `One ${group.subject_label} from ${zoneName(group.from)} more`);
      const shown = element('span', 'attack-number');
      const all = button('attack-all', '', () => set(numbers[name] === group.count ? 0 : group.count));
      updates.push(() => {
        shown.textContent = `${numbers[name]} of ${group.count}`;
        all.textContent = numbers[name] === group.count ? 'none' : group.count === 1 ? 'send' : 'all';
        less.disabled = numbers[name] === 0;
        more.disabled = numbers[name] === group.count;
        line.setAttribute('class', `attack-line${numbers[name] ? ' going' : ''}`);
      });
      line.append(who, less, shown, more, all);
      hoverable(line, group.zones || [], group.route || []);
      box.append(line);
    }
  }
  const foot = element('div', 'attack-foot');
  const everyone = button('attack-everyone', '', () => {
    const full = attack.groups.every((group) => numbers[group.order.group] === group.count);
    for (const group of attack.groups) numbers[group.order.group] = full ? 0 : group.count;
    update();
  });
  const send = button('button primary attack-send', '', () => orderAttack(attack, { ...numbers }, war?.confirm || null, () => {
    PLAY.zone = null; PLAY.armed = null;  // The attack is ordered: back to the whole list.
  }));
  updates.push(() => {
    const count = total();
    const units = `${count} ${count === 1 ? 'unit' : 'units'}`;
    everyone.textContent = attack.groups.every((group) => numbers[group.order.group] === group.count) ? 'Nobody' : 'Everyone';
    send.disabled = !count && !attack.open;
    send.textContent = attack.open ? (count ? `Send ${units} more` : 'Send no more')
      : count ? `${going.length ? 'Add' : 'Attack with'} ${units}` : 'Set how many go';
  });
  foot.append(everyone, send);
  box.append(foot);
  update();
  return box;
}

/** The zones that can be attacked, each a button to its order. */
function attackChips(attacks, words) {
  const box = element('div', 'sentence tone-attack attack-chips');
  box.append(element('span', 'sentence-text', words));
  const zones = element('div', 'sentence-zones');
  for (const zone of new Set(attacks.map((attack) => attack.zone))) {
    const chip = button('zone-chip tone-attack', shortName(zone), () => { PLAY.zone = zone; PLAY.armed = null; renderGame(); });
    if (attacksOn(PLAY.menu, zone).some((attack) => attack.groups.some((group) => group.confirm))) {
      chip.append(element('span', 'chip-warning', 'war'));
    }
    chip.title = `${zoneName(zone)}: ${zoneSummary(zone)}`;
    hoverable(chip, [zone]);
    zones.append(chip);
  }
  box.append(zones);
  return box;
}

/** What the nation has bought and is having built, as the server read it from
 * the game's state: this turn's purchases and payments, what waits from
 * earlier turns, and how much its factories and shipyards can place. */
/** A block that opens and closes, and stays as the person left it: `key` names
 * the block and the kind of decision it stands in. `more` is added to its head. */
function folding(className, key, open, title, more = null) {
  const box = element('details', className);
  box.open = PLAY.folds[key] ?? open;
  const head = element('summary', '', title);
  if (more) head.append(more);
  head.addEventListener('click', () => { PLAY.folds[key] = !box.open; });  // Before the block itself turns.
  box.append(head);
  return box;
}

function queueView(queue, kind, researching = false) {
  const bought = queue.now.reduce((sum, line) => sum + line.count, 0);
  const waiting = queue.earlier.reduce((sum, line) => sum + line.count, 0);
  // Open where buying and placing are decided; one line in the other phases, and
  // while research, which comes before any purchase, is still to be chosen.
  const stage = researching ? 'research' : kind;
  const box = folding('queue', `queue:${stage}`, ['production', 'place_units'].includes(stage), bought
    ? `What you have bought · ${number(queue.spent)} IPP this turn`
    : `What you have bought · nothing yet this turn${waiting ? `, ${number(waiting)} from earlier turns` : ''}`);
  const list = (title, lines) => {
    if (!lines.length) return;
    box.append(element('h4', 'queue-title', title));
    for (const line of lines) {
      const row = element('p', 'queue-line');
      row.append(element('strong', '', `${line.text}${line.count > 1 ? ` ×${line.count}` : ''}`),
        document.createTextNode(` · ${[line.cost && `${line.cost}${line.count > 1 ? ' each' : ''}`, line.after]
          .filter(Boolean).join(' · ')}`));
      box.append(row);
    }
  };
  list('This turn', queue.now);
  list('From earlier turns', queue.earlier);
  if (!bought && !waiting) box.append(element('p', 'queue-line', 'Nothing is bought or being built.'));
  if (queue.capacity) box.append(element('p', 'queue-note', queue.capacity));
  return box;
}

/** What has happened in the turn now being played, phase by phase: the person's own moves, each
 * sentence once with the number of times it was made, and under a move what followed from it,
 * as the saved events record it: a roll's face and result, the units each side lost, the land
 * that changed hands. Dice that no move of the person's asked for, such as the battles of
 * Combat, stand on their own line. */
function turnMoves() {
  const steps = UI.replay?.steps || [];
  const clock = UI.state?.clock;
  const same = (step) => Boolean(clock && step?.clock) && step.clock.round_index === clock.round_index
    && step.clock.nation_index === clock.nation_index;
  let start = UI.position;
  while (start > 0 && same(steps[start - 1])) start -= 1;
  const changes = possessionChanges(UI.replay);
  const phases = [];
  const battles = new Map();
  let own = false;
  let seeks = 0;
  for (let index = start; index < UI.position; index += 1) {
    const step = steps[index];
    if (!phases.length || phases[phases.length - 1].phase !== step.clock?.phase) {
      phases.push({ phase: step.clock?.phase, lines: [] });
      own = false;
    }
    const lines = phases[phases.length - 1].lines;
    const results = [...(step.effects || []), ...(changes[index] || []).map((change) => possessionChangeText(change, UI.replay))];
    // A battle's dice: one line for the battle, with each side's hits, read as the Combat panel reads them.
    const battle = step.kind === 'chance' ? step.chance?.request?.continuation : null;
    const report = battle && seeks < 30 ? (seeks += 1, diceReport(step, UI.model.seek(index), UI.replay)) : null;
    if (report?.battle && report.hits !== null && report.dice.length) {
      const key = `${step.clock?.phase}|${battle}`;
      let line = battles.get(key);
      if (!line) {
        line = { text: `${report.battle.kind} in ${zoneName(report.battle.zone)}`, count: 1, results: [], dice: true };
        battles.set(key, line);
        lines.push(line);
      }
      const firer = report.dice.find((die) => die.nation)?.nation;
      line.results.push({ roll: true, text: `${firer ? `${human(firer)} rolled ` : ''}${report.dice.length} ${report.dice.length === 1 ? 'die' : 'dice'}: ${report.hits} ${report.hits === 1 ? 'hit' : 'hits'}` }, ...results);
      continue;
    }
    if (step.kind === 'chance') {
      let line = own ? lines[lines.length - 1] : null;
      if (!line && !results.length) continue;
      if (!line) {  // Dice no move of the person's asked for: named as the event journal names them.
        const text = String(eventSummary(step, UI.replay)).split(' · ')[0];
        line = lines[lines.length - 1]?.dice && lines[lines.length - 1].text === text ? lines[lines.length - 1] : null;
        if (!line) { line = { text, count: 1, results: [], dice: true }; lines.push(line); }
      }
      if (step.outcome) {
        // A roll of one die is named by the face it showed.
        const faces = (step.chance?.events || []).find((event) => event.kind === 'chance')?.payload?.outcome?.faces || [];
        const rolled = faces.length === 1 && faces[0].length ? `rolled ${faces[0].at(-1)}, ` : '';
        line.text += ` · ${rolled}${step.outcome}`;
      }
      line.results.push(...results);
      continue;
    }
    own = step.by === 'human' && !step.automatic;
    // Ending a phase is said by the heading of the next. What another's move or a move played for
    // the person did, such as removing the units a battle's hits took, goes under the line before.
    if (!own || step.action?.action?.kind === 'end_phase') {
      if (results.length && lines.length) lines[lines.length - 1].results.push(...results);
      else if (results.length) lines.push({ text: String(eventSummary(step, UI.replay)).split(' · ')[0], count: 1, results, dice: true });
      continue;
    }
    const last = lines[lines.length - 1];
    const raw = step.action?.action;
    if (['attack_zone', 'attack_send'].includes(raw?.kind)) {  // An attack is one move, with all its units.
      const zone = raw.parameters.zone;
      let line = last?.attack && last.zone === zone && last.nation === raw.nation && raw.kind === 'attack_send' ? last : null;
      if (!line) {
        line = { attack: true, nation: raw.nation, zone, sent: [], numbers: {}, count: 1, results: [], steps: [] };
        lines.push(line);
      }
      line.steps.push(index);
      if (step.sent) {
        line.sent.push(step.sent);
        line.numbers[step.group] = (line.numbers[step.group] || 0) + raw.parameters.count;
      }
      line.text = `Attack ${zoneName(zone)}${line.sent.length ? ` with ${listed(line.sent)}` : ''}`;
      line.results.push(...results);
      continue;
    }
    // The sentence without the nation it begins with: the panel's head names it.
    const text = String(step.summary || '').replace(/^(The )?[^·:]{1,24} · /, '');
    if (last && !last.dice && last.text === text && !last.results.length && !results.length) {
      last.count += 1;
      last.steps.push(index);
    } else lines.push({ text, count: 1, results, steps: [index] });
  }
  if (seeks) UI.model.seek(UI.position);
  return phases.filter((phase) => phase.lines.length);
}

/** Moves as lines of a list, the same move made several times in a row once with its number. */
function countedLines(labels) {
  const lines = [];
  for (const label of labels) {
    const last = lines[lines.length - 1];
    if (last && last.text === label) last.count += 1;
    else lines.push({ text: label, count: 1 });
  }
  return lines.map(({ text, count }) => `• ${text}${count > 1 ? ` ×${count}` : ''}`);
}

/** The attacks the person has ordered in the turn now being played, as lines of its moves. */
const turnAttacks = () => turnMoves().flatMap((phase) => phase.lines).filter((line) => line.attack);

/** The later moves that a change undoes, as the server's plan names them. */
function undoneLines(plan) {
  const lines = countedLines(plan.dependent);
  if (plan.unplayed.length) {
    lines.push('', 'The game would come to a roll of the dice or a decision of the network’s before these, so they are '
      + 'taken back too:', ...countedLines(plan.unplayed));
  }
  return lines;
}

/** Take back an attack and open its order again with the same numbers, to change them. */
async function changeAttack(line) {
  if (!(await takeBack(line, true))) return;
  PLAY.numbers[attackKey(line)] = { ...line.numbers };
  PLAY.zone = line.zone;
  PLAY.armed = null;
  renderGame();
}

/** Take back a line of the turn's moves: the server says first what goes with it, the moves of the
 * same order and the later moves that no longer fit, and the person confirms. With `again`, the line
 * is to be ordered again at once, and only the loss of other moves is asked about. */
async function takeBack(line, again = false) {
  if (!deciding()) return false;
  let plan;
  try {
    plan = (await request('/api/play/take-back', { moves: line.steps, check: true, game: PLAY.game.id })).plan;
  } catch (error) {
    notice(error.message);
    return false;
  }
  if (again && !plan.dependent.length && !plan.unplayed.length) return command('/api/play/take-back', { moves: line.steps });
  const them = plan.taken.length > 1 ? 'them' : 'it';
  const text = ['Take back:', ...countedLines(plan.taken)];
  if (plan.dependent.length) text.push('', `These later moves no longer fit without ${them}, and are taken back too:`);
  text.push(...undoneLines(plan));
  if (plan.kept === 1) text.push('', `Your other move after ${them} stays as you made it.`);
  else if (plan.kept) text.push('', `Your other ${number(plan.kept)} moves after ${them} stay as you made them.`);
  else text.push('', `No other move of yours comes after ${them}.`);
  if (!(await confirmed(text.join('\n')))) return false;
  return command('/api/play/take-back', { moves: line.steps });
}

function movesView(phases) {
  const total = phases.reduce((sum, phase) => sum + phase.lines.reduce((count, line) => count + (line.dice ? 0 : line.count), 0), 0);
  // Closed, the block still shows the last line, with what followed from it.
  const last = phases[phases.length - 1].lines.at(-1);
  const box = folding('phase-moves', 'moves', false,
    `What you have done this turn · ${number(total)} ${total === 1 ? 'move' : 'moves'}`,
    element('span', 'phase-moves-last', `Last: ${last.text}${last.count > 1 ? ` ×${last.count}` : ''}${last.results.length ? ` · ${last.results.map((result) => result.text ?? result).join(' · ')}` : ''}`));
  for (const phase of phases) {
    if (phases.length > 1) box.append(element('h4', 'queue-title', PHASE_NAMES[phase.phase] || phaseText(phase.phase)));
    const list = element('ol', 'phase-moves-list');
    for (const line of phase.lines) {
      const item = element('li', line.dice ? 'dice' : '', `${line.text}${line.count > 1 ? ` ×${line.count}` : ''}`);
      // A move of the person's since the last roll of the dice or move of the network can be taken back.
      if (line.steps && deciding() && PLAY.window !== null && line.steps.every((index) => index >= PLAY.window)) {
        const back = button('take-back', 'take back', () => takeBack(line));
        back.title = line.count > 1 ? `Take back these ${line.count} moves, and what no longer fits without them`
          : 'Take back this move, and what no longer fits without it';
        if (line.attack) {
          const change = button('take-back', 'change', () => changeAttack(line));
          change.title = 'Set again how many of each stack go';
          item.append(change);
        }
        item.append(back);
      }
      for (const result of line.results) {
        item.append(element('span', result.roll ? 'phase-move-roll' : 'phase-move-result', result.text ?? result));
      }
      list.append(item);
    }
    box.append(list);
  }
  return box;
}

// What each colour of the list says, in the words its key uses (studies/campaign/action_text.py, TONES).
const TONE_WORDS = { go: 'goes there', attack: 'attack: a battle or a war', air: 'stays in the air',
  loss: 'a unit is lost', chance: 'a die decides', money: 'costs IPP' };

/** The key to the list's colours, naming only those the decision uses. */
function toneKey(menu) {
  const tones = new Set(menu.rows.map((row) => row.tone));
  const items = [];
  if (menu.subjects.some((subject) => subject.from)) items.push(['source', 'your units that can act']);
  if (menu.held.length) items.push(['held', 'your units that cannot act now']);
  for (const [tone, words] of Object.entries(TONE_WORDS)) if (tones.has(tone)) items.push([tone, words]);
  if (items.length < 2) return null;
  const key = element('p', 'tone-key');
  for (const [tone, words] of items) {
    const item = element('span', `tone-swatch tone-${tone}`);
    item.append(element('i'), document.createTextNode(words));
    key.append(item);
  }
  return key;
}

/** Each side's latest roll in a battle, from the recorded dice: how many dice, how many hits. */
function lastRolls(id) {
  const steps = UI.replay?.steps || [];
  const found = {};
  for (let index = UI.position - 1; index >= Math.max(0, UI.position - 24); index -= 1) {
    const step = steps[index];
    if (step?.kind !== 'chance' || step.chance?.request?.continuation !== id) continue;
    const report = diceReport(step, UI.model.seek(index), UI.replay);
    const side = report?.dice?.find((die) => die.side)?.side;
    if (side && !found[side] && report.hits !== null) found[side] = { dice: report.dice.length, hits: report.hits };
    if (found.attacker && found.defender) break;
  }
  UI.model.seek(UI.position);
  return found;
}

/** A number of units by their name: "1 Marine", "2 Marines", "3 Infantry". */
function unitsOf(count, name) {
  const same = ['Infantry', 'Artillery', 'Cavalry', 'Militia', 'Aircraft'].includes(name.split(' ').pop());
  return `${count} ${count === 1 || same ? name : `${name}s`}`;
}

/** The battle a decision belongs to: where, who fights with what, and each side's latest roll. */
function battleView(id) {
  const battle = activeBattles(UI.state).find((item) => item.id === id);
  if (!battle) return null;
  const rolls = lastRolls(id);
  const line = element('div', 'decision-battle');
  line.append(element('strong', '', `${battle.kind} in ${zoneName(battle.zone)}${battle.round ? ` · combat round ${battle.round}` : ''}`));
  for (const side of battle.sides) {
    const units = side.nations.flatMap((group) => group.units.map((unit) => unitsOf(unit.count, human(unit.type))));
    const part = element('span', 'battle-side');
    part.style.setProperty('--faction', factionColor(side.nation));
    part.append(element('i'), document.createTextNode(`${human(side.nation)} ${side.role === 'attacker' ? 'attacks' : 'defends'} with ${units.join(', ') || 'no units'}`));
    const roll = rolls[side.role];
    if (roll) part.append(element('small', '', `last roll: ${roll.hits} ${roll.hits === 1 ? 'hit' : 'hits'} from ${roll.dice} ${roll.dice === 1 ? 'die' : 'dice'}`));
    line.append(part);
  }
  return line;
}

function menuView(box) {
  const { decision, menu } = PLAY;
  box.append(element('p', 'decision-prompt', decision.prompt));
  const battle = decision.battle ? battleView(decision.battle) : null;
  if (battle) box.append(battle);
  if (decision.note) box.append(element('p', 'decision-note', decision.note));
  const nation = UI.state?.nations?.[decision.nation];
  if (['production', 'place_units', 'recruitment_choice'].includes(decision.kind) && Number.isFinite(Number(nation?.treasury))) {
    // What the nation collects as its turn ends, and where that comes from, as the server reads it.
    const income = decision.income?.total
      ?? Object.values(nation.income_components || {}).reduce((sum, value) => sum + (Number(value) || 0), 0);
    const money = element('p', 'decision-money');
    money.append(document.createTextNode(`${human(decision.nation)}’s treasury: `), element('strong', '', `${number(nation.treasury, 1)} IPP`),
      document.createTextNode(` · income as your turn ends: ${number(income, 1)} IPP`));
    if (decision.income?.parts) money.append(element('small', 'decision-income', decision.income.parts));
    box.append(money);
  }
  if (decision.queue) {
    box.append(queueView(decision.queue, decision.kind,
      menu.rows.some((row) => firstAction(row).kind === 'economy_research')));
  }
  const moves = turnMoves();
  if (moves.length) box.append(movesView(moves));
  if (decision.kind === 'declaration_offer') {
    const quiet = button('link-button', 'Declare nothing, and stop asking me', () => command('/api/play/settings', { auto_pass: true }));
    quiet.title = 'Declaration offers are then passed for you. Untick “Pass declaration offers for me” below when you want to declare war.';
    box.append(quiet);
  }
  const subject = armedSubject();
  if (PLAY.zone || subject) {
    const chips = element('div', 'chips');
    if (PLAY.zone) chips.append(element('span', 'chip', zoneName(PLAY.zone)));
    if (subject) chips.append(element('span', 'chip', `${subject.label}${subject.units.size > 1 ? ` ×${subject.units.size}` : ''}`));
    if (!decision.attack) chips.append(button('chip-clear', 'Show everything', clearChoice));
    box.append(chips);
    if (PLAY.zone) box.append(element('p', 'zone-summary', zoneSummary(PLAY.zone)));
  }
  if (menu.rows.length > OPEN_ROWS && !PLAY.zone) {
    const search = element('input', 'decision-filter');
    search.type = 'search'; search.placeholder = 'Filter: a unit, a zone, a word…'; search.value = PLAY.words;
    search.setAttribute('aria-label', 'Filter the legal actions');
    search.addEventListener('input', () => { PLAY.words = search.value; renderChoices(); });
    box.append(search);
  }
  const key = toneKey(menu);
  if (key) box.append(key);
  PLAY.choices = element('div', 'choices');
  box.append(PLAY.choices);
  renderChoices();
}

function renderChoices() {
  const list = PLAY.choices;
  if (!list || !PLAY.menu) return;
  list.replaceChildren();
  const { menu } = PLAY;
  const everything = menu.rows.length <= OPEN_ROWS;
  let shown = 0;
  const here = PLAY.zone ? zoneEntries(menu, PLAY.zone) : null;
  const made = here?.builds.length ? PLAY.decision.production?.[PLAY.zone] : '';
  // With a zone chosen: first the units its factory or shipyard can take, then
  // what stands in it or is done in it, the person's units there that cannot
  // act last under each heading, then what can come to it from elsewhere.
  // Without one: every group, filtered by the words typed; units that cannot
  // act only where words are typed.
  if (here) for (const attack of here.attacks) { list.append(attackView(attack)); shown += 1; }
  if (PLAY.decision.attack) return;  // The attack that goes on is the whole decision.
  if (!here && !armedSubject() && menu.attacks.length && !PLAY.words.trim()) {
    list.append(element('h3', 'choice-group', 'Attacks on land zones'));
    const going = turnAttacks();
    const begun = (attack) => going.some((line) => line.zone === attack.zone && line.nation === attack.nation);
    for (const [attacks, words] of [[menu.attacks.filter((attack) => !begun(attack)), 'Attack …'],
      [menu.attacks.filter(begun), 'Send more units to the attack on …']]) {
      if (attacks.length) list.append(attackChips(attacks, words));
    }
  }
  const sections = here
    ? [{ title: 'Units to build', note: 'A unit is bought for no place. In Place Units you put it at a factory, or a '
      + `ship at a shipyard, that has capacity left${made ? `. Here: ${made}` : ''}.`,
    keep: (entry) => entry.type === 'row' && here.builds.includes(entry) },
    { title: here.builds.length ? `For ${zoneName(PLAY.zone)} itself` : null, own: true, keep: (entry) => {
      if (entry.type === 'held') return here.held.includes(entry);
      return entry.type === 'subject'
        ? entry.from === PLAY.zone || entry.key === PLAY.armed || (!entry.from && entry.rows.some((row) => here.rows.includes(row)))
        : here.rows.includes(entry);
    } },
    { title: `To ${zoneName(PLAY.zone)} from elsewhere`, keep: (entry) => entry.type === 'subject' && Boolean(entry.from)
        && entry.from !== PLAY.zone && entry.key !== PLAY.armed && entry.rows.some((row) => here.rows.includes(row)) }]
    : [{ title: null, keep: (entry) => (entry.type !== 'held' || Boolean(PLAY.words.trim())) && matches(entry, PLAY.words) }];
  const notes = PLAY.decision?.group_notes || {};
  for (const section of sections) {
    let titled = false;
    for (const group of menu.groups) {
      const entries = group.entries.filter(section.keep);
      if (!entries.length) continue;
      if (section.title && !titled) {
        list.append(element('h3', 'choice-section', section.title));
        if (section.note) list.append(element('p', 'choice-section-note', section.note));
        titled = true;
      }
      list.append(element('h3', 'choice-group', group.title));
      // What to know before choosing under this heading, where something under it can be chosen.
      if (notes[group.key] && entries.some((entry) => entry.type !== 'held')) {
        list.append(element('p', 'choice-group-note', notes[group.key]));
      }
      // And what to know about the chosen zone's own units under this heading.
      const zoneNote = section.own && PLAY.decision?.zone_notes?.[PLAY.zone]?.[group.key];
      if (zoneNote && entries.some((entry) => entry.type !== 'held')) {
        list.append(element('p', 'choice-group-note', zoneNote));
      }
      // Units bought for no place compare best side by side.
      if (entries.length > 1 && entries.every((entry) => entry.type === 'row' && firstAction(entry).purchase)) {
        list.append(purchaseTable(entries));
        shown += entries.length;
        continue;
      }
      for (const entry of entries) {  // The stacks that cannot act come last in their group.
        shown += 1;
        if (entry.type === 'row') { list.append(rowView(entry)); continue; }
        if (entry.type === 'held') { list.append(heldView(entry)); continue; }
        const open = everything || Boolean(here) || PLAY.opened.has(entry.key) || entry.key === PLAY.armed
          || (Boolean(PLAY.words.trim()) && entries.length <= 6);
        list.append(subjectView(entry, open));
      }
    }
  }
  if (!shown) list.append(element('p', 'empty-copy', menu.endPhase && !menu.rows.length
    ? 'Nothing else can be done in this phase.' : 'Nothing matches. Clear the filter to see every legal action.'));
  // The whole list ends with the units that cannot act, folded, each with why.
  if (!here && !PLAY.words.trim() && menu.held.length) {
    const count = menu.held.reduce((sum, entry) => sum + entry.units.size, 0);
    const block = folding('held-all', `held:${PLAY.decision.kind}`, false,
      `Your units that cannot act now · ${number(count)} ${count === 1 ? 'unit' : 'units'}`);
    for (const { entry, places } of heldMerged(menu.held)) block.append(heldView(entry, places));
    list.append(block);
  }
  // A view of one zone leaves out what belongs to no zone: say so.
  const rest = here ? leftOut(menu, PLAY.zone).length : 0;
  if (rest) {
    const more = element('p', 'choice-rest', `${number(rest)} more ${rest === 1 ? 'choice belongs' : 'choices belong'} to no zone. `);
    more.append(button('link-button', 'Show everything', clearChoice));
    list.append(more);
  }
}

function waitingView(box) {
  if (PLAY.status === 'failed') {
    box.append(element('p', 'decision-error', `The game stopped on an error: ${PLAY.error}`),
      element('p', 'decision-prompt', 'Everything up to the last whole action is saved. Start the server again to resume the game.'));
    return;
  }
  if (PLAY.status === 'finished') { resultView(box); return; }
  if (!live()) {
    const waiting = PLAY.queue.length;
    box.append(element('p', 'decision-prompt', `You are looking back at event ${number(UI.position)} of ${number(UI.replay.steps.length + waiting)}. You choose your moves at the present.`),
      button('button primary', 'Back to the present', skipToPresent));
    return;
  }
  if (PLAY.queue.length) {
    box.append(element('p', 'decision-prompt', `Showing what happened: ${number(PLAY.queue.length)} more ${PLAY.queue.length === 1 ? 'event' : 'events'}.`),
      button('button subtle-dark', 'Skip to the present', skipToPresent));
    return;
  }
  if (PLAY.busy) { box.append(element('p', 'decision-prompt thinking', 'Playing your move…')); return; }
  const thinking = PLAY.thinking;
  const text = thinking
    ? `The network is choosing for the ${seat(thinking.player)}: ${phaseText(thinking.kind)}, ${number(thinking.actions)} legal ${thinking.actions === 1 ? 'action' : 'actions'}.`
    : 'The server is rolling the dice…';
  box.append(element('p', 'decision-prompt thinking', text));
}

function resultView(box) {
  const result = PLAY.result || {};
  const you = PLAY.game.human;
  box.append(element('h3', 'result-title', 'The game is over'));
  const order = Object.entries(result.returns || {}).sort((a, b) => b[1] - a[1]);
  const table = element('div', 'result-scores');
  order.forEach(([player, score], index) => {
    const row = element('div', `result-row${player === you ? ' you' : ''}`);
    row.style.setProperty('--faction', factionColor(player));
    row.append(element('span', 'result-rank', `${index + 1}`), element('span', 'result-name', `${seat(player)}${player === you ? ' · you' : ''}`),
      element('strong', '', signed(score)), element('span', 'result-wealth', `wealth ${number(result.wealth?.[player]?.wealth, 1)}`));
    table.append(row);
  });
  box.append(table, element('p', 'decision-prompt', 'A final score is an alliance’s own wealth minus the other two alliances’ wealth.'));
  const saved = element('p', 'result-files');
  saved.append(document.createTextNode('Saved in '), element('code', '', PLAY.game.folder),
    document.createTextNode(': replay.json, which the Observatory opens, and moves.jsonl, the move log with the seed, every action and these scores.'));
  box.append(saved, button('button primary', 'Play another game', () => openStart()));
}

function renderDecision() {
  const box = $('decision-body');
  // The same decision drawn again keeps the person's place in a long list.
  const key = PLAY.decision ? `${PLAY.game?.id}|${PLAY.decision.kind}|${PLAY.decision.nation}|${PLAY.zone}` : '';
  const scroll = key && key === PLAY.drawn ? box.scrollTop : 0;
  PLAY.drawn = key;
  PLAY.hover = null;
  box.replaceChildren();
  box.setAttribute('aria-busy', 'false');
  const active = deciding();
  const decision = PLAY.decision;
  $('decision-title').textContent = active ? 'Your decision' : PLAY.status === 'finished' ? 'Final scores' : 'Your decision';
  $('decision-caption').textContent = active
    ? `${human(decision.nation)} · ${decision.title || phaseText(decision.kind)} · ${number(PLAY.menu.count)} ${PLAY.menu.count === 1 ? 'choice' : 'choices'}`
    : PLAY.status === 'finished' ? 'The campaign has ended' : '';
  $('decision-tag').textContent = active ? 'YOUR MOVE' : PLAY.status === 'finished' ? 'FINISHED'
    : PLAY.status === 'failed' ? 'STOPPED' : !live() ? 'LOOKING BACK' : 'THE NETWORK’S MOVE';
  $('decision-tag').className = `small-tag${active ? ' your-move' : ''}`;
  if (active) menuView(box); else waitingView(box);
  const end = $('end-phase');
  end.hidden = !(active && PLAY.menu.endPhase);
  if (!end.hidden) end.textContent = `${PLAY.menu.endPhase.text} ▸`;
  // Where the button to end the phase would stand, say why the phase cannot end yet.
  const blocked = active && !PLAY.menu.endPhase ? decision.blocked || '' : '';
  $('end-blocked').hidden = !blocked;
  $('end-blocked').textContent = blocked;
  $('undo').disabled = !(PLAY.undo && PLAY.status === 'human' && live() && !PLAY.queue.length && !PLAY.busy);
  $('auto-pass').checked = Boolean(PLAY.settings.auto_pass);
  $('auto-forced').checked = Boolean(PLAY.settings.auto_forced);
  if (scroll) box.scrollTop = scroll;
}

// The strip, the network's panel and the battle beside the decision ------------------------------------

function renderStrip() {
  const state = UI.state;
  if (!state || !PLAY.game) return;
  const phase = PHASE_NAMES[state.clock?.phase] || phaseText(state.clock?.phase);
  $('turn-phase').textContent = state.terminal ? 'The campaign has ended' : `${human(state.current_nation)}’s turn · ${phase}`;
  const owner = state.decision_player;
  $('decision-owner').textContent = state.terminal ? 'Nobody: the game is over'
    : owner === PLAY.game.human ? `You, the ${seat(owner)}` : owner ? `The network, for the ${seat(owner)}` : 'The dice';
  $('decision-kind').textContent = state.terminal ? '' : phaseText(state.decision_kind);
  $('scores-now').textContent = standings(state)
    .map((entry) => `${seat(entry.player)}${entry.player === PLAY.game.human ? ' (you)' : ''} ${signed(entry.score)}`).join(' · ');
  const cash = Object.entries(state.nations || {}).filter(([, nation]) => Number.isFinite(Number(nation.treasury)) && nation.treasury !== null)
    .map(([id, nation]) => `${human(id)} ${number(nation.treasury, 1)}`);
  $('treasuries-now').textContent = `Wealth minus the other two alliances’ wealth · treasuries: ${cash.join(' · ')} IPP`;
}

function renderNetwork() {
  const box = $('network-body');
  box.replaceChildren();
  if (!UI.replay) return;
  const steps = UI.replay.steps;
  const searched = lastSearched(steps, UI.position);
  $('network-tag').textContent = PLAY.game ? `GENERATION ${PLAY.game.model.generation}` : '—';
  if (searched < 0) {
    box.append(element('p', 'empty-copy', 'The network has not searched a decision yet.'));
  } else {
    const step = steps[searched];
    const search = step.search;
    box.append(element('h3', 'network-heading', `Its latest searched decision · event ${number(searched + 1)}`));
    const values = element('div', 'value-estimates');
    ['axis', 'allies', 'comintern'].forEach((player, index) => {
      const item = element('span', '', `${seat(player)}${player === PLAY.game?.human ? ' (you)' : ''}`);
      item.append(element('strong', '', signed(search.values[index])));
      values.append(item);
    });
    box.append(element('p', 'network-note', `The final scores its search for the ${seat(step.actor)} expected:`), values);
    const list = element('ol', 'network-alternatives');
    for (const action of topAlternatives(search)) {
      const chosen = action.id === step.action?.id;
      const item = element('li', chosen ? 'chosen' : '');
      item.append(element('span', 'alternative-label', action.label),
        element('span', 'alternative-visits', `${number(action.visits)} ${Number(action.visits) === 1 ? 'visit' : 'visits'} · prior ${(Number(action.prior) * 100).toFixed(0)}%${chosen ? ' · played' : ''}`));
      list.append(item);
    }
    box.append(element('p', 'network-note', 'What it looked at most:'), list,
      button('link-button', 'See this decision in full', () => { stop(); seek(searched); $('search-panel').scrollIntoView?.({ behavior: 'smooth', block: 'nearest' }); renderGame(); }));
  }
  const from = sinceOwnMove(steps, UI.position);
  const recent = joinAttacks(steps.slice(from, UI.position).map((step, index) => ({ step, number: from + index + 1 }))
    .filter(({ step }) => !(step.action?.kind === 'pass_interrupt')));
  box.append(element('h3', 'network-heading', 'Since your last move'));
  if (!recent.length) { box.append(element('p', 'empty-copy', 'Nothing yet.')); return; }
  const log = element('div', 'network-log');
  for (const { step, number: index, parts, sent } of recent.slice(-40)) {
    const row = button(`network-event${step.by === 'human' ? ' own' : ''}`, '', () => { stop(); seek(index); renderGame(); });
    // An attack with all its units, and what followed from sending them.
    const label = sent ? [`${step.summary}${sent.length ? ` with ${listed(sent)}` : ''}`,
      ...parts.flatMap((part) => eventSummary(part.step, UI.replay).split(' · ').slice(String(part.step.summary).split(' · ').length))].join(' · ')
      : eventSummary(step, UI.replay);
    row.append(element('span', 'event-index', String(index)),
      element('span', 'event-label', `${label}${step.automatic ? ' (played for you)' : ''}`));
    row.title = 'Look at the board after this event';
    log.append(row);
  }
  if (recent.length > 40) box.append(element('p', 'network-note', `${number(recent.length - 40)} earlier events are in the event journal below.`));
  box.append(log);
  log.scrollTop = log.scrollHeight;
}

/** Beside the decision, show the battle it belongs to with its latest dice. */
function renderBattle() {
  const panel = $('combat-panel');
  if (!UI.replay) { panel.hidden = true; return; }
  if (live() && !UI.dice) {
    const battles = new Set(activeBattles(UI.state).map((battle) => battle.id));
    if (PLAY.decision?.battle) battles.add(PLAY.decision.battle);
    const steps = UI.replay.steps;
    for (let index = UI.position - 1; index >= Math.max(0, UI.position - 16) && battles.size; index -= 1) {
      const step = steps[index];
      if (step.kind !== 'chance' || !battles.has(step.chance?.request?.continuation)) continue;
      const before = UI.model.seek(index);
      UI.model.seek(UI.position);
      UI.dice = diceReport(step, before, UI.replay);
      // The dice are that roll's; the two sides are the units left now.
      const now = activeBattles(UI.state).find((battle) => battle.id === UI.dice.battleId);
      if (now && UI.dice.battle) UI.dice.battle.sides = now.sides;
      renderCombat();
      $('combat-caption').textContent = now ? `The latest dice of this battle · event ${number(index + 1)}`
        : `The last dice of a battle that is over, with the units that fought it · event ${number(index + 1)}`;
      UI.dice = null;
      break;
    }
  }
  panel.hidden = $('combat-tag').textContent === 'NO COMBAT';
}

function renderGame() {
  if (!PLAY.game || !UI.replay) return;
  renderStrip();
  renderDecision();
  renderNetwork();
  renderBattle();
  decorate();
  if (deciding()) continueRepeat();
}

// Starting, resuming, settings ---------------------------------------------------------------------

function showStart() {
  $('start').hidden = false;
  $('game').hidden = Boolean(!PLAY.game);
  PLAY.startOpen = true;
  refreshStart();
}

async function refreshStart() {
  let options;
  try { options = await request('/api/play/options'); }
  catch (error) { notice(`The play server does not answer: ${error.message}`); return; }
  PLAY.options = options;
  const seats = $('start-alliances');
  seats.replaceChildren();
  options.alliances.forEach((alliance, index) => {
    const label = element('label', 'start-alliance');
    label.style.setProperty('--faction', factionColor(alliance.id));
    const input = element('input');
    input.type = 'radio'; input.name = 'alliance'; input.value = alliance.id; input.checked = index === 1;
    const text = element('span');
    text.append(element('strong', '', alliance.name), element('em', '', alliance.nations), element('small', '', alliance.note));
    label.append(input, text);
    seats.append(label);
  });
  const exports = $('start-export');
  exports.replaceChildren();
  for (const entry of options.exports) {
    const option = element('option', '', `${entry.label}${entry.size ? ` · ${entry.size}` : ''} · ${entry.modified.replace('T', ' ')}${entry.playable ? '' : ` · cannot be played: ${entry.reason}`}`);
    option.value = entry.path; option.disabled = !entry.playable;
    exports.append(option);
  }
  if (options.defaults.export) exports.value = options.defaults.export;
  else exports.append(element('option', '', 'No model export found: give one with --models'));
  $('start-seed').value = options.defaults.seed;
  $('start-simulations').value = options.defaults.simulations;
  $('start-button').disabled = !options.defaults.export;
  const games = $('start-games');
  games.replaceChildren();
  for (const game of options.games) {
    const row = element('div', 'saved-game');
    const about = element('span', 'saved-about');
    about.append(element('strong', '', `${seat(game.human)} · seed ${game.seed}`),
      element('small', '', `${game.started.replace('T', ' ')} · ${number(game.transitions)} events · ${game.model} · ${game.status === 'finished' ? 'finished' : game.current ? 'open now' : 'not finished'}`));
    row.append(about);
    if (game.current) row.append(button('button subtle-dark', 'Back to it', () => { $('start').hidden = true; $('game').hidden = false; PLAY.startOpen = false; }));
    else if (game.status !== 'finished') row.append(button('button subtle-dark', 'Resume', () => resumeGame(game.id)));
    if (game.replay || game.current) {
      const link = element('a', 'button subtle-dark', 'Watch');
      link.href = `./observatory?replay=${encodeURIComponent(game.id)}`; link.target = '_blank'; link.rel = 'noopener';
      row.append(link);
    }
    games.append(row);
  }
  if (!options.games.length) games.append(element('p', 'empty-copy', `No saved games yet. Games are saved under ${options.games_folder}.`));
}

function openStart() {
  if (PLAY.startOpen && PLAY.game) { $('start').hidden = true; PLAY.startOpen = false; return; }
  showStart();
  $('start').scrollIntoView?.({ behavior: 'smooth', block: 'start' });
}

async function startGame(event) {
  event.preventDefault();
  const alliance = [...$('start-alliances').querySelectorAll('input')].find((input) => input.checked)?.value;
  const seed = $('start-seed').value.trim();
  if (!/^\d{1,15}$/.test(seed)) { $('start-status').textContent = 'The seed is a whole number of at most 15 digits.'; return; }
  if (PLAY.game && PLAY.status !== 'finished'
    && !(await confirmed('Start a new game? The game now open stays saved and can be resumed from this page.'))) return;
  $('start-button').disabled = true;
  $('start-status').textContent = 'Loading the network and setting up the board…';
  try {
    const data = await request('/api/play/new', { alliance, seed: Number(seed), export: $('start-export').value,
      simulations: Number($('start-simulations').value) });
    $('start-status').textContent = '';
    PLAY.game = null;
    adopt(data);
  } catch (error) {
    $('start-status').textContent = error.message;
  } finally {
    $('start-button').disabled = false;
  }
}

async function resumeGame(id) {
  $('start-status').textContent = 'Rebuilding the game from its saved moves…';
  try {
    const data = await request('/api/play/resume', { id });
    $('start-status').textContent = '';
    PLAY.game = null;
    adopt(data);
  } catch (error) {
    $('start-status').textContent = error.message;
  }
}

// Wiring ------------------------------------------------------------------------------------------------

UI.liveGame = true;
UI.afterSeek = () => { if (PLAY.game) { renderStrip(); renderDecision(); renderNetwork(); renderBattle(); decorate(); } };
$('map').addEventListener('click', (event) => {
  if (Date.now() < UI.suppressClickUntil) return;
  const node = event.target?.closest?.('[data-location]');
  if (node) zoneChosen(node.getAttribute('data-location'));
});
// Over a zone the armed stack can go to, show the way it would take.
$('map').addEventListener('mouseover', (event) => {
  const id = event.target?.closest?.('[data-location]')?.getAttribute('data-location');
  const rows = id && deciding() ? targetsOf(armedSubject()).get(id) : null;
  if (!rows) return;
  const first = firstAction(rowFor(rows) || rows[0]);
  PLAY.hover = { zones: first.zones || [], route: first.route || [] };
  decorate();
});
$('map').addEventListener('mouseout', (event) => {
  if (PLAY.hover && event.target?.closest?.('[data-location]')) { PLAY.hover = null; decorate(); }
});
$('map').addEventListener('keyup', (event) => {
  if (event.key !== 'Enter' && event.key !== ' ') return;
  const node = event.target?.closest?.('[data-location]');
  if (node) zoneChosen(node.getAttribute('data-location'));
});
document.addEventListener('keydown', (event) => {
  if (event.key === 'Escape' && (PLAY.zone || PLAY.armed)) clearChoice();
});
$('end-phase').addEventListener('click', () => playAction(PLAY.menu?.endPhase));
$('undo').addEventListener('click', () => command('/api/play/undo'));
$('auto-pass').addEventListener('change', (event) => command('/api/play/settings', { auto_pass: event.target.checked }));
$('auto-forced').addEventListener('change', (event) => command('/api/play/settings', { auto_forced: event.target.checked }));
$('pace').addEventListener('change', () => { if (PLAY.queue.length) skipToPresent(); });
$('open-start').addEventListener('click', openStart);
$('start-form').addEventListener('submit', startGame);
$('last').addEventListener('click', () => { if (PLAY.queue.length) skipToPresent(); });

globalThis.CAMPAIGN_PLAY = { PLAY, adopt, zoneChosen, playAction, renderGame, skipToPresent, decorate };
if (!globalThis.CAMPAIGN_PLAY_TEST) reload();
