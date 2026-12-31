#!/bin/zsh
set -eu
cd "${0:A:h}"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
export UV_THREADPOOL_SIZE=1
umask 077

args=()
defaultRoom=world
if [[ ${1:-} == --hotseat ]]; then
    defaultRoom=hotseat
    args+=(--hotseat)
fi
printf 'World table · July 1936\n\nRoom name [%s]: ' "$defaultRoom"
read -r room
room=${room:-$defaultRoom}
if [[ ! "$room" =~ ^[a-zA-Z0-9_-]{1,48}$ ]]; then
    print 'Use a short room name with letters, digits, dashes or underscores.'
    exit 1
fi
if [[ "$defaultRoom" == world ]]; then
    printf 'Start a temporary internet link through Cloudflare? [y/N] '
    read -r share
    if [[ "$share" == [Yy]* ]]; then
        command -v cloudflared >/dev/null || { print 'Install cloudflared first.'; exit 1; }
        args+=(--online)
    fi
fi

command -v node >/dev/null && node -e "process.exit(+process.versions.node.split('.')[0] >= 24 ? 0 : 1)" ||
    { print 'Install Node.js 24 or later.'; exit 1; }
if [[ ${args[1]:-} != --online ]]; then
    # A local table can run alongside another host, including an online game.
    port=8341
    [[ "$defaultRoom" == hotseat ]] && port=8342
    if node -e '
        const [room,port]=process.argv.slice(1);
        fetch("http://127.0.0.1:"+port+"/api/info",{signal:AbortSignal.timeout(1500),redirect:"error"})
          .then(r=>r.json()).then(info=>process.exit(info.hotseat && info.room===room?0:2))
          .catch(e=>process.exit(e.cause?.code==="ECONNREFUSED"?1:2))' -- "$room" "$port"; then
        exec open "http://127.0.0.1:$port/"
    elif [[ $? == 2 ]]; then
        args+=(--port 0)
    fi
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target world_engine --parallel 2
if [[ -f game_content/maps/gw36map_full.png ]] && command -v cwebp >/dev/null; then
    if [[ ! -s output/world/board.webp || game_content/maps/gw36map_full.png -nt output/world/board.webp ]]; then
        mkdir -p output/world
        cwebp -quiet -q 83 -metadata none game_content/maps/gw36map_full.png -o output/world/board.tmp.webp &&
            mv output/world/board.tmp.webp output/world/board.webp
    fi
fi
print 'Keep this window open during the game. Press Control-C to stop.'
exec caffeinate -i node web/world/server.mjs --room="$room" --open "${args[@]}"
