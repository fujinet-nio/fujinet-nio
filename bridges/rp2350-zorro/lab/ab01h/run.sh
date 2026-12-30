#!/bin/sh
set -eu
cd "$(dirname "$0")"
python3 -B -c 'import arm' || exit 2
python3 -B check.py || { rc=$?; [ "$rc" = 10 ] && exit 1; exit 2; }
