#!/usr/bin/env bash
# Shape-only decode on a connected arm64 phone, old settings vs the engine's fast defaults, on a fast and a slow core.
# Engine sources come from the app copy. Core masks 80 / 01 suit a 6 + 2 core phone (cores 6-7 fast): adjust per phone.
set -euo pipefail
cd "$(dirname "$0")/.."
NDK=${NDK:-$HOME/Android/Sdk/ndk/28.0.13004108}
U=${ENGINE:?set ENGINE to an engine directory that holds include/ and src/}
D=/data/local/tmp/ltshape
mkdir -p build/phone
CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++"
F=()
[ -f $U/src/swipe_fp16.cpp ] && F=(build/phone/fp16.o) &&
    "$CXX" --target=aarch64-linux-android23 -march=armv8.2-a+fp16 -std=c++20 -O3 -I $U/include -c $U/src/swipe_fp16.cpp -o ${F[0]}
"$CXX" --target=aarch64-linux-android23 -std=c++20 -O3 -static-libstdc++ \
    -Wl,-z,max-page-size=16384 -I $U/include $U/src/swipe_{layout,net,beam,geo,engine}.cpp ${F[@]+"${F[@]}"} harness/phone_shape.cpp -o build/phone/shape-aarch64
head -${SWIPES:-1000} bench-data/eval/heliboard-en.tsv > build/phone/swipes.tsv
adb shell mkdir -p $D
adb push build/phone/shape-aarch64 bench-data/dict/lt-en_US-words.tsv upstream/openswipe/scripts/swipe/layouts/qwerty.tsv build/phone/swipes.tsv $D/
adb shell chmod 755 $D/shape-aarch64
for core in 80:fast 01:slow; do
    for mode in base fast; do
        echo -n "${core#*:} core, "
        adb shell "cd $D && taskset ${core%:*} ./shape-aarch64 $mode lt-en_US-words.tsv qwerty.tsv swipes.tsv 0.37374"
    done
done
adb shell rm -r $D
