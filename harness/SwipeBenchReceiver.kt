// SPDX-License-Identifier: GPL-3.0-only
package helium314.keyboard.latin.bench

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import helium314.keyboard.keyboard.Keyboard
import helium314.keyboard.keyboard.KeyboardId
import helium314.keyboard.keyboard.KeyboardLayoutSet
import helium314.keyboard.keyboard.KeyboardSwitcher
import helium314.keyboard.latin.DictionaryFacilitatorImpl
import helium314.keyboard.latin.NgramContext
import helium314.keyboard.latin.Suggest
import helium314.keyboard.latin.SuggestedWords
import helium314.keyboard.latin.WordComposer
import helium314.keyboard.latin.common.InputPointers
import helium314.keyboard.latin.settings.Settings
import helium314.keyboard.latin.utils.JniUtils
import java.io.File
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread
import kotlin.math.roundToInt

/**
 * Debug builds only, never merged. Replays swipes through the native gesture decoder with the shown QWERTY keyboard.
 * Input swipe_in.tsv: word \t u,v,t;u,v,t;... with u,v in upstream's letter-area units (q centre = 0.05,1/6).
 * Output swipe_out.tsv: word \t top5 joined by '|'. No previous words, main dictionary only.
 */
class SwipeBenchReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val dir = context.getExternalFilesDir(null) ?: return
        val output = File(dir, "swipe_out.tsv")
        output.delete()
        val keyboard = runCatching {
            val field = KeyboardSwitcher::class.java.getDeclaredField("mKeyboardLayoutSet").apply { isAccessible = true }
            (field.get(KeyboardSwitcher.getInstance()) as KeyboardLayoutSet).getKeyboard(KeyboardId.ELEMENT_ALPHABET)
        }.getOrNull()
        val appContext = context.applicationContext
        thread(name = "swipe-bench") {
            val result = try {
                run(appContext, requireNotNull(keyboard) { "show the keyboard first" }, File(dir, "swipe_in.tsv"))
            } catch (e: Exception) {
                "#error\t$e\n"
            }
            val partial = File(dir, "swipe_out.tmp")
            partial.writeText(result)
            partial.renameTo(output)
        }
    }

    private fun run(context: Context, keyboard: Keyboard, input: File): String {
        require(JniUtils.sHaveNativeGestureLib) { "no imported gesture library" }
        fun center(c: Char) = requireNotNull(keyboard.getKey(c.code)) { "no key $c" }
            .let { it.x + it.width / 2f to it.y + it.height / 2f }
        val q = center('q')
        val keyW = (center('p').first - q.first) / 9
        val rowH = (center('z').second - q.second) / 2
        require(keyW > 0 && rowH > 0) { "not a QWERTY keyboard" }
        val facilitator = DictionaryFacilitatorImpl()
        try {
            facilitator.resetDictionaries(context, keyboard.mId.locale, false, false, false, "", null)
            facilitator.waitForLoadingMainDictionaries(30, TimeUnit.SECONDS)
            require(facilitator.hasAtLeastOneInitializedMainDictionary()) { "no main dictionary" }
            // a and z positions in layout units, upstream qwerty.tsv has a = 0.1,0.5 and z = 0.2,0.833
            val units = listOf('a', 'z').joinToString(" ") { c ->
                val k = center(c)
                "$c=${(k.first - q.first) / keyW / 10 + 0.05f},${(k.second - q.second) / rowH / 3 + 1f / 6}"
            }
            val out = StringBuilder("#meta\tlocale=${keyboard.mId.locale}\tkeyW=$keyW\trowH=$rowH\t$units\n")
            val start = System.nanoTime()
            var count = 0
            input.forEachLine { line ->
                val (word, trace) = line.split('\t')
                val points = trace.split(';').map { it.split(',') }
                val pointers = InputPointers(points.size)
                for ((u, v, t) in points) {
                    val x = q.first + (u.toFloat() - 0.05f) * 10 * keyW
                    val y = q.second + (v.toFloat() - 1f / 6) * 3 * rowH
                    pointers.addPointer(x.roundToInt().coerceAtLeast(0), y.roundToInt().coerceAtLeast(0), 0, t.toInt())
                }
                val composer = WordComposer()
                composer.setBatchInputPointers(pointers)
                val results = facilitator.getSuggestionResults(composer.getComposedDataSnapshot(),
                    NgramContext.EMPTY_PREV_WORDS_INFO, keyboard, Settings.getValues().mSettingsValuesForSuggestion,
                    Suggest.SESSION_ID_GESTURE, SuggestedWords.INPUT_STYLE_TAIL_BATCH)
                out.append(word).append('\t').append(results.take(5).joinToString("|") { it.mWord }).append('\n')
                count++
            }
            out.append("#time\t${(System.nanoTime() - start) / 1e6 / count.coerceAtLeast(1)}\n#done\n")
            return out.toString()
        } finally {
            facilitator.closeDictionaries()
        }
    }
}
