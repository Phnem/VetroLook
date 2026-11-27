#!/bin/sh
# Configure and build the Qt shell on Linux; optionally test or run it.
#   qt/scripts/build.sh            build
#   qt/scripts/build.sh test       build and run both CTest tests
#   qt/scripts/build.sh run ...    build and start the shell with arguments
# QT_PREFIX overrides the SDK fetched into qt/build/sdk/linux.
set -eu
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
qt=${QT_PREFIX:-$source_dir/build/sdk/linux}
if [ ! -d "$qt/lib/cmake/Qt6" ]; then
    echo "No Qt in $qt. Fetch it first: python3 qt/scripts/fetch_qt.py linux" >&2
    exit 1
fi

cd "$source_dir"
cmake --preset linux -DCMAKE_PREFIX_PATH="$qt"
cmake --build --preset linux

case ${1:-} in
    test) ctest --preset linux --verbose ;;
    run) shift; exec "$source_dir/build/linux/VetroLookQtShell" "$@" ;;
    "") ;;
    *) echo "usage: build.sh [test | run [arguments]]" >&2; exit 2 ;;
esac
