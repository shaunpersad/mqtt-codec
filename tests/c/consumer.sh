#!/bin/sh
# Builds tests/c/smoke.c as a C-only project in each way that a C project can use the codec:
# - add_subdirectory
# - find_package, after an install
# - pkg-config, with no CMake
# CMAKE_CXX_COMPILER is "false", so a step that needs a C++ compiler fails.
#
# Usage: consumer.sh SOURCE_DIR WORK_DIR
set -eu

source_dir=$1
work=$2
here=$(cd "$(dirname "$0")" && pwd)
flags="-Wall -Wextra -pedantic-errors -Werror"

rm -rf "$work"
mkdir -p "$work"

# Runs a command quietly, and prints its output when it fails.
run() {
  if ! "$@" >"$work/log" 2>&1; then
    cat "$work/log"
    echo "failed: $*"
    exit 1
  fi
}

echo "add_subdirectory:"
run cmake -S "$here/consumer" -B "$work/subdirectory" -DMQTT_CODEC_CONSUME=subdirectory \
  -DMQTT_CODEC_SOURCE_DIR="$source_dir" -DCMAKE_CXX_COMPILER=false -DCMAKE_C_FLAGS="$flags"
run cmake --build "$work/subdirectory"
"$work/subdirectory/consumer"

echo "find_package:"
run cmake -S "$source_dir" -B "$work/library" -DMQTT_CODEC_BUILD_TESTS=OFF -DCMAKE_CXX_COMPILER=false
run cmake --build "$work/library"
run cmake --install "$work/library" --prefix "$work/prefix"
run cmake -S "$here/consumer" -B "$work/package" -DCMAKE_PREFIX_PATH="$work/prefix" -DCMAKE_CXX_COMPILER=false \
  -DCMAKE_C_FLAGS="$flags"
run cmake --build "$work/package"
"$work/package/consumer"

echo "pkg-config:"
if command -v pkg-config >/dev/null 2>&1; then
  pc_dir=$(dirname "$(find "$work/prefix" -name mqtt_codec.pc)")
  cflags=$(PKG_CONFIG_PATH="$pc_dir" pkg-config --cflags mqtt_codec)
  libs=$(PKG_CONFIG_PATH="$pc_dir" pkg-config --libs mqtt_codec)
  arch=""
  if command -v lipo >/dev/null 2>&1; then
    # On macOS, build for the architecture that CMake built the library for. They differ when CMake runs under
    # Rosetta.
    arch="-arch $(lipo -archs "$(find "$work/prefix" -name libmqtt_codec.a)")"
  fi
  # The flags stay unquoted, so the shell splits them into arguments.
  run "${CC:-cc}" -std=c99 $arch $flags $cflags "$here/smoke.c" $libs -o "$work/pkg-config-consumer"
  "$work/pkg-config-consumer"
else
  echo "skipped: pkg-config is not installed"
fi
