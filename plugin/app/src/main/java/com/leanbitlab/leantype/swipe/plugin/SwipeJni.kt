// SPDX-License-Identifier: MIT
package com.leanbitlab.leantype.swipe.plugin

import android.util.Log

object SwipeJni {
    private const val TAG = "SwipeJni"

    val loaded: Boolean = try {
        System.loadLibrary("jni_swipe")
        true
    } catch (e: UnsatisfiedLinkError) {
        Log.e(TAG, "Failed to load jni_swipe", e)
        false
    }

    external fun nativeCreate(modelPath: ByteArray, labels: IntArray, boxes: FloatArray, words: ByteArray): Long
    external fun nativeDecode(handle: Long, points: FloatArray, aspect: Float, count: Int): ByteArray
    external fun nativeDestroy(handle: Long)
}
