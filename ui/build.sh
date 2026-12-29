#!/bin/bash
# Builds unsigned synthetic fixtures. No signing material or device connection.
set -euo pipefail
umask 077
here=$(cd "$(dirname "$0")" && pwd -P)
tooling="$ANDROID_HOME/build-tools/36.0.0"
platform="$ANDROID_HOME/platforms/android-36/android.jar"
kt="$KOTLIN_HOME"
java="$JAVA_HOME/bin"
[[ -r "$platform" && -x "$tooling/aapt2" && -x "$java/java" && -r "$kt/lib/kotlin-compiler.jar" ]] || exit 1
export PATH="$java:$PATH"
mkdir -p "$here/../build/android"
work=$(mktemp -d "$here/../build/android/build.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
for flavor in broken fixed; do
  fault=false
  if [[ "$flavor" = broken ]]; then fault=true; fi
  b="$work/$flavor"
  mkdir -p "$b/gen" "$b/classes" "$b/dex"
  cp -R "$here/template/." "$b/"
  sed "s/LAB_FAULTS/$fault/g" "$here/template/src/MainActivity.kt" > "$b/src/MainActivity.kt"
  "$tooling/aapt2" compile --dir "$b/res" -o "$b/res.zip"
  "$tooling/aapt2" link -I "$platform" --manifest "$b/AndroidManifest.xml" --java "$b/gen" -o "$b/base.apk" "$b/res.zip"
  "$java/javac" --release 8 -classpath "$platform" -d "$b/classes" "$b"/gen/lab/q4/transit/R.java
  "$java/java" -Dkotlin.home="$kt" -cp "$kt/lib/kotlin-compiler.jar" org.jetbrains.kotlin.cli.jvm.K2JVMCompiler \
    -no-reflect -jvm-target 17 -cp "$platform:$b/classes" -d "$b/classes" "$b"/src/*.kt
  "$java/jar" cf "$b/app.jar" -C "$b/classes" .
  "$tooling/d8" --min-api 29 --lib "$platform" --output "$b/dex" "$b/app.jar" "$kt/lib/kotlin-stdlib.jar"
  zip -qj "$b/base.apk" "$b"/dex/classes*.dex
  target="$here/../build/android/$flavor-unsigned.apk"
  "$tooling/zipalign" -f 4 "$b/base.apk" "$target"
  "$tooling/zipalign" -c 4 "$target"
  "$tooling/aapt2" dump permissions "$target"
  echo "$flavor ready"
done
