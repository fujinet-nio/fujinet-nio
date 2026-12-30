#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=${CC:-cc}
ar=${AR:-ar}
d=$tmp
for file in lab/ab01e/lifecycle.h lab/ab01d/irq_policy.h .deps/apio/include/apio.h .deps/epio/include/epio.h; do
    if [ ! -f "$file" ]; then echo "Missing $file. See lab/ab01g/README.md" >&2; exit 2; fi
done
status=0
for profile in debug release; do
    echo "=== $profile ==="
    if [ "$profile" = debug ]; then set -- -O0 -g; else set -- -O2 -DNDEBUG; fi
    set -- "$@" -std=gnu11 -DAPIO_EMULATION=1 -fshort-enums -I.deps/apio/include -I.deps/epio/include
    for src in .deps/epio/src/*.c; do
        "$cc" "$@" -c "$src" -o "$d/$(basename "$src" .c).o" || exit 2
    done
    "$ar" rcs "$d/libepio.a" "$d"/*.o || exit 2
    set -- "$@" -Wall -Wextra -Werror

    "$cc" "$@" lab/ab01c/reset_guard.c lab/ab01g/test_integration.c "$d/libepio.a" -o "$d/integration" || exit 2
    "$d/integration" || exit 2
    "$cc" "$@" lab/ab01g/test_bus.c -o "$d/check" || exit 2
    "$d/check" || { rc=$?; [ "$rc" = 1 ] || exit 2; status=1; }
done
if [ "$status" = 1 ]; then echo "UNMET: delayed ACK stress. No hardware timing qualification."; fi
exit "$status"
