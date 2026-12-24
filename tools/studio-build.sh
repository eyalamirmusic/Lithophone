#!/usr/bin/env bash
# Runs on the Mac Studio, called by tools/remote.sh: configures when needed,
# builds the named targets (all if none) and prints only what matters.
# With --web first it does so for the web preset, in build-web.
set -uo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/build"
web=""

if [[ "${1:-}" == "--web" ]]; then
    web=1
    build="$root/build-web"
    shift
fi

log="$build/last-build.log"
mkdir -p "$build"

report()
{
    awk -v own="^([.][.]|$root)/(Lib|Tests|Apps)/" '
        /(error|warning|note): / {
            shown = 0
            if ($0 ~ /error: / || ($0 ~ own && $0 ~ /warning: /)) shown = 5
        }
        /^CMake Error|^Undefined symbols|^duplicate symbol|^ld: error|^ninja: error/ {
            shown = 8
        }
        /^\[[0-9]+\/[0-9]+\]/ { shown = 0 }
        shown > 0 { print; --shown }
    ' "$log" | awk '!/^FAILED/' | head -n 120
}

finish()
{
    local code="$1"
    local found
    found="$(report)"
    [[ -z "$found" ]] || echo "$found"

    if [[ "$code" -eq 0 ]]; then
        echo "BUILD OK (${SECONDS}s)"
    else
        [[ -n "$found" ]] || tail -n 25 "$log"
        echo "BUILD FAILED (${SECONDS}s; full log: studio:$log)"
    fi

    exit "$code"
}

configure()
{
    if [[ -n "$web" ]]; then
        (cd "$root" && cmake --preset web "-DCPM_SOURCE_CACHE=$HOME/.cache/CPM")
        return
    fi

    local launchers=()

    if command -v ccache > /dev/null; then
        for lang in C CXX OBJC OBJCXX; do
            launchers+=("-DCMAKE_${lang}_COMPILER_LAUNCHER=ccache")
        done
    fi

    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        "-DCPM_SOURCE_CACHE=$HOME/.cache/CPM" \
        ${launchers[@]+"${launchers[@]}"}
}

if [[ ! -f "$build/build.ninja" ]]; then
    configure > "$log" 2>&1 || finish 1
fi

# -k 0: one broken file must not stop the rest of the named targets.
ninja -C "$build" -k 0 "$@" > "$log" 2>&1
finish $?
