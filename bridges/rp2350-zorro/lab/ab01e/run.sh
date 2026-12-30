#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=${CC:-cc}
ar=${AR:-ar}
d=$tmp
for profile in debug release; do
    echo "=== $profile ==="
    if [ "$profile" = debug ]; then set -- -O0 -g; else set -- -O2 -DNDEBUG; fi
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic "$@" lab/ab01e/test_lifecycle.c -o "$tmp/life" || exit 2
    "$tmp/life"
    set -- "$@" -std=gnu11 -DAPIO_EMULATION=1 -fshort-enums -I.deps/apio/include -I.deps/epio/include
    for src in .deps/epio/src/*.c; do
        "$cc" "$@" -c "$src" -o "$d/$(basename "$src" .c).o" || exit 2
    done
    "$ar" rcs "$d/libepio.a" "$d"/*.o || exit 2
    set -- "$@" -Wall -Wextra -Werror
    "$cc" "$@" lab/ab01c/reset_guard.c lab/ab01e/test_handoff.c "$d/libepio.a" -o "$d/handoff" || exit 2
    "$d/handoff"
done
echo 'PASS logical lifecycle only. Reset delivery and physical bus service remain unverified.'
