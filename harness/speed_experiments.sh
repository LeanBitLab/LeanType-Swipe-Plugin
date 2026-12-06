#!/usr/bin/env bash
# Experiment builds of upstream's network (sources untouched), timed on an arm64 phone (masks as in phone_speed.sh).
# neon32: let clang use NEON on armv7. fp16: matrix-vector product in half precision on arm64 (needs asimdhp).
set -euo pipefail
cd "$(dirname "$0")/.."
NDK=${NDK:-$HOME/Android/Sdk/ndk/28.0.13004108}
CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++"
U=upstream/openswipe/engine
B=build/exp
D=/data/local/tmp/ltswipe
mkdir -p $B
python3 -I - <<'PY'
import re
src = open("upstream/openswipe/engine/src/swipe_net.cpp").read()
fp16 = '''inline void gemvAccum(float *__restrict out, int nOut, const float *__restrict x, int nIn, const float *__restrict W) {
    // experiment: single thread; weights converted to fp16 once per matrix; nOut is a multiple of 8, at most 384
    static std::unordered_map<const float *, std::vector<__fp16>> cache;
    const float *key = W;
    std::vector<__fp16> &h = cache[key];
    if (h.empty()) h.assign(W, W + size_t(nIn) * nOut);
    if (nOut % 8 || nOut > 384) __builtin_trap();
    __fp16 acc[384];
    for (int o = 0; o < nOut; o += 4) vst1_f16(acc + o, vcvt_f16_f32(vld1q_f32(out + o)));
    int i = 0;
    for (; i + 4 <= nIn; i += 4) {
        const float16_t x0 = x[i], x1 = x[i + 1], x2 = x[i + 2], x3 = x[i + 3];
        const __fp16 *w0 = h.data() + size_t(i) * nOut, *w1 = w0 + nOut, *w2 = w1 + nOut, *w3 = w2 + nOut;
        for (int o = 0; o < nOut; o += 8) {
            float16x8_t a = vld1q_f16(acc + o);
            a = vfmaq_n_f16(a, vld1q_f16(w0 + o), x0);
            a = vfmaq_n_f16(a, vld1q_f16(w1 + o), x1);
            a = vfmaq_n_f16(a, vld1q_f16(w2 + o), x2);
            a = vfmaq_n_f16(a, vld1q_f16(w3 + o), x3);
            vst1q_f16(acc + o, a);
        }
    }
    for (; i < nIn; ++i) {
        const float16_t xv = x[i];
        for (int o = 0; o < nOut; o += 8)
            vst1q_f16(acc + o, vfmaq_n_f16(vld1q_f16(acc + o), vld1q_f16(h.data() + size_t(i) * nOut + o), xv));
    }
    for (int o = 0; o < nOut; o += 4) vst1q_f32(out + o, vcvt_f32_f16(vld1_f16(acc + o)));
}
'''
new, n = re.subn(r"inline void gemvAccum\(.*?\n}\n", lambda m: fp16, src, count=1, flags=re.S)
assert n == 1
open("build/exp/swipe_net_fp16.cpp", "w").write("#include <arm_neon.h>\n#include <unordered_map>\n" + new)
PY
FLAGS="-std=c++20 -O3 -static-libstdc++ -I $U/include"
OTHER=("$U"/src/swipe_{layout,beam,geo,engine}.cpp harness/phone_bench.cpp)
build() { # name target net-source net-flags...
    local name=$1 target=$2 net=$3; shift 3
    $CXX --target=$target $FLAGS "$@" -c "$net" -o $B/$name.o
    $CXX --target=$target $FLAGS $B/$name.o "${OTHER[@]}" -o $B/$name
}
build base64 aarch64-linux-android23 $U/src/swipe_net.cpp
build fp16 aarch64-linux-android23 $B/swipe_net_fp16.cpp -march=armv8.2-a+fp16
build base32 armv7a-linux-androideabi23 $U/src/swipe_net.cpp
build neon32 armv7a-linux-androideabi23 $U/src/swipe_net.cpp -funsafe-math-optimizations
for n in base32 neon32; do
    echo "$n vector multiply-adds in the network: $($NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-objdump -d $B/$n.o | grep -cE 'v(ml|fm)a\.f32\s+q' || true)"
done
head -300 bench-data/eval/heliboard-en.tsv > $B/s300.tsv
adb shell mkdir -p $D
adb push $B/base64 $B/fp16 $B/base32 $B/neon32 models/swipe-model.bin bench-data/dict/lt-en_US-words.tsv \
    upstream/openswipe/scripts/swipe/layouts/qwerty.tsv $B/s300.tsv bench-data/eval/heliboard-en.tsv $D/ >/dev/null
run() { adb shell "cd $D && chmod 755 $1 && TOPS=tops-$1 taskset $2 ./$1 swipe-model.bin lt-en_US-words.tsv qwerty.tsv $3 0.37374"; }
for n in base64 fp16 base32 neon32; do
    echo "== $n fast core, 5000 swipes"; run $n 80 heliboard-en.tsv
    adb pull $D/tops-$n $B/ >/dev/null
    echo "== $n slow core, 300 swipes"; run $n 01 s300.tsv
done
python3 -I -c '
for a, b in (("base64", "fp16"), ("base32", "neon32"), ("base64", "base32")):
    x, y = (open("build/exp/tops-" + n).read().splitlines() for n in (a, b))
    print(f"same first guess {a} vs {b}: {100 * sum(map(str.__eq__, x, y)) / len(x):.2f}% of {len(x)}")'
adb shell rm -r $D
