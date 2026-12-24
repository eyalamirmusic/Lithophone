#!/usr/bin/env bash
# Runs on the Mac Studio, called by tools/remote.sh web-run: the web build in
# headless Chrome, through eacp's launcher. Options before -- are the launcher's
# (--timeout 200, --run-for 30), those after it the game's. Prints what matters
# with real seconds since the start; the whole log is build-web/last-run.log.
set -uo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
log="$root/build-web/last-run.log"
chrome="${CHROME:-/Applications/Google Chrome.app/Contents/MacOS/Google Chrome}"
node="$(command -v node || echo /opt/homebrew/bin/node)"
eacp="$(grep -hoE '[^ ="]*/CPM/eacp/[0-9a-f]+' "$root/build-web/build.ninja" | head -n 1)"

launcher=()

while [[ $# -gt 0 && "$1" != "--" ]]; do
    launcher+=("$1")
    shift
done

[[ $# -eq 0 ]] || shift

"$node" "$eacp/CMake/Web/Launch.mjs" headless "$root/build-web/bin/Lithophone.js" \
    --webgpu --isolated --chrome "$chrome" ${launcher[@]+"${launcher[@]}"} -- --mute "$@" 2>&1 \
    | perl -MTime::HiRes=time -ne \
        'BEGIN { $| = 1; $t = time } printf "%7.2f  %s", time - $t, $_' > "$log"
code="${PIPESTATUS[0]}"

# A shader that fails is printed whole: its first lines are enough.
grep -vE 'ERROR:(gles|gpu|google_apis|registration)|DevTools listening' "$log" \
    | cut -c1-400 | awk 'NR <= 60 { print; next } { rest[NR % 40] = $0 }
        END { if (NR > 100) print "..."
              for (i = (NR > 100 ? NR - 39 : 61); i <= NR; ++i) print rest[i % 40] }'

if grep -q 'WebGPU: ' "$log"; then
    echo "WEBGPU ERRORS: $(grep -c 'WebGPU: ' "$log")"
    [[ "$code" -ne 0 ]] || code=1
fi

if grep -q 'GPU device: no WebGPU device' "$log"; then
    [[ "$code" -ne 0 ]] || code=1
fi

echo "EXIT $code (full log: studio:$log)"
exit "$code"
