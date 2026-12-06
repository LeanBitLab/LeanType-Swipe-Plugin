#!/usr/bin/env bash
# Times the engine on a connected arm64 phone. Needs the swipes and word list in bench-data/ and the model in models/.
# CPU masks 80 / 01 are a fast and a slow core on a 6 + 2 core phone (cores 6-7 fast): adjust per phone.
set -euo pipefail
cd "$(dirname "$0")/.."
NDK=${NDK:-$HOME/Android/Sdk/ndk/28.0.13004108}
U=upstream/openswipe/engine
D=/data/local/tmp/ltswipe
mkdir -p build/phone
SRC=("$U"/src/swipe_{layout,net,beam,geo,engine}.cpp harness/phone_bench.cpp)
for t in aarch64-linux-android23 armv7a-linux-androideabi23; do
    "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++" --target=$t -std=c++20 -O3 -static-libstdc++ \
        -Wl,-z,max-page-size=16384 -I $U/include "${SRC[@]}" -o build/phone/bench-${t%%-*}
done
head -1000 bench-data/eval/heliboard-en.tsv > build/phone/swipes.tsv
adb shell mkdir -p $D
adb push build/phone/bench-aarch64 build/phone/bench-armv7a models/swipe-model.bin bench-data/dict/lt-en_US-words.tsv \
    upstream/openswipe/scripts/swipe/layouts/qwerty.tsv build/phone/swipes.tsv $D/
for abi in aarch64 armv7a; do
    for core in 80:fast 01:slow; do
        echo "$abi ${core#*:} core"
        adb shell "cd $D && chmod 755 bench-$abi && taskset ${core%:*} ./bench-$abi swipe-model.bin lt-en_US-words.tsv qwerty.tsv swipes.tsv 0.37374"
    done
done
adb shell rm -r $D
