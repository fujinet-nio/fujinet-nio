#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cc=${CC:-cc}
ar=${AR:-ar}
for dep in apio epio; do
    if ! test -f ".deps/$dep/include/$dep.h"; then
        echo "Run ./scripts/setup.sh --host-only from the bridge directory first" >&2
        exit 2
    fi
done
status=0
for mode in debug release; do
    set -- -std=gnu11 -DAPIO_EMULATION=1 -fshort-enums -I.deps/apio/include -I.deps/epio/include -Isrc
    if [ "$mode" = debug ]; then set -- "$@" -O0 -g; else set -- "$@" -O2 -DNDEBUG; fi
    echo "=== $mode ==="
    for src in .deps/epio/src/*.c; do
        "$cc" "$@" -c "$src" -o "$d/$(basename "$src" .c).o" || exit 2
    done
    "$ar" rcs "$d/libepio.a" "$d"/*.o || exit 2
    set -- "$@" -Wall -Wextra -Werror
    "$cc" "$@" src/capture_program.c tests/test_capture.c "$d/libepio.a" -o "$d/base" || exit 2
    "$d/base" || exit 2
    "$cc" "$@" lab/ab01c/reset_guard.c lab/ab01c/test_guard.c "$d/libepio.a" -o "$d/guard" || exit 2
    "$d/guard" || { rc=$?; [ "$rc" = 1 ] || exit 2; status=1; }
done
exit "$status"
