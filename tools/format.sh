#!/bin/bash
# Checks or fixes the formatting of the C and C++ sources with clang-format.
#
# Usage: tools/format.sh [check|fix]
#
# CI uses clang-format 21.1.8 from PyPI (pip install clang-format==21.1.8). The clang-format in Xcode's toolchain
# gives the same output. Set CLANG_FORMAT to pick a binary.
set -eu
cd "$(dirname "$0")/.."

clang_format=${CLANG_FORMAT:-$(command -v clang-format || xcrun --find clang-format 2>/dev/null || true)}
if [ -z "$clang_format" ]; then
  echo "clang-format not found. Install it with: pip install clang-format==21.1.8" >&2
  exit 2
fi

# The vendored Catch2 files keep their own formatting.
files=()
while IFS= read -r file; do
  files+=("$file")
done < <(git ls-files 'src/*.c' 'src/*.h' 'include/*.h' 'fuzz/*.c' 'fuzz/*.h' 'tests/c/*.c' \
  'tests/_support/*.cpp' 'tests/_support/*.h' 'tests/codec/*.cpp' 'tests/spec/*.cpp')

if [ "${1:-check}" = fix ]; then
  "$clang_format" -i "${files[@]}"
else
  "$clang_format" --dry-run --Werror "${files[@]}"
  echo "${#files[@]} files are formatted."
fi
