// Checks that the packed word list gives back every word, its frequency and its tree position. From the repo root:
// E=plugin/app/src/main/cpp/engine; g++ -std=c++20 -I$E/include harness/lexicon_check.cpp $E/src/swipe_{beam,layout}.cpp -o build/lexicon_check && build/lexicon_check
#include <cstdio>
#include <map>
#include <string>
#include "swipekb/swipe_beam.hpp"
using namespace swipekb;

static int failed = 0;
static void check(bool ok, const char *what) { if (!ok) { std::printf("FAILED: %s\n", what); ++failed; } }

int main() {
    std::vector<SwipeKey> keys;
    for (int i = 0; i < 26; ++i) keys.push_back({char32_t('a' + i), (i % 10 + .5f) / 10, (i / 10 + .5f) / 3, .05f, .16f});
    const SwipeLayout layout(std::move(keys));
    SwipeLexicon empty;
    empty.finish();
    check(empty.wordCount() == 0 && empty.firstChild(0) < 0, "empty list");

    std::map<std::string, int> words{{"que", 9}, {"qu\u00e9", 8}, {"Haus", 7}, {"a", 6}, {"hello", 5}, {"helo", 4}};
    for (int i = 0; i < 500; ++i) words["shared" + std::string(1, char('a' + i % 26)) + char('a' + i / 26)] = i % 200;
    SwipeLexicon lex;
    for (const auto &[w, f] : words) lex.add(w, f, layout);
    lex.add("haus", 3, layout);                          // rarer capitalisation of a word that is there
    lex.add("a" + std::string(300, '-'), 1, layout);     // too long for a one-byte length
    lex.finish();
    check(lex.wordCount() == words.size(), "word count");
    for (uint32_t w = 0; w < lex.wordCount(); ++w) {
        const auto it = words.find(lex.text(w));
        check(it != words.end() && it->second == lex.freq(w), "text and frequency");
        const int32_t n = lex.find(layout.wordKeys(lex.text(w)));
        check(n > 0 && lex.wordBegin(n) <= w && w < lex.wordEnd(n) && lex.bestFreq(n) >= lex.freq(w), "tree position");
        if (it != words.end()) words.erase(it);
    }
    check(words.empty(), "every word once");
    std::printf(failed ? "%d checks failed\n" : "all checks passed\n", failed);
    return failed != 0;
}
