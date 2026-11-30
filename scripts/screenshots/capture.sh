#!/usr/bin/env bash
#
# capture.sh -- Reproducibly capture the README screenshots of NCD.
#
# Builds a throwaway demo directory tree, indexes it with NCD in per-user
# mode (nothing is written to /var/lib/ncd or your real NCD data), drives
# the real TUI and agent commands inside a detached tmux session, and
# renders each pane to a PNG with render_ansi.py.
#
# Requirements (Linux / WSL): bash, tmux, script (util-linux), python3 + Pillow,
# a monospace TTF (DejaVu Sans Mono by default), and a built NewChangeDirectory.
#
# Usage:
#   ./build.sh                                   # build NewChangeDirectory first
#   scripts/screenshots/capture.sh               # writes assets/screenshots/*.png
#
# Environment overrides:
#   NCD_BIN    path to the NewChangeDirectory binary (default: <repo>/NewChangeDirectory)
#   DEMO_HOME  where the demo tree is created and shown as $HOME (default: /home/dev;
#              falls back to /tmp/ncd-demo/home/dev if /home/dev can't be created)
#   OUT_DIR    output directory for PNGs (default: <repo>/assets/screenshots)
#   KEEP=1     keep the work dir, demo tree and raw .ansi captures
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
NCD_BIN="${NCD_BIN:-${REPO_ROOT}/NewChangeDirectory}"
OUT_DIR="${OUT_DIR:-${REPO_ROOT}/assets/screenshots}"
COLS=120
SESSION="ncd-shot-$$"

for tool in tmux script python3; do
    command -v "$tool" >/dev/null || { echo "capture.sh: '$tool' is required" >&2; exit 1; }
done
python3 -c "import PIL" 2>/dev/null || { echo "capture.sh: python3 Pillow is required (pip install pillow)" >&2; exit 1; }
[[ -x "$NCD_BIN" ]] || { echo "capture.sh: NCD binary not found at $NCD_BIN (run ./build.sh or set NCD_BIN)" >&2; exit 1; }
"$NCD_BIN" -v >/dev/null || { echo "capture.sh: $NCD_BIN does not run on this machine" >&2; exit 1; }

# ------------------------------------------------------------------ demo tree
DEMO_HOME="${DEMO_HOME:-/home/dev}"
if [[ -e "$DEMO_HOME" && ! -e "$DEMO_HOME/.ncd-demo" ]]; then
    echo "capture.sh: $DEMO_HOME exists and is not an NCD demo tree; set DEMO_HOME" >&2
    exit 1
fi
if ! mkdir -p "$DEMO_HOME" 2>/dev/null; then
    DEMO_HOME="/tmp/ncd-demo/home/dev"
    echo "capture.sh: using DEMO_HOME=$DEMO_HOME" >&2
    mkdir -p "$DEMO_HOME"
fi
touch "$DEMO_HOME/.ncd-demo"

dirs=(
  projects/acme-web/src/components/header projects/acme-web/src/components/footer
  projects/acme-web/src/pages projects/acme-web/public/images projects/acme-web/tests/e2e
  projects/acme-api/src/handlers projects/acme-api/src/models projects/acme-api/migrations
  projects/acme-api/tests/unit projects/acme-api/docs
  projects/acme-admin/src/views projects/acme-shared/src/utils
  projects/ncd-plugins/src projects/ncd-plugins/tests
  projects/payments-service/src/main/java/com/acme/payments
  projects/payments-service/src/test/java projects/payments-service/deploy/k8s
  projects/ml-pipeline/notebooks projects/ml-pipeline/src/features projects/ml-pipeline/src/training
  projects/ml-pipeline/data/raw projects/ml-pipeline/data/processed
  projects/infra/terraform/modules/vpc projects/infra/terraform/modules/eks projects/infra/ansible/roles
  projects/mobile-app/android/app/src projects/mobile-app/ios/AcmeApp projects/mobile-app/src/screens
  work/clients/contoso/reports/2026 work/clients/fabrikam/reports/2026 work/clients/fabrikam/invoices
  docs/notes/meetings docs/specs/api docs/specs/ui
  downloads/installers downloads/datasets
  src/github.com/acme/cli/cmd src/github.com/acme/cli/internal/config src/github.com/acme/sdk-go/client
  vendor/acme-legacy/src
)
for d in "${dirs[@]}"; do mkdir -p "$DEMO_HOME/$d"; done

# ------------------------------------------------------------------ sandbox
WORK="$(mktemp -d)"
mkdir -p "$WORK/bin" "$WORK/data" "$WORK/run" "$WORK/raw"
# Shim so the real wrapper runs unchanged but NCD keeps its data in $WORK.
cat > "$WORK/bin/NewChangeDirectory" <<EOF
#!/bin/sh
exec "$NCD_BIN" --user-mode "\$@"
EOF
chmod +x "$WORK/bin/NewChangeDirectory"
cp "$REPO_ROOT/ncd" "$WORK/bin/ncd"

cleanup() {
    tmux kill-session -t "$SESSION" 2>/dev/null || true
    if [[ "${KEEP:-0}" != "1" ]]; then
        rm -rf "$WORK"
        rm -rf "$DEMO_HOME"
    else
        echo "kept: $WORK  $DEMO_HOME"
    fi
}
trap cleanup EXIT

export XDG_DATA_HOME="$WORK/data" XDG_RUNTIME_DIR="$WORK/run"
echo "Indexing demo tree..."
script -qec "'$WORK/bin/NewChangeDirectory' -r '$DEMO_HOME'" /dev/null >/dev/null

# ------------------------------------------------------------------ tmux helpers
tmux new-session -d -s "$SESSION" -x "$COLS" -y 32 \
    "env -i HOME='$DEMO_HOME' TERM=xterm-256color LANG=C.UTF-8 PATH=/usr/bin:/bin \
     XDG_DATA_HOME='$XDG_DATA_HOME' XDG_RUNTIME_DIR='$XDG_RUNTIME_DIR' bash --norc --noprofile"
sleep 0.4
type_line() { tmux send-keys -t "$SESSION" -l "$1"; tmux send-keys -t "$SESSION" Enter; sleep "${2:-0.6}"; }
keys()      { tmux send-keys -t "$SESSION" "$@"; sleep 0.4; }
grab()      { tmux capture-pane -t "$SESSION" -e -p > "$WORK/raw/$1.ansi"; }

type_line "PS1='\[\e[32m\]dev@box\[\e[0m\]:\[\e[94m\]\w\[\e[0m\]\$ '"
type_line "ncd() { source '$WORK/bin/ncd' \"\$@\"; }; cd ~; clear"

# Shot 1: selector -- jump, then search + live filter
type_line "ncd payments" 1.0
type_line "ncd src" 1.0
keys -l "acme"
keys Down
grab hero
keys Escape; keys Escape

# Shot 2: navigator mode
tmux resize-window -t "$SESSION" -x "$COLS" -y 24 2>/dev/null || true
type_line "cd ~/projects/acme-api; clear"
type_line "ncd ." 1.0
grab navigator
keys Escape

# Shot 3: agent mode (deterministic, machine-readable output)
tmux resize-window -t "$SESSION" -x "$COLS" -y 40 2>/dev/null || true
type_line "cd ~; clear"
type_line "ncd --agent:query tests"
type_line "ncd --agent:query acme/src --limit 3"
type_line "ncd --agent:query terraform --json"
type_line "ncd --agent:tree ~/projects/acme-api --depth 2 --flat"
type_line "ncd --agent:check ~/projects/infra/terraform; echo \"exit=\$?\""
type_line "ncd --agent:mkdir ~/projects/acme-api/src/routes --json"
grab agent

# ------------------------------------------------------------------ render
mkdir -p "$OUT_DIR"
R="python3 ${SCRIPT_DIR}/render_ansi.py"
$R "$WORK/raw/hero.ansi"      "$OUT_DIR/ncd-selector.png"  --cols "$COLS" --title "ncd — search, filter, jump"
$R "$WORK/raw/navigator.ansi" "$OUT_DIR/ncd-navigator.png" --cols "$COLS" --title "ncd . — navigator mode"
$R "$WORK/raw/agent.ansi"     "$OUT_DIR/ncd-agent.png"     --cols "$COLS" --title "ncd --agent — for coding agents"
[[ "${KEEP:-0}" == "1" ]] && cp "$WORK"/raw/*.ansi "$OUT_DIR/" || true
echo "Screenshots written to $OUT_DIR"
