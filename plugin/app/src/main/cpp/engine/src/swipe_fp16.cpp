// SPDX-License-Identifier: MIT

#include "swipekb/swipe_fp16.hpp"

#if defined(__ARM_FEATURE_FP16_VECTOR_ARITHMETIC)
#include <arm_neon.h>

namespace swipekb {

void toHalf(const float *in, uint16_t *out, size_t n) {
    auto *h = reinterpret_cast<__fp16 *>(out);
    for (size_t i = 0; i < n; ++i) h[i] = __fp16(in[i]);
}

void gemvAccumHalf(float *__restrict out, int nOut, const float *__restrict x, int nIn, const uint16_t *__restrict W) {
    const auto *w = reinterpret_cast<const __fp16 *>(W);
    __fp16 acc[kMaxHalfOut];
    for (int o = 0; o < nOut; o += 4) vst1_f16(acc + o, vcvt_f16_f32(vld1q_f32(out + o)));
    int i = 0;
    for (; i + 4 <= nIn; i += 4) {
        const float16_t x0 = x[i], x1 = x[i + 1], x2 = x[i + 2], x3 = x[i + 3];
        const __fp16 *w0 = w + size_t(i) * nOut, *w1 = w0 + nOut, *w2 = w1 + nOut, *w3 = w2 + nOut;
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
            vst1q_f16(acc + o, vfmaq_n_f16(vld1q_f16(acc + o), vld1q_f16(w + size_t(i) * nOut + o), xv));
    }
    for (int o = 0; o < nOut; o += 4) vst1q_f32(out + o, vcvt_f32_f16(vld1_f16(acc + o)));
}

}
#endif
