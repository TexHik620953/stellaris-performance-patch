#!/bin/sh
# Run only the native Linux game in a separate environment; no system changes.
set -eu
if [ "$(uname -s)-$(uname -m)" != Linux-x86_64 ] || [ "$(id -u)" = 0 ]; then
    echo "Requires native Linux x86_64, as a normal user." >&2
    exit 1
fi
if [ "$#" -lt 1 ] || [ ! -x "$1/stellaris" ]; then
    echo "Usage: sh launch-jemalloc.sh /path/to/Stellaris [game arguments]" >&2
    exit 1
fi
cd -- "$1"
shift
for lib in /usr/lib/x86_64-linux-gnu/libjemalloc.so.2 /usr/lib64/libjemalloc.so.2 /usr/lib/libjemalloc.so.2; do
    if [ -f "$lib" ] && [ -r "$lib" ]; then
        echo "Experimental allocator: $lib"
        export LD_PRELOAD="$lib${LD_PRELOAD:+:$LD_PRELOAD}"
        exec ./stellaris "$@"
    fi
done
echo "System libjemalloc.so.2 not found. No changes made." >&2
exit 1
