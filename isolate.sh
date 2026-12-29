#!/bin/bash
set -euo pipefail
umask 077
here=$(cd "$(dirname "$0")" && pwd -P)
job=$1
case "$job" in *[!A-Za-z0-9_-]*|'') exit 42;; esac
mode=$2
policy=build
case "$mode" in krun|srun|check|jest|tsc) policy=run;;esac
[[ "$policy" =~ ^(build|run)$ ]]
dir="$here/sandbox/$job"
[[ -d "$dir" && ! -L "$dir" ]]
[[ "$(uname -s)" = Darwin && -x /usr/bin/sandbox-exec ]] || exit 44
[[ ! -L "$here/sandbox" && -d "$here/sandbox" ]] || exit 45
jdk="$dir/tmp/no-jdk"
kt="$dir/tmp/no-kotlin"
rn="$dir/tmp/no-rn"
sdk="/"
node=$(realpath "$(command -v node)")
case "$mode" in
  kotlin|krun) jdk=$(realpath "$here/kits/jdk/Contents/Home")
    kt=$(realpath "$here/kits/kotlin")
    [[ -x "$jdk/bin/java" && -r "$kt/lib/kotlin-stdlib.jar" ]] || exit 46;;
  tsc|jest) rn=$(realpath "$here/kits/rn")
    [[ -d "$rn/node_modules" ]] || exit 47;;
  swift|srun) sw=$(xcrun --find swiftc)
    sdk=$(xcrun --show-sdk-path);;
esac
cd "$dir"
mkdir -p tmp/cache
case "$mode" in
 swift) set -- "$sw" -swift-version 6 -module-cache-path "$dir/tmp/cache" -sdk "$sdk" -module-name Lab main.swift src/*.swift -o swift-case;;
 srun) set -- "$dir/swift-case";;
 kotlin) set -- "$jdk/bin/java" -Djava.io.tmpdir="$dir/tmp" -Duser.home="$dir" -Dkotlin.home="$kt" -XX:ActiveProcessorCount=3 -XX:-UsePerfData -Xmx1g -cp "$kt/lib/kotlin-compiler.jar" org.jetbrains.kotlin.cli.jvm.K2JVMCompiler -no-reflect -cp "$kt/lib/kotlinx-coroutines-core-jvm.jar" -jvm-target 17 -d "$dir/classes" Main.kt src/*.kt;;
 krun) set -- "$jdk/bin/java" -Djava.io.tmpdir="$dir/tmp" -Duser.home="$dir" -XX:ActiveProcessorCount=2 -XX:-UsePerfData -Xmx192m -cp "$dir/classes:$kt/lib/kotlin-stdlib.jar:$kt/lib/kotlinx-coroutines-core-jvm.jar" MainKt;;
 jest) set -- "$node" "$rn/node_modules/jest/bin/jest.js" --runInBand --no-cache --silent --config "$dir/jest.config.cjs" --runTestsByPath "$dir/unit.test.js";;
 tsc) set -- "$node" "$rn/node_modules/typescript/bin/tsc" --noEmit --pretty false --project "$dir/tsconfig.json";;
 check) set -- "$node" "$dir/probe.cjs";;
 *) exit 43;;
esac
ulimit -t 65
ulimit -n 512
ulimit -f 196608
ulimit -c 0
exec env -i HOME="$dir" CFFIXED_USER_HOME="$dir" USER=bench LOGNAME=bench LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 TZ=UTC TMPDIR="$dir/tmp" TMP="$dir/tmp" TEMP="$dir/tmp" PATH=/usr/bin:/bin SDKROOT="$sdk" NODE_ENV=test CI=1 NODE_PATH="$rn/node_modules" JAVA_HOME="$jdk" /usr/bin/sandbox-exec -D WORK="$dir" -D NODE="$node" -D JDK="$jdk" -D KOTLIN="$kt" -D RN="$rn" -D EXEC="$dir/swift-case" -f "$here/policies/$policy.sb" "$@"
