#!/usr/bin/env bash
# Builds panchang_jni.c for the host JVM and runs JniSmokeTest against it.
set -euo pipefail
cd "$(dirname "$0")/../.."

JAVA_HOME="${JAVA_HOME:-$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")}"
OUT=tests/jni/out
mkdir -p "$OUT"

case "$(uname -s)" in
  Darwin) PLATFORM=darwin; LIB="$OUT/libpanchang_jni.dylib" ;;
  *)      PLATFORM=linux;  LIB="$OUT/libpanchang_jni.so" ;;
esac

"${CC:-cc}" -std=c99 -O2 -Wall -Wextra -Werror -fPIC -shared \
  -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/$PLATFORM" -Icore-c/include -Icore-c/src \
  android-wearos/core/src/main/cpp/panchang_jni.c core-c/src/*.c -lm -o "$LIB"

javac -d "$OUT" tests/jni/com/nareshagarwal/panchangkit/core/PanchangNative.java tests/jni/JniSmokeTest.java
java -cp "$OUT" JniSmokeTest "$(pwd)/$LIB"
