// The child reads only trusted commands assembled by the room. All seats share one engine.
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

export const root = fileURLToPath(new URL("../../", import.meta.url));
export const scenario = join(root, "game_content", "scenarios", "world_1936");
export const setup = JSON.parse(readFileSync(join(scenario, "setup.json")));
export const engineFile = process.env.GWRL_WORLD_ENGINE || [
    "build/world_engine", "build/Release/world_engine.exe", "build/world_engine.exe"
].map(path => join(root, path)).find(existsSync);

export class Engine {
    constructor() {
        if (!engineFile) throw new Error("Build the world_engine target in build/ first.");
        this.worker = spawn(engineFile, [scenario], {
            cwd: root, stdio: ["pipe", "pipe", "inherit"], windowsHide: true,
        });
        this.worker.on("error", e => this.failed(e));
        this.worker.stdin.on("error", e => this.failed(e));
        this.worker.on("exit", code => this.failed(new Error("Engine exited (" + code + ").")));
        createInterface({input: this.worker.stdout, crlfDelay: Infinity}).on("line", line => {
            const pending = this.pending;
            if (!pending) return this.close();
            this.pending = undefined;
            clearTimeout(pending.timer);
            try {
                const reply = JSON.parse(line);
                if (reply.error) pending.reject(new Error(reply.error));
                else pending.resolve(reply.result);
            } catch (e) { pending.reject(e); this.close(); }
        });
    }

    failed(error) {
        this.dead = true;
        if (this.pending) {
            clearTimeout(this.pending.timer);
            this.pending.reject(error);
            this.pending = undefined;
        }
    }

    request(command) {
        if (this.dead) throw new Error("Engine unavailable.");
        if (this.pending) throw new Error("Concurrent engine requests.");
        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => this.close(), 60000);
            this.pending = {resolve, reject, timer};
            this.worker.stdin.write(JSON.stringify(command) + "\n");
        });
    }

    close() {
        this.failed(new Error("Engine closed. The last saved position is intact."));
        this.worker.kill();
    }
}

export function powerFor(snapshot, id) {
    const seen = new Set();
    while (id && !seen.has(id)) {
        seen.add(id);
        if (id === "free_france") return "france";
        const nation = snapshot.nations[id];
        if (!nation) return null;
        if (nation.defender) id = nation.defender;
        else if (nation.controller && nation.controller !== id) id = nation.controller;
        else if (nation.side && Object.hasOwn(setup.seats["6"], id)) return id;
        else if (id === "dadao") return "japan";
        else return null;
    }
    return null;
}

export function seatFor(snapshot, action, seats) {
    const who = action?.nation ?? snapshot.actor;
    const controller = powerFor(snapshot, who);
    const seat = seats[controller];
    if (!seat) throw new Error("No seat assigned for " + who);
    return seat;
}
