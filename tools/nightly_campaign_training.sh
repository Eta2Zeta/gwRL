#!/bin/bash
# Controls automatic nightly campaign training on macOS (default 23:00 to 05:00 local time)
# via two user launchd agents:
#   - com.gwrl.nightly-training-start (daily 23:00, AbandonProcessGroup=true)
#   - com.gwrl.nightly-training-stop  (daily 05:00)
#
# State files live under studies/campaign/runs/ (git-ignored):
#   - NIGHTLY_TARGET       : absolute path to the active run part (must contain launch.sh)
#   - NIGHTLY_DISABLED     : if present, scheduled starts are skipped cleanly
#   - nightly-training.log : timestamped log of every start, skip, stop and morning summary
#
# Usage:
#   tools/nightly_campaign_training.sh set-target <run-part-dir>
#   tools/nightly_campaign_training.sh install
#   tools/nightly_campaign_training.sh uninstall
#   tools/nightly_campaign_training.sh status
#   tools/nightly_campaign_training.sh enable | disable
#   tools/nightly_campaign_training.sh start [--force]
#   tools/nightly_campaign_training.sh stop
set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
REPO_ROOT=${GWRL_REPO_ROOT:-$(cd "$SCRIPT_DIR/.." && pwd)}
RUNS_DIR=${GWRL_RUNS_DIR:-"$REPO_ROOT/studies/campaign/runs"}
AGENTS_DIR=${GWRL_LAUNCH_AGENTS_DIR:-"$HOME/Library/LaunchAgents"}
TARGET_FILE="$RUNS_DIR/NIGHTLY_TARGET"
DISABLED_FILE="$RUNS_DIR/NIGHTLY_DISABLED"
LOG_FILE="$RUNS_DIR/nightly-training.log"
LAUNCHD_LOG_FILE="$RUNS_DIR/nightly-launchd.log"
MIN_FREE_GIB=${GWRL_MIN_FREE_GIB:-10}
START_LABEL="com.gwrl.nightly-training-start"
STOP_LABEL="com.gwrl.nightly-training-stop"
START_PLIST="$AGENTS_DIR/$START_LABEL.plist"
STOP_PLIST="$AGENTS_DIR/$STOP_LABEL.plist"
PY="$REPO_ROOT/.venv/bin/python"

mkdir -p "$RUNS_DIR"

log_msg() {
  local line
  line="$(date '+%F %T') $*"
  echo "$line" >> "$LOG_FILE"
  echo "$line"
}

free_gib() {
  df -k "$RUNS_DIR" | awk 'NR==2 {print int($4 / 1048576)}'
}

count_matching() {
  local out
  out=$(pgrep -f "$1" 2>/dev/null || true)
  if [ -z "$out" ]; then
    echo 0
  else
    printf '%s\n' "$out" | wc -l | tr -d ' '
  fi
}

read_target() {
  if [ ! -f "$TARGET_FILE" ]; then
    return 1
  fi
  local target
  target=$(head -n 1 "$TARGET_FILE" | tr -d '\r\n')
  if [ -z "$target" ]; then
    return 1
  fi
  printf '%s\n' "$target"
}

target_process_pattern() {
  local name
  name=$(basename "$1")
  printf '%s/(code|run-control|watchdog\\.sh)|\\./keeper\\.sh|log_cpu_memory\\.py\n' "$name"
}

in_nightly_window() {
  local hm="${GWRL_NOW_HM:-$(date +%H:%M)}"
  local h="${hm%%:*}"
  local m="${hm##*:}"
  local mins=$((10#$h * 60 + 10#$m))
  # Allowed start window: 23:00 (1380) through 04:29 (269).
  # Prevents macOS launchd from firing a missed 23:00 job during the daytime after a reboot/wake.
  if [ "$mins" -ge 1380 ] || [ "$mins" -lt 270 ]; then
    return 0
  fi
  return 1
}

cmd_set_target() {
  if [ $# -lt 1 ]; then
    echo "usage: $0 set-target <run-part-dir>" >&2
    exit 2
  fi
  local raw="$1"
  local resolved
  if [ -d "$raw" ]; then
    resolved=$(cd "$raw" && pwd -P)
  elif [ -d "$REPO_ROOT/$raw" ]; then
    resolved=$(cd "$REPO_ROOT/$raw" && pwd -P)
  else
    echo "ERROR: target directory does not exist: $raw" >&2
    exit 1
  fi
  if [ ! -x "$resolved/launch.sh" ]; then
    echo "ERROR: target directory has no executable launch.sh: $resolved" >&2
    exit 1
  fi
  printf '%s\n' "$resolved" > "$TARGET_FILE"
  log_msg "set-target: $resolved"
}

cmd_enable() {
  rm -f "$DISABLED_FILE"
  log_msg "enable: nightly training enabled"
}

cmd_disable() {
  touch "$DISABLED_FILE"
  log_msg "disable: nightly training disabled (scheduled starts will be skipped)"
}

cmd_start() {
  local force=0
  if [ "${1:-}" = "--force" ]; then
    force=1
  fi

  local target
  if ! target=$(read_target); then
    log_msg "start: no NIGHTLY_TARGET configured ($TARGET_FILE); skipping"
    exit 0
  fi
  if [ ! -x "$target/launch.sh" ]; then
    log_msg "start: target launch.sh missing or not executable ($target/launch.sh); skipping"
    exit 1
  fi

  if [ "$force" -eq 0 ] && [ -e "$DISABLED_FILE" ]; then
    log_msg "start: NIGHTLY_DISABLED exists; skipping $(basename "$target")"
    exit 0
  fi

  if [ "$force" -eq 0 ] && ! in_nightly_window; then
    local now_hm="${GWRL_NOW_HM:-$(date +%H:%M)}"
    log_msg "start: current time $now_hm is outside nightly window (23:00-04:30); skipping $(basename "$target")"
    exit 0
  fi

  if [ -e "$target/FAILED" ]; then
    log_msg "start: FAILED sentinel exists in $target; refusing automatic start until diagnosed"
    exit 0
  fi

  local avail
  avail=$(free_gib)
  if [ "$avail" -lt "$MIN_FREE_GIB" ]; then
    log_msg "start: only ${avail} GiB free (< ${MIN_FREE_GIB} GiB minimum); skipping $(basename "$target")"
    exit 0
  fi

  local busy
  busy=$(count_matching 'studies\.campaign\.run (train|evaluate)|\./keeper\.sh|log_cpu_memory\.py')
  if [ "$busy" -ne 0 ]; then
    log_msg "start: campaign process already running ($busy matching processes); skipping $(basename "$target")"
    exit 0
  fi

  log_msg "start: launching $(basename "$target") (${avail} GiB free disk)"
  local out
  out=$(cd "$target" && ./launch.sh </dev/null 2>&1)
  while IFS= read -r line; do
    [ -n "$line" ] && log_msg "start:   $line"
  done <<< "$out"
}

morning_summary() {
  local target="$1"
  if [ ! -x "$PY" ] || [ ! -f "$target/run/manifest.json" ]; then
    return 0
  fi
  "$PY" - "$target" <<'PY' 2>/dev/null || true
import json, math, sys
from pathlib import Path

target = Path(sys.argv[1])
man = json.loads((target / "run/manifest.json").read_text())
c = man.get("counters", {})
updates = man.get("runner", {}).get("updates", [])
failed = len(man.get("runner", {}).get("failed_games", []))
ckpt = target / "run/checkpoint.pt"
ckpt_gb = ckpt.stat().st_size / 1e9 if ckpt.exists() else 0.0
kl_str = ""
if updates:
    sub = updates[-min(12, len(updates)):]
    samples = sum(sum(u["fresh_games"].get(p, {}).get("samples", 0) for p in ("axis", "allies", "comintern")) for u in sub)
    sq = sum(sum(u["fresh_games"].get(p, {}).get("value_squared_error", 0.0) for p in ("axis", "allies", "comintern")) for u in sub)
    kl = sum(sum(u["fresh_games"].get(p, {}).get("policy_kl", 0.0) for p in ("axis", "allies", "comintern")) for u in sub)
    if samples > 0:
        kl_str = f", last-{len(sub)} KL={kl/samples:.3f} miss={100*math.sqrt(sq/samples):.2f}"
print(f"updates={c.get('updates', 0)}, episodes={c.get('episodes', 0)}, failed={failed}, ckpt={ckpt_gb:.2f}GB{kl_str}")
PY
}

cmd_stop() {
  local target
  if ! target=$(read_target); then
    log_msg "stop: no NIGHTLY_TARGET configured ($TARGET_FILE); nothing to stop"
    exit 0
  fi
  local name pattern rem
  name=$(basename "$target")
  pattern=$(target_process_pattern "$target")
  rem=$(count_matching "$pattern")
  if [ "$rem" -eq 0 ]; then
    touch "$target/STOP"
    log_msg "stop: $name already stopped (0 processes)"
    exit 0
  fi

  log_msg "stop: pausing $name cleanly ($rem processes active)"
  touch "$target/STOP"

  if [ -f "$target/supervisor.pid" ]; then
    local sup
    sup=$(cat "$target/supervisor.pid" 2>/dev/null | tr -d '[:space:]')
    if [ -n "$sup" ] && kill -0 "$sup" 2>/dev/null; then
      if ps -p "$sup" -o args= 2>/dev/null | grep -q "supervise_campaign_training"; then
        log_msg "stop: sending SIGTERM to supervisor $sup"
        kill -TERM "$sup" 2>/dev/null || true
      else
        log_msg "stop: supervisor.pid ($sup) is not supervise_campaign_training; skipping kill"
      fi
    fi
  fi

  local i
  for i in $(seq 1 150); do
    rem=$(count_matching "$pattern")
    if [ "$rem" -eq 0 ]; then
      local summary avail
      summary=$(morning_summary "$target")
      avail=$(free_gib)
      log_msg "stop: $name exited cleanly after ${i}s (${summary:-no manifest}, ${avail} GiB free)"
      exit 0
    fi
    sleep 1
  done

  rem=$(count_matching "$pattern")
  log_msg "stop: WARNING $rem processes still active for $name after 150s"
  pgrep -fl "$pattern" >> "$LOG_FILE" 2>&1 || true
  exit 1
}

write_plist() {
  local plist_path="$1" label="$2" action="$3" hour="$4" minute="$5" abandon="$6"
  mkdir -p "$(dirname "$plist_path")"
  cat > "$plist_path" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<!-- Managed by tools/nightly_campaign_training.sh -->
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>${label}</string>
    <key>WorkingDirectory</key>
    <string>${REPO_ROOT}</string>
    <key>ProgramArguments</key>
    <array>
        <string>/bin/bash</string>
        <string>${REPO_ROOT}/tools/nightly_campaign_training.sh</string>
        <string>${action}</string>
    </array>
    <key>EnvironmentVariables</key>
    <dict>
        <key>HOME</key>
        <string>${HOME}</string>
        <key>PATH</key>
        <string>/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin</string>
    </dict>
    <key>StartCalendarInterval</key>
    <dict>
        <key>Hour</key>
        <integer>${hour}</integer>
        <key>Minute</key>
        <integer>${minute}</integer>
    </dict>
    <key>AbandonProcessGroup</key>
    <${abandon}/>
    <key>StandardOutPath</key>
    <string>${LAUNCHD_LOG_FILE}</string>
    <key>StandardErrorPath</key>
    <string>${LAUNCHD_LOG_FILE}</string>
</dict>
</plist>
EOF
}

cmd_render_plists() {
  write_plist "$START_PLIST" "$START_LABEL" "start" 23 0 "true"
  write_plist "$STOP_PLIST" "$STOP_LABEL" "stop" 5 0 "false"
  if command -v plutil >/dev/null 2>&1; then
    plutil -lint "$START_PLIST" >/dev/null
    plutil -lint "$STOP_PLIST" >/dev/null
  fi
  echo "Wrote $START_PLIST and $STOP_PLIST"
}

cmd_install() {
  if ! read_target >/dev/null; then
    echo "ERROR: set a target first with: $0 set-target <run-part-dir>" >&2
    exit 1
  fi
  cmd_render_plists
  local domain="gui/$(id -u)"
  launchctl bootout "$domain/$START_LABEL" 2>/dev/null || true
  launchctl bootout "$domain/$STOP_LABEL" 2>/dev/null || true
  launchctl bootstrap "$domain" "$START_PLIST"
  launchctl bootstrap "$domain" "$STOP_PLIST"
  log_msg "install: loaded $START_LABEL (23:00) and $STOP_LABEL (05:00) in $domain"
}

cmd_uninstall() {
  local domain="gui/$(id -u)"
  launchctl bootout "$domain/$START_LABEL" 2>/dev/null || true
  launchctl bootout "$domain/$STOP_LABEL" 2>/dev/null || true
  rm -f "$START_PLIST" "$STOP_PLIST"
  log_msg "uninstall: unloaded and removed $START_LABEL and $STOP_LABEL"
}

cmd_status() {
  local target="(unset)"
  if target=$(read_target); then
    :
  else
    target="(unset)"
  fi
  local state="enabled"
  [ -e "$DISABLED_FILE" ] && state="disabled"
  echo "Target:   $target"
  echo "Schedule: 23:00 start / 05:00 stop ($state)"
  echo "Free disk: $(free_gib) GiB (minimum ${MIN_FREE_GIB} GiB)"
  if command -v launchctl >/dev/null 2>&1; then
    local domain="gui/$(id -u)"
    for lbl in "$START_LABEL" "$STOP_LABEL"; do
      if launchctl print "$domain/$lbl" >/dev/null 2>&1; then
        echo "Agent $lbl: loaded"
      else
        echo "Agent $lbl: NOT loaded"
      fi
    done
  fi
  if [ "$target" != "(unset)" ] && [ -d "$target" ]; then
    local pattern rem summary
    pattern=$(target_process_pattern "$target")
    rem=$(count_matching "$pattern")
    summary=$(morning_summary "$target")
    echo "Active processes: $rem"
    [ -n "$summary" ] && echo "Latest run state: $summary"
    [ -e "$target/FAILED" ] && echo "WARNING: $target/FAILED exists"
  fi
  if [ -f "$LOG_FILE" ]; then
    echo "Recent log ($LOG_FILE):"
    tail -n 6 "$LOG_FILE" | sed 's/^/  /'
  fi
}

case "${1:-}" in
  set-target)    shift; cmd_set_target "$@" ;;
  enable)        cmd_enable ;;
  disable)       cmd_disable ;;
  start)         shift; cmd_start "$@" ;;
  stop)          cmd_stop ;;
  render-plists) cmd_render_plists ;;
  install)       cmd_install ;;
  uninstall)     cmd_uninstall ;;
  status)        cmd_status ;;
  *)
    echo "Usage: $0 {set-target <dir>|install|uninstall|status|enable|disable|start [--force]|stop|render-plists}" >&2
    exit 2
    ;;
esac
