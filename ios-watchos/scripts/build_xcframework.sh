#!/usr/bin/env bash
# Optional: prebuilt PanchangCore.xcframework for consumers that do not use SwiftPM.
# The apps in this repo compile core-c from source through the root Package.swift
# and do not need this. Requires macOS with Xcode command line tools.
set -euo pipefail
cd "$(dirname "$0")/../.."

OUT=build/apple
SRC=(core-c/src/*.c)
rm -rf "$OUT" && mkdir -p "$OUT/headers"
cp core-c/include/panchang.h "$OUT/headers/"
cat > "$OUT/headers/module.modulemap" <<'MAP'
module CPanchang {
    header "panchang.h"
    export *
}
MAP

build_slice() { # name sdk min-version-flag arch...
  local name=$1 sdk=$2 minflag=$3; shift 3
  local objdir="$OUT/$name/obj" archflags=()
  for a in "$@"; do archflags+=(-arch "$a"); done
  mkdir -p "$objdir"
  for f in "${SRC[@]}"; do
    xcrun --sdk "$sdk" clang -std=c99 -O2 -Wall -Wextra -Werror \
      "${archflags[@]}" "$minflag" -Icore-c/include -Icore-c/src \
      -c "$f" -o "$objdir/$(basename "${f%.c}").o"
  done
  xcrun libtool -static -o "$OUT/$name/libpanchang.a" "$objdir"/*.o
}

build_slice ios            iphoneos         -mios-version-min=17.0               arm64
build_slice ios-sim        iphonesimulator  -mios-simulator-version-min=17.0     arm64 x86_64
build_slice watchos        watchos          -mwatchos-version-min=10.0           arm64 arm64_32
build_slice watchos-sim    watchsimulator   -mwatchos-simulator-version-min=10.0 arm64 x86_64

args=()
for s in ios ios-sim watchos watchos-sim; do
  args+=(-library "$OUT/$s/libpanchang.a" -headers "$OUT/headers")
done
xcodebuild -create-xcframework "${args[@]}" -output "$OUT/PanchangCore.xcframework"
echo "Wrote $OUT/PanchangCore.xcframework"
