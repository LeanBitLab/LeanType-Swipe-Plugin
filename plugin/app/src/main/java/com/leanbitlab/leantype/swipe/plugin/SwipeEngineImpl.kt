// SPDX-License-Identifier: MIT
package com.leanbitlab.leantype.swipe.plugin

import helium314.keyboard.latin.gesture.ISwipeEngine

/** Entry class the keyboard loads by name. */
class SwipeEngineImpl : ISwipeEngine {
    override fun create(modelPath: String, labels: IntArray, boxes: FloatArray, words: ByteArray): Long =
        if (SwipeJni.loaded) SwipeJni.nativeCreate(modelPath.toByteArray(), labels, boxes, words) else 0L

    override fun decode(handle: Long, points: FloatArray, aspect: Float, count: Int): ByteArray =
        if (handle != 0L && SwipeJni.loaded) SwipeJni.nativeDecode(handle, points, aspect, count) else ByteArray(0)

    override fun destroy(handle: Long) {
        if (handle != 0L && SwipeJni.loaded) SwipeJni.nativeDestroy(handle)
    }
}
