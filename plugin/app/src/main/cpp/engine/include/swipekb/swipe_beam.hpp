// SPDX-FileCopyrightText: 2026 Destin Moss <https://youcoded.ai>
//
// SPDX-License-Identifier: MIT

// Lexicon trie + CTC prefix beam search: turns the network's per-step key probabilities into ranked words.
//
// WHY a trie-constrained search (the published standard for CTC gesture typing): only prefixes of real dictionary
// words are ever extended, so the search is cheap and can never output a non-word; a word prior (dictionary
// frequency, or a sentence-context language model) is added when a word is finished, and a cheap optimistic
// "best word below this prefix" bonus keeps likely words alive while the beam is pruned.
// Written for this project from its design doc, without reference to other swipe engines' code.
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "swipekb/swipe_layout.hpp"

namespace swipekb {

class SwipeLexicon {
public:
    // Adds a word (UTF-8) with a 0..255 frequency score. Words are matched by their folded key sequence; a word that
    // maps to no key is ignored. Call finish() once after the last add().
    void add(std::string_view word, int freq, const SwipeLayout &layout);
    // "word<TAB>freq" lines. Returns the number of words added (0 = unreadable).
    size_t loadTsv(const std::string &path, const SwipeLayout &layout);
    void finish();

    size_t wordCount() const { return freqs_.size(); }
    std::string text(uint32_t w) const;
    int freq(uint32_t w) const { return freqs_[w]; }
    size_t nodeCount() const { return nodes_.empty() ? 0 : nodes_.size() - 1; }

    struct Node {
        uint32_t next : 31 = 0;    // next sibling, 0 = none
        uint32_t hasChild : 1 = 0; // the first child is the next node: nodes are stored in depth-first order
        uint32_t wordBegin = 0;    // words ending exactly here: up to the next node's wordBegin (best frequency first)
    };
    uint8_t key(int32_t i) const { return nodeKey_[i]; }            // key that leads into this node
    uint8_t bestFreq(int32_t i) const { return nodeFreq_[i]; }      // best frequency of any word at or below this node
    uint32_t wordBegin(int32_t i) const { return nodes_[i].wordBegin; }
    int32_t nextSibling(int32_t i) const { return nodes_[i].next ? int32_t(nodes_[i].next) : -1; }
    int32_t firstChild(int32_t i) const { return nodes_[i].hasChild ? i + 1 : -1; }
    uint32_t wordEnd(int32_t i) const { return nodes_[i + 1].wordBegin; }
    // Words in trie order, so a node's words are the contiguous range [wordBegin, wordEnd).
    uint32_t wordAt(uint32_t slot) const { return slot; }
    // Node reached by a key sequence, or -1.
    int32_t find(const std::vector<int> &keys) const;
    // True when the list's frequencies are not word counts: a real list has almost no words at 200+ (they are skewed
    // towards 0), while Arabic and Hebrew lists spread them evenly, so junk words top the ranking. Set by finish().
    bool flatFreq() const { return flatFreq_; }

private:
    bool flatFreq_ = false;
    // Large word lists have over a million words, so a word is offsets into shared buffers and has no heap blocks of
    // its own. Both lists end with one extra entry that marks the end of the last word or node.
    static constexpr uint32_t kBlock = 16;   // each block starts with a whole word; the others drop what they share with the one before
    std::vector<uint32_t> blocks_;           // where each block starts in texts_
    std::string texts_;                      // per word: shared length, rest length, rest
    std::vector<uint8_t> freqs_, nodeKey_, nodeFreq_;
    std::vector<Node> nodes_;
    struct Pending { uint32_t keys, lower, text, end; uint8_t freq; };   // offsets of the three parts in pendingText_
    std::vector<Pending> pending_;
    std::string pendingText_;
};

struct BeamParams {
    int beam = 48;           // prefixes kept per step
    int keysPerStep = 8;     // only the most likely keys at a step may start a new letter
    float lookahead = 0.03f; // nats per frequency point of the best word below a prefix (pruning only)
    float freqWeight = 0.03f;// nats per frequency point added when a word is finished (when no scorer is given)
    float hintBonus = 4.0f;  // extra pruning bonus for words the sentence context makes likely
};

struct SwipeCandidate {
    uint32_t word = 0;
    float score = 0;   // ctc + prior, nats, higher is better
    float ctc = 0;     // log-probability of the key sequence alone
};

// Thread-confined: owns reusable scratch arrays.
class SwipeBeamSearch {
public:
    explicit SwipeBeamSearch(const SwipeLexicon &lex) : lex_(lex) {}
    // logProbs: steps x (1 + keyCount), blank first. `prior` (optional) returns the natural-log prior of a lexicon word
    // (language model in context + frequency); without it dictionary frequency is used. `hints` are words the context
    // favours; they get a pruning bonus so the beam does not drop them early.
    std::vector<SwipeCandidate> decode(const float *logProbs, int steps, int keyCount, const BeamParams &p, int topN,
                                       const std::function<float(uint32_t)> &prior = {},
                                       const std::vector<uint32_t> &hints = {});

private:
    const SwipeLexicon &lex_;
    std::vector<uint32_t> stamp_;        // hash table of the prefixes reached in the current step: node -> index
    std::vector<uint32_t> slot_;
    std::vector<uint32_t> bonusStamp_;   // per node, empty until a decode has hints
    std::vector<float> bonus_;
    uint32_t generation_ = 0;
};

}
