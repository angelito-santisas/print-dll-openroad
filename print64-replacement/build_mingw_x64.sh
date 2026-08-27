#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "$0")" && pwd)"
output_dir="$project_dir/bin/x64"

mkdir -p "$output_dir"

x86_64-w64-mingw32-gcc \
  -std=c11 \
  -O2 \
  -Wall \
  -Wextra \
  -Werror \
  -shared \
  -static-libgcc \
  -Wl,--subsystem,windows \
  -Wl,--no-insert-timestamp \
  -Wl,--out-implib,"$output_dir/libprint64.a" \
  -o "$output_dir/print64.dll" \
  "$project_dir/src/print64.c" \
  "$project_dir/src/print64.def" \
  -lcomdlg32 \
  -lgdi32 \
  -luser32 \
  -lwinspool

x86_64-w64-mingw32-gcc \
  -std=c11 \
  -O2 \
  -Wall \
  -Wextra \
  -Werror \
  -static-libgcc \
  -Wl,--no-insert-timestamp \
  -o "$output_dir/test_print64.exe" \
  "$project_dir/test/test_print64.c"

echo "Built $output_dir/print64.dll"
echo "Built $output_dir/test_print64.exe"
