/** Sharp screenshots of a page as Chrome renders it, for looking at the play page
 * (web/campaign_viewer/play.md) or the Observatory after a change.
 *
 *   node tools/screenshot_page.mjs plan.json
 *
 * The plan is JSON:
 *   { "url": "http://127.0.0.1:8771/", "width": 1440, "height": 900, "scale": 2, "wait": 7000,
 *     "css": "…", "shots": [{ "out": "page.jpg" },
 *       { "out": "panel.png", "setup": "CAMPAIGN_PLAY.zoneChosen('sea_p14')", "selector": ".decision-panel",
 *         "css": ".decision-body { max-height: none !important }", "part": [0, 900] }] }
 * "url" is the page; "width" and "height" the viewport in CSS pixels; "scale" the
 * device pixels for each of them; "wait" the milliseconds the page is given to load.
 * Each shot runs its "setup", a script evaluated in the page (a promise is
 * awaited), then takes the element of "selector" whole, or its "part"
 * [top, height] in CSS pixels, or the viewport; "css" is added to the page for
 * that shot, such as rules that let a scrolling list grow to its full length.
 * A shot ending in .jpg is a JPEG.
 *
 * It runs Google Chrome headless with a profile of its own in a temporary
 * folder, never the person's own Chrome profile, and closes it at the end. The
 * CHROME environment variable names another Chrome. A play page needs a play
 * server: start one for checks on another port with a games folder of its own
 * (`--port 8771 --games-dir <scratch folder>`), never the person's game. */
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawn } from 'node:child_process';

const plan = JSON.parse(fs.readFileSync(process.argv[2], 'utf8'));
const chromePath = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
const port = plan.port || 9333;
const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'screenshot-page-'));
const sleep = (ms) => new Promise((resolve) => { setTimeout(resolve, ms); });
const chrome = spawn(chromePath, ['--headless=new', `--remote-debugging-port=${port}`, `--user-data-dir=${profile}`,
  '--no-first-run', '--no-default-browser-check', '--hide-scrollbars', `--window-size=${plan.width},${plan.height}`,
  'about:blank'], { stdio: 'ignore' });

try {
  let targets = [];
  for (let attempt = 0; attempt < 150 && !targets.some((target) => target.type === 'page'); attempt += 1) {
    try { targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json(); } catch { await sleep(100); }
  }
  const page = targets.find((target) => target.type === 'page');
  if (!page) throw new Error('Chrome did not open a page');
  const socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
  // The DevTools protocol: each command has a number, and its answer names it.
  let counter = 0;
  const pending = new Map();
  socket.onmessage = (event) => {
    const message = JSON.parse(event.data);
    if (!message.id || !pending.has(message.id)) return;
    const { resolve, reject } = pending.get(message.id);
    pending.delete(message.id);
    if (message.error) reject(new Error(message.error.message)); else resolve(message.result);
  };
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    counter += 1;
    pending.set(counter, { resolve, reject });
    socket.send(JSON.stringify({ id: counter, method, params }));
  });
  const evaluate = async (expression) => {
    const result = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.exception?.description || result.exceptionDetails.text);
    return result.result.value;
  };
  await send('Page.enable');
  await send('Runtime.enable');
  await send('Emulation.setDeviceMetricsOverride', { width: plan.width, height: plan.height, deviceScaleFactor: plan.scale || 2, mobile: false });
  await send('Page.navigate', { url: plan.url });
  await sleep(plan.wait ?? 6000);
  for (const shot of plan.shots) {
    await evaluate(`(() => { let node = document.getElementById('screenshot-css'); if (!node) { node = document.createElement('style');
      node.id = 'screenshot-css'; document.head.append(node); } node.textContent = ${JSON.stringify(`${plan.css || ''}\n${shot.css || ''}`)}; })()`);
    if (shot.setup) {
      const value = await evaluate(shot.setup);
      if (value !== undefined && value !== true) console.log(`${shot.out}: ${typeof value === 'string' ? value : JSON.stringify(value)}`);
    }
    await sleep(shot.wait ?? 400);
    let clip = { x: 0, y: 0, width: plan.width, height: plan.height, scale: 1 };
    if (shot.selector) {
      const rect = await evaluate(`(() => { const node = document.querySelector(${JSON.stringify(shot.selector)}); if (!node) return null;
        const r = node.getBoundingClientRect(); return { x: r.left + scrollX, y: r.top + scrollY, width: r.width, height: r.height }; })()`);
      if (!rect) { console.log(`${shot.out}: nothing matches ${shot.selector}`); continue; }
      const pad = shot.pad ?? 0;
      clip = { x: Math.max(0, rect.x - pad), y: Math.max(0, rect.y - pad), width: rect.width + 2 * pad, height: rect.height + 2 * pad, scale: 1 };
      if (shot.part) {
        clip.y += shot.part[0];
        clip.height = Math.max(1, Math.min(shot.part[1], clip.height - shot.part[0]));
      }
    }
    const { data } = await send('Page.captureScreenshot', { format: shot.out.endsWith('.jpg') ? 'jpeg' : 'png', quality: 88, clip,
      captureBeyondViewport: true });
    fs.writeFileSync(shot.out, Buffer.from(data, 'base64'));
    console.log(shot.out);
  }
  socket.close();
} finally {
  chrome.kill();
  await sleep(300);
  fs.rmSync(profile, { recursive: true, force: true });
}
