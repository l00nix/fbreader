#!/bin/sh
# Build from a source checkout with a prepared ELKS IA-16 toolchain.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ -n "${ELKS:-}" ]; then
    PATH="$ELKS/cross/bin:$ELKS/elks/tools/bin:$PATH"
    export PATH
fi
exec make -C "$root/native" "$@"
