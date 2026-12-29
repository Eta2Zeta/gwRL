#!/bin/zsh
set -eu
cd "${0:A:h}"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
export UV_THREADPOOL_SIZE=1
umask 077

printf 'World table · July 1936\n\nRoom name [world]: '
read -r room
room=${room:-world}
if [[ ! "$room" =~ ^[a-zA-Z0-9_-]{1,48}$ ]]; then
    print 'Use a short room name with letters, digits, dashes or underscores.'
    exit 1
fi
printf 'Start a temporary internet link through Cloudflare? [y/N] '
read -r share
args=()
if [[ "$share" == [Yy]* ]]; then
    command -v cloudflared >/dev/null || { print 'Install cloudflared first.'; exit 1; }
    args+=(--online)
fi

command -v node >/dev/null && node -e "process.exit(+process.versions.node.split('.')[0] >= 24 ? 0 : 1)" ||
    { print 'Install Node.js 24 or later.'; exit 1; }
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
exec caffeinate -i node web/world/server.mjs --room "$room" --open "${args[@]}"
