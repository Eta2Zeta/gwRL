// Optional local browser test. The TLS proxy listens only on loopback.
import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, rmSync } from "node:fs";
import { request } from "node:http";
import { createServer } from "node:https";
import { createRequire } from "node:module";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { serve } from "../web/world/server.mjs";
import { Engine } from "../web/world/engine.mjs";
import { HOTSEAT } from "../web/world/room.mjs";
import { countersFor } from "../web/world/public/counters.js";
import { areasFor,arrangeForces } from "../web/world/public/placement.js";

const enabled=process.env.GWRL_BROWSER_TEST==="1";
const require=createRequire(import.meta.url);

const battlePanel=page=>page.locator("#battleBoard");
async function settledRolls(page){
    const panel=page.locator("#dialog[open] .rollWindow:not(.rolling)");
    await panel.waitFor();
    return panel;
}
async function checkRolls(page,events){
    const panel=await settledRolls(page);
    const faces=await panel.locator(".rolledDie").evaluateAll(nodes=>nodes.map(n=>[+n.dataset.sides,+n.dataset.value]));
    assert.deepEqual(faces,events.flatMap(r=>r.values.map(v=>[r.sides,v])));
    return panel;
}
const battleOrder=(page,kind)=>battlePanel(page).locator('[data-battle-order="'+kind+'"]').first();
async function settledBattle(page){
    const panel=battlePanel(page);
    await panel.waitFor();
    await page.locator("#battleBoard.rolling").waitFor({state:"hidden"});
    return panel;
}
async function playBattleOrder(page,kind){
    const panel=battlePanel(page);
    if(!await panel.isVisible())await page.locator('[data-order="'+kind+'"]').first().click();
    await settledBattle(page);
    await battleOrder(page,kind).click();
    if(await panel.locator(".battleConfirm").isVisible())await panel.locator(".battleConfirm .primary").click();
}

async function expandProduction(page,name){
    const panel=page.locator('details[data-group="'+name+'"]');
    const summary=panel.locator(":scope > summary");
    await summary.waitFor();
    if(!await panel.evaluate(node=>node.open))await summary.click();
    return panel;
}

test("Review one unsent question offline, with the table choice kept out of the draft",{
    skip:!enabled,timeout:42000,
},async t=>{
    const {chromium}=require("playwright");
    const browser=await chromium.launch({channel:process.env.GWRL_BROWSER_CHANNEL||undefined,headless:true,
        timeout:14000,args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    t.after(()=>browser.close());
    const page=await browser.newPage({viewport:{width:390,height:844},reducedMotion:"reduce",offline:true});
    const errors=[];
    page.on("pageerror",e=>errors.push(e.message));
    page.setDefaultTimeout(4500);
    await page.addInitScript(()=>Object.defineProperty(navigator,"clipboard",{
        value:{writeText:async value=>{window.testCopy=value;}},
    }));
    await page.goto(new URL("../game_content/rules/html/index.html#Q-047",import.meta.url).href);
    const queue=page.locator("#developer-questions");
    const current=queue.locator(".question-card:visible");
    assert.equal(await current.getAttribute("data-issue"),"RCL-118");
    assert.match(await current.innerText(),/Warships only/);
    await queue.getByText("Copy question",{exact:true}).click();
    const draft=await page.evaluate(()=>window.testCopy);
    assert.match(draft,/v4.3[\s\S]*A12[\s\S]*A10[\s\S]*§1.8[\s\S]*pp7–8/);
    assert.doesNotMatch(draft,/Warships only|default|RCL-/i);
    const photo=async (name,area=queue)=>{
        if(!process.env.GWRL_BROWSER_SHOTS)return;
        await area.evaluate(n=>n.scrollIntoView({behavior:"instant",block:"start"}));
        await area.screenshot({path:join(process.env.GWRL_BROWSER_SHOTS,name+".png"),timeout:12500});
    };
    await photo("danish-phone");
    const picker=queue.getByLabel("Choose a question");
    const map=current.locator(".map-example");
    assert.equal(await queue.locator("image[href]").count(),0);
    await map.locator("summary").click();
    await map.locator(".map-key").waitFor();
    assert.match(await map.innerText(),/A12[\s\S]*A10[\s\S]*Denmark/);
    assert.equal(await map.locator("path.sea").count(),2);
    const image=new URL("../game_content/maps/gw36map_full.png",import.meta.url);
    if(existsSync(image)){
        await page.waitForSelector(".map-example[open] input:enabled");
        assert.equal(await map.locator("image").evaluate(n=>n.href.baseVal),"../../maps/gw36map_full.png");
        await map.getByLabel("Tile outlines").uncheck();
        assert(!await map.locator(".traces").isVisible());
        await map.getByLabel("Tile outlines").check();
    }
    await map.scrollIntoViewIfNeeded();
    await photo("straits-map",current);
    await map.locator("summary").click();
    for(const id of await picker.locator("option").evaluateAll(opts=>opts.map(o=>o.value))){
        await picker.selectOption(id);
        assert.equal(await current.getAttribute("id"),id);
        assert.equal(new URL(page.url()).hash,"#"+id);
        if(id.startsWith("Q-"))assert.equal(await current.locator(".table-answer").count(),1,id);
        await queue.getByText("Copy question",{exact:true}).click();
        const copied=await page.evaluate(()=>window.testCopy);
        assert.equal(copied,"Global War 1936 v4.3\n\n"+await current.locator(".draft p").evaluateAll(
            rows=>rows.map(row=>row.textContent).join("\n\n")));
        assert.doesNotMatch(copied,/RCL-|Q-\d+|\]\(|https?:\/\/|World table|Player interpretation|Project ruling/);
        assert(await queue.evaluate(n=>n.scrollWidth<=n.clientWidth+1));
        assert.equal(await page.locator(await current.locator("a").getAttribute("href")).count(),1);
        for(const view of await map.locator(".question-map").all()){
            assert.equal(await view.locator("path").count(),await view.locator(".map-key span").count());
            assert(await view.evaluate(panel=>{
                const rect=panel.querySelector("svg").viewBox.baseVal;
                const dots=Array.from(panel.querySelectorAll("circle"),dot=>{
                    const {e:x,f:y}=dot.parentElement.transform.baseVal.getItem(0).matrix;
                    return {x,y,r:dot.r.baseVal.value};
                });
                return dots.every(({x,y,r},i)=>x-r>rect.x && y-r>rect.y && x+r<rect.x+rect.width &&
                    y+r<rect.y+rect.height && dots.slice(0,i).every(b=>Math.hypot(x-b.x,y-b.y)>r+b.r));
            }),id+" has a clipped or overlapping marker");
        }
    }
    assert(await queue.getByText("Next",{exact:true}).isDisabled());
    const find=queue.getByLabel("Find a developer question");
    await find.fill("a12 Denmark");
    assert.equal(await current.getAttribute("id"),"Q-047");
    assert.equal(await picker.locator("option").count(),1);
    assert(await queue.getByText("Next",{exact:true}).isDisabled());
    await find.fill("not-a-real-question");
    assert(!await current.count());
    assert(await queue.getByText("Copy question",{exact:true}).isHidden());
    await find.fill("RCL-080");
    assert.equal(await current.getAttribute("id"),"Q-074");
    await queue.getByText("Next",{exact:true}).click();
    assert.equal(await current.getAttribute("id"),"RCL-080");
    await find.press("Escape");
    assert.equal(await current.getAttribute("id"),"RCL-080");
    await find.fill("Kerulen");
    await map.locator("summary").click();
    if(existsSync(image))await page.waitForSelector(".map-example[open]:visible input:enabled");
    await photo("mongolia",current);
    await map.locator("summary").click();
    await page.goto(new URL("../game_content/rules/html/index.html#Q-071",import.meta.url).href);
    await queue.locator("#Q-071:visible").waitFor();
    assert.equal(await find.inputValue(),"");
    await picker.selectOption("Q-049");
    await map.locator("summary").click();
    await map.getByLabel("Map area").selectOption({label:"Arctic Line"});
    if(existsSync(image))await page.waitForSelector(".map-example[open]:visible input:enabled");
    await photo("arctic",current);
    await map.locator("summary").click();
    for(const id of ["019","055","059"]){
        await picker.selectOption("RCL-"+id);
        assert.match(await current.innerText(),/Earlier answer/);
    }
    for(const [id,pattern] of [["Q-071",/M1.*M2.*Tunisia/s],["Q-074",/A23.*London.*Southern England/s],
        ["Q-075",/London.*A23/s],["Q-076",/A42.*A43.*A35.*A33/s]]){
        await picker.selectOption(id);
        await map.locator("summary").click();
        if(existsSync(image))await page.waitForSelector(".map-example[open]:visible input:enabled");
        assert.match(await map.locator(".map-key").innerText(),pattern);
        await map.scrollIntoViewIfNeeded();
        await photo(id,current);
        await map.locator("summary").click();
    }
    await picker.selectOption("Q-072");
    assert.match(await current.innerText(),/Call to Arms[\s\S]*Stage II[\s\S]*unused advance/);
    assert.match(await current.locator(".table-answer").innerText(),/Lose the unused advance/);
    await picker.selectOption("Q-073");
    assert.match(await current.locator(".table-answer").innerText(),/absorbing power/);
    await queue.getByText("Copy question",{exact:true}).click();
    const upgrade=await page.evaluate(()=>window.testCopy);
    assert.match(upgrade,/Italy delivered a Militia upgrade/);
    assert.doesNotMatch(upgrade,/linked ruling|Return pieces|absorbing power/);
    await picker.selectOption("RCL-010");
    assert.match(await current.innerText(),/Dadao[\s\S]*Project ruling/);
    for(const id of ["009","010","015","017","018","020","023"]){
        await picker.selectOption("RCL-"+id);
        assert.match(await queue.locator("#draft-number").innerText(),/Project answer only/);
        assert.match(await current.innerText(),/Project ruling/);
        assert.match(await current.locator(".draft").innerText(),/RB §/);
    }
    await picker.selectOption("RCL-049");
    assert.match(await queue.locator("#draft-number").innerText(),/Discussed · Open/);
    assert.match(await current.innerText(),/Hong Kong/);
    await picker.selectOption("RCL-086");
    assert.match(await current.innerText(),/Player interpretation/);
    await queue.getByText("Copy question",{exact:true}).click();
    assert.doesNotMatch(await page.evaluate(()=>window.testCopy),/Player interpretation|World table|\]\(/);
    await picker.selectOption("Q-042");
    assert(await queue.getByText("Previous",{exact:true}).isDisabled());
    await map.locator("summary").click();
    if(existsSync(image)){
        await page.waitForSelector(".map-example[open] input:enabled");
        assert(!await map.getByLabel("Tile outlines").isChecked(),"Fiji’s roundel is covered");
        await map.getByLabel("Tile outlines").check();
    }
    await map.getByLabel("Map area").selectOption({label:"Pitcairn Island"});
    assert.match(await map.locator(".map-key:visible").innerText(),/Pitcairn Island/);
    assert(await queue.evaluate(n=>n.scrollWidth<=n.clientWidth+1));
    await map.locator("summary").click();
    await queue.getByText("Next",{exact:true}).click();
    assert.equal(await current.getAttribute("id"),"Q-043");
    await queue.getByText("Next",{exact:true}).click();
    await page.setViewportSize({width:1400,height:920});
    await photo("danish-desktop");
    await current.locator("a").click();
    await page.locator("#note-RCL-118-rb-1-8").getByText("Read Q-047").click();
    assert.equal(await current.getAttribute("id"),"Q-047");
    await queue.evaluate(n=>{n.dataset.board="missing-local-board.png";});
    await picker.selectOption("Q-054");
    await map.locator("summary").click();
    await map.getByText(/local board image is unavailable/).waitFor();
    assert(await map.getByLabel("Tile outlines").isDisabled());
    assert(await map.locator(".traces:visible").count());
    assert.match(await map.innerText(),/Yunnan/);
    assert.equal(await map.locator("image").count(),0);
    await photo("fallback-traces",current);
    assert.deepEqual(errors,[]);
});

test("Hotseat passes a decision to another side and back in the same tab",{
    skip:!enabled,timeout:90000,
},async t=>{
    const folder=mkdtempSync(join(tmpdir(),"hotseat-browser-"));
    // Make both armies score a hit in West Poland, so each must take a loss.
    const request=Engine.prototype.request;
    const dice=t.mock.method(Engine.prototype,"request",function(command){
        return request.call(this,command.op==="open"?{...command,seed:"19"}:command);
    });
    let app,browser,custom;
    t.after(async()=>{
        await browser?.close();await custom?.close();await app?.close();
        rmSync(folder,{recursive:true,force:true});
    });
    try {app=await serve({folder,port:0,hotseat:true});}
    finally {dice.mock.restore();}
    const {chromium}=require("playwright");
    browser=await chromium.launch({channel:process.env.GWRL_BROWSER_CHANNEL||undefined,headless:true,
        timeout:18000,args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    const page=await browser.newPage({viewport:{width:1440,height:910}});
    const errors=[],paths=new Set();
    page.on("pageerror",e=>errors.push(e.message));
    page.on("request",r=>paths.add(new URL(r.url()).pathname));
    page.setDefaultTimeout(10000);
    const shot=async name=>{
        if(process.env.GWRL_BROWSER_SHOTS)
            await page.screenshot({path:join(process.env.GWRL_BROWSER_SHOTS,"hotseat-"+name+".png")});
    };
    const click=name=>page.getByRole("button",{name,exact:true}).click();
    const actor=async (name,turn="Germany")=>{
        await page.locator("#panelHeading .tag").filter({hasText:"Playing as · "+name}).waitFor();
        assert.equal(await page.locator("#people").innerText(),"Hotseat");
        assert.equal(await page.locator("#active strong").innerText(),turn);
        assert(!/Waiting for|Manage invitations/.test(await page.locator("#phaseActions").innerText()));
        assert.equal(page.context().pages().length,1);
    };
    const confirm=async order=>{
        const revision=app.room.revision+1;
        await order.click();
        await page.locator("dialog .dialogActions button:last-child").click();
        await page.waitForFunction(n=>document.querySelector("#ticker").textContent.includes("#"+n+" "),revision);
        const dice=app.room.journal()[0].events.filter(r=>!r.battle);
        if(dice.length){
            const tray=await checkRolls(page,dice);
            if(dice.some(r=>r.purpose==="world_income"))await shot("income");
            await tray.locator(".primary").click();
        }
    };
    await page.goto(app.local);
    await actor("Germany");
    await shot("start");
    await click("Hotseat");
    const modal=page.locator("dialog");
    assert.match(await modal.innerText(),/Axis[\s\S]*Comintern[\s\S]*Allies/);
    await shot("controls");
    await page.keyboard.press("Escape");
    await page.getByLabel("Filter orders").fill("pact");
    await confirm(page.getByRole("button",{name:"Japan · Offer Japanese–Soviet non-aggression to USSR"}));
    await actor("USSR");
    await page.reload();
    await actor("USSR");
    await shot("response");
    assert.equal(await page.locator(".diplomacyGroup").count(),0);
    assert.equal(await page.locator('[data-order="world_decline_pact"]:visible').count(),1);
    await confirm(page.locator('[data-order="world_accept_pact"]'));
    await actor("Germany");
    await expandProduction(page,"Diplomacy");
    await expandProduction(page,"Break pact");
    assert.equal(await page.locator('[data-order="world_offer_pact"]').count(),0);
    const withdraw=page.locator('[data-order="world_break_pact"]').first();
    assert.match(await withdraw.innerText(),/5 IPP/);
    await withdraw.click();await click("Cancel");
    assert.equal(app.room.revision,3);
    await page.setViewportSize({width:390,height:844});
    await expandProduction(page,"Canals and straits");
    await confirm(page.locator('[data-order="world_request_passage"]').filter({hasText:"Great Britain"}));
    await actor("Great Britain");
    await shot("phone");
    await confirm(page.locator('[data-order="world_grant_passage"]'));
    await actor("Germany");
    assert.deepEqual(app.room.journal().map(row=>row.seat),[3,1,2,1]);
    await click("Hotseat");await click("Save a copy");
    await page.getByLabel("Room name").fill("practice");
    await click("Save copy");
    await page.getByRole("heading",{name:"Copy saved"}).waitFor();
    assert(!/invitation/i.test(await modal.innerText()));
    await click("Done");
    await page.setViewportSize({width:1440,height:910});
    const endPhase=()=>confirm(page.locator("#phaseActions button.primary"));
    await endPhase();
    await endPhase();
    for(let i=0;i<3;i++){
        await page.getByLabel("Filter orders").fill("West Poland");
        await confirm(page.locator('[data-order="movement_route"]').filter({hasText:"Infantry → West Poland"}).first());
    }
    await endPhase();
    const battle=async kind=>{
        const n=app.room.revision+1;
        await playBattleOrder(page,kind);
        await page.waitForFunction(n=>document.querySelector("#ticker").textContent.includes("#"+n+" "),n);
    };
    const panel=battlePanel(page);
    await page.locator('[data-order="land_begin_battle"]').first().click();
    assert.match(await panel.innerText(),/West Poland/);
    assert.equal(await panel.locator(".battleDie").count(),0);
    await battle("land_begin_battle");
    // Both decisions have the same prompt and combat zone, but opposite sides.
    await actor("Poland");
    const casualty=battleOrder(page,"land_take_casualty");
    await settledBattle(page);
    await casualty.waitFor();
    assert.match(await panel.locator(".battleQuestion").innerText(),/Poland/i);
    const faces=()=>panel.locator(".dieBox").evaluateAll(dice=>dice.map(d=>Number(d.dataset.value)));
    assert.deepEqual(await faces(),app.room.journal()[0].events[0].values);
    assert.equal(await panel.locator('[data-outcome="Hit"]').count(),1);
    const rev=app.room.revision;
    await panel.locator(".replayDice").click();
    await panel.locator(".battleDie").first().waitFor();
    assert(await panel.evaluate(d=>d.classList.contains("rolling") && d.querySelector(".battleCommands").inert));
    await panel.locator(".skipDice").click();
    assert.deepEqual(await faces(),app.room.journal()[0].events[0].values);
    assert.equal(app.room.revision,rev);
    await panel.locator(".battleMap").click();
    assert.equal(await panel.count(),0);
    assert.match(await page.locator(".zoneName").innerText(),/West Poland/);
    await page.locator(".battleOpen").click();
    assert.deepEqual(await faces(),app.room.journal()[0].events[0].values);
    await panel.locator('.battleRank.eligible[data-type="infantry"]').click();
    await panel.getByRole("button",{name:"Back"}).click();
    assert.equal(app.room.revision,rev);
    await shot("defense");
    await battle("land_take_casualty");
    await actor("Germany");
    await settledBattle(page);
    await casualty.waitFor();
    assert.match(await panel.locator(".battleQuestion").innerText(),/Germany/i);
    assert.equal(await panel.locator('[data-status="Pending loss"]').count(),1);
    assert.match(await panel.locator('.rollTray[data-side="defender"]').innerText(),/1 hit/);
    await shot("return");
    await battle("land_take_casualty");
    assert.deepEqual(app.room.journal().slice(0,2).map(row=>row.seat),[1,3]);
    assert.equal(await panel.locator('[data-status="Lost"]').count(),2);
    const firstRound=await faces();
    await page.setViewportSize({width:390,height:844});
    await page.reload();
    await settledBattle(page);
    assert.deepEqual(await faces(),firstRound,"Reopening should show settled dice");
    assert.equal(await panel.locator('[data-status="Lost"]').count(),2);
    await page.emulateMedia({reducedMotion:"reduce"});
    await battle("land_continue_fighting");
    assert(!await panel.locator(".skipDice").isVisible());
    const secondRound=await faces();
    assert.deepEqual(secondRound,app.room.journal()[0].events.flatMap(r=>r.values));
    const viewed=app.room.revision;
    await panel.getByLabel("Show dice for round").selectOption("1");
    assert.deepEqual(await faces(),firstRound);
    assert(!await panel.locator(".battleCommands").isVisible());
    await panel.getByRole("button",{name:"Current round"}).click();
    assert.deepEqual(await faces(),secondRound);
    assert.equal(viewed,app.room.revision);
    assert(await panel.locator(".battleCommands").isVisible());
    for(const [width,height] of [[320,586],[844,390],[796,1200],[390,844]]){
        await page.setViewportSize({width,height});
        const overflow=await panel.evaluate(d=>[d,...d.querySelectorAll(".battleTitle,.battleField,.battleBottom,.battleDeck,.rollTray,.combatArmy")]
            .filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>e.className));
        assert.deepEqual(overflow,[],String(width));
    }
    for(let step=0;step<30 && app.room.position.snapshot.turn==="germany";step++){
        const {snapshot,actingSeat}=app.room.state(0);
        const end=page.locator("#phaseActions button.primary");
        // Spain's recruitment and the starting placement can block End turn.
        const required=app.room.state(actingSeat).offers.find(a=>!a.interrupt);
        if(snapshot.actor==="spanish_nationalists")await actor("Spanish Nationalists");
        if(await panel.isVisible())await battle(required.kind);
        else await confirm(await end.count()?end:page.locator('[data-order="'+required.kind+'"]').first());
    }
    await actor("CCP","CCP");
    assert.equal(app.room.state(0).actingSeat,2);
    await shot("next-turn");
    assert(!paths.has("/api/claim") && !paths.has("/api/lobby"));
    // Custom table choices are available through the ordinary local host page.
    custom=await serve({folder,name:"custom",port:0});
    await page.goto(custom.adminURL);
    const toggle=page.getByLabel("Hotseat · Play all sides in one tab");
    await toggle.check();
    assert(!await page.getByLabel("Players",{exact:true}).isVisible());
    await page.getByLabel("Australian strategic rail",{exact:true}).selectOption("separate");
    await page.getByLabel("Resolve forced combat steps automatically").check();
    await click("Play hotseat");
    await actor("Germany");
    assert(custom.room.config.hotseat && custom.room.config.quickCombat);
    assert.equal(custom.room.config.settings.australia,"separate");
    assert.equal(custom.room.revision,1);
    // The same small screen can select several different technologies.
    const tech=name=>page.locator(".technologyChoice").filter({hasText:name});
    const selected=page.locator('.technologyChoice[aria-pressed="true"]');
    await expandProduction(page,"Research");
    assert.equal(await page.locator(".technologyChoice").count(),16);
    await tech("Radar").click();
    await click("Clear");
    assert.equal(await selected.count(),0);
    const filter=page.getByLabel("Filter orders");
    await filter.fill("radar");
    await tech("Radar").press("Space");
    await filter.fill("artillery");
    await tech("Advanced Artillery").click();
    await filter.fill("");
    await tech("Improved Logistics").click();
    assert.equal(await selected.count(),3);
    assert(await tech("Jet Fighters").isDisabled());
    await tech("Improved Logistics").click();
    await tech("Jet Fighters").click();
    assert.equal(custom.room.revision,1,"Selecting technologies spent a roll");
    await click("About Jet Fighters");
    assert.match(await modal.innerText(),/intercept/i);
    await click("Done");
    assert.equal(await selected.count(),3);
    await shot("research-choices");
    await click("Roll 3 dice");
    await page.getByRole("heading",{name:"Research results"}).waitFor();
    const rolls=custom.room.journal().reverse();
    await checkRolls(page,rolls.flatMap(r=>r.events));
    assert.deepEqual(rolls.map(r=>r.action.params.technology),["radar","advanced_artillery","jet_fighters"]);
    assert.equal(await modal.locator(".researchResult").count(),3);
    assert.deepEqual(await modal.locator(".dice").allTextContents(),rolls.map(r=>String(r.events[0].values[0])));
    assert(await modal.evaluate(d=>d.scrollWidth<=d.clientWidth));
    await shot("research-results");
    await click("Done");
    assert.equal(custom.room.revision,4);
    assert.equal(custom.room.position.snapshot.nations.germany.cash,20);
    assert.equal(custom.room.position.snapshot.phase,"production");
    assert.equal(await page.locator(".technologyChoice").count(),0);
    await page.reload();await actor("Germany");
    await page.getByRole("button",{name:"End phase",exact:true}).waitFor();
    await click("Log");
    assert.doesNotMatch(await page.locator("#pane").innerText(),/Bavaria|Berlin|Western Germany|factory/i);
    assert.deepEqual(errors,[]);
});

test("Madrid explains the forced retreat on the board, in Orders and after reopening the table",{
    skip:!enabled,timeout:65000,
},async t=>{
    // Keep both sides alive until the city limit, without using a player's save.
    const request=Engine.prototype.request;
    const tape=t.mock.method(Engine.prototype,"request",async function(command){
        const result=await request.call(this,command);
        if(command.op!=="open")return result;
        const save=await request.call(this,{op:"save"});
        save.random.test_tape=Array(40).fill(12);
        return {...result,...await request.call(this,{op:"restore",save})};
    });
    const {room,state,page,errors}=await boardGame(t);
    tape.mock.restore();
    const step=async kind=>{
        const {revision,offers,snapshot}=state();
        const a=offers.find(o=>o.kind===kind && (kind!=="movement_route" ||
            (o.params.path[0]==="land_esp_galicia_and_leon" && o.params.path.at(-1)==="land_esp_madrid" &&
                snapshot.units[o.params.unit].type==="infantry")));
        assert(a,kind);
        await room.select(HOTSEAT,{index:a.index,revision});
    };
    await step("movement_route");await step("end_phase");
    await page.reload();
    await page.locator('[data-order="land_begin_battle"]').first().click();
    const board=await settledBattle(page);
    assert.equal(await board.locator(".combatRound").innerText(),"Round 1 of 3");
    assert.match(await board.locator(".battleRule").innerText(),/three rounds per turn/);
    const act=async kind=>{
        const n=room.revision+1;
        await playBattleOrder(page,kind);
        await page.waitForFunction(n=>document.querySelector("#ticker").textContent.includes("#"+n+" "),n);
        await settledBattle(page);
    };
    for(const k of ["land_begin_battle","air_ground","air_ground","land_progress_battle","land_continue_fighting"])
        await act(k);
    assert.equal(await board.locator(".combatRound").innerText(),"Round 2 of 3");
    assert.match(await board.locator(".battleQuestion").innerText(),/Continue or retreat/);
    await act("land_continue_fighting");
    assert.equal(await board.locator(".combatRound").innerText(),"Round 3 of 3");
    assert.equal(await battleOrder(page,"land_continue_fighting").count(),0);
    assert.match(await board.locator(".battleRule").innerText(),/Madrid is a city.*three rounds.*must retreat/);
    assert.match(await board.locator(".battleQuestion").innerText(),/Retreat required.*\s+.*Galicia and Leon/);
    const rev=room.revision;
    await page.reload();
    await settledBattle(page);
    await board.locator(".battleClose").click();
    assert.equal(await page.locator("#panelHeading h2").innerText(),"Retreat required");
    assert.match(await page.locator(".battleBox").innerText(),/Madrid is a city/);
    await page.locator('[data-order="land_retreat_begin"]').first().click();
    assert.match(await page.locator("#dialog").innerText(),/three rounds/);
    await page.keyboard.press("Escape");
    await page.locator(".battleOpen").click();
    assert.equal(room.revision,rev);
    await act("land_retreat_begin");
    assert.match(await board.locator(".battleQuestion").innerText(),/Choose a retreat destination/);
    await act("land_retreat_unit");
    assert.equal(await board.locator(".battleResult").innerText(),"Forced retreat");
    assert.deepEqual(errors,[]);
});

for(const face of [4,12])test("Recruitment shows a "+(face===4?"successful":"failed")+" throw and replays without spending another roll",{
    skip:!enabled,timeout:55000,
},async t=>{
    const request=Engine.prototype.request;
    const tape=t.mock.method(Engine.prototype,"request",async function(command){
        const reply=await request.call(this,command);
        if(command.op!=="open")return reply;
        const save=await request.call(this,{op:"save"});
        save.random.test_tape=[face];
        return {...reply,...await request.call(this,{op:"restore",save})};
    });
    const {page,room,state,btn,errors,wait}=await boardGame(t,true);
    tape.mock.restore();
    const clips=[];
    page.on("request",r=>{
        const path=new URL(r.url()).pathname;
        if(path.startsWith("/dice/") && /\/\d+-\d+\.webp$/.test(path))clips.push(path.split("/").at(-1));
    });
    const start=room.revision;
    await btn("End phase").click();
    await page.locator("#dialog .dialogActions button:last-child").click();
    await wait(start+1);
    const attempt=page.locator('[data-order="recruitment_roll"]').first();
    await attempt.click();
    await btn("Roll D12").waitFor();
    assert.match(await page.locator("#dialog .preview").innerText(),/1–4 · 33%[\s\S]*Galicia and Leon/);
    await btn("Cancel").click();
    assert.equal(room.revision,start+1);
    await attempt.click();
    await btn("Roll D12").click();
    const dialog=page.locator("#dialog");
    await dialog.locator(".rollWindow.rolling .resultDie").waitFor();
    assert.equal(await dialog.locator(".rollOutcome").isVisible(),false);
    await page.keyboard.press("Escape");
    const saved=room.revision;
    assert.equal(saved,start+2);
    const events=room.journal()[0].events;
    const panel=await checkRolls(page,events);
    assert.equal(await panel.locator(".rollIdentity b").innerText(),"Spanish Nationalists");
    assert.equal(await panel.locator(".recruitScale .qualifies").count(),4);
    assert.equal(await panel.locator(".recruitScale .rolled").innerText(),String(face));
    assert.equal(await panel.locator(".rollOutcome").innerText(),face===4?"Recruitment successful":"No recruits");
    assert.match(await panel.innerText(),/Needed 4 or less/);
    await panel.locator(".rollPlaces summary").click();
    assert.match(await panel.locator(".rollPlaces").innerText(),/Balearic Islands.*Galicia and Leon.*Spanish Morocco/);
    for(const [width,height] of [[320,560],[390,844],[844,390],[1280,768]]){
        await page.setViewportSize({width,height});
        const overflow=await panel.evaluate(d=>{
            const spills=[d,...d.querySelectorAll(".rollRow,.rollActions,.rollInfo,.rollBody")]
                .filter(e=>e.scrollWidth>e.clientWidth+1);
            // The transparent shadow canvas extends past the box on purpose.
            // The die and the type label must both fit inside the felt.
            for(const el of d.querySelectorAll(".resultDie,.rolledDie small")){
                const f=el.getBoundingClientRect(),r=el.closest(".resultDice").getBoundingClientRect();
                if(f.left<r.left-1 || f.right>r.right+1 || f.top<r.top-1 || f.bottom>r.bottom+1)spills.push(el);
            }
            return spills.map(e=>e.className||e.tagName);
        });
        assert.deepEqual(overflow,[],String(width));
        if(process.env.GWRL_BROWSER_SHOTS)await page.screenshot({
            path:join(process.env.GWRL_BROWSER_SHOTS,"recruit-"+face+"-"+width+".png")});
    }
    await panel.getByRole("button",{name:"Replay dice"}).click();
    await btn("Skip animation").click();
    await checkRolls(page,events);
    // The die enters from the left. The felt, landing spot and magnification
    // must stay fixed through the bounce and the reveal of the saved face.
    const die=dialog.locator(".resultDie");
    const drawing=()=>die.evaluate(c=>c.toDataURL());
    const skipped=await drawing();
    await page.clock.install();
    await page.clock.pauseAt(new Date(Date.now()+2000));
    await panel.locator(".replayDice").evaluate(b=>b.click());
    const pose=()=>die.evaluate(c=>{
        const f=c.getBoundingClientRect(),tray=c.closest(".resultDice").getBoundingClientRect();
        const stage=c.parentElement.getBoundingClientRect(),shadow=c.previousElementSibling;
        const pixels=shadow.getContext("2d").getImageData(0,0,shadow.width,shadow.height);
        return {x:f.x+f.width/2,y:f.y+f.height/2,hasShadow:pixels.data.some((v,i)=>i%4===3 && v>100),
            anchored:[tray.toJSON(),stage.toJSON()],sameSize:Math.abs(f.width-stage.width)<.01 && Math.abs(f.height-stage.height)<.01};
    });
    await page.clock.runFor(32);
    const launch=await pose();
    const [tray,stage]=launch.anchored;
    assert(launch.x<tray.left && launch.hasShadow && launch.sameSize);
    await page.clock.runFor(320);
    const bounce=await pose();
    assert(bounce.x>tray.left && bounce.x<tray.left+tray.width/2);
    assert(bounce.hasShadow && bounce.sameSize);
    assert.deepEqual(bounce.anchored,launch.anchored);
    assert.notEqual(await drawing(),skipped);
    await page.clock.runFor(1300);
    await page.clock.resume();
    await checkRolls(page,events);
    const rest=await pose();
    assert.deepEqual(rest.anchored,launch.anchored);
    assert(Math.abs(rest.x-tray.left-tray.width/2)<1);
    assert.equal(rest.y,stage.top+stage.height/2);
    assert(rest.hasShadow && rest.sameSize);
    assert.equal(await drawing(),skipped);
    await panel.locator(".primary").click();
    assert.equal(state().snapshot.prompt==="recruitment_choice",face===4);
    if(face===4)await page.locator('[data-order="recruitment_place_infantry"]').first().waitFor();
    await page.reload();
    await btn("Last roll").waitFor();
    assert(!await dialog.isVisible());
    await page.emulateMedia({reducedMotion:"reduce"});
    await btn("Last roll").click();await checkRolls(page,events);
    assert(!await btn("Skip animation").isVisible());
    assert.equal(await drawing(),skipped);
    await btn("Done").click();
    await btn("Log").click();
    await page.getByLabel("Log filter").selectOption("rolls");
    await page.locator(".logDice").first().click();
    await checkRolls(page,events);
    await btn("Done").click();
    assert.deepEqual(clips,["12-"+face+".webp"]);
    assert.equal(room.revision,saved);
    assert.deepEqual(room.journal()[0].events,events);
    if(face===4){
        await btn("Orders").click();
        await page.locator('[data-order="recruitment_place_infantry"]').first().click();
        await btn("Confirm").click();
        await wait(saved+1);
        assert.equal(room.journal()[0].events.length,0);
        assert(!await dialog.isVisible());
    }
    assert.deepEqual(errors,[]);
});

test("A missing throw never blocks the next order or changes the saved result",{
    skip:!enabled,timeout:35000,
},async t=>{
    const {page,room,btn,errors,wait}=await boardGame(t,true);
    const start=room.revision;
    await btn("End phase").click();
    await page.locator("#dialog .dialogActions button:last-child").click();
    await wait(start+1);
    const requested=[];
    await page.route(/\/dice\/[^/]+\/12-\d+\.webp$/,async r=>{
        requested.push(r.request().url());
        await r.abort();
    },{times:1});
    await page.locator('[data-order="recruitment_roll"]').first().click();
    await btn("Roll D12").click();
    await wait(start+2);
    const events=room.journal()[0].events;
    const result=await checkRolls(page,events);
    assert.equal(requested.length,1);
    assert(await result.locator(".primary").isEnabled());
    await btn("Replay dice").click();
    await btn("Skip animation").waitFor();
    await page.emulateMedia({reducedMotion:"reduce"});
    await checkRolls(page,events);
    assert(!await btn("Replay dice").isVisible());
    assert.equal(room.revision,start+2);
    assert.deepEqual(room.journal()[0].events,events);
    assert.deepEqual(errors,[]);
});

test("The shore bombardment and landing have separate dice, even if the engine advances a round",{
    skip:!enabled,timeout:64000,
},async t=>{
    const request=Engine.prototype.request;
    const seed=t.mock.method(Engine.prototype,"request",function(command){
        return request.call(this,command.op==="open"?{...command,seed:"19"}:command);
    });
    const {room,state,page,errors}=await boardGame(t);
    seed.mock.restore();
    const step=async(kind,test=()=>true)=>{
        const {revision,offers}=state();
        const order=offers.find(o=>o.kind===kind && test(o.params));
        assert(order,kind);
        await room.select(HOTSEAT,{revision,index:order.index});
    };
    const zone="land_esp_basque_country";
    for(const type of ["infantry","artillery"])await step("naval_load",p=>{
        const {units}=state().snapshot;
        return units[p.unit].zone==="land_spanish_morocco" && units[p.unit].type===type &&
            units[p.transport].zone==="sea_a44";
    });
    const {snapshot,offers,revision}=state();
    const indices=offers.filter(a=>a.kind==="naval_start_move" && snapshot.units[a.params.unit].zone==="sea_a44")
        .map(o=>o.index);
    const position=snapshot.key,routes=await room.fleet(HOTSEAT,{revision,position,indices});
    const route=routes.findIndex(a=>a.params.request.path.at(-1)==="sea_a28");
    await room.select(HOTSEAT,{revision,position,zone:"sea_a28",moves:[{indices,route}]});
    for(const type of ["artillery","infantry"])await step("naval_declare_assault",p=>
        p.zone===zone && state().snapshot.units[p.cargo].type===type);
    await step("end_phase");
    await page.reload();
    const panel=battlePanel(page);
    const act=async kind=>{
        const rev=room.revision+1;
        await playBattleOrder(page,kind);
        await page.waitForFunction(n=>document.querySelector("#ticker").textContent.includes("#"+n+" "),rev);
        await settledBattle(page);
    };
    await act("naval_begin_assault");
    await act("naval_select_bombardment");
    await act("naval_finish_shore_selection");
    assert.match(await panel.innerText(),/Shore fire complete/);
    assert.equal(await panel.locator(".dieBox").count(),1);
    const before=room.revision;
    await panel.getByRole("button",{name:"Review land battle"}).click();
    assert.equal(room.revision,before);
    assert.equal(await panel.locator(".dieBox").count(),0);
    await act("land_begin_battle");
    assert.equal(await panel.locator(".dieBox").count(),2);
    assert.equal(await panel.locator(".roundPicker").inputValue(),"1");
    assert.match(await panel.locator(".combatRound").innerText(),/Round 2/);
    assert(await battleOrder(page,"land_pair_artillery").isVisible());
    assert.deepEqual(errors,[]);
});

async function boardGame(t,noncombat=false){
    const folder=mkdtempSync(join(tmpdir(),"world-board-moves-"));
    const app=await serve({folder,port:0,hotseat:true});
    let browser;
    t.after(async()=>{
        await browser?.close();await app.close();rmSync(folder,{recursive:true,force:true});
    });
    const {room}=app;
    const state=()=>room.state(HOTSEAT);
    const step=async kind=>{
        const {revision,offers}=state();
        await room.select(HOTSEAT,{revision,index:offers.find(o=>o.kind===kind && !o.interrupt).index});
    };
    await step("economy_finish_research");await step("end_phase");
    if(noncombat){await step("end_phase");await step("end_phase");}
    const meta=await (await fetch(app.local+"/api/meta",{headers:{"X-World-Hotseat":"1"}})).json();
    const areas=areasFor(meta);
    browser=await require("playwright").chromium.launch({channel:process.env.GWRL_BROWSER_CHANNEL||undefined,
        headless:true,timeout:18000,args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    const page=await browser.newPage({viewport:{width:1440,height:960},hasTouch:true});
    const errors=[];
    page.on("pageerror",e=>errors.push(e.message));page.setDefaultTimeout(11000);
    await page.goto(app.local);
    const btn=name=>page.getByRole("button",{name,exact:true});
    await btn("End phase").waitFor();
    const rect=await page.locator("#board").boundingBox();
    let center;
    const find=async zone=>{
        const field=page.getByLabel("Find a zone or sea");
        await field.fill(meta.zones[zone].name);await field.press("Enter");
        await page.locator(".zoneName").filter({hasText:meta.zones[zone].name}).waitFor();
        center=meta.zones[zone].pos;
    };
    const at=([x,y])=>[rect.x+rect.width/2+(x-center[0])*.67,rect.y+rect.height/2+(y-center[1])*.67];
    const target=z=>at(meta.zones[z].pos);
    const stack=(zone,type,owner)=>{
        const {snapshot,layout}=state();
        const place=arrangeForces(areas,snapshot,layout).get(zone);
        const c=countersFor(place,.67).find(p=>p.compact || p.stack.u.type===type && (!owner||p.stack.u.owner===owner));
        assert(c,zone+" "+type);
        return at([c.x,c.y]);
    };
    const select=(z,type,owner)=>page.mouse.click(...stack(z,type,owner),{button:"right"});
    const box=async (from,to,{add=false,cancel=false,preview}={})=>{
        if(add)await page.keyboard.down("Shift");
        await page.mouse.move(...from);
        await page.mouse.down({button:"right"});
        await page.mouse.move(...to,{steps:7});
        if(preview)assert.equal(await page.locator("#hover").innerText(),preview);
        if(cancel)await page.keyboard.press("Escape");
        await page.mouse.up({button:"right"});
        if(add)await page.keyboard.up("Shift");
    };
    const drop=async (point,z,abort=false)=>{
        await page.mouse.move(...point);await page.mouse.down();
        await page.mouse.move(...target(z),{steps:9});
        if(abort)await page.keyboard.press("Escape");
        await page.mouse.up();
    };
    const wait=async rev=>page.waitForFunction(n=>document.querySelector("#ticker").innerText.includes("#"+n+" "),rev);
    const destination=z=>page.locator('[data-destination="'+z+'"]');
    return {room,state,btn,page,errors,find,target,stack,select,box,drop,wait,destination};
}

test("A ship's wider ends identify that stack, and its code finds the full unit name",{
    skip:!enabled,timeout:45000,
},async t=>{
    const {page,find,stack,btn,errors}=await boardGame(t);
    const zone="sea_a29";
    await find(zone);
    for(const [type,name,code] of [["battleship","Battleship","BB"],["destroyer","Destroyer","DD"]]){
        const row=page.locator('.stack[data-unit="'+type+'"]');
        assert((await row.innerText()).includes("2 × "+name+" ("+code+")"));
        const icon=row.locator("canvas");
        assert.equal(await icon.getAttribute("data-ship"),code);
        const {width,height}=await icon.boundingBox();
        assert(width>height*1.7);
        const [x,y]=stack(zone,type);
        for(const dx of [-24,24]){
            await page.mouse.move(x+dx,y);
            const tip=await page.locator("#hover").innerText();
            assert(tip.includes("2 × "+name+" ("+code+") · France (FR)"),tip);
            assert(!tip.includes(type==="battleship"?"Destroyer":"Battleship"),tip);
        }
        await page.mouse.move(x,y+18);
        const overview=await page.locator("#hover").innerText();
        assert(overview.includes("Destroyer (DD)") && overview.includes("Battleship (BB)"),overview);
    }
    await page.setViewportSize({width:796,height:1000});
    await find("sea_a44");
    const cruiser=page.locator('.slot .stack[data-unit="heavy_cruiser"]');
    const icon=await cruiser.locator("canvas").boundingBox();
    const badge=await cruiser.locator(".badge").boundingBox();
    const title=await cruiser.locator(".grow").boundingBox();
    assert(badge.y>=icon.y+icon.height-1 && badge.x+badge.width<=title.x);
    await btn("How to play").click();
    await btn("Technology, units and facilities").click();
    const summaries=page.locator(".referenceList summary:has(canvas[data-ship])");
    // A clipped list icon can conceal a gun that spills over the rim on the board.
    const spills=await summaries.locator("canvas").evaluateAll(async icons=>{
        const {paintPiece}=await import("/pieces.js");
        const pad=document.createElement("canvas");
        pad.width=176;pad.height=132;
        const ctx=pad.getContext("2d",{willReadFrequently:true});
        return icons.map(icon=>icon.dataset.piece).filter(type=>{
            ctx.clearRect(0,0,pad.width,pad.height);
            paintPiece(ctx,type,"france",88,66,144);
            ctx.clearRect(16,16,144,100);
            return ctx.getImageData(0,0,pad.width,pad.height).data.some(value=>value!==0);
        });
    });
    assert.deepEqual(spills,[]);
    const names=await summaries.allInnerTexts();
    assert.equal(names.length,16);
    for(const name of names){
        const [,code]=name.match(/\(([A-Z]{2,3})\)/);
        await page.getByLabel("Search reference").fill(code.toLowerCase());
        assert.deepEqual(await page.locator(".referenceList summary").allInnerTexts(),[name]);
    }
    assert.deepEqual(errors,[]);
});

test("Right-drag selects only eligible counters, including across tiles and in a mixed battle",{
    skip:!enabled,timeout:75000,
},async t=>{
    const {room,state,btn,page,errors,find,target,stack,box,wait,destination}=await boardGame(t);
    const gal="land_esp_galicia_and_leon",west="land_esp_western_andalucia",madrid="land_esp_madrid";
    const east="land_esp_eastern_andalucia";
    const status=page.locator("#selection");
    const bounds=(...points)=>{
        const xs=points.map(p=>p[0]),ys=points.map(p=>p[1]);
        return [[Math.min(...xs)-22,Math.min(...ys)-22],[Math.max(...xs)+22,Math.max(...ys)+22]];
    };
    const start=state().snapshot.key;
    const layout=room.layout;
    await find(gal);
    const corners=bounds(...["infantry","cavalry","fighter","artillery"].map(type=>stack(gal,type)));
    // Enclose the Basque Country defenders and a possible destination
    // without issuing a move. The preview must not include the defenders.
    const area=bounds(...corners,stack("land_esp_basque_country","infantry"),target(madrid));
    await box(...area,{preview:"4 units selected"});
    assert.match(await status.innerText(),/4 units selected/);
    assert.doesNotMatch(await page.locator(".moveUnits").innerText(),/Republicans/);
    assert.equal(await page.locator(".moveUnits .moveUnit").count(),4);
    assert.match(await destination(east).innerText(),/2 of 4/);
    assert.match(await destination(madrid).innerText(),/All 4/);
    const other=bounds(stack(west,"infantry"));
    await box(...other,{cancel:true,preview:"1 unit selected"});
    assert.match(await status.innerText(),/4 units selected/);
    await box(...other,{add:true,preview:"5 units selected"});
    assert.match(await destination(madrid).innerText(),/All 5/);
    await box(...corners,{add:true,preview:"5 units selected"});
    // Losing focus during selection must preserve the last committed box.
    await page.mouse.move(...other[0]);await page.mouse.down({button:"right"});
    await page.mouse.move(...other[1],{steps:4});
    await page.getByLabel("Find a zone or sea").focus();
    await page.mouse.up({button:"right"});
    await page.keyboard.press("Escape");
    assert.match(await status.innerText(),/5 units selected/);
    await box(...other,{preview:"1 unit selected"});
    assert.match(await btn("Deselect Infantry from Western Andalucia").innerText(),/×/);
    await box(...corners.toReversed(),{preview:"4 units selected"});
    assert.equal(room.revision,3);
    assert.equal(state().snapshot.key,start);
    assert.deepEqual(room.layout,layout);
    await page.mouse.click(...target(east));await wait(5);
    assert.deepEqual(state().movement.moves.map(o=>state().snapshot.units[o.units[0]].type).sort(),["cavalry","fighter"]);
    await btn("Cancel attack").click();await wait(6);
    await box(...bounds(...corners,...other),{preview:"5 units selected"});
    await page.mouse.click(...target(madrid));await wait(11);
    await box(...bounds(stack(east,"infantry")),{preview:"0 units selected"});
    assert.equal(await page.locator("#moveTargets").count(),0);
    // Zoom out until Madrid is a single total containing attackers and
    // defenders. Only the five Spanish Nationalists have an editable order.
    await find(madrid);
    await btn("Zoom out").click();await btn("Zoom out").click();
    await box(...bounds(target(madrid)),{preview:"5 units selected"});
    assert.match(await status.innerText(),/5 units selected/);
    assert.equal(await destination(gal).count(),1);
    assert.equal(await destination(west).count(),1);
    assert.doesNotMatch(await page.locator(".moveUnits").innerText(),/Republicans/);
    assert.equal(room.revision,11);
    await btn("Clear").click();
    await btn("Cancel attack").click();await wait(12);
    assert.equal(state().snapshot.key,start);
    assert.deepEqual(errors,[]);
});

test("Right-drag in noncombat respects stack quantities, hidden pieces and cancelled gestures",{
    skip:!enabled,timeout:60000,
},async t=>{
    const {room,state,btn,page,errors,find,target,stack,box,wait}=await boardGame(t,true);
    const eastern="land_ger_eastern_germany",berlin="land_ger_berlin";
    const initial=state().snapshot;
    await find(eastern);
    const [x,y]=stack(eastern,"infantry"),[mx,my]=stack(eastern,"militia");
    // Start directly on a unit, dragging over a second stack.
    await box([Math.floor(x),Math.floor(y)],[mx+18,my+18],{preview:"3 units selected"});
    assert.equal(room.layout.version,0);
    assert.equal(room.revision,5);
    await page.getByLabel("Selected Infantry from Eastern Germany").selectOption("1");
    assert.match(await page.locator("#selection").innerText(),/2 units selected/);
    await box([x+20,y+20],[x-20,y-20],{cancel:true});
    assert.equal(await page.getByLabel("Selected Infantry from Eastern Germany").inputValue(),"1");
    await page.mouse.click(...target(berlin));await wait(7);
    assert.deepEqual(state().movement.moves.map(o=>state().snapshot.units[o.units[0]].type).sort(),["infantry","militia"]);
    await btn("Undo").click();await wait(8);
    assert.deepEqual(state().snapshot,initial);
    await btn("Map layers").click();
    await page.getByLabel("Unit stacks",{exact:true}).uncheck();
    await box([x-20,y-20],[x+20,y+20],{preview:"0 units selected"});
    assert.equal(await page.locator("#moveTargets").count(),0);
    assert.equal(room.revision,8);
    assert.deepEqual(errors,[]);
});

test("Board movement sends only reachable stacks, supports drag-back, and restores a cancelled battle",{
    skip:!enabled,timeout:90000,
},async t=>{
    const {room,state,btn,page,errors,find,target,stack,select,drop,wait,destination}=await boardGame(t);
    const gal="land_esp_galicia_and_leon",madrid="land_esp_madrid",east="land_esp_eastern_andalucia";
    const west="land_esp_western_andalucia",nationalists="spanish_nationalists";
    const battle=z=>Object.values(state().snapshot.battles).find(b=>b.zone===z);
    const units=state().snapshot.units;
    const original=state().snapshot.key;
    const soldier=Object.keys(units).find(id=>units[id].zone===gal && units[id].type==="infantry");
    await find(gal);
    await drop(stack(gal,"infantry"),madrid,true);
    await drop(stack(gal,"infantry"),west);
    await page.getByText(/None of these units can reach/).waitFor();
    assert.equal(room.revision,3);
    await drop(stack(gal,"infantry"),madrid);await wait(4);
    assert.deepEqual(battle(madrid).attackers,[soldier]);
    assert.equal(await page.locator("dialog").isVisible(),false);
    await drop(stack(madrid,"infantry",nationalists),gal);await wait(5);
    assert.equal(state().snapshot.key,original);
    await btn("Redo").click();await wait(6);
    await btn("Return Infantry to Galicia and Leon").click();await wait(7);
    for(const type of ["infantry","artillery","cavalry","fighter"])await select(gal,type);
    assert.match(await destination(madrid).innerText(),/4/);
    assert.match(await destination(east).innerText(),/2 of 4/);
    assert.equal(await destination(west).count(),0);
    await select(gal,"fighter");
    assert.match(await page.locator("#selection").innerText(),/3 units selected/);
    await page.keyboard.down("Shift");await page.mouse.click(...stack(gal,"fighter"));await page.keyboard.up("Shift");
    assert.match(await page.locator("#selection").innerText(),/4 units selected/);
    await page.mouse.click(...target(east));await wait(9);
    assert.deepEqual(battle(east).attackers.map(id=>units[id].type).sort(),["cavalry","fighter"]);
    assert.equal(state().snapshot.units[soldier].zone,gal);
    assert.equal(await page.locator("#moveTargets").count(),0);
    await btn("Cancel attack").click();await wait(10);
    for(const type of ["infantry","artillery","cavalry","fighter"])await select(gal,type);
    await select(west,"infantry");
    assert.match(await page.locator("#selection").innerText(),/5 units selected/);
    await drop(stack(gal,"artillery"),madrid);await wait(15);
    assert.equal(battle(madrid).attackers.length,5);
    assert(battle(madrid).attackers.every(id=>state().snapshot.units[id].zone===madrid));
    assert.equal(state().snapshot.phase,"combat_movement");
    assert.equal(await page.locator(".moveHistory .moveUnit").count(),5);
    await btn("Return Infantry to Galicia and Leon").click();await wait(16);
    assert.equal(state().snapshot.units[soldier].zone,gal);
    assert.equal(battle(madrid).attackers.length,4);
    await page.reload();await btn("Redo").click();await wait(17);
    assert.equal(battle(madrid).attackers.length,5);
    await page.keyboard.press("Control+z");await wait(18);
    assert.equal(state().snapshot.key,original);
    await page.keyboard.press("Control+Shift+z");await wait(19);
    assert.equal(battle(madrid).attackers.length,5);
    await btn("Cancel attack").click();await wait(20);
    assert.equal(state().snapshot.key,original);
    assert.deepEqual(errors,[]);
});

test("Board movement handles whole and partial stacks, rail allowances, and touch controls",{
    skip:!enabled,timeout:80000,
},async t=>{
    const {room,state,btn,page,errors,find,target,stack,select,drop,wait,destination}=await boardGame(t,true);
    const eastern="land_ger_eastern_germany",berlin="land_ger_berlin",bavaria="land_ger_bavaria";
    const before=state().snapshot;
    const soldiers=Object.keys(before.units).filter(id=>before.units[id].zone===eastern && before.units[id].type==="infantry");
    assert.equal(soldiers.length,2);
    await find(eastern);
    await select(eastern,"infantry");
    await page.getByLabel("Selected Infantry from Eastern Germany").selectOption("1");
    assert.match(await page.locator("#selection").innerText(),/1 unit selected/);
    await page.keyboard.press("Escape");
    assert.equal(await page.locator("#moveTargets").count(),0);
    await drop(stack(eastern,"infantry"),berlin);await wait(7);
    assert(soldiers.every(id=>state().snapshot.units[id].zone===berlin));
    assert.equal(room.layout.version,0);
    await btn("Undo").click();await wait(8);
    assert.deepEqual(state().snapshot,before);
    await select(eastern,"infantry");
    await page.getByLabel("Selected Infantry from Eastern Germany").selectOption("1");
    await page.mouse.click(...target(bavaria));await wait(9);
    assert.equal(soldiers.filter(id=>state().snapshot.units[id].zone===bavaria).length,1);
    assert.notDeepEqual(state().snapshot.remaining.rail,before.remaining.rail);
    await btn("Undo").click();await wait(10);
    assert.deepEqual(state().snapshot,before);
    await page.setViewportSize({width:390,height:844});
    await find("land_esp_galicia_and_leon");
    await btn("Select Cavalry in Galicia and Leon").tap();
    await btn("Add units").tap();
    await page.getByLabel("Find a stack or zone").fill("Galicia");
    await page.getByRole("checkbox",{name:/Infantry.*Galicia/}).check();
    await btn("Add 1 unit").tap();
    await destination("land_esp_western_andalucia").tap();await wait(12);
    await btn("Return Cavalry to Galicia and Leon").tap();await wait(13);
    await btn("Return Infantry to Galicia and Leon").tap();await wait(14);
    assert.deepEqual(state().snapshot,before);
    assert(await page.locator("#panel").evaluate(p=>p.scrollWidth<=p.clientWidth));
    assert.deepEqual(errors,[]);
});

test("Board movement previews declarations and assembles ships without committing an intermediate order",{
    skip:!enabled,timeout:80000,
},async t=>{
    const {room,state,btn,page,errors,find,stack,select,box,drop,wait,destination}=await boardGame(t);
    const ships="sea_a44",to="sea_a35";
    await find("land_ger_eastern_germany");
    await drop(stack("land_ger_eastern_germany","infantry"),"land_pol_west_poland");
    await btn("Confirm war").waitFor();
    assert.match(await page.locator("dialog").innerText(),/Poland[\s\S]*2D12/);
    await btn("Cancel").click();
    assert.equal(room.revision,3);
    await find(ships);
    const [x,y]=stack(ships,"heavy_cruiser"),[tx,ty]=stack(ships,"naval_transport");
    await box([x-18,y-18],[tx+18,ty+18],{preview:"2 units selected"});
    await destination(to).waitFor();
    assert.match(await destination(to).innerText(),/All 2 can reach/);
    await btn("Clear").click();
    await select(ships,"heavy_cruiser");
    await select(ships,"naval_transport");
    await destination(to).waitFor();
    assert.match(await destination(to).innerText(),/2/);
    assert.equal(room.revision,3);
    await destination(to).click();await wait(4);
    const fleet=state().movement.moves[0];
    assert.equal(fleet.units.length,2);
    assert.equal(fleet.kind,"naval_route");
    assert(fleet.units.every(id=>state().snapshot.units[id].zone===to));
    await btn("Return Naval Transport to A44").click();await wait(5);
    assert.equal(state().movement.moves[0].units.length,1);
    await btn("Redo").click();await wait(6);
    await btn("Cancel moves").click();await wait(7);
    assert(fleet.units.every(id=>state().snapshot.units[id].zone===ships));
    await find("land_ger_eastern_germany");
    await drop(stack("land_ger_eastern_germany","infantry"),"land_pol_west_poland");
    await btn("Confirm war").waitFor();
    assert.match(await page.locator("dialog").innerText(),/2 units ordered to West Poland/);
    await btn("Confirm war").click();await wait(9);
    const rolls=room.journal().flatMap(r=>r.events);
    assert.deepEqual(rolls.map(r=>r.nation),["great_britain","france"]);
    const tray=await checkRolls(page,rolls);
    assert.equal(await tray.locator(".resultDie").count(),4);
    assert.deepEqual(await tray.locator(".rollOutcome").allInnerTexts(),rolls.map(r=>"+"+(r.after-r.before)+" IPP"));
    await tray.getByRole("button",{name:"Done"}).click();
    const attackers=()=>Object.values(state().snapshot.battles).find(b=>b.zone==="land_pol_west_poland").attackers;
    assert.equal(attackers().length,2);
    await btn("Recall reinforcements").click();await wait(10);
    assert.equal(attackers().length,1);
    assert.equal(room.journal().filter(entry=>entry.events.length).length,1);
    await btn("Redo").click();await wait(11);
    assert.equal(attackers().length,2);
    assert.deepEqual(errors,[]);
});

async function productionTable(t,prepare){
    const folder=mkdtempSync(join(tmpdir(),"world-production-"));
    const start=()=>serve({folder,hotseat:true,port:0});
    let app,browser;
    t.after(async()=>{
        await browser?.close();await app?.close();
        rmSync(folder,{recursive:true,force:true});
    });
    const request=Engine.prototype.request;
    const setup=prepare && t.mock.method(Engine.prototype,"request",async function(command){
        const result=await request.call(this,command);
        if(command.op!=="open")return result;
        const save=await request.call(this,{op:"save"});
        prepare(save.state);
        return {...result,...await request.call(this,{op:"restore",save})};
    });
    try{app=await start();}finally{setup?.mock.restore();}
    browser=await require("playwright").chromium.launch({
        channel:process.env.GWRL_BROWSER_CHANNEL||undefined,headless:true,timeout:18000,
        args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    const p=await browser.newPage({viewport:{width:1440,height:984}});
    const errors=[];
    p.on("pageerror",error=>errors.push(error.message));
    p.setDefaultTimeout(10000);
    const click=name=>p.getByRole("button",{name,exact:true}).click();
    const modal=p.locator("dialog");
    const item=type=>p.locator('[data-build="'+type+'"]');
    const site=id=>p.locator('[data-site="'+id+'"]');
    const group=title=>expandProduction(p,title);
    const confirm=async(name="Confirm")=>{
        const revision=app.room.revision+1;
        await modal.getByRole("button",{name,exact:true}).click();
        await p.waitForFunction(n=>document.querySelector("#ticker").innerText.includes("#"+n+" "),revision);
    };
    const builds=type=>Object.values(app.room.position.snapshot.construction).filter(b=>b.type===type);
    const cash=(who="germany")=>app.room.position.snapshot.nations[who].cash;
    const shot=async name=>{
        if(process.env.GWRL_BROWSER_SHOTS)await p.screenshot({path:join(process.env.GWRL_BROWSER_SHOTS,"production-"+name+".png")});
    };
    const restart=async()=>{await app.close();app=await start();};
    return {app,p,click,modal,item,site,group,confirm,builds,cash,shot,errors,restart};
}

test("Diplomacy separates pact offers and war targets without hiding required replies",{
    skip:!enabled,timeout:65000,
},async t=>{
    const {app,p,click,group,confirm,modal,shot,errors}=await productionTable(t);
    const state=()=>app.room.state(HOTSEAT);
    await p.goto(app.local);
    const panel=await group("Diplomacy");
    const submenu=name=>p.locator('.diplomacyGroup[data-group="'+name+'"]');
    const offer=submenu("Offer pact"),war=submenu("Declare war");
    const offers=state().offers.filter(a=>a.kind==="world_offer_pact");
    const attacks=state().offers.filter(a=>a.kind==="politics_declare_war");
    assert(offers.length>1 && attacks.length>offers.length);
    for(const [sub,kind,list] of [[offer,"world_offer_pact",offers],[war,"politics_declare_war",attacks]]){
        assert.equal(await sub.locator(".groupCount").innerText(),String(list.length));
        assert.equal(await sub.locator('[data-order="'+kind+'"]').count(),list.length);
        assert.equal(await sub.locator("button:visible").count(),0);
    }
    assert.equal(await panel.locator(".diplomacyGroup").count(),2);
    const start=app.room.revision;
    await p.waitForFunction(()=>{
        const view=document.querySelector("#pane").getBoundingClientRect();
        return [...document.querySelectorAll(".diplomacyGroup summary")].every(s=>{
            const r=s.getBoundingClientRect();return r.top>=view.top && r.bottom<=view.bottom;
        });
    });
    await shot("diplomacy");
    await offer.locator("summary").press("Enter");
    assert.equal(await offer.locator("button:visible").count(),offers.length);
    assert.equal(await war.locator("button:visible").count(),0);
    await click("Japan · Offer Japanese–Soviet non-aggression to USSR");
    assert.match(await modal.innerText(),/JAPAN[\s\S]*To USSR/i);
    await click("Cancel");
    await war.locator("summary").press("Space");
    assert.equal(await offer.locator("button:visible").count(),0);
    const targets=war.locator(".warTarget");
    assert.deepEqual(await targets.evaluateAll(buttons=>buttons.map(b=>b.dataset.nation+"/"+b.dataset.target).sort()),
        attacks.map(a=>a.nation+"/"+a.params.target).sort());
    await click("Germany · Declare war on USA");
    await p.getByRole("button",{name:"Confirm war"}).waitFor();
    assert.match(await modal.innerText(),/GERMANY[\s\S]*Declare war on USA/i);
    await click("Cancel");
    assert.equal(app.room.revision,start);
    const category=p.getByLabel("Order category"),filter=p.getByLabel("Filter orders");
    await category.selectOption("Diplomacy");
    await filter.fill("offer pact");
    assert.equal(await war.count(),0);
    assert.equal(await offer.locator("button:visible").count(),offers.length);
    await filter.fill("declaration of war");
    assert.equal(await offer.count(),0);
    assert.equal(await war.locator("button:visible").count(),attacks.length);
    await filter.fill("");
    await p.getByLabel("Order nation").selectOption("japan");
    assert.equal(await war.locator(".warNation").innerText(),"Japan");
    assert.equal(await offer.locator("button:visible").count(),1);
    await p.getByLabel("Order nation").selectOption("");
    await category.selectOption("");
    await p.getByLabel("Order nation").selectOption("ussr");
    assert.equal(await offer.locator("button:visible").count(),1);
    assert.equal(await war.count(),0);
    await p.getByLabel("Order nation").selectOption("");
    for(const [width,height] of [[390,844],[320,640],[844,390],[1280,800]]){
        await p.setViewportSize({width,height});
        const overflow=await panel.evaluate(d=>[d,...d.querySelectorAll("summary,.warTargets,.order,.diplomacyGroup")]
            .filter(e=>e.scrollWidth>e.clientWidth+1).map(e=>e.className));
        assert.deepEqual(overflow,[],String(width));
    }
    await click("Skip research");await confirm("Skip research");
    await click("End phase");await confirm("End phase");
    await category.selectOption("Diplomacy");
    assert.equal(await p.locator(".diplomacyGroup[open]").count(),0);
    await war.locator("summary").click();
    await click("CCP · Declare war on Japan");
    await modal.getByText(/chance to declare first/).waitFor();
    await confirm();
    assert.equal(state().snapshot.prompt,"politics_declaration_priority");
    assert.equal(await p.locator(".diplomacyGroup").count(),0);
    await p.locator('[data-order="politics_priority_decline"]').waitFor();
    assert(await p.locator('[data-order="politics_priority_declare"]:visible').count());
    assert.deepEqual(errors,[]);
});

test("Diplomats, pact offers and declarations share a category and keep their own orders",{
    skip:!enabled,timeout:45000,
},async t=>{
    const {app,p,group,modal,click,errors}=await productionTable(t);
    const {room}=app;
    const {offers,revision}=room.state(HOTSEAT);
    const war=offers.find(a=>a.kind==="politics_declare_war" && a.nation==="germany" && a.params.target==="great_britain");
    await room.select(HOTSEAT,{index:war.index,revision});
    const expected=room.state(HOTSEAT).offers.filter(a=>a.kind==="world_diplomacy");
    assert(expected.length);
    await p.goto(app.local);
    const diplomacy=await group("Diplomacy");
    assert.equal(await p.locator('details.productionGroup[data-group^="Diplomacy"]').count(),1);
    assert.deepEqual(await diplomacy.locator(".diplomacyGroup").evaluateAll(items=>items.map(e=>e.dataset.group)),
        ["Send a diplomat","Offer pact","Declare war"]);
    const diplomats=await group("Send a diplomat");
    const options=diplomats.locator('[data-order="world_diplomacy"]');
    assert.equal(await options.count(),expected.length);
    assert.equal(await diplomacy.locator(".warTarget:visible").count(),0);
    await options.first().click();
    await modal.getByRole("button",{name:"Roll D12"}).waitFor();
    await click("Cancel");
    assert.equal(room.revision,revision+1);
    await group("Offer pact");
    assert.equal(await options.first().isVisible(),false);
    assert.deepEqual(errors,[]);
});

test("Production groups purchases, then asks for a legal site, facing or sea access",{
    skip:!enabled,timeout:110000,
},async t=>{
    const {app,p,click,modal,item,site,group,confirm,builds,cash,shot,errors,restart}=await productionTable(t);
    await p.setViewportSize({width:1366,height:769});
    await p.goto(app.local);
    const first=p.locator(".productionGroup");
    await first.first().waitFor();
    assert.equal(await p.locator(".productionGroup[open]").count(),0);
    assert.equal(await p.locator("#pane button.order:visible").count(),0);
    assert.match(await p.getByLabel("Order category").innerText(),/Facilities \(14\)/);
    assert.equal(await p.locator("#pane").evaluate(pane=>pane.scrollTop),0);
    await p.getByLabel("Filter orders").fill("Eastern Germany");
    await item("medium_factory").click();
    assert.deepEqual(await p.locator(".buildSite b").allTextContents(),["Eastern Germany"]);
    await p.keyboard.press("Escape");
    assert.equal(await p.getByLabel("Filter orders").inputValue(),"Eastern Germany");
    await p.getByLabel("Filter orders").fill("");
    await group("Research");
    await p.locator(".technologyChoice").filter({hasText:"Radar"}).click();
    await group("Facilities");
    const facilities=p.locator('[data-group="Facilities"]');
    assert.equal(await p.locator(".productionGroup[open]").count(),1);
    assert.deepEqual(await facilities.locator(".facilityChoice:visible b").allTextContents(),
        ["Minor Factory","Medium Factory","Major Factory"]);
    assert.equal(await item("medium_factory").count(),1);
    assert.equal(await item("fortification").count(),1);
    assert.equal(await facilities.locator(".facilityChoice").count(),14);
    await shot("factories");
    await item("medium_factory").click();
    assert.deepEqual(await p.locator(".buildSite b").allTextContents(),["Bavaria","Berlin","Eastern Germany","Western Germany"]);
    await shot("sites");
    // The center of the initial camera is Berlin. A site click only opens a review.
    const map=await p.locator("#board").boundingBox();
    await p.mouse.click(map.x+map.width/2,map.y+map.height/2);
    await modal.waitFor();
    assert.match(await modal.innerText(),/Medium Factory[\s\S]*Berlin[\s\S]*7 \/ 7 IPP[\s\S]*13 IPP/);
    await click("Cancel");
    assert.equal(app.room.revision,1);
    assert.equal(cash(),20);
    await site("land_ger_bavaria").click();
    await confirm();
    assert.equal(cash(),13);
    assert.equal(builds("medium_factory").length,1);
    assert.equal(builds("medium_factory")[0].site,"land_ger_bavaria");
    assert.deepEqual(builds("medium_factory")[0].remaining,[7]);
    assert.equal(await p.locator('.technologyChoice[aria-pressed="true"]').count(),1);
    await click("Clear");
    await group("Defenses");
    await item("fortification").click();
    assert.equal(await p.locator(".buildSite").count(),5);
    await site("land_ger_eastern_germany").click();
    assert.equal(await p.locator(".buildFacing").count(),6);
    await p.locator(".buildFacing").filter({hasText:"West Poland"}).click();
    assert.match(await modal.innerText(),/Eastern Germany facing West Poland/);
    await shot("fort");
    await confirm();
    assert.equal(cash(),8);
    assert.deepEqual(builds("fortification")[0].borders,["land_pol_west_poland"]);
    assert.equal(builds("fortification")[0].site,"land_ger_eastern_germany");
    await item("fortification").click();
    await site("land_ger_eastern_germany").click();
    assert.equal(await p.locator(".buildFacing").filter({hasText:"West Poland"}).count(),0);
    await p.keyboard.press("Escape");
    await site("land_ger_berlin").waitFor();
    await click("Cancel build");
    await item("coastal_artillery").click();
    await site("land_ger_western_germany").click();
    assert.deepEqual(await p.locator(".buildFacing b").allTextContents(),["Facing A11","Facing A12"]);
    await click("Cancel build");
    await p.setViewportSize({width:390,height:844});
    await group("Factories");
    await item("medium_factory").click();
    assert(await p.locator("#pane").evaluate(n=>n.scrollWidth<=n.clientWidth && n.scrollHeight<=n.clientHeight));
    await click("Cancel build");
    await group("Ports and yards");
    await item("minor_port").click();
    await site("land_ger_western_germany").click();
    assert.equal(await p.locator(".buildFacing").count(),3);
    await shot("port");
    await p.locator(".buildFacing").filter({hasText:"A11 and A12"}).click();
    assert.match(await modal.innerText(),/Western Germany facing A11 and A12/);
    await confirm();
    assert.equal(cash(),5);
    assert.deepEqual(builds("minor_port")[0].borders,["sea_a11","sea_a12"]);
    await group("Land units");
    const infantry=p.locator('[data-order="economy_purchase"]').filter({hasText:/^Infantry3 IPP/});
    await infantry.click();await confirm();
    assert.equal(cash(),2);
    assert.equal(builds("infantry").length,1);
    assert.equal(await infantry.count(),0);
    await restart();
    assert.deepEqual(builds("minor_port")[0].borders,["sea_a11","sea_a12"]);
    assert.equal(builds("medium_factory")[0].site,"land_ger_bavaria");
    assert.equal(cash(),2);
    assert.deepEqual(errors,[]);
});

test("Production keeps payment plans and repair amounts inside the purchase",{
    skip:!enabled,timeout:70000,
},async t=>{
    const factory="setup_germany_land_ger_berlin_major_factory_1";
    const {app,p,click,modal,item,site,group,confirm,builds,cash,shot,errors}=await productionTable(t,state=>{
        state.nations.germany.technology_stages.improved_construction=4;
        state.facilities[factory].damage=3;
    });
    await p.goto(app.local);
    const ships=await group("Ships");
    const battleship=ships.locator(".order").filter({hasText:"Battleship"});
    assert.equal(await battleship.count(),1);
    await p.getByLabel("Filter orders").fill("bb");
    const filtered=await p.locator(".order").allInnerTexts();
    assert.equal(filtered.length,2);
    assert(filtered.every(title=>title.includes("Battleship (BB)")));
    await p.getByLabel("Filter orders").fill("");
    await group("Ships");
    await battleship.click();
    assert.match(await modal.innerText(),/Battleship \(BB\)/);
    const plan=modal.getByLabel("Payment plan");
    const quantity=modal.getByLabel("Quantity");
    await quantity.selectOption("2");
    assert.match(await modal.innerText(),/10 \/ 10 \/ 10 IPP/);
    await plan.selectOption("1");
    assert.equal(await quantity.count(),0);
    assert.match(await modal.innerText(),/Treasury after payment\s*8 IPP/);
    await shot("ship-plan");
    await click("Cancel");
    const repairs=await group("Repairs");
    await repairs.locator(".order").filter({hasText:"Berlin"}).click();
    await modal.getByLabel("Repair amount").selectOption("1");
    await confirm();
    assert.equal(cash(),18);
    const save=await app.room.engine.request({op:"save"});
    assert.equal(save.state.repairs["repair_"+factory].remaining_damage,2);
    await group("Facilities");
    await item("medium_factory").click();
    await site("land_ger_bavaria").click();
    await plan.selectOption("1");
    assert.match(await modal.innerText(),/Bavaria[\s\S]*14 IPP[\s\S]*4 IPP/);
    await confirm();
    assert.equal(cash(),4);
    assert.deepEqual(builds("medium_factory")[0].remaining,[]);
    assert.deepEqual(errors,[]);
});

test("Production filters large site lists and preserves railroad consent and separate treasuries",{
    skip:!enabled,timeout:100000,
},async t=>{
    const {app,p,modal,item,group,confirm,cash,shot,errors}=await productionTable(t);
    const {room}=app;
    const advanceTo=async nation=>{
        for(let i=0;i<100;i++){
            const {snapshot:s,revision,offers}=room.state(HOTSEAT);
            if(s.turn===nation && s.phase==="production" && !s.prompt)return;
            const eligible=offers.filter(a=>!a.interrupt);
            const action=eligible.find(a=>a.kind==="end_phase")||eligible.find(a=>a.kind==="economy_finish_research")
                ||eligible.find(a=>a.kind==="economy_place")||eligible[0];
            await room.select(HOTSEAT,{revision,index:action.index});
        }
        assert.fail("Did not reach "+nation);
    };
    await advanceTo("ussr");
    const before=cash("ussr");
    await p.goto(app.local);
    await group("Facilities");
    await group("Railroads");
    await item("railroad").click();
    const filter=p.getByLabel("Filter building locations");
    await filter.fill("Amur");
    await p.locator('[data-site="land_usr_amur"]').click();
    await p.locator(".buildFacing").filter({hasText:"Eastern Manchuria"}).click();
    assert.match(await modal.innerText(),/Japan must agree/);
    await confirm("Request permission");
    assert.equal(cash("ussr"),before);
    assert.equal(room.position.snapshot.actor,"japan");
    await p.locator('[data-order="economy_decline_rail"]').click();
    await confirm();
    assert.equal(cash("ussr"),before);
    await p.goto("about:blank");
    await advanceTo("great_britain");
    const treasury=cash("great_britain"),anzac=cash("anzac");
    await p.goto(app.local);
    await group("Facilities");
    await group("Bases");
    assert.equal(await item("airbase").count(),3);
    await shot("shared");
    await p.getByLabel("Order nation").selectOption("anzac");
    assert.equal(await item("airbase").count(),1);
    await item("airbase").click();
    await filter.fill("No such place");
    assert.equal(await p.locator(".buildSite").count(),0);
    await filter.fill("tasMANia");
    assert.equal(await p.locator(".buildSite").count(),1);
    await shot("location-search");
    await p.locator(".buildSite").click();
    assert.match(await modal.innerText(),/ANZAC[\s\S]*Tasmania/);
    await confirm();
    assert.equal(cash("anzac"),anzac-3);
    assert.equal(cash("great_britain"),treasury);
    assert.deepEqual(errors,[]);
});

test("An interrupt between research dice preserves the first result and stops the rest",{
    skip:!enabled,timeout:70000,
},async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-research-"));
    const app=await serve({folder,port:0});
    let browser;
    t.after(async()=>{
        await browser?.close();await app.close();
        rmSync(folder,{recursive:true,force:true});
    });
    const {room}=app;
    const {players}=await room.start({count:3,settings:{research:"low"}});
    const {key}=room.claim({name:"Comintern",invite:players[1].invite});
    browser=await require("playwright").chromium.launch({
        channel:process.env.GWRL_BROWSER_CHANNEL||undefined,headless:true,timeout:18000,
        args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    const p=await browser.newPage({viewport:{width:800,height:1000}});
    p.setDefaultTimeout(11000);
    const click=name=>p.getByRole("button",{name,exact:true}).click();
    const tech=name=>p.locator(".technologyChoice").filter({hasText:name});
    await p.goto(app.local+"/#join="+players[0].invite);
    await p.getByLabel("Player name").fill("Axis");
    await click("Join table");
    await expandProduction(p,"Research");
    await tech("Radar").click();
    await tech("Heavy Armor").click();
    await tech("Jet Fighters").click();
    const count=p.locator('.technologyChoice[aria-pressed="true"]');
    assert.equal(await count.count(),3);
    assert.match(await tech("Radar").innerText(),/7 or less/);
    let sent=0;
    await p.route("**/api/order",async route=>{
        if(++sent===2){
            const {revision,offers}=room.state(2);
            const reply=offers.find(a=>a.kind==="world_offer_pact" && a.nation==="ussr");
            await room.exclusive(()=>room.select(key,{revision,index:reply.index}));
        }
        await route.continue();
    });
    await click("Roll 3 dice");
    await p.getByRole("heading",{name:"Research results"}).waitFor();
    assert.equal(sent,2);
    assert.equal(room.revision,3);
    assert.equal(await p.locator(".researchResult").count(),1);
    assert.match(await p.locator("dialog").innerText(),/Radar[\s\S]*7 or less[\s\S]*position has changed/i);
    assert.deepEqual(room.journal().map(r=>r.action.kind),["world_offer_pact","economy_research"]);
    await click("Done");
    await p.locator('[data-order="world_accept_pact"]').click();
    await p.locator("dialog .dialogActions button:last-child").click();
    await p.getByText("2 research rolls left",{exact:true}).waitFor();
    await expandProduction(p,"Research");
    assert.equal(await count.count(),0);
    assert.equal(await tech("Radar").count(),0);
    await tech("Heavy Armor").click();
    await p.getByLabel("Filter orders").fill("Infantry");
    await p.locator('[data-order="economy_purchase"]').filter({hasText:/^Infantry3 IPP/}).first().click();
    await p.locator("dialog .dialogActions button:last-child").click();
    await p.locator("#turnNotice").filter({hasText:"17 IPP"}).waitFor();
    await p.getByLabel("Filter orders").fill("");
    assert.equal(await tech("Heavy Armor").getAttribute("aria-pressed"),"true");
    await click("Roll 1 die");
    await p.getByRole("heading",{name:"Research results"}).waitFor();
    assert.equal(room.journal()[0].events[0].technology,"heavy_armor");
    assert.equal(room.state(1).snapshot.nations.germany.research,1);
});

test("A local host and remote players can fight, reconnect and replace a seat",{
    skip:!enabled,timeout:150000,
},async t=>{
    const {chromium}=require("playwright");
    const folder=mkdtempSync(join(tmpdir(),"world-browser-"));
    const key=join(folder,"test.key"),cert=join(folder,"test.crt");
    let app, browser;
    const failures=[],requests=[];
    t.after(async()=>{
        await browser?.close();
        await app?.close();
        rmSync(folder,{recursive:true,force:true});
    });
    execFileSync("openssl",["req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj",
        "/CN=localhost","-keyout",key,"-out",cert],{timeout:10000,stdio:"ignore"});
    const proxy=createServer({cert:readFileSync(cert),key:readFileSync(key)},(req,res)=>{
        requests.push(req.url);
        if (!app) {res.writeHead(503).end();return;}
        const upstream=request(app.local+req.url,{method:req.method,headers:{
            ...req.headers,"x-forwarded-for":"127.0.0.1","x-forwarded-proto":"https",
        }},reply=>{
            res.writeHead(reply.statusCode,reply.headers);
            reply.pipe(res);
        });
        upstream.on("error",()=>res.destroy());
        res.on("close",()=>upstream.destroy());
        req.pipe(upstream);
    });
    await new Promise((resolve,reject)=>proxy.once("error",reject).listen(0,"127.0.0.1",resolve));
    t.after(async()=>{
        proxy.closeAllConnections();
        await new Promise(resolve=>proxy.close(resolve));
    });
    const publicOrigin="https://127.0.0.1:"+proxy.address().port;
    const start=()=>serve({folder,port:0,publicOrigin});
    app=await start();
    browser=await chromium.launch({channel:process.env.GWRL_BROWSER_CHANNEL || undefined,headless:true,
        timeout:18000,args:["--disable-gpu","--disable-background-networking","--renderer-process-limit=2"]});
    const open=async (mobile=false)=>{
        const context=await browser.newContext({ignoreHTTPSErrors:true,
            viewport:mobile?{width:390,height:844}:{width:1440,height:910},isMobile:mobile,hasTouch:mobile});
        const p=await context.newPage();
        p.setDefaultTimeout(12500);
        p.on("pageerror",e=>failures.push(e.message));
        return p;
    };
    const photo=async(p,id)=>{
        if(process.env.GWRL_BROWSER_SHOTS)
            await p.screenshot({path:join(process.env.GWRL_BROWSER_SHOTS,id+".png"),timeout:6500});
    };
    const click=async(p,name)=>p.getByRole("button",{name,exact:true}).first().click();
    const active=p=>p.waitForSelector("#game:not([hidden]) #active strong");
    const accept=async(p,link,name,disconnect=false)=>{
        await p.goto(link);
        await p.getByRole("heading",{name:"Take your seat"}).waitFor();
        await p.getByLabel("Player name").fill(name);
        if(disconnect)await p.route("**/api/state",r=>r.fulfill({status:503,json:{error:"Paused"}}),{times:1});
        await click(p,"Join table");
        if(disconnect){
            await p.getByRole("heading",{name:"Seat saved"}).waitFor();
            assert.equal(new URL(p.url()).hash,"");
            assert(app.room.roster().some(r=>r.name===name));
            await click(p,"Reconnect");
        }
        await active(p);
        assert.equal(new URL(p.url()).hash,"");
        assert.equal(await p.locator("#people").innerText(),name);
    };
    const revision=async(p,n)=>p.waitForFunction(v=>document.querySelector("#ticker").innerText.includes("#"+v+" "),n);
    const confirm=async(p,selector,quantity=1,completed=quantity)=>{
        const next=app.room.revision+completed;
        await selector.click();
        if(quantity>1) {
            await p.getByLabel("Quantity").selectOption(String(quantity));
            if (app.room.position.snapshot.phase==="production"){
                assert.match(await p.locator("dialog").innerText(),/11 IPP/);
                await photo(p,"quantity");
            }
        }
        await p.locator("dialog .dialogActions button:last-child").click();
        await revision(p,next);
    };
    const order=(p,fragment)=>p.locator("#pane button.order").filter({hasText:fragment}).first();
    const end=p=>confirm(p,p.locator("#phaseActions button.primary"));
    const host=await open();
    await host.goto(app.adminURL);
    await host.waitForSelector("form");
    assert.equal(await host.getByLabel("Hotseat · Play all sides in one tab").count(),0);
    await photo(host,"host");
    const railNote=host.locator("form .ruleNote").filter({hasText:"RCL-117"});
    await railNote.locator("summary").click();
    assert.match(await railNote.innerText(),/Open[\s\S]*Commonwealth[\s\S]*Sydney/);
    await host.getByLabel("Australian strategic rail",{exact:true}).selectOption("separate");
    await photo(host,"setup-rulings");
    await railNote.locator("summary").click();
    const lookup=host.getByLabel("Filter table rulings");
    const passage=host.getByRole("group",{name:"Soviet and German ships in neutral Danish Straits"});
    await lookup.fill("Q-047");
    await lookup.press("Enter");
    assert.equal(app.room.revision,0);
    assert.equal(await host.locator("form .ruling:visible").count(),1);
    assert(await passage.getByLabel("Warships only").isChecked());
    await passage.getByLabel("Allow transports too").check();
    await host.locator("form .ruleNote:visible summary").click();
    assert.match(await host.locator("form").innerText(),/A12[\s\S]*Warship definition/);
    await photo(host,"setup-denmark");
    await lookup.fill("absent topic");
    await host.getByText("No matching rulings.").waitFor();
    await lookup.fill("RCL-118");
    assert(await passage.getByLabel("Allow transports too").isChecked());
    await passage.getByLabel("Warships only").check();
    await lookup.fill("Q-076");
    await host.setViewportSize({width:390,height:844});
    const sailing=host.getByRole("group",{name:"Combat sailing to a quiet sea"});
    await sailing.getByLabel(/a recovery flight/).check();
    await host.locator("form .ruleNote:visible summary").click();
    assert.match(await host.locator("form").innerText(),/Q-076 open[\s\S]*A42/);
    assert(await host.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
    await photo(host,"setup-recovery");
    await host.setViewportSize({width:1440,height:910});
    await lookup.fill("");
    assert(!await passage.isVisible());
    assert.equal(await host.getByLabel("Australian strategic rail",{exact:true}).inputValue(),"separate");
    const combat=host.getByRole("checkbox",{name:"Resolve forced combat steps automatically"});
    await host.getByText("Individual island assignments",{exact:true}).click();
    await host.getByLabel("Fiji",{exact:true}).selectOption("great_britain");
    await host.getByText("Individual island assignments",{exact:true}).click();
    assert.equal(await combat.isChecked(),false);
    await combat.check();
    await combat.uncheck();
    const players=host.getByRole("combobox",{name:"Players",exact:true});
    await players.selectOption("9");
    assert.equal(await host.getByLabel("France",{exact:true}).inputValue(),"9");
    assert.equal(await host.getByLabel("CCP",{exact:true}).inputValue(),"7");
    await players.selectOption("2");
    await click(host,"Create table and invitations");
    await host.waitForSelector("#players .lobbySeat");
    assert.equal(app.room.config.settings.naval_purpose,"committed");
    const readInvite=async (host,id)=>{
        // Read what the user actually copies, never print the link.
        await host.evaluate(()=>Object.defineProperty(navigator,"clipboard",{
            configurable:true,value:{writeText:async text=>{window.copiedInvite=text;}},
        }));
        await host.locator(".lobbySeat").nth(id-1).getByRole("button",{name:"Copy invite"}).click();
        const link=await host.evaluate(()=>window.copiedInvite);
        assert(new URL(link).origin===publicOrigin && link.includes("/#join="));
        return link;
    };
    const a=await open(),b=await open(true);
    const link=await readInvite(host,1);
    assert(!link.includes(app.room.hostKey));
    await accept(a,link,"Ada");
    const secondLink=await readInvite(host,2);
    await accept(b,secondLink,"Bo",true);
    const claims=()=>requests.filter(path=>path==="/api/claim").length;
    await b.goto(secondLink);
    await click(b,"Resume saved seat");
    await active(b);
    assert.equal(await b.locator("#people").innerText(),"Bo");
    assert.equal(claims(),2,"Reopening the invitation tried to consume it again");
    await expandProduction(a,"Research");
    await a.waitForSelector('#pane button.order:has-text("Advanced Artillery")');
    const contained=async p=>{
        const overflow=await p.evaluate(()=>["header","pane","phaseActions","mapOrders","ticker","tabs","gameBody"].filter(id=>{
            const r=document.getElementById(id).getBoundingClientRect();
            return r.right>innerWidth+1 || r.left< -1 || r.bottom>innerHeight+1;
        }));
        assert.deepEqual(overflow,[]);
    };
    await contained(a);await contained(b);
    assert.match(await a.locator("#pane").innerText(),/3 research rolls left/);
    await photo(a,"opening"); await photo(b,"phone");
    await b.locator("#people").click();
    await b.getByText("Table rulings",{exact:true}).click();
    const rules=b.locator(".tableRules");
    const filter=rules.getByLabel("Filter table rulings");
    await filter.fill("rcl-117");
    assert.equal(await rules.locator(".ruling:visible").count(),1);
    assert.match(await rules.innerText(),/Separate · 1 per turn/);
    await rules.locator("summary:visible").click();
    assert.match(await rules.innerText(),/Sydney/);
    assert(await rules.evaluate(n=>n.scrollWidth<=n.clientWidth+1));
    await photo(b,"phone-rulings");
    await filter.fill("RCL-099");
    assert.match(await rules.innerText(),/Fix in v4.4/);
    await filter.fill("Q-072");
    await rules.locator("summary:visible").click();
    assert.match(await rules.innerText(),/Lose the unused advance[\s\S]*Call to Arms/);
    await filter.fill("Q-073");
    await rules.locator("summary:visible").click();
    assert.match(await rules.innerText(),/absorbing power[\s\S]*Spanish Nationalists/);
    for(const [id,pattern] of [["Q-071",/Germany controls Vichy/],["Q-074",/bombers may fly on/],
        ["Q-075",/fighter scrambles from London/],["Q-076",/fighter launches from a carrier/]]){
        await filter.fill(id);
        assert.equal(await rules.locator("summary:visible").count(),1);
        await rules.locator("summary:visible").click();
        assert.match(await rules.innerText(),pattern);
        assert(await rules.evaluate(n=>n.scrollWidth<=n.clientWidth+1));
    }
    await filter.fill("NoSuchRuling");
    assert.match(await rules.innerText(),/No matching rulings/);
    await filter.fill("RCL-118");
    assert.equal(await rules.locator(".ruling:visible").count(),1);
    await filter.fill("Q-047");
    assert.match(await rules.innerText(),/RCL-118/);
    await rules.locator("summary:visible").click();
    await rules.getByRole("button",{name:"A12",exact:true}).click();
    assert.equal(await b.locator(".zoneName").innerText(),"A12");
    assert.match(await b.locator("#pane").innerText(),/Naval Transport/);
    await b.getByText("Table rulings for A12",{exact:true}).click();
    await b.locator("#pane .ruleNote summary").filter({hasText:"RCL-118"}).click();
    await b.locator("#pane .ruleNote").scrollIntoViewIfNeeded();
    await photo(b,"ships-rule");
    await b.locator("#pane .ruleNote").getByRole("button",{name:"A10",exact:true}).click();
    assert.equal(await b.locator(".zoneName").innerText(),"A10");
    const openArea=async name=>{
        const field=b.getByLabel("Find a zone or sea");
        await field.fill(name);
        await field.press("Enter");
        await b.getByText("Table rulings for "+name,{exact:true}).click();
    };
    await openArea("Fiji");
    assert.match(await b.locator("#pane .ruling").innerText(),/Fiji at setup[\s\S]*Great Britain/);
    await openArea("Haiti");
    assert.match(await b.locator("#pane .ruling").innerText(),/Hispaniola rail[\s\S]*North America/);
    assert.equal(app.room.revision,1);
    await click(b,"Nations");
    const showNation=async(p,id)=>{
        await p.locator("#pane button.nation").filter({hasText:new RegExp("^"+id)}).first().click();
        await p.getByRole("heading",{name:id,exact:true}).waitFor();
        await p.getByText("National rules",{exact:true}).click();
        await p.getByText("War declarations and Home Country",{exact:true}).click();
        await p.locator("dialog .relations .tokens button").first().waitFor();
        const modal=p.locator("dialog");
        assert(!/undefined|NaN|\[object Object\]/.test(await modal.innerText()));
        assert(await modal.evaluate(n=>n.scrollWidth<=n.clientWidth+1));
        return modal;
    };
    const usa=await showNation(b,"USA");
    assert.match(await usa.innerText(),/Research technology at major factories/);
    assert.match(await usa.innerText(),/Reach 63 IPP/);
    await photo(b,"national");
    await b.keyboard.press("Escape");
    await click(a,"Nations");
    const germany=await showNation(a,"Germany");
    assert.equal(await germany.locator(".relations .tokens button").count(),4);
    await germany.locator(".relations button").filter({hasText:"Declare war on USA"}).click();
    await a.getByRole("button",{name:"Confirm war"}).waitFor();
    await click(a,"Cancel");
    assert.equal(app.room.revision,1);
    await click(a,"Orders");
    await click(b,"How to play");await click(b,"Technology, units and facilities");
    const library=b.locator("#dialog .referenceList");
    assert.equal(await library.locator("details").count(),84);
    const drawings=await library.locator("canvas[data-piece]").evaluateAll(icons=>icons.map(c=>{
        const data=c.getContext("2d").getImageData(0,0,c.width,c.height).data;
        return [...data.filter((v,i)=>i%4===3&&v>127)].length>200?c.toDataURL():null;
    }));
    assert(!drawings.includes(null),"A piece has no visible shape");
    assert.equal(new Set(drawings).size,68,"Repeated or missing unit or facility icon");
    assert(!/undefined|NaN|null/.test(await library.textContent()));
    const referenceSearch=b.getByLabel("Search reference");
    const findShips=async query=>{
        await referenceSearch.fill(query);
        return library.locator("canvas[data-piece]").evaluateAll(xs=>xs.map(x=>x.dataset.piece));
    };
    const warships=await findShips("Warships");
    assert.equal(warships.length,14);
    assert(warships.includes("submarine") && !warships.some(id=>id.endsWith("transport")));
    const surface=await findShips("Surface Ship");
    assert.equal(surface.length,13);
    assert(surface.includes("naval_transport") && surface.includes("attack_naval_transport"));
    assert(!surface.some(id=>id.includes("submarine")));
    assert.deepEqual(await findShips("Surface warships"),warships.filter(id=>surface.includes(id)));
    assert.equal((await findShips("Capital ships")).length,4);
    assert((await findShips("armour")).includes("light_armor"));
    await referenceSearch.fill("Naval transport");
    await library.locator('summary:has([data-piece="naval_transport"])').click();
    assert.match(await library.innerText(),/Surface Ship · Naval Transport[\s\S]*cannot escort/);
    await photo(b,"transport-class");
    await b.getByLabel("Search reference").fill("logistics");
    await library.locator("summary").first().click();
    assert.match(await library.innerText(),/once per turn to reset/);
    await photo(b,"reference");
    await b.keyboard.press("Escape");await b.keyboard.press("Escape");
    await click(b,"Score");
    assert.equal(await b.locator(".objective").count(),26);
    await order(b,"The Sun Never Sets").click();
    const objective=b.locator("#dialog");
    assert.match(await objective.innerText(),/2 of 2 points/);
    assert.equal(await objective.locator(".order .met").count(),5);
    await photo(b,"objective");
    await objective.locator(".order").filter({hasText:"Malta"}).click();
    assert.equal(await b.locator(".zoneName").innerText(),"Malta");
    await click(b,"Score");
    for (const row of await b.locator(".objective").all()) {
        await row.click();
        await objective.locator(".objectiveBonus").waitFor();
        const body=await objective.innerText();
        assert(!/undefined|NaN/.test(body),body);
        assert.match(body,/Rulebook §3.3/);
        await b.keyboard.press("Escape");
    }
    await click(b,"Orders");
    await expandProduction(a,"Research");
    assert.equal(await a.locator(".technologyChoice").count(),16);
    assert.equal(await b.locator(".technologyChoice").count(),0);
    assert.equal(await a.locator(".technologyChoice").filter({hasText:"Advanced Artillery"}).count(),1);
    await click(a,"About Advanced Artillery");
    assert.match(await a.locator("#dialog").innerText(),/attrition/);
    assert.doesNotMatch(await a.locator("#dialog").innerText(),/Bavaria|Berlin|Western Germany|factory/i);
    await photo(a,"research");
    await click(a,"Done");
    await click(b,"How to play");await click(b,"Technology, units and facilities");
    await b.getByLabel("Search reference").fill("armour");
    await order(a,"Advanced Artillery").click();
    await click(a,"Roll 1 die");
    await a.getByRole("heading",{name:"Research results"}).waitFor();
    await checkRolls(a,app.room.journal()[0].events);
    await click(a,"Done");
    await revision(b,2);
    assert.equal(await b.getByLabel("Search reference").inputValue(),"armour");
    assert.equal(await b.locator(".rollPreview").count(),0);
    await b.locator("dialog .icon").click();
    await b.locator("dialog").waitFor({state:"hidden"});
    await b.locator(".rollPreview .researchResult").waitFor();
    await b.locator(".rollPreview .battleClose").click();
    assert.match(await a.locator("#pane").innerText(),/2 research rolls left/);
    assert.equal(await a.locator(".technologyChoice").count(),15);
    assert.equal(await a.locator(".technologyChoice").filter({hasText:"Advanced Artillery"}).count(),0);
    await click(a,"Skip research");
    assert.match(await a.locator("dialog").innerText(),/give up 2 unused research rolls/);
    await click(a,"Cancel");
    await end(a);
    const find=a.getByLabel("Find a zone or sea");
    const canvas=a.locator("#board");
    const rect=await canvas.boundingBox();
    const scale=Math.min(.67,Math.max(.52,rect.width/1400));
    const board=await (await fetch(app.local+"/api/meta",{headers:{Authorization:"Bearer "+app.room.hostKey}})).json();
    const project=([cx,cy],x,y)=>[rect.x+rect.width/2+(x-cx)*scale,rect.y+rect.height/2+(y-cy)*scale];
    await find.fill("Central Mongolia");await find.press("Enter");
    for(const [y,zone] of [[1477,"Buryatia"],[1541,"Central Mongolia"]]){
        const [x,top]=project(board.zones.land_mongolia_central_mongolia.pos,6584,y);
        await a.mouse.move(x,top);
        assert((await a.locator("#hover").innerText()).startsWith(zone),zone);
        await a.mouse.click(x,top);
        assert.equal(await a.locator(".zoneName").innerText(),zone);
    }
    await a.mouse.move(0,0);
    await photo(a,"central-mongolia");
    // The shipyard opens its territory. The sea underneath stays navigable.
    await find.fill("Northern Ireland");await find.press("Enter");
    const yard="facility_northern_ireland_major_shipyard";
    const site=project(board.zones.land_gbr_northern_ireland.pos,...board.symbols[yard]);
    await a.mouse.click(...site);
    assert.equal(await a.locator(".zoneName").innerText(),"Northern Ireland");
    assert.equal(await a.locator("#pane .picked").getAttribute("data-facility"),yard);
    await click(a,"Map layers");await a.locator("#layer-facilities").uncheck();await click(a,"Map layers");
    await a.mouse.click(...site);
    assert.equal(await a.locator(".zoneName").innerText(),"A17");
    await click(a,"Map layers");await a.locator("#layer-facilities").check();await click(a,"Map layers");
    await find.fill("Konigsberg");await find.press("Enter");
    await a.locator(".supply summary").click();
    const result=a.locator(".supplyResult");
    await result.getByText("Supply path found").waitFor();
    assert.equal(await result.locator("button").count(),3);
    await result.locator("button").nth(1).click();
    assert.match(await result.innerText(),/A12/);
    await photo(a,"supply");
    await a.getByLabel("Supply nation").selectOption("usa");
    await result.getByText("No supply path").waitFor();
    await find.fill("Eastern Germany");await find.press("Enter");
    await a.waitForSelector(".zoneName");
    await a.waitForSelector('#pane .stack canvas[data-piece="infantry"]');
    await photo(a,"sector");
    const cursor=(x,y)=>project(board.zones.land_ger_eastern_germany.pos,x,y);
    const [dx,dy]=board.zones.land_pol_west_poland.pos;
    const [bx,by]=board.zones.land_cze_bohemia.pos;
    const pick=(x,y)=>a.mouse.click(...cursor(x,y));
    const areas=areasFor(board);
    const view=app.room.state(1);
    const places=arrangeForces(areas,view.snapshot,view.layout);
    const infantry=places.get("land_ger_eastern_germany").spots.find(p=>p.stack.u.type==="infantry");
    const drag=async (from,to)=>{
        await a.mouse.move(...cursor(...from));
        await a.mouse.down();
        await a.mouse.move(...cursor(...to),{steps:6});
        await a.mouse.up();
    };
    const seen=version=>Promise.all([a,b].map(page=>page.waitForSelector('#board[data-layout="'+version+'"]')));
    await drag([infantry.x,infantry.y],[dx,dy]);
    await a.getByText("The stack stayed in place.",{exact:false}).waitFor();
    assert.equal(app.room.layout.version,0);
    const revisionBefore=app.room.revision;
    await drag([infantry.x,infantry.y],[3241,1160]);
    await seen(1);
    const pin=app.room.layout.points[infantry.stack.ids[0]];
    assert(Math.hypot(pin[0]-3241,pin[1]-1160)<3);
    assert.equal(app.room.revision,revisionBefore);
    await a.getByRole("button",{name:"Auto-arrange Infantry"}).waitFor();
    await a.mouse.move(...cursor(...pin));
    assert.match(await a.locator("#hover").innerText(),/2 × Infantry/);
    await photo(a,"arranged");
    await click(a,"Auto-arrange Infantry");
    await seen(2);
    assert.deepEqual(app.room.layout.points,{});
    // Off-turn touch drag. The other seat keeps its order preview open.
    const mobileBoard=b.locator("#board"),mobileFind=b.getByLabel("Find a zone or sea");
    await mobileFind.fill("Paris");await mobileFind.press("Enter");
    const mobileRect=await mobileBoard.boundingBox();
    const [px,py]=board.zones.land_fra_paris.pos;
    const gun=places.get("land_fra_paris").spots.find(p=>p.stack.u.type==="artillery");
    await click(a,"Orders");
    await a.locator("#selection button").first().click();
    await expandProduction(a,"Land units");
    await order(a,/^Infantry3 IPP/).click();
    await a.locator("dialog h2").waitFor();
    const touch=await b.context().newCDPSession(b);
    const finger=(type,x,y)=>touch.send("Input.dispatchTouchEvent",{type,touchPoints:type==="touchEnd"?[]:[
        {x:mobileRect.x+mobileRect.width/2+(x-px)*.52,y:mobileRect.y+mobileRect.height/2+(y-py)*.52}]});
    await finger("touchStart",gun.x,gun.y);
    await finger("touchMove",2570,1738);
    await finger("touchMove",2570,1720);
    await finger("touchEnd");
    await seen(3);
    assert.equal(app.room.revision,revisionBefore);
    assert(app.room.layout.points[gun.stack.ids[0]]);
    assert(await a.locator("dialog").isVisible());
    await photo(b,"touch");
    await click(a,"Cancel");
    await click(host,"Reset piece layout");
    await click(host,"Reset layout");
    await seen(4);
    assert.deepEqual(app.room.layout.points,{});
    await click(b,"Position Artillery");
    await b.getByText("Select a spot in Paris.",{exact:false}).waitFor();
    await b.keyboard.press("Escape");
    await b.locator("#placing").waitFor({state:"hidden"});
    await click(b,"Position Artillery");
    const tap=b.touchscreen;
    await tap.tap(mobileRect.x+mobileRect.width/2,mobileRect.y+mobileRect.height/2+10);
    await seen(5);
    assert(app.room.layout.points[gun.stack.ids[0]]);
    await click(b,"Auto-arrange Artillery");
    await seen(6);
    await click(b,"Position Artillery");
    await b.keyboard.press("ArrowRight");
    await b.keyboard.press("Enter");
    await seen(7);
    assert(app.room.layout.points[gun.stack.ids[0]][0]>gun.x);
    await click(b,"Auto-arrange Artillery");
    await seen(8);
    assert.equal(app.room.revision,revisionBefore);
    await find.fill("Eastern Germany");await find.press("Enter");
    // The interior just south of the factory is far from the focus point.
    await pick(3230,1120);
    await a.locator(".zoneName").filter({hasText:"Eastern Germany"}).waitFor();
    await click(a,"Orders");
    await a.locator("#selection button").first().click();
    await a.getByLabel("Filter orders").fill("infantry");
    await confirm(a,order(a,/^Infantry3 IPP/),3);
    assert.equal(app.room.state(1).snapshot.nations.germany.cash,11);
    await end(a);
    await find.fill("Eastern Germany");await find.press("Enter");
    await pick(infantry.x,infantry.y);
    await a.getByText("Select a green destination",{exact:false}).waitFor();
    await photo(a,"destinations");
    await pick(bx,by);
    await a.locator("#dialog .routeChoice").waitFor();
    assert.match(await a.locator("#dialog").innerText(),/Annex Bohemia/);
    assert.match(await a.locator("#dialog").innerText(),/Infantry → Bohemia/);
    await a.keyboard.press("Escape");
    await pick(dx,dy);
    await a.locator("#dialog h2").filter({hasText:"Infantry → West Poland"}).waitFor();
    await a.locator("dialog .preview.war").filter({hasText:"Poland"}).waitFor();
    assert.match(await a.locator("dialog").innerText(),/2D12/);
    assert(await a.getByRole("button",{name:"Confirm war"}).isEnabled());
    await photo(a,"declaration");
    await a.waitForSelector('#dialog h2 canvas[data-piece="infantry"]');
    assert.equal(app.room.revision,7);
    await click(a,"Cancel");
    await a.getByLabel("Filter orders").fill("West Poland");
    await photo(a,"attack");
    await confirm(a,order(a,"Infantry → West Poland"),2,1);
    await revision(b,8);
    const income=app.room.journal()[0].events;
    await checkRolls(a,income);
    await click(a,"Done");
    await b.locator(".rollPreview .reviewRolls").click();
    await checkRolls(b,income);
    await click(b,"Done");
    assert.equal(app.room.revision,8);
    assert(app.room.state(1).snapshot.nations.germany.enemies.includes("poland"));
    await contained(b);await photo(b,"defender");
    await a.reload();
    await active(a);
    assert.equal(await a.locator("#people").innerText(),"Ada");
    const select=async(p,which)=>confirm(p,p.locator('[data-order="'+which+'"]').first());
    // Off-turn consent is guaranteed, unlike casualties on a random combat roll.
    await b.locator("#phaseActions button").filter({hasText:"interrupts"}).click();
    await b.locator('.diplomacyGroup[data-group="Offer pact"] summary').click();
    assert.equal(await b.locator('.warTarget:visible').count(),0);
    assert.equal(await b.locator('[data-order="world_offer_pact"]:visible').count(),1);
    await select(b,"world_offer_pact");
    await revision(a,9);
    assert.equal(app.room.state(0).snapshot.actor,"japan");
    const restart=async()=>{
        const previous=app.room.revision;
        const saved=app.room.state(1).snapshot.key;
        const old=app;
        app=null;
        await old.close();
        app=await start();
        assert.equal(app.room.revision,previous);
        assert.equal(app.room.state(1).snapshot.key,saved);
        await b.reload();
        await active(b);
        assert.equal(await b.locator("#people").innerText(),"Bo");
    };
    await restart();
    const consent=a.locator('[data-order="world_accept_pact"]').first();
    assert.match(await consent.innerText(),/Japanese–Soviet non-aggression.*From USSR/);
    await select(a,"world_accept_pact");
    await a.waitForFunction(()=>document.querySelector("#ticker").textContent.includes("Connected"));
    assert.equal(app.room.state(0).snapshot.world["pact:nonaggression"],1);
    await click(a,"Nations");
    const japan=await showNation(a,"Japan");
    assert.match(await japan.innerText(),/Japanese–Soviet pact is in force/);
    assert.match(await japan.innerText(),/5 IPP to withdraw/);
    await photo(a,"agreements");
    await a.keyboard.press("Escape");
    await click(a,"Orders");
    await end(a);
    const orderInBattle=async(p,kind)=>{
        const next=app.room.revision+1;
        await playBattleOrder(p,kind);
        await revision(p,next);
    };
    await orderInBattle(a,"land_begin_battle");
    const actions=[];
    for (let n=0;n<45;++n){
        const {snapshot,actingSeat,revision:r}=app.room.state(0);
        if(snapshot.phase!=="combat" || !Object.keys(snapshot.battles).length&&!snapshot.prompt) break;
        const p=actingSeat===1?a:b;
        await revision(p,r);
        await contained(p);
        const view=await settledBattle(p);
        assert.match(await view.innerText(),/West Poland/);
        const waiting=p===a?b:a;
        await revision(waiting,r);
        await settledBattle(waiting);
        assert.equal(await battlePanel(waiting).locator("[data-battle-order]").count(),0);
        const shown=page=>battlePanel(page).locator(".dieBox").evaluateAll(all=>all.map(d=>d.dataset.value));
        assert.deepEqual(await shown(waiting),await shown(p));
        if(snapshot.decisionBattle) {
            const area=p.locator("#pane .battleBox");
            await area.waitFor();
            assert.match(await area.innerText(),/West Poland/);
            const battle=snapshot.battles[snapshot.decisionBattle];
            const rolls=app.room.state(0).recent.flatMap(r=>r.events).filter(e=>e.fire &&
                e.battle===snapshot.decisionBattle && e.round===battle.round);
            if(rolls.length){
                const count=rolls.reduce((n,r)=>n+r.fire.length,0);
                assert.equal(await view.locator(".dieBox").count(),count);
                assert.equal(await area.locator(".shot").count(),count);
                await contained(p);
            }
            if (p===b) await photo(p,"response");
            else await photo(p,"combat");
        }
        const options=app.room.state(actingSeat).offers.filter(o=>!o.interrupt);
        const priority=["air_decline_scramble","air_ground","land_finish_pairing","land_continue",
            "land_take_casualty","land_progress_battle","land_finish_battle"];
        const which=priority.find(k=>options.some(o=>o.kind===k))||options[0]?.kind;
        assert(which,"No way to finish the battle");
        if (which==="end_phase") break;
        actions.push(which);
        await orderInBattle(p,which);
    }
    assert(!app.room.state(0).snapshot.prompt);
    assert(app.room.state(1).offers.some(o=>o.kind==="end_phase"),"Battle stalled");
    const shots=app.room.journal().flatMap(entry=>entry.events).filter(e=>e.purpose==="land_combat_roll");
    assert(shots.length>0);
    for(const shot of shots){
        assert.equal(shot.zone,"land_pol_west_poland");
        assert.match(shot.battle,/^land_battle_/);
        assert.equal(shot.fire.length,shot.values.length);
        assert(shot.fire.every(d=>["poland","germany"].includes(d.nation) && d.type && d.threshold>0));
    }
    t.diagnostic("Combat choices "+actions.join(", "));
    await end(a);
    await a.locator("details.allowances summary").click();
    assert.match(await a.locator("details.allowances").innerText(),/Europe\s+4/);
    await photo(a,"allowances");
    const host2=await open();
    await host2.goto(app.adminURL);
    await click(host2,"Save a copy");
    await host2.getByLabel("Room name").fill("backup");
    await photo(host2,"backup");
    await click(host2,"Save copy");
    await host2.getByRole("heading",{name:"Copy saved"}).waitFor();
    await click(host2,"Done");
    await host2.locator(".lobbySeat").nth(1).getByRole("button",{name:"Replace link"}).click();
    await host2.locator("dialog button.danger").click();
    await b.waitForSelector("#welcome:not([hidden]) form");
    await b.addInitScript(()=>{
        for(const name of ["localStorage","sessionStorage"])
            Object.defineProperty(window,name,{configurable:true,get(){throw new Error("Storage blocked");}});
    });
    await accept(b,await readInvite(host2,2),"Bo again");
    assert.match(await b.locator("#toast").textContent(),/blocks storage/);
    await click(b,"Log");await contained(b);await photo(b,"phoneLog");
    assert((await b.locator(".event").count())>6);
    assert.match(await b.locator("#pane").innerText(),/Germany and Poland are at war/);
    await b.getByLabel("Log filter").selectOption("highlights");
    await b.locator(".event.highlight").first().waitFor();
    assert.equal(await b.locator(".event:not(.highlight)").count(),0);
    await photo(b,"highlights");
    await b.getByLabel("Log filter").selectOption("rolls");
    await b.locator(".shot").first().waitFor();
    assert.equal(await b.locator(".shot").count(),shots.reduce((n,r)=>n+r.fire.length,0));
    for (const size of [[320,660],[375,810],[768,1024],[844,390],[1024,760]]){
        await b.setViewportSize({width:size[0],height:size[1]});await contained(b);
    }
    assert(requests.some(url=>url.includes("/api/state?since=")));
    assert.deepEqual(failures,[]);
    assert(!requests.some(url=>url.includes("join=")||url.includes("host=")||url.includes(link.split("=")[1])));
});
