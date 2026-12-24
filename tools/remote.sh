#!/usr/bin/env bash
# Builds, tests and renders on the Mac Studio; run it from the MacBook.
#   tools/remote.sh sync
#   tools/remote.sh build [target...]
#   tools/remote.sh web-build
#   tools/remote.sh web-run [launcher options...] [-- game args...]
#   tools/remote.sh web-page <shot name> <seconds,seconds...> [WxH [--profile | --no-webgpu | --no-isolation | --phone [touches...]] [-- game args...]]
#   tools/remote.sh test <target> [args...]
#   tools/remote.sh shot <target> <local.png> [preview args...]
#   tools/remote.sh exec <target> [args...]
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
host="studio"
remote="Code/GameIdea"
lock="/tmp/lithophone-remote.lock"

usage()
{
    sed -n '2,10p' "$root/tools/remote.sh" | cut -c3-
    exit 2
}

[[ $# -ge 1 ]] || usage

if [[ -z "${LITHO_REMOTE_LOCKED:-}" ]]; then
    exec env LITHO_REMOTE_LOCKED=1 lockf -k "$lock" "$root/tools/remote.sh" "$@"
fi

quoted()
{
    [[ $# -eq 0 ]] || printf '%q ' "$@"
}

on_studio()
{
    ssh -o ConnectTimeout=10 "$host" "bash -c $(printf '%q' "set -o pipefail; cd ~/$remote && $1")"
}

sync_sources()
{
    ssh -o ConnectTimeout=10 "$host" "mkdir -p $remote"
    rsync -az --delete --exclude .git --exclude 'build*/' \
        --exclude 'cmake-build-*/' --exclude shots/ "$root/" "$host:$remote/"
}

build()
{
    sync_sources
    on_studio "tools/studio-build.sh $(quoted "$@")"
}

web_build()
{
    sync_sources
    on_studio "tools/studio-build.sh --web Lithophone"
}

binary_of()
{
    echo "if [[ -d build/bin/$1.app ]]; then bin=build/bin/$1.app/Contents/MacOS/$1; else bin=build/bin/$1; fi"
}

command="$1"
shift

case "$command" in
    sync)
        sync_sources
        echo "synced"
        ;;
    build)
        build "$@"
        ;;
    web-build)
        web_build
        on_studio "ls -l build-web/bin/*.html build-web/bin/*.js \$(ls build-web/bin/*.wasm 2> /dev/null) | awk '{ printf \"%10.2f MB  %s\\n\", \$5 / 1048576, \$NF }'"
        ;;
    web-run)
        web_build
        on_studio "tools/studio-web-run.sh $(quoted "$@")"
        ;;
    web-page)
        [[ $# -ge 2 ]] || usage
        out="$1"
        times="$2"
        size="${3:-1600x900}"
        shift $(($# < 3 ? $# : 3))
        web_build
        code=0
        on_studio "mkdir -p shots; \$(command -v node || echo /opt/homebrew/bin/node) tools/web-page.mjs build-web/bin shots/$out $times $size $(quoted "$@")" || code=$?

        for at in ${times//,/ }; do
            scp -q "$host:$remote/shots/$out-$at.png" "$root/shots/" && echo "$root/shots/$out-$at.png"
        done

        exit "$code"
        ;;
    test)
        [[ $# -ge 1 ]] || usage
        target="$1"
        shift
        build "$target"
        on_studio "$(binary_of "$target"); EACP_HEADLESS=1 \$bin $(quoted "$@") > build/last-test.log 2>&1; code=\$?; tail -n 40 build/last-test.log | grep -vE '^(\[ *(OK|RUN) *\]|PASS|ok )'; exit \$code"
        ;;
    shot)
        [[ $# -ge 2 ]] || usage
        target="$1"
        out="$2"
        shift 2
        [[ "$out" == */* ]] || out="shots/$out"
        [[ "$out" == /* ]] || out="$root/$out"
        build "$target"
        on_studio "$(binary_of "$target"); mkdir -p shots && rm -f shots/$target.png && EACP_HEADLESS=1 \$bin --out shots/$target.png $(quoted "$@") 2>&1 | tail -n 20"
        mkdir -p "$(dirname "$out")"
        scp -q "$host:$remote/shots/$target.png" "$out"
        echo "$out"
        ;;
    exec)
        [[ $# -ge 1 ]] || usage
        target="$1"
        shift
        build "$target"
        on_studio "$(binary_of "$target"); \$bin $(quoted "$@") 2>&1 | tail -n 40"
        ;;
    *)
        usage
        ;;
esac
