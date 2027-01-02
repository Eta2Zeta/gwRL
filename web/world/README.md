# Host a world game

The [July 1936 world scenario](../../game_content/scenarios/world_1936/README.md)
uses the same C++ combat engine as training. Each person plays in a browser.
The host runs Node.js and the engine. No model or Python environment is needed.

## On this Mac

### Play all sides in one tab

Double-click [Play Hotseat.command](../../Play%20Hotseat.command). Press Return
to start or resume the `hotseat` room. Type a new name for a separate game.
Leave the launcher open while playing. Every order saves automatically.

The header shows whose national turn it is. **Playing as** shows whose
decision you’re making. If both armies score hits when Germany attacks West
Poland, you choose a Polish loss and then a German one in the same tab.
Other nations’ optional interruptions are in **Orders**. Open **Hotseat** to
check the rulings, save a copy or reset piece positions.

**Play Hotseat.command** starts new games with the default rulings and one
seat per alliance. Anyone using the local board controls all three.
To choose rulings before play, start a new room with **Host World.command**,
decline the internet link and select
**Hotseat · Play all sides in one tab**, then **Play hotseat**.

### Play with invitations

Double-click [Host World.command](../../Host%20World.command) in the repository
and choose local or online. The launcher builds the engine if necessary, opens
a private host page and keeps this room’s saves on your Mac.

1. Pick two to nine seats, assign the nations and review the
   [table choices](../../game_content/scenarios/world_1936/rulings.json).
   Search **Table rulings** by topic or number. For example, type
   **Q-047** or **RCL-118** and open the [Danish Straits case](../../game_content/rules/html/index.html#Q-047).
   Clearing the search keeps your selections.
   The selected option governs the game even if the question is open.
   Three to six seats follow the printed chart. Additional players take
   the CCP, KMT and France in that order by default (RB §2.1 p18).
   Two seats put the Allies and Comintern under one player, with separate
   turns and scores.
   Optionally automate forced combat steps, including a casualty with
   only one legal target. A choice or possible interruption stops this.
   Automatic steps appear in the log and never end a phase.
2. Select **Create table and invitations**. In online mode, leave the
   launcher running while the new address becomes reachable. This can
   take several minutes. When **Copy invite** becomes available, send
   each person their own link. Keep the host URL private.
   Use **Join here** to take your own seat in another tab.
   **Copy local link** works only on the host computer.
3. Each invite can be claimed once. Reopen it in the same browser
   and choose **Resume saved seat**. If the board fails to load after
   joining, select **Reconnect**. Keep the tab open if storage is blocked.
   **Replace link** disconnects that seat and creates a new invitation.
   If the internet link closes, select **Reconnect** in the lobby.
   Replace claimed links when the browser or public address changes.
4. Keep the Mac awake while people play. Stop with Control-C. Run the launcher
   again to resume. Use a new room name to start a different game.

The built-in online option uses a [Cloudflare Quick Tunnel](https://developers.cloudflare.com/tunnel/get-started/quick-tunnels/).
It gives a temporary HTTPS address. Traffic passes through Cloudflare.
For a stable address point an HTTPS reverse proxy at `127.0.0.1:8341`,
preserve the public Host header and use `--origin https://your-domain.example`
instead of `--online`. The room listens on loopback. The public origin cannot
use the host controls.

## Command line

Use CMake, a C++20 compiler and Node.js 24 or later. Run from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target world_engine --parallel 2
node web/world/server.mjs --room world --open
```

For hotseat, use `node web/world/server.mjs --hotseat --open` after building.
It defaults to room `hotseat` on port 8342 and stays local. For invitation
games, add `--online` to use an installed `cloudflared`. Set a different
port with `--port 8343`. The board uses the host’s local
`game_content/maps/gw36map_full.png` or its WebP copy in `output/world`.
The [tile outlines](../../docs/map_audits/full_world/implementation.md#tile-outlines)
load when the host starts. In **Layers**, turn on **Tile outlines** to
compare them with the printed borders or turn off **Board artwork** to
see a plain map colored by current possession.

## Pieces

Click a tile or its port to see forces and facilities in **Zone**.
Where a port covers water, turn off **Facility markers** in **Layers**
to select the sea underneath. Tap a total or choose **Zoom to pieces** for individual
[silhouettes](public/silhouettes.js). The number counts identical units.
A total includes cargo. If a tile runs out of space, a plus and number
indicate additional stacks in the list.

The [colored strip](public/pieces.js) shows the nation and count.
**SN** means Spanish Nationalists. The letters under a ship identify its
type. A **BB** with **FR** and **2** represents two French battleships.
Hover over a stack or open **Zone** to see its full name.
To look up a ship code, open **? → Technology, units and facilities**.
The [ship codes](public/pieces.js) use [US Navy symbols](https://www.history.navy.mil/research/histories/ship-histories/abbreviations.html)
where they fit and distinct labels for game variants like **HBB** for a heavy battleship.

Gold rims show your forces, a red badge shows damage, an anchor means
in port and an up arrow means aboard. Check **Zone** for the ship,
its cargo and the coast a facility serves.

Drag your stack inside its tile, or choose **Position** and select a spot.
With the keyboard, move the ring with the arrow keys and press Enter.
Shift moves one pixel at a time. Escape cancels.
Everyone sees that arrangement, even between turns. **Auto-arrange**
releases one stack. The host can choose **Reset piece layout** in the
lobby. Rearranging within a tile spends no movement.
The [room](room.mjs) saves the layout separately from orders. A piece
leaving its zone loses its saved position. Cancelling a move restores
the old spot if it is still free and the host has not reset the layout.
If a corrected border leaves a
saved spot outside the tile, the board places the stack inside it automatically.

## Playing

Search by name or sea number with **/**. Select a zone to inspect
connections, units and facilities. **Trace supply** draws a path for the
chosen nation. Select a numbered stop to follow it. The **Orders** panel
lists unfinished tasks when you cannot end the phase.

**Purchases.** In Production, open **Land units**, **Aircraft & rockets**
or **Ships** in **Orders**. Choose a unit and quantity. For a building,
open **Facilities** and choose a type, such as **Factories** → **Medium
Factory**. Select a location from the list or a green zone on the map.
If several borders or sea accesses are legal, choose which to use.
Check the paying nation and the payment schedule before confirming.
With Improved Construction, you can choose between available payment plans.
Open **Construction** to pay the next stage of an existing project.

**Research.** Germany starts with three rolls (Germany setup p8, RB §8.2
p45). In **Orders**, open **Research**, select three different technologies and press
**Roll 3 dice**, or roll fewer and choose the rest later in Production.
Use **i** to see a technology’s benefits. **Clear** cancels selections.
**Skip research** gives up the remaining rolls after confirmation.
Each roll saves separately.
The [research rules](../../docs/engine/economy.md#6-research) explain how
the game counts rolls and keeps factories available for movement.

**Dice.** The [results window](public/board.js) shows what each die was
for, the target or modifiers and the outcome. For recruitment, check
which territories count, then choose **Roll D12**. Green numbers succeed.
On success, **Choose benefit** opens the legal orders. If a declaration
triggers several income rolls, each country shows the increase it received.
Other players can open **Review** when the dice appear on their map.

Gold marks a hit or a successful check. **Skip animation** reveals the
result immediately. Reduced motion on your device skips all dice animations.
Choose **Last roll** to replay the latest throw. For an earlier order, open
**Log**, filter by **Rolls** and choose **Replay dice**. The [host](../../tools/world_engine.cpp)
saves the result before playback. Replaying never changes the game.

In the [Blender script](../../tools/render_world_dice.py), `simulate` releases
a spinning die above the felt. Blender’s Bullet physics engine calculates
the bounces. For each possible result, `place` positions the whole throw
once so it ends in the center. The camera stays fixed.

The [packing script](../../tools/pack_world_dice.py) stores the die, its
shadow and the position of each frame. The [browser](public/board.js)
plays the [recording](public/dice/) that landed on the saved face.
No physics engine runs during play.

**Movement.** In Combat movement or Noncombat movement, hold the right
mouse button and drag a box around your units. Release to select the
eligible stacks whose centers are inside, even across several zones.
Hold Shift to add another box. Right-click or Shift-click a stack to
toggle it. Press Escape while dragging to cancel the box, or afterward
to clear the selection. On a touchscreen, use **Select** in **Zone**,
then **Add units**.

Adjust the count to send part of a stack. Click a green destination on
the map or in the list. Only units with a legal order there go.
You can also drag a stack to another tile with the left mouse button.

For example, drag the Spanish Nationalist infantry from Galicia and Leon
to Madrid. The attack appears immediately. Other attackers can join
until you end Combat movement. Resolve the battle in Combat.
The [board](public/maneuvers.js) prefers a direct route over a detour
and asks about different missions or declarations of war. For a particular
route or a special order, click a stack and choose from **Orders**.

**Changing a move.** Drag a counter back to its origin or use **×** in
**Orders** to return one unit. **Cancel attack** returns the editable
attackers together. **Undo** reverses the last group. **Redo** restores
the last cancellation. Use Command-Z and Shift-Command-Z on Mac, or
Ctrl-Z and Ctrl-Shift-Z. A new order clears Redo.
The [host](moves.mjs) checks the remaining orders again. If a later move
needs the one you want to cancel, remove the later move first.
Only the current player’s uninterrupted movement orders can be changed.
A roll, declaration, response, other kind of order or phase change commits
the preceding moves. Rearranging pieces does not. For example, when
Germany’s first attacker in Poland triggers a declaration and income rolls,
that unit stays committed. **Recall reinforcements** returns the units
that joined afterward, preserving the declaration and rolls.

The map wraps east to west. Hover over an order to preview its route.
Before an attack, check which wars start immediately, who pays and which
income rolls follow. The preview stops before dice or another player’s reply.
**Quantity** repeats
matching purchases, placements, moves and fleet selections. Each order
is checked and saved separately. A roll, new war, new decision or loss of
eligibility stops the sequence. The panel names the
next player to act, including defenders, even when the turn belongs to someone
else.

**Diplomacy.** In **Orders**, open **Diplomacy** and choose **Offer pact** or
**Declare war**. Each pact shows the sender and recipient. For war, choose
a target under the declaring nation and review the consequences before
confirming. Eligible players can do either during another player’s turn.
Pact replies and declaration priority appear directly in **Orders**.
If a different alliance declares war, each eligible nation in the active
alliance gets a separate chance to declare first (RB §5.1 p35).

For a joint defense, each affected player can accept or dispute a casualty
proposal. A disputed choice goes to the high roller (RB §§0.3–0.4 pp8–9).
In Noncombat Movement open **Strategic moves left** to see the rail
allowance by region. Choose **Request rail access** to cross another
player’s aligned territory. They can also grant it from their own orders.
Building track across a border needs separate consent. The receiving
player sees the builder and both ends of the proposed line.

**Combat.** Choose a battle in **Orders**. The [battle board](public/board.js)
shows the attacker on the left and defender on the right. The unit list
shows base values. Read the adjusted target beside each die. Gold marks
a hit. Choose a highlighted unit or a listed order, then confirm your
choice. A pending loss can still fire back before removal.

The round counter shows terrain limits from the start. A city such as
Madrid allows three rounds per turn unless Japan uses Surprise Attack.
If the defenders hold, **Retreat required** explains why. Choose **Begin
retreat**, confirm, then choose each [retreat destination](../../docs/engine/land_combat.md#4-retreat)
and any aircraft landings (RB §1.7.7 p13 and §10.3 p62).

Use the round selector for earlier rolls and **Current round** to resume.
**View map** leaves the decision open. Choose **Battle board** to return.

**Log** records orders, income, losses and dice. Filter by **Highlights**
for turn changes, wars, conquests and scoring. Select a linked result
to locate it on the map. **Score** shows
victory cities and each objective. Select an objective to see its bonus,
current progress and scoring conditions. Select a territory there to locate it.
In **Nations**, select a country to check its national rules, active
pacts, Home Country and eligibility to declare war. An available
declaration opens the same confirmation as **Orders**. Open **?** to
search technologies, units and facilities. Search by class, too.
**Warships** includes submarines and excludes transports. **Surface Ships**
includes transports and excludes submarines. **Surface Warships** excludes
both (RB §0.2 pp7–8). Select your name and **Table rulings**
to look up this game’s choices by topic, question or RCL number. A geography question
links to the places in its example. Select **A12** to see the fleet, then
open **Table rulings for A12** for the Danish Straits.

[The room](room.mjs) stores one SQLite database per room under
`output/world/`. Keep it private. Only one host can open the room at a time.
Each order saves its dice and the position. The host automatically
passes empty turns after a surrender, keeping any surviving nation
on a shared turn in play. To recover an earlier turn or
make a backup during play, use **Save a copy** in **Hotseat** or the host lobby. Choose
the current position or a turn start and give the copy a new room name.
Opening that room restores the log and positions through that point.
Hotseat copies stay local. Multiplayer copies get fresh invitations.
The original game continues unchanged.
Use the same game source files when resuming. The browser submits a
choice from the [engine’s menu](../../tools/world_engine.cpp). The
[room](room.mjs) checks the seat and position, rolls on the host and
sends changed rows. A missed update or restart loads the full board.

After building the executable, run
`node --test --test-concurrency=1 tests/world_*.test.mjs`.
Set `GWRL_LONG_GAME=1` to include a six-seat game through final scoring.
For a full game with purchases, diplomacy, invasions, air and sea combat,
run `GWRL_ACTIVE_GAME=1 node --max-old-space-size=320 --test tests/world_playthrough.test.mjs`.
Set `GWRL_TEST_HOTSEAT=1` for all three alliances on one local board.
For invitation games, set `GWRL_TEST_SEATS` to change the default of six players or
`GWRL_TEST_AUTOMATIC=1` to exercise automatic combat.
Use `GWRL_TEST_RULINGS=followups` to check all six alternate follow-up
choices and neutral Danish passage for transports across restarts.
With Playwright, Chromium and OpenSSL installed, run
`GWRL_BROWSER_TEST=1 node --test tests/world_browser.test.mjs` to check
production menus, group movement, cancellations, battle and recruitment dice,
replay, single-tab handoffs and multiplayer
through a temporary local HTTPS proxy.
The test never opens a public tunnel.
Set `GWRL_BROWSER_CHANNEL=chrome` to use installed Chrome.
The [China training campaign](../../studies/campaign/README.md) and its
[viewer](../campaign_viewer/README.md) have separate launch commands.
