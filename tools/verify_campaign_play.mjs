/** Checks of the play page without a browser or a server: the list a person
 * chooses from (play-model.js) and the page's behaviour (play.js on app.js)
 * against a minimal DOM and scripted server answers.
 *
 *   node tools/verify_campaign_play.mjs [decisions.json]
 *
 * With a file of real decisions, as the play server describes them
 * (tests/test_campaign_play.py writes one), every one is checked too. */
import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import * as model from '../web/campaign_viewer/model.js';
import * as layout from '../web/campaign_viewer/map-layout.js';
import * as playModel from '../web/campaign_viewer/play-model.js';

const { buildMenu, firstAction, unitCount, rowLabel, reachableIds, sourceZones, targetsOf, rowFor, lesserOnly, looseTargets,
  targetTone, sentenceGroups, zoneEntries, zoneHasEntries, buildZones, leftOut, matches, sameAgain, standings, signed,
  topAlternatives, lastSearched, sinceOwnMove, unitsToSend, attacksOn, attackTargets, joinAttacks, listed } = playModel;

// A decision as the server sends it: two Mountain Infantry alike and a Cavalry in Shensi that can attack,
// a purchase with a place, a battle to begin, and the end of the phase.
const GROUPS = [['battle', 'Battles'], ['buy_facility', 'Buy facilities'], ['land', 'Land units'], ['air', 'Aircraft'],
  ['end', 'End the phase']];
const LABELS = { mountain_infantry: 'Mountain Infantry', cavalry: 'Cavalry', fighter: 'Fighter' };
const stack = (type) => `unit|land_china_shensi|ccp|${type}`;
function move(id, unit, type, to, extra = {}) {
  return { id, kind: 'movement_route', nation: 'ccp', group: 'land', subject: stack(type), subject_label: LABELS[type],
    unit, item: null, from: 'land_china_shensi', to, text: `Attack ${to.slice(11)}`, detail: '', repeat: true,
    zones: ['land_china_shensi', to], route: ['land_china_shensi', to], units: [unit], role: null, confirm: null,
    label: `${LABELS[type]}, Shensi: Attack ${to.slice(11)}`, tone: 'attack', ...extra };
}
/** A group of units alike that can attack a zone: one entry, with how many can go. */
const attack = (id, members, type, to, extra = {}) => move(id, members[0], type, to, { count: members.length, members,
  units: members, order: { nation: 'ccp', zone: to, group: `${type}s` }, joins: false, later: false, ...extra });
const war = 'Attack hopeh. This attack puts the CCP at war with the Zhili Clique.';
const decision = () => ({ number: 0, kind: 'combat_movement', title: 'Combat Movement', player: 'comintern', nation: 'ccp',
  prompt: 'Move the units that will attack.', note: '', battle: null, groups: GROUPS,
  actions: [
    { id: 'battle', kind: 'land_begin_battle', nation: 'ccp', group: 'battle', subject: null, subject_label: null,
      unit: null, item: null, from: null, to: 'land_china_szechwan', text: 'Fight the battle in Szechwan', detail: '',
      repeat: false, zones: ['land_china_szechwan'], route: [], units: [], role: null, confirm: null,
      label: 'Fight the battle in Szechwan', tone: 'attack' },
    { id: 'buy-a', kind: 'economy_purchase', nation: 'ccp', group: 'buy_facility', subject: 'buy|airbase|printed',
      subject_label: 'Buy: Airbase · 3 IPP', unit: null, item: null, from: null, to: 'land_china_shensi',
      text: 'in Shensi', detail: 'facing Hopeh', repeat: false, zones: ['land_china_hopeh', 'land_china_shensi'],
      route: [], units: [], role: null, confirm: null, label: 'Buy: Airbase · 3 IPP: in Shensi (facing Hopeh)', tone: 'money' },
    { id: 'buy-b', kind: 'economy_purchase', nation: 'ccp', group: 'buy_facility', subject: 'buy|airbase|printed',
      subject_label: 'Buy: Airbase · 3 IPP', unit: null, item: null, from: null, to: 'land_china_shensi',
      text: 'in Shensi', detail: 'facing Szechwan', repeat: false, zones: ['land_china_szechwan', 'land_china_shensi'],
      route: [], units: [], role: null, confirm: null, label: 'Buy: Airbase · 3 IPP: in Shensi (facing Szechwan)', tone: 'money' },
    attack('cav-s', ['cav'], 'cavalry', 'land_china_szechwan'),
    attack('mi-h', ['mi1', 'mi2'], 'mountain_infantry', 'land_china_hopeh', { confirm: war, war: ['warlord_beiping_hopeh'] }),
    attack('mi-s', ['mi1', 'mi2'], 'mountain_infantry', 'land_china_szechwan'),
    { id: 'end', kind: 'end_phase', nation: 'ccp', group: 'end', subject: null, subject_label: null, unit: null,
      item: null, from: null, to: null, text: 'End Combat Movement', detail: '', repeat: false, zones: [], route: [],
      units: [], role: 'end_phase', confirm: 'End Combat Movement? No more units can be moved into attacks.',
      label: 'End Combat Movement', tone: 'plain' },
  ] });

// The list: every legal action in exactly one row, interchangeable units together, ways kept apart.
{
  const first = decision();
  const menu = buildMenu(first);
  assert.equal(menu.count, 7);
  assert.equal(menu.endPhase.id, 'end');
  assert.deepEqual(reachableIds(menu).sort(), first.actions.map((action) => action.id).sort(),
    'every legal action is reachable, once');
  assert.deepEqual(menu.groups.map((group) => group.title), ['Battles', 'Buy facilities', 'Land units']);
  const [cavalry, infantry] = menu.groups[2].entries;
  assert.deepEqual([cavalry.label, cavalry.units.size, infantry.label, infantry.units.size],
    ['Cavalry', 1, 'Mountain Infantry', 2]);
  assert.deepEqual(infantry.rows.map((row) => [rowLabel(row), unitCount(row), row.actions.length]),
    [['Attack hopeh', 2, 1], ['Attack szechwan', 2, 1]]);
  assert.equal(firstAction(infantry.rows[1]).id, 'mi-s');
  const airbase = menu.groups[1].entries[0];
  assert.equal(airbase.rows.length, 1, 'two borders of one site are ways of one row');
  assert.deepEqual(airbase.rows[0].variants.map((variant) => variant.detail), ['facing Hopeh', 'facing Szechwan']);
  assert.equal(unitCount(airbase.rows[0]), 1, 'ways are not units');
  assert.deepEqual([...sourceZones(menu)], ['land_china_shensi']);
  assert.deepEqual([...targetsOf(infantry).keys()], ['land_china_hopeh', 'land_china_szechwan']);
  assert.deepEqual([...looseTargets(menu).keys()], ['land_china_szechwan']);
  const here = zoneEntries(menu, 'land_china_szechwan');
  assert.deepEqual([here.subjects.length, here.rows.map((row) => row.text), here.attacks.map((one) => one.groups.length)],
    [0, ['Fight the battle in Szechwan'], [2]], 'an attack is one order, not a row for each stack');
  assert.equal(zoneEntries(menu, 'land_china_shensi').subjects.length, 2);
  assert.ok(matches(infantry, 'hopeh') && !matches(cavalry, 'hopeh') && matches(cavalry, ''));
  assert.deepEqual(standings({ wealth: { axis: { wealth: 50 }, allies: { wealth: 14 }, comintern: { wealth: 8 } } })
    .map((entry) => entry.score), [28, -44, -56]);
  assert.deepEqual([signed(28.04), signed(-44), signed('x')], ['+28.0', '−44.0', '—']);
  const steps = [{ by: 'human' }, { by: 'network', search: { values: [1, 2, 3], actions: [{ id: 'a', visits: 3 }, { id: 'b', visits: 9 }] } },
    { by: 'dice' }, { by: 'human', automatic: true }, { by: 'network', search: { values: null, actions: [] } }];
  assert.equal(lastSearched(steps, 5), 1);
  assert.equal(lastSearched(steps, 1), -1);
  assert.equal(sinceOwnMove(steps, 5), 1, 'a move played for the person is not their own');
  assert.deepEqual(topAlternatives(steps[1].search).map((action) => action.id), ['b', 'a']);
  // Rows that say the same but for their zone read as one sentence with a blank; two are not worth one.
  const names = { land_korea: 'Korea', land_rehe: 'Rehe', sea_p14: 'sea zone P14', land_tokyo: 'Tokyo' };
  const said = (text, to, tone = 'go', secondary = false) => ({ text, to, tone, secondary });
  const rows = [said('Land in Korea', 'land_korea'), said('Land in Rehe', 'land_rehe'), said('Land in sea zone P14', 'sea_p14'),
    said('Fly to Korea without landing', 'land_korea', 'air', true), said('Fly to Rehe without landing', 'land_rehe', 'air', true),
    said('Start a fleet order', null, 'plain')];
  assert.deepEqual(sentenceGroups(rows, (id) => names[id]).map((group) => [group.template, group.tone, group.rows.length]),
    [['Land in …', 'go', 3], [null, 'air', 1], [null, 'air', 1], [null, 'plain', 1]]);
  assert.deepEqual([targetTone([rows[0], rows[3]]), targetTone([rows[3]]), targetTone([said('Attack Rehe', 'land_rehe', 'attack')])],
    ['go', 'air', 'attack'], 'a zone is coloured by what a click there does');
}

// Attacks: every group that can go to a zone is in one order. Groups that read alike, as Infantry of
// one zone with different marks, are sent one after the other; aircraft that can only support are in
// the order and in no row of their own.
{
  const first = decision();
  const support = attack('ftr-h', ['ftr'], 'fighter', 'land_china_hopeh', { group: 'air', text: 'Support the battle in hopeh', later: true });
  const alike = attack('mi3-s', ['mi3'], 'mountain_infantry', 'land_china_szechwan',
    { order: { nation: 'ccp', zone: 'land_china_szechwan', group: 'others' } });
  first.actions.splice(6, 0, support, alike);
  const menu = buildMenu(first);
  assert.deepEqual(menu.attacks.map((one) => [one.nation, one.zone, one.open, one.groups.map((group) => group.id)]),
    [['ccp', 'land_china_szechwan', false, ['cav-s', 'mi-s', 'mi3-s']], ['ccp', 'land_china_hopeh', false, ['mi-h', 'ftr-h']]]);
  assert.ok(!menu.subjects.some((subject) => subject.label === 'Fighter'));
  assert.deepEqual(reachableIds(menu).sort(), first.actions.map((action) => action.id).sort());
  assert.deepEqual([...attackTargets(menu).keys()].sort(), ['land_china_hopeh', 'land_china_szechwan']);
  assert.equal(attacksOn(menu, 'land_china_hopeh').length, 1);
  const infantry = menu.subjects.find((subject) => subject.label === 'Mountain Infantry');
  assert.deepEqual([infantry.units.size, infantry.rows.map((row) => unitCount(row))], [3, [2, 3]]);
  const [one] = infantry.rows[1].variants[0].actions;
  assert.deepEqual([1, 2, 3].map((count) => unitsToSend(menu, one, count)),
    [{ mountain_infantrys: 1 }, { mountain_infantrys: 2 }, { mountain_infantrys: 2, others: 1 }]);
  // A journal tells an attack in one entry, with everyone it sends.
  const step = (kind, sent, summary = '') => ({ by: 'network', summary, sent, action: { action: { kind } } });
  const steps = [step('attack_zone', undefined, 'Japan · Attack Beiping'), step('attack_send', '3 Infantry from Rehe'),
    step('attack_send', ''), step('attack_send', 'a Fighter from Tokyo'), step('end_phase', undefined, 'Japan · End Combat Movement')];
  assert.deepEqual(joinAttacks(steps.map((entry, index) => ({ step: entry, number: index + 1 })))
    .map((entry) => [entry.step.summary, entry.number, entry.sent && listed(entry.sent)]),
  [['Japan · Attack Beiping', 4, '3 Infantry from Rehe and a Fighter from Tokyo'], ['Japan · End Combat Movement', 5, null]]);
  assert.deepEqual([listed([]), listed(['a']), listed(['a', 'b', 'c'])], ['', 'a', 'a, b and c']);
}

// Units that each act by an action of their own, here two Infantry that board one transport: one row, and
// "the same again" finds the next unit.
const boarding = () => ({ ...decision(), actions: ['mi1', 'mi2'].map((unit) => move(`${unit}-b`, unit, 'mountain_infantry', 'sea_p32',
  { kind: 'naval_load', text: 'Board the Naval Transport in sea zone P32', tone: 'go' })) });
{
  const first = boarding();
  const [infantry] = buildMenu(first).subjects;
  assert.deepEqual(infantry.rows.map((row) => [rowLabel(row), unitCount(row), row.actions.length]),
    [['Board the Naval Transport in sea zone P32', 2, 2]]);
  assert.equal(sameAgain({ actions: first.actions.slice(1) }, first.actions[0]).id, 'mi2-b', 'the same again finds the next unit of the stack');
  assert.equal(sameAgain({ actions: [] }, first.actions[0]), null);
}

// Production: a unit is bought for no place, and the server names the zones
// whose factory can take it; Militia needs none; a facility is bought for its zone.
const purchase = (id, text, sites, note, bought) => ({ id, kind: 'economy_purchase', nation: 'ccp', group: 'buy_land',
  subject: null, subject_label: null, unit: null, item: null, from: null, to: null, text, detail: '', note,
  repeat: false, zones: sites, sites, route: [], units: [], role: null, confirm: null, label: text, tone: 'money',
  purchase: bought });
const production = () => {
  const base = decision();
  return { ...base, kind: 'production', title: 'Production', prompt: 'Buy units and facilities.',
    production: { land_china_shensi: 'Minor Factory (up to 1 unit this turn)' },
    income: { total: 5, parts: '5 from the 3 zones the CCP holds' },
    queue: { spent: 4, capacity: 'This turn your factories place up to 9 units and your shipyards up to 20 ships.',
      now: [{ text: 'Upgrade: Militia to Infantry', count: 2, cost: '2 IPP', after: 'placed in this turn’s Place Units' }],
      earlier: [{ text: 'Fleet Carrier', count: 1, cost: '5 IPP paid so far', after: '10 IPP still to pay, in 2 payments' }] },
    groups: [['buy_land', 'Buy land units'], ...GROUPS],
    actions: [purchase('buy-infantry', 'Buy: Infantry · 3 IPP', ['land_china_shensi'], 'attack 2, defence 4, movement 1',
      { name: 'Infantry', payments: [3], stats: { attack: 2, defence: 4, movement: 1 } }),
      purchase('buy-militia', 'Buy: Militia · 2 IPP', [], 'defence 2', { name: 'Militia', payments: [2], stats: { defence: 2 } }),
      ...base.actions.filter((action) => action.group === 'buy_facility'),
      { ...base.actions[1], id: 'buy-fort', subject: 'buy|fortification|printed', subject_label: 'Buy: Fortification · 5 IPP',
        detail: '', zones: ['land_china_shensi'], label: 'Buy: Fortification · 5 IPP: in Shensi' },
      { ...base.actions.at(-1), text: 'End Production', label: 'End Production', confirm: 'End Production?' }] };
};
{
  const menu = buildMenu(production());
  assert.deepEqual(reachableIds(menu).sort(), ['buy-a', 'buy-b', 'buy-fort', 'buy-infantry', 'buy-militia', 'end']);
  assert.deepEqual([...buildZones(menu)], ['land_china_shensi']);
  const here = zoneEntries(menu, 'land_china_shensi');
  assert.deepEqual(here.builds.map((row) => row.text), ['Buy: Infantry · 3 IPP']);
  assert.deepEqual(here.rows.map((row) => row.text), ['in Shensi', 'in Shensi'], 'the facilities bought for the zone');
  assert.deepEqual(leftOut(menu, 'land_china_shensi').map((row) => row.text), ['Buy: Militia · 2 IPP']);
  assert.deepEqual(zoneEntries(menu, 'land_china_szechwan').builds, []);
  assert.equal(leftOut(menu, 'land_china_szechwan').length, 2);
  assert.deepEqual([...looseTargets(menu).keys()], [], 'where a facility could be bought is not marked');
  // Place Units: a finished unit stands nowhere yet, and the zones that can take it are marked.
  const placing = { ...production(), kind: 'place_units', groups: [['place', 'Place units and facilities']],
    actions: ['land_china_shensi', 'land_china_szechwan'].map((zone) => ({ ...purchase(`place-${zone}`, `in ${zone.slice(11)}`, [], ''),
      kind: 'economy_place', group: 'place', subject: 'place|infantry|ccp', subject_label: 'Place: Infantry',
      item: 'project-1', to: zone, zones: [zone] })) };
  assert.deepEqual([...looseTargets(buildMenu(placing)).keys()], ['land_china_shensi', 'land_china_szechwan']);
}

// Noncombat Movement: an aircraft can land in a zone, or fly there without
// landing, which leaves it in the air and keeps the phase from ending. A click
// on the zone means the landing; the list keeps both.
const flying = () => {
  const base = decision();
  const flight = (id, kind, text, secondary, to = 'land_china_szechwan') => ({ ...move(id, 'ftr', 'cavalry', to), kind,
    group: 'air', subject: 'unit|land_china_shensi|ccp|fighter', subject_label: 'Fighter', text, secondary,
    label: `Fighter, Shensi: ${text}` });
  return { ...base, kind: 'non_combat_movement', title: 'Noncombat Movement', groups: [['air', 'Aircraft']],
    blocked: 'Noncombat Movement cannot end while an aircraft is in the air: Fighter over Shensi. Land it first.',
    actions: [flight('ftr-land', 'air_land_noncombat', 'Land in szechwan', false),
      flight('ftr-fly', 'air_fly', 'Fly to szechwan without landing', true),
      flight('ftr-fly-h', 'air_fly', 'Fly to hopeh without landing', true, 'land_china_hopeh')] };
};
{
  const menu = buildMenu(flying());
  const [fighter] = menu.subjects;
  const there = targetsOf(fighter).get('land_china_szechwan');
  assert.deepEqual(there.map((row) => [row.text, row.secondary]),
    [['Land in szechwan', false], ['Fly to szechwan without landing', true]]);
  assert.equal(rowFor(there).text, 'Land in szechwan', 'a click on the zone is the landing');
  assert.equal(rowFor([there[1]]), null, 'a flight that stays in the air is chosen in the list, not by a click on the map');
  assert.equal(rowFor([there[0], { ...there[0], text: 'Land on the carrier' }]), null, 'two real ways: the person chooses');
  assert.equal(rowFor([]), null);
  assert.deepEqual([lesserOnly(there), lesserOnly(targetsOf(fighter).get('land_china_hopeh')), lesserOnly([])],
    [false, true, false]);
}

for (const path of process.argv.slice(2)) {
  const decisions = JSON.parse(fs.readFileSync(path, 'utf8'));
  let actions = 0;
  for (const real of decisions) {
    const menu = buildMenu(real);
    assert.deepEqual(reachableIds(menu).sort(), real.actions.map((action) => action.id).sort());
    for (const row of menu.rows) {
      assert.ok(row.text && row.variants.length && firstAction(row));
      const { actions: ways } = row.variants[0];
      assert.ok(unitCount(row) <= ways.reduce((sum, action) => sum + (action.count || 1), 0));
    }
    // Every attack has a unit that can start it, and its groups, each named once, hold as many units as can go.
    for (const attack of menu.attacks) {
      assert.ok(attack.open || attack.groups.some((group) => !group.later), attack.zone);
      assert.equal(new Set(attack.groups.map((group) => group.order.group)).size, attack.groups.length);
      for (const group of attack.groups) assert.ok(group.count > 0 && group.members.length >= group.count, group.id);
    }
    for (const subject of menu.subjects) assert.ok(subject.label && subject.rows.length);
    // A zone that can build a unit lists that unit, and names its factory or shipyard.
    for (const zone of buildZones(menu)) {
      assert.ok(zoneEntries(menu, zone).builds.length, zone);
      assert.ok(real.production[zone], `${zone} has no factory or shipyard named`);
    }
    actions += real.actions.length;
  }
  console.log(`${path}: ${decisions.length} real decisions, ${actions} legal actions, each reachable once`);
}

// The page. A minimal DOM, the real scripts, and a server that answers from a script.
class FakeElement {
  constructor(tag = '') {
    this.tag = tag; this.childNodes = []; this.listeners = {}; this.attributes = {};
    this.value = ''; this.checked = false; this.disabled = false; this.hidden = false; this.className = '';
    this.style = { setProperty() {} };
  }
  append(...nodes) { this.childNodes.push(...nodes); }
  replaceChildren(...nodes) { this.childNodes = [...nodes]; }
  addEventListener(name, listener) { this.listeners[name] = listener; }
  setAttribute(name, value) { this.attributes[name] = String(value); }
  getAttribute(name) { return this.attributes[name] ?? null; }
  getBoundingClientRect() { return { left: 0, top: 0, width: 1100, height: 888 }; }
  setPointerCapture() {}
  get firstChild() { return this.childNodes[0]; }
}
const elements = new Map();
const $ = (id) => {
  if (!elements.has(id)) elements.set(id, new FakeElement());
  return elements.get(id);
};
$('map').append($('board-art'), $('map-overlays'), $('play-overlays'));
const requests = [];
const answers = [];
const confirmations = [];
let confirmAnswer = true;
const timers = [];
const context = vm.createContext({
  ...model, ...layout, ...playModel, console, URL, Blob, CAMPAIGN_PLAY_TEST: true,
  history: { replaceState() {} },
  document: { getElementById: $, createElement: (tag) => new FakeElement(tag), createElementNS: (_, tag) => new FakeElement(tag),
    createTextNode: (text) => ({ textContent: text }), addEventListener() {}, body: { dataset: { play: 'true' } } },
  window: { location: { href: 'http://127.0.0.1:8770/' },
    setTimeout(callback) { timers.push(callback); return timers.length; }, clearTimeout() {},
    confirm(text) { confirmations.push(text); return confirmAnswer; } },
  fetch: async (url, options) => {
    requests.push({ url, body: options?.body ? JSON.parse(options.body) : null });
    assert.ok(answers.length, `Unexpected request: ${url}`);
    const data = answers.shift();
    return { ok: !data.error, status: data.error ? 400 : 200, json: async () => data };
  },
});
const strip = (source) => source.replace(/^import\s+\{[^}]+\}\s+from '\.\/[\w-]+\.js';\s*/gm, '');
const app = strip(fs.readFileSync(new URL('../web/campaign_viewer/app.js', import.meta.url), 'utf8'))
  .replace(/if \(globalThis\.CAMPAIGN_REPLAY\)[\s\S]*$/, '');
const page = strip(fs.readFileSync(new URL('../web/campaign_viewer/play.js', import.meta.url), 'utf8'));
vm.runInContext(`${app}\n${page}\nglobalThis.testApi = { UI, seek };`, context);
const { UI, seek } = context.testApi;
const { PLAY, adopt, zoneChosen, playAction, skipToPresent } = context.CAMPAIGN_PLAY;
const settle = () => new Promise((resolve) => { setTimeout(resolve, 0); });
const descendants = (node) => (node.childNodes || []).flatMap((child) => [child, ...descendants(child)]);
const textOf = (node) => [node.textContent || '', ...(node.childNodes || []).map(textOf)].join(' ');
const withClass = (node, name) => descendants(node).filter((item) => String(item.className || '').split(/\s+/).includes(name));
const mapNode = (id) => descendants($('map-overlays')).find((node) => node.getAttribute?.('data-location') === id);
const marks = (id) => mapNode(id).getAttribute('class').split(/\s+/).filter((name) => name.startsWith('play-')).sort();

const scenario = JSON.parse(fs.readFileSync(
  new URL('../game_content/scenarios/japan_china_1936/map.json', import.meta.url), 'utf8'));
const unit = (id, type, zone) => [id, { id, type, owner: 'ccp', zone }];
const initial = { clock: { round_index: 0, phase: 'combat_movement', nation_index: 0 }, current_nation: 'ccp',
  decision_player: 'comintern', decision_kind: 'combat_movement', terminal: false,
  units: Object.fromEntries([unit('mi1', 'mountain_infantry', 'land_china_shensi'),
    unit('mi2', 'mountain_infantry', 'land_china_shensi'), unit('cav', 'cavalry', 'land_china_shensi')]),
  territories: { land_china_shensi: { possessor: 'ccp' }, land_china_szechwan: { possessor: 'kmt' } },
  nations: { ccp: { alliance: 'comintern', player: 'comintern', treasury: 2, at_war_with: ['kmt'] },
    kmt: { alliance: 'allies', player: 'allies', treasury: 6, at_war_with: ['ccp'] } },
  wealth: { axis: { wealth: 51.5 }, allies: { wealth: 14.2 }, comintern: { wealth: 8.2 } }, politics: {} };
const game = { id: 'test-game', seed: '7', human: 'comintern', folder: '/games/test-game', simulations: 150,
  model: { generation: 264, label: 'test export', path: '/models/generation-000264.pt' } };
const answer = (extra) => ({ game, version: 1, total: 0, since: 0, truncated: false, status: 'human', thinking: null,
  error: null, result: null, settings: { auto_pass: false, auto_forced: true }, undo: false, steps: [], ...extra });
const header = { schema: 'campaign-replay-v1', metadata: { title: 'You as the Comintern', seed: '7' }, map: scenario,
  factions: { ccp: { name: 'CCP', player: 'comintern' }, kmt: { name: 'KMT', player: 'allies' } }, initial };

// A game opens at the person's decision: the list, the end of the phase, and the board's marks.
adopt(answer({ replay: header, decision: decision() }));
assert.equal(UI.replay.steps.length, 0);
assert.equal($('game').hidden, false);
assert.equal($('decision-tag').textContent, 'YOUR MOVE');
assert.match($('decision-caption').textContent, /CCP · Combat Movement · 7 choices/);
assert.match($('turn-phase').textContent, /CCP’s turn · Combat Movement/);
assert.match($('decision-owner').textContent, /You, the Comintern/);
assert.match($('scores-now').textContent, /Axis \+29\.1 · Allies −45\.5 · Comintern \(you\) −57\.5/);
let panel = textOf($('decision-body'));
for (const words of ['Move the units that will attack.', 'Attacks on land zones', 'Attack …', 'war', 'Fight the battle in Szechwan',
  'Buy: Airbase · 3 IPP', 'Mountain Infantry', '×2', 'Attack hopeh', 'STARTS A WAR', 'all 2', 'Cavalry']) assert.ok(panel.includes(words), words);
assert.equal($('end-phase').hidden, false);
assert.equal($('end-phase').textContent, 'End Combat Movement ▸');
assert.equal($('undo').disabled, true);
assert.deepEqual(marks('land_china_shensi'), ['play-source']);
assert.deepEqual(marks('land_china_szechwan'), ['play-attack', 'play-target'], 'the battle to fight is marked, as an attack');
assert.deepEqual(marks('land_china_hopeh'), ['play-attack', 'play-target'], 'and so is a zone that can be attacked');
// Every row is coloured by what it does, and the key names the colours this decision uses.
assert.ok(withClass($('decision-body'), 'tone-attack').some((node) => textOf(node).includes('Fight the battle in Szechwan')));
for (const words of ['your units that can act', 'attack: a battle or a war', 'costs IPP']) assert.ok(panel.includes(words), words);

// Choosing the zone lists its stacks; choosing a stack marks where it can go; choosing a marked zone is the move.
zoneChosen('land_china_shensi');
assert.equal(PLAY.zone, 'land_china_shensi');
assert.equal(PLAY.armed, null, 'two stacks stand there: the person chooses one');
const head = withClass($('decision-body'), 'subject-head').find((node) => textOf(node).includes('Mountain Infantry'));
head.listeners.click();
assert.match(PLAY.armed, /mountain_infantry/);
assert.deepEqual(marks('land_china_hopeh'), ['play-attack', 'play-target']);
assert.deepEqual(marks('land_china_szechwan'), ['play-attack', 'play-target']);
assert.deepEqual(marks('land_china_shensi'), ['play-from', 'play-source', 'play-zone']);
const own = { kind: 'action', actor: 'comintern', nation: 'ccp', by: 'human', clock: initial.clock, search: null };
/** The events of an attack on Szechwan: the zone, then each group with how many of it go. */
const attackOn = (index, groups) => [{ ...own, index, summary: 'The CCP · Attack Szechwan', changes: {},
  action: { id: 'zone', kind: 'play', action: { kind: 'attack_zone', nation: 'ccp', parameters: { zone: 'land_china_szechwan' } } } },
...groups.map(([group, sent, ...units], place) => ({ ...own, index: index + 1 + place, group, sent, summary: `The CCP · ${group}`,
  action: { id: `send-${group}`, kind: 'play', action: { kind: 'attack_send', nation: 'ccp',
    parameters: { zone: 'land_china_szechwan', count: units.length } } },
  changes: { units: { upsert: Object.fromEntries(units.map((id) => [id, { id, type: 'mountain_infantry', owner: 'ccp', zone: 'land_china_szechwan' }])), remove: [] } } }))];
const moved = attackOn(0, [['cavalrys', ''], ['mountain_infantrys', 'a Mountain Infantry from Shensi', 'mi1']]);
/** What is left once a Mountain Infantry has gone to Szechwan: units left at home may still join the attack. */
const second = decision();
second.number = 3;
second.actions = second.actions.filter((action) => action.id !== 'mi-h' && !action.order).concat(
  attack('mi-h', ['mi2'], 'mountain_infantry', 'land_china_hopeh', { confirm: war, war: ['warlord_beiping_hopeh'] }),
  attack('mi-s', ['mi2'], 'mountain_infantry', 'land_china_szechwan', { joins: true }),
  attack('cav-s', ['cav'], 'cavalry', 'land_china_szechwan', { joins: true }));
answers.push(answer({ version: 2, total: 3, steps: moved, decision: second, undo: true, window: 0, history: 0 }));
zoneChosen('land_china_szechwan');
await settle();
assert.deepEqual(requests.at(-1), { url: '/api/play/attack', body: { nation: 'ccp', zone: 'land_china_szechwan',
  send: { mountain_infantrys: 1 }, position: 0, since: 0, history: null, game: 'test-game' } });
assert.equal(UI.replay.steps.length, 3);
assert.equal(UI.position, 3, 'the board shows the move');
assert.equal(UI.state.units.mi1.zone, 'land_china_szechwan');
assert.equal($('undo').disabled, false);
assert.match(PLAY.armed, /mountain_infantry/, 'the stack stays chosen for its next unit');

// An attack that starts a war asks first, and is not played when the person says no.
confirmAnswer = false;
zoneChosen('land_china_hopeh');
await settle();
assert.equal(confirmations.at(-1), war);
assert.equal(requests.length, 1, 'nothing was sent');
confirmAnswer = true;

// A stack of several units has one switch: with "all 2" chosen, a click on an attack sends both in one
// order, and a click on what each unit does by itself plays it for each that can, one request after another.
{
  const chooseAll = () => {
    zoneChosen('land_china_shensi');
    if (!PLAY.armed) withClass($('decision-body'), 'subject-head').find((node) => textOf(node).includes('Mountain Infantry')).listeners.click();
    const box = withClass($('decision-body'), 'subject').find((node) => String(node.className).includes('armed'));
    withClass(box, 'count-option').find((node) => node.textContent === 'all 2').listeners.click();
    assert.ok(PLAY.many.has(PLAY.armed));
    return withClass(box, 'subject-list')[0];
  };
  const row = (list, words) => list.childNodes.find((node) => node.className === 'choice' && textOf(node).includes(words));
  adopt(answer({ replay: header, decision: decision() }));
  const simple = row(chooseAll(), 'Attack szechwan');
  assert.ok(simple && !withClass(simple, 'choice-all').length, 'the stack’s switch stands for the row’s own button');
  answers.push(answer({ version: 2, total: 3, steps: moved, decision: { ...decision(), number: 3 } }));
  simple.childNodes[0].listeners.click();
  await settle();
  assert.deepEqual([requests.at(-1).url, requests.at(-1).body.send], ['/api/play/attack', { mountain_infantrys: 2 }]);

  adopt(answer({ replay: header, decision: boarding() }));
  const board = row(chooseAll(), 'Board the Naval Transport');
  const sent = requests.length;
  const boarded = (index, id) => ({ ...own, index, summary: 'The CCP · Mountain Infantry, Shensi: Board the Naval Transport in sea zone P32',
    action: { id, kind: 'play', action: { kind: 'naval_load', nation: 'ccp', parameters: {} } }, changes: {} });
  answers.push(answer({ version: 2, total: 1, steps: [boarded(0, 'mi1-b')], decision: { ...boarding(), number: 1, actions: boarding().actions.slice(1) } }),
    answer({ version: 3, total: 2, since: 1, steps: [boarded(1, 'mi2-b')], decision: { ...decision(), number: 2 } }));
  board.childNodes[0].listeners.click();
  for (let turn = 0; turn < 6; turn += 1) await settle();
  assert.deepEqual(requests.slice(sent).map((request) => [request.url, request.body.action, request.body.position]),
    [['/api/play/act', 'mi1-b', 0], ['/api/play/act', 'mi2-b', 1]]);
  assert.equal(UI.replay.steps.length, 2);
  // The panel keeps count of what the person has done in the phase: the same move twice is told once.
  panel = textOf($('decision-body'));
  assert.ok(panel.includes('What you have done this turn · 2 moves'), 'the moves of the turn are counted');
  assert.ok(panel.includes('Last: Mountain Infantry, Shensi: Board the Naval Transport in sea zone P32 ×2'), 'once, without the nation');
  PLAY.many.clear();
}

// A zone that can be attacked, chosen with no stack armed, opens the attack as one order: a number to
// set for each stack, and one button.
{
  const choices = decision();
  choices.actions.splice(6, 0, attack('ftr-h', ['ftr1', 'ftr2'], 'fighter', 'land_china_hopeh',
    { group: 'air', text: 'Support the battle in hopeh', later: true }));
  adopt(answer({ replay: header, decision: choices, history: 0 }));
  zoneChosen('land_china_hopeh');
  assert.equal(PLAY.zone, 'land_china_hopeh');
  const form = () => withClass($('decision-body'), 'attack-form')[0];
  const line = (words) => withClass(form(), 'attack-line').find((node) => textOf(node).includes(words));
  const press = (node, words) => descendants(node).find((item) => item.tag === 'button' && item.textContent === words).listeners.click();
  for (const words of ['Attack Hopeh', 'STARTS A WAR', 'Land units', 'Mountain Infantry', '0 of 2', 'Aircraft', 'Fighter',
    'They go only in support: a land unit has to go too.', 'Set how many go']) assert.ok(textOf(form()).includes(words), words);
  const send = () => withClass(form(), 'attack-send')[0];
  assert.equal(send().disabled, true, 'an attack sends at least one unit');
  press(line('Mountain Infantry'), '+');
  press(line('Fighter'), 'all');
  assert.ok(textOf(line('Mountain Infantry')).includes('1 of 2') && textOf(line('Fighter')).includes('2 of 2'));
  assert.equal(send().textContent, 'Attack with 3 units');
  // The numbers stay while the person looks at something else.
  zoneChosen('land_china_shensi');
  zoneChosen('land_china_hopeh');
  if (!form()) { PLAY.armed = null; PLAY.zone = null; zoneChosen('land_china_hopeh'); }
  assert.equal(send().textContent, 'Attack with 3 units');
  const count = requests.length;
  confirmAnswer = false;
  send().listeners.click();
  await settle();
  assert.deepEqual([confirmations.at(-1), requests.length], [war, count], 'a war is asked about first');
  confirmAnswer = true;
  // The server says when other moves would be undone; the person's yes is sent with the same order.
  answers.push({ plan: { taken: ['Attack Hopeh with a Cavalry from Shensi'], dependent: ['Fighter, Shensi: Patrol over sea zone P32'],
    unplayed: [], kept: 0 } }, answer({ version: 2, total: 3, steps: moved, decision: second, history: 1 }));
  send().listeners.click();
  for (let turn = 0; turn < 6; turn += 1) await settle();
  assert.equal(confirmations.at(-1), 'With these units in the attack on Hopeh, other moves of yours no longer fit:\n• Fighter, Shensi: Patrol over sea zone P32');
  assert.deepEqual(requests.slice(count).map(({ url, body }) => [url, body.zone, body.send, body.sure, body.history]),
    [['/api/play/attack', 'land_china_hopeh', { mountain_infantrys: 1, fighters: 2 }, undefined, 0],
      ['/api/play/attack', 'land_china_hopeh', { mountain_infantrys: 1, fighters: 2 }, true, 0]]);
  assert.deepEqual([PLAY.zone, PLAY.history], [null, 1], 'with the attack ordered, the whole list is shown again');

  // An attack that something interrupted is the whole decision, with the numbers still wanted.
  const rest = { ...decision(), number: 3, attack: 'land_china_szechwan', title: 'Attack on Szechwan', prompt: 'The attack on Szechwan goes on.',
    held: [], blocked: 'Combat Movement goes on once the attack on Szechwan is ordered.',
    actions: [attack('mi-s', ['mi1', 'mi2'], 'mountain_infantry', 'land_china_szechwan', { wanted: 2 })] };
  adopt(answer({ version: 3, total: 3, since: 3, decision: rest, history: 1 }));
  assert.equal(PLAY.zone, 'land_china_szechwan');
  assert.equal(send().textContent, 'Send 2 units more');
  press(line('Mountain Infantry'), 'none');
  assert.deepEqual([send().textContent, send().disabled], ['Send no more', false]);
  assert.equal(withClass($('decision-body'), 'subject').length, 0);
  zoneChosen('land_china_shensi');
  assert.equal(PLAY.zone, 'land_china_szechwan', 'nothing else can be chosen until it is ordered');
}

// In a movement phase the person's units that cannot act are named with why, under the heading of their
// kind and after the stacks that can act. A zone where only such units stand opens to say why; the whole
// list leaves them out unless words are typed. A heading's note says what to know before choosing under it.
{
  const holding = { ...decision(), group_notes: { land: 'Read this before moving a land unit.' },
    held: [{ key: 'held|land_china_shensi|ccp|militia', label: 'Militia', from: 'land_china_shensi', units: ['mil'],
      group: 'land', why: 'can neither attack from here nor board a transport',
      text: 'It can neither attack from here nor board a transport.' },
    { key: 'held|land_china_suiyuan|ccp|infantry', label: 'Infantry', from: 'land_china_suiyuan', units: ['inf1', 'inf2'],
      group: 'land', why: 'has used all its movement this turn', text: 'Each has used all its movement this turn.' },
    { key: 'held|land_china_suiyuan|ccp|militia', label: 'Militia', from: 'land_china_suiyuan', units: ['mil2'],
      group: 'land', why: 'can neither attack from here nor board a transport',
      text: 'It can neither attack from here nor board a transport.' }] };
  const menu = buildMenu(holding);
  assert.deepEqual(menu.held.map((entry) => [entry.label, entry.units.size]), [['Militia', 1], ['Infantry', 2], ['Militia', 1]]);
  assert.deepEqual(menu.groups[2].entries.map((entry) => entry.type), ['subject', 'subject', 'held', 'held', 'held']);
  assert.deepEqual(reachableIds(menu).sort(), holding.actions.map((action) => action.id).sort(), 'they are no actions');
  const suiyuan = zoneEntries(menu, 'land_china_suiyuan');
  assert.ok(zoneHasEntries(suiyuan) && suiyuan.held.length === 2 && !suiyuan.subjects.length);
  assert.ok(matches(menu.held[1], 'movement') && !matches(menu.held[1], 'szechwan'));
  adopt(answer({ replay: header, decision: holding }));
  assert.ok(textOf(withClass($('decision-body'), 'tone-key')[0]).includes('your units that cannot act now'), 'the key names their grey');
  const folded = withClass($('decision-body'), 'held-all');
  assert.equal(folded.length, 1, 'the whole list ends with them, folded');
  assert.ok(!folded[0].open && textOf(folded[0]).includes('Your units that cannot act now · 4 units'));
  assert.equal(withClass($('decision-body'), 'held').length, 2, 'and has them nowhere else');
  // There, one type held for the same reason in several zones is one entry that names the zones.
  const militia = textOf(withClass(folded[0], 'held')[0]).replace(/\s+/g, ' ');
  for (const words of ['Militia', '×2', 'Shensi, Suiyuan', 'Each can neither attack from here nor board a transport.']) {
    assert.ok(militia.includes(words), words);
  }
  zoneChosen('land_china_suiyuan');
  assert.equal(PLAY.zone, 'land_china_suiyuan', 'a zone where units cannot act opens');
  let list = textOf(PLAY.choices);
  for (const words of ['Infantry', '×2', 'cannot act now', 'Each has used all its movement this turn.']) assert.ok(list.includes(words), words);
  assert.ok(!list.includes('Read this before'), 'a heading with nothing to choose under it has no note');
  zoneChosen('land_china_shensi');
  list = textOf(PLAY.choices);
  assert.ok(list.indexOf('Read this before moving a land unit.') < list.indexOf('Cavalry'));
  assert.ok(list.indexOf('Mountain Infantry') < list.indexOf('It can neither attack'), 'after the stacks that can act');
  assert.equal(withClass($('decision-body'), 'held').length, 1);
}

// An attack is one line of the turn's moves, with everyone it sends. A line made since the last roll of the
// dice or move of the network has a button that takes it back: it asks the server what goes with it, says
// so, and on the person's word takes it back. The answer then begins with the first event that changed.
const third = decision();
third.number = 4;
third.actions = third.actions.filter((action) => !action.order).concat(
  attack('mi-s', ['mi2'], 'mountain_infantry', 'land_china_szechwan', { joins: true }));
const bought = { ...own, index: 0, summary: 'The CCP · Buy: Militia · 2 IPP', action: { id: 'buy-militia', kind: 'play',
  action: { kind: 'economy_purchase', nation: 'ccp', parameters: {} } }, changes: {} };
const attacked = attackOn(1, [['cavalrys', 'a Cavalry from Shensi', 'cav'], ['mountain_infantrys', 'a Mountain Infantry from Shensi', 'mi1']]);
{
  adopt(answer({ version: 3, total: 4, replay: header, steps: [bought, ...attacked], decision: third, window: 4, history: 0 }));
  panel = textOf($('decision-body'));
  for (const words of ['What you have done this turn · 2 moves',
    'Last: Attack Szechwan with a Cavalry from Shensi and a Mountain Infantry from Shensi',
    'Send more units to the attack on …']) assert.ok(panel.includes(words), words);
  assert.equal(withClass($('decision-body'), 'take-back').length, 0, 'not for a line with a move before the window');
  adopt(answer({ version: 3, total: 4, since: 4, decision: third, window: 1, history: 0 }));
  const button = (words) => withClass($('decision-body'), 'take-back').find((node) => node.textContent === words);
  assert.ok(button('take back') && button('change'));
  zoneChosen('land_china_szechwan');
  assert.ok(textOf(withClass($('decision-body'), 'attack-form')[0]).includes('Going already: a Cavalry from Shensi and a Mountain Infantry from Shensi.'));
  let sent = requests.length;
  answers.push({ plan: { taken: ['Attack Szechwan with a Cavalry from Shensi and a Mountain Infantry from Shensi'],
    dependent: ['Fighter, Shensi: Support the attack on Szechwan'], unplayed: [], kept: 1 } },
  answer({ version: 4, total: 1, since: 1, truncated: true, decision: { ...decision(), number: 1 }, window: 1, history: 1 }));
  button('take back').listeners.click();
  for (let turn = 0; turn < 8; turn += 1) await settle();
  assert.deepEqual(requests.slice(sent).map((request) => [request.url, request.body.moves, request.body.check, request.body.history]),
    [['/api/play/take-back', [1, 2, 3], true, undefined], ['/api/play/take-back', [1, 2, 3], undefined, 0]]);
  assert.equal(confirmations.at(-1), ['Take back:', '• Attack Szechwan with a Cavalry from Shensi and a Mountain Infantry from Shensi', '',
    'These later moves no longer fit without it, and are taken back too:', '• Fighter, Shensi: Support the attack on Szechwan', '',
    'Your other move after it stays as you made it.'].join('\n'));
  assert.deepEqual([UI.replay.steps.length, PLAY.history], [1, 1]);
  assert.equal(UI.state.units.mi1.zone, 'land_china_shensi');

  // Changing an attack takes it back and opens its order with the same numbers; nothing is asked where no other move is lost.
  adopt(answer({ version: 5, total: 4, since: 1, steps: attacked, decision: third, window: 1, history: 1 }));
  sent = requests.length;
  const asked = confirmations.length;
  answers.push({ plan: { taken: ['Attack Szechwan'], dependent: [], unplayed: [], kept: 0 } },
    answer({ version: 6, total: 1, since: 1, truncated: true, decision: { ...decision(), number: 1 }, window: 1, history: 2 }));
  button('change').listeners.click();
  for (let turn = 0; turn < 8; turn += 1) await settle();
  assert.deepEqual([requests.length - sent, confirmations.length - asked, PLAY.zone], [2, 0, 'land_china_szechwan']);
  const form = textOf(withClass($('decision-body'), 'attack-form')[0]);
  assert.ok(form.includes('1 of 1') && form.includes('1 of 2') && form.includes('Attack with 2 units'), form);

  // Moves written anew in the middle of the game: the page keeps what it has before them.
  adopt(answer({ version: 7, total: 4, since: 1, truncated: true, steps: attacked, decision: third, window: 1, history: 3 }));
  assert.deepEqual([UI.replay.steps.length, UI.position, PLAY.history], [4, 4, 3]);
  // A server started again counts the histories from none: the game is read again whole.
  answers.push(answer({ version: 1, total: 2, replay: header, steps: moved.slice(0, 2), decision: { ...third, number: 2 }, window: 0, history: 0 }));
  adopt(answer({ version: 1, total: 4, since: 4, decision: third, window: 1, history: 0 }));
  await settle();
  assert.deepEqual([requests.at(-1).url, UI.replay.steps.length, PLAY.history], ['/api/play/state?since=0', 2, 0]);
}

// Ending the phase asks first.
const fourth = { ...third, number: 3, kind: 'combat', title: 'Combat', actions: third.actions.slice(0, 1) };
answers.push(answer({ version: 4, total: 3, since: 2, steps: [{ ...own, index: 2, summary: 'The CCP · End Combat Movement', action: { id: 'end', kind: 'play' }, changes: {} }], decision: fourth, history: 0 }));
$('end-phase').listeners.click();
await settle();
await settle();
assert.match(confirmations.at(-1), /^End Combat Movement\?/);
assert.equal(requests.at(-1).body.action, 'end');
assert.equal($('end-phase').hidden, true, 'no end of the phase is offered while a battle waits');
assert.equal(PLAY.armed, null, 'another kind of decision starts with nothing chosen');

// While the network chooses, the person is told so; its events arrive by asking again.
const searched = { index: 3, kind: 'action', actor: 'allies', nation: 'kmt', by: 'network', summary: 'The KMT · End Production',
  action: { id: 'kmt-end', kind: 'play' }, clock: initial.clock, changes: {},
  search: { values: [24, -46, -76], simulations: 150, depth_cap: 100000, legal_actions: 5,
    actions: [{ id: 'kmt-end', label: 'End Production', visits: 90, prior: 0.6, policy: 0.6 },
      { id: 'kmt-buy', label: 'Buy: Infantry · 3 IPP', visits: 60, prior: 0.4, policy: 0.4 }] } };
answers.push(answer({ version: 6, total: 4, since: 3, steps: [searched], decision: { ...fourth, number: 4 } }));
adopt(answer({ version: 5, total: 3, since: 3, status: 'network', decision: null,
  thinking: { player: 'allies', kind: 'production', nation: 'kmt', actions: 5 } }));
assert.match(textOf($('decision-body')), /The network is choosing for the Allies: production, 5 legal actions\./);
assert.equal($('decision-tag').textContent, 'THE NETWORK’S MOVE');
for (let turn = 0; turn < 4; turn += 1) await settle();
assert.match(requests.at(-1).url, /^\/api\/play\/state\?game=test-game&since=3&history=0&version=5&wait=20$/);
assert.equal(UI.replay.steps.length, 4);
assert.equal(PLAY.status, 'human');
const network = textOf($('network-body'));
for (const words of ['Its latest searched decision · event 4', '+24.0', '−46.0', 'End Production', '90 visits', 'played',
  'Buy: Infantry · 3 IPP', 'Since your last move', 'The KMT · End Production']) assert.ok(network.includes(words), words);

// Looking back shows an earlier board, and nothing can be played from there.
seek(1);
assert.match(textOf($('decision-body')), /You are looking back at event 1 of 4/);
assert.equal($('decision-tag').textContent, 'LOOKING BACK');
assert.deepEqual(marks('land_china_shensi'), []);
const sent = requests.length;
await playAction(PLAY.decision.actions[0]);
zoneChosen('land_china_szechwan');
assert.equal(requests.length, sent, 'a person looking back cannot play');
skipToPresent();
assert.equal(UI.position, 4);
assert.equal($('decision-tag').textContent, 'YOUR MOVE');

// An action taken back shortens the game on the page.
adopt(answer({ version: 7, total: 3, since: 3, truncated: true, decision: fourth }));
assert.equal(UI.replay.steps.length, 3);
assert.equal(UI.position, 3);

// The record of who held which zone follows an event that was taken back and
// replaced by another, also when nothing read it in between.
{
  const taking = (to) => ({ kind: 'action', changes: { territories: { upsert: { zone: { possessor: to } } } } });
  const recording = { initial: { territories: { zone: { possessor: 'first' } },
    nations: { first: {}, second: {}, third: {} }, politics: {} }, steps: [taking('second')] };
  assert.deepEqual(model.possessionChanges(recording)[0].map((change) => change.to), ['second']);
  recording.steps.length = 0;
  recording.steps.push(taking('third'));
  assert.deepEqual(model.possessionChanges(recording).map((changes) => changes.map((change) => change.to)), [['third']]);
}

// Production: the zone with a factory is marked, and choosing it lists the
// units to build before what is bought for the zone itself; what belongs to no
// zone is counted, not hidden.
adopt(answer({ version: 8, total: 3, since: 3, decision: { ...production(), number: 3 } }));
assert.equal(PLAY.zone, null);
// What is bought this turn and what is still being built stand at the head of the list.
panel = textOf($('decision-body'));
for (const words of ['income as your turn ends: 5 IPP', '5 from the 3 zones the CCP holds',
  'What you have bought · 4 IPP this turn', 'This turn', 'Upgrade: Militia to Infantry ×2',
  '2 IPP each · placed in this turn’s Place Units', 'From earlier turns', 'Fleet Carrier',
  '5 IPP paid so far · 10 IPP still to pay, in 2 payments',
  'This turn your factories place up to 9 units and your shipyards up to 20 ships.']) assert.ok(panel.includes(words), words);
// Units bought for no place stand side by side in a table: name, price and printed values; a click buys one.
const purchases = withClass($('decision-body'), 'purchase-line').filter((node) => node.tag === 'button');
assert.deepEqual(purchases.map((node) => textOf(node).replace(/\s+/g, ' ').trim()), ['Infantry 3 IPP 2 4 1', 'Militia 2 IPP – 2 –']);
assert.ok(panel.indexOf('What you have bought') < panel.indexOf('PRICE') || panel.indexOf('What you have bought') < panel.indexOf('Price'));
assert.equal(withClass($('decision-body'), 'queue')[0].open, true, 'open where purchases are decided');
assert.ok(marks('land_china_shensi').includes('play-source'), 'a zone that can build is marked');
assert.match($('map-hint').textContent, /what can be built there/);
zoneChosen('land_china_shensi');
assert.equal(PLAY.zone, 'land_china_shensi');
panel = textOf($('decision-body'));
for (const words of ['Units to build', 'In Place Units you put it at a factory', 'Here: Minor Factory (up to 1 unit this turn).',
  'Buy: Infantry · 3 IPP', 'attack 2, defence 4, movement 1', 'For Shensi itself', 'Buy: Airbase · 3 IPP',
  'Buy: Fortification · 5 IPP', '1 more choice belongs to no zone.', 'Show everything']) assert.ok(panel.includes(words), words);
assert.ok(!panel.includes('Buy: Militia'), 'Militia needs no factory: it is in the full list');
assert.ok(panel.indexOf('Buy: Infantry') < panel.indexOf('Buy: Airbase'), 'the units come first');
zoneChosen('land_china_szechwan');
assert.equal(PLAY.zone, null, 'a zone with nothing to do or build shows the whole list again');
panel = textOf($('decision-body'));
assert.ok(panel.includes('Militia') && panel.includes('2 IPP') && !panel.includes('Units to build'));

// A phase that cannot end says why where its button would stand, and a click
// on the zone an aircraft can land in is the landing, not the flight that stays in the air.
// The Fighter comes with an event that leaves it in the air over Shensi.
adopt(answer({ version: 9, total: 4, since: 3, decision: { ...flying(), number: 4 },
  steps: [{ ...own, index: 3, summary: 'The CCP · Fighter, Szechwan: Fly to Shensi without landing', action: { id: 'x', kind: 'play' },
    changes: { units: { upsert: { ftr: { id: 'ftr', type: 'fighter', owner: 'ccp', zone: 'land_china_shensi',
      turn_flags: { air_in_flight: 1 } } }, remove: [] } } }] }));
skipToPresent();
assert.equal($('end-phase').hidden, true);
assert.equal($('end-blocked').hidden, false);
assert.match($('end-blocked').textContent, /cannot end while an aircraft is in the air: Fighter over Shensi/);
assert.match(PLAY.armed, /fighter/, 'the only stack is chosen at once');
panel = textOf($('decision-body'));
assert.ok(panel.indexOf('Land in szechwan') < panel.indexOf('Fly to szechwan without landing'));
// In the list, the stack in the air is marked, and a landing and a flight that stays in the air differ by their kind.
assert.equal(withClass($('decision-body'), 'air-flying').length, 1);
assert.equal(withClass($('decision-body'), 'subject-air').length, 1);
assert.equal(withClass($('decision-body'), 'kind-air_land_noncombat').length, 1);
assert.equal(withClass($('decision-body'), 'kind-air_fly').length, 2);
// On the map, the zone of the aircraft in the air is marked, a zone it can land in is a place to go,
// and one it could only fly over is marked as air and is not played by a click.
assert.ok(marks('land_china_szechwan').includes('play-target') && !marks('land_china_szechwan').includes('play-air'));
assert.deepEqual(marks('land_china_hopeh'), ['play-air', 'play-target']);
assert.ok(mapNode('land_china_shensi').getAttribute('class').split(/\s+/).includes('airborne'));
const sentBefore = requests.length;
zoneChosen('land_china_hopeh');
await settle();
assert.equal(requests.length, sentBefore, 'nothing is played');
assert.equal(PLAY.zone, 'land_china_hopeh');
assert.ok(textOf($('decision-body')).includes('Fly to hopeh without landing'), 'the list offers the flight there');
// The next decision holds a research attempt: its row says which rolls pass the stage.
const research = { ...purchase('research-radar', 'Research Radar', [], 'passes the stage on a roll of 1 to 7: 7 chances in 12'),
  kind: 'economy_research', group: 'research' };
// With the landing come a research attempt of the person's and its die: the closed block of the
// phase's moves names the last move, the face the die showed and what the roll did.
answers.push(answer({ version: 10, total: 7, since: 4,
  decision: { ...production(), number: 7, actions: [research, ...production().actions] },
  steps: [{ ...own, index: 4, summary: 'The CCP · Fighter, Shensi: Land in Szechwan', action: { id: 'ftr-land', kind: 'play' }, changes: {} },
    { ...own, index: 5, summary: 'The CCP · Research Radar', action: { id: 'research-radar', kind: 'play' }, changes: {} },
    { ...own, index: 6, kind: 'chance', by: 'dice', actor: null, action: null, summary: 'Resolve dice', changes: {},
      outcome: 'the research succeeded: stage 1 of 4 reached',
      chance: { request: { purpose: 'economy_research:radar', dice: [{ sides: 12 }] },
        events: [{ kind: 'chance', payload: { outcome: { faces: [[5]] } } }] } }] }));
zoneChosen('land_china_szechwan');
await settle();
assert.deepEqual(requests.at(-1).body, { action: 'ftr-land', position: 4, since: 4, history: 0, game: 'test-game' });
assert.equal(PLAY.zone, null, 'a move played from the map leaves no zone chosen');
panel = textOf($('decision-body'));
for (const words of ['Research Radar', 'passes the stage on a roll of 1 to 7: 7 chances in 12',
  'Last: Research Radar · rolled 5, the research succeeded: stage 1 of 4 reached']) assert.ok(panel.includes(words), words);
assert.equal(withClass($('decision-body'), 'queue')[0].open, false, 'one line while research is still to be chosen');
assert.equal($('end-blocked').hidden, true, 'a phase that can end shows its button, not a reason');
assert.equal($('end-phase').hidden, false);

// The end: the final scores, and where the game was saved.
adopt(answer({ version: 11, total: 7, since: 7, status: 'finished', decision: null,
  result: { human: 'comintern', returns: { axis: 30.5, allies: -50.25, comintern: -70 },
    wealth: { axis: { wealth: 60 }, allies: { wealth: 19.6 }, comintern: { wealth: 9.9 } } } }));
const end = textOf($('decision-body'));
for (const words of ['The game is over', 'Axis', '+30.5', 'Comintern · you', '−70.0', '/games/test-game', 'replay.json', 'moves.jsonl']) {
  assert.ok(end.includes(words), words);
}
assert.equal($('decision-tag').textContent, 'FINISHED');
assert.equal($('end-phase').hidden, true);
assert.equal(answers.length, 0, 'every scripted answer was used');
console.log('Campaign play checks passed: the list, the map shortcuts, confirmations, the network’s turn, looking back and the end');
