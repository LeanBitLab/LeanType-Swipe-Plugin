// SPDX-License-Identifier: MIT

// Matrix-vector product in half precision, about twice as fast as float on arm64 cores that have it (ARMv8.2 FP16).
// swipe_fp16.cpp is the only file compiled for those cores, so nothing else may end up using their instructions.
#pragma once

#include <cstddef>
#include <cstdint>

namespace swipekb {

constexpr int kMaxHalfOut = 1536;   // largest nOut gemvAccumHalf takes, which is the largest the model loader accepts

void toHalf(const float *in, uint16_t *out, size_t n);
// out[o] += sum_i x[i] * W[i * nOut + o]; nOut is a multiple of 8, at most kMaxHalfOut.
void gemvAccumHalf(float *out, int nOut, const float *x, int nIn, const uint16_t *W);

}
