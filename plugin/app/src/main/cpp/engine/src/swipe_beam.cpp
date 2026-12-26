// SPDX-FileCopyrightText: 2026 Destin Moss <https://youcoded.ai>
//
// SPDX-License-Identifier: MIT

#include "swipekb/swipe_beam.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <numeric>

namespace swipekb {

namespace {
constexpr float kNegInf = -1e30f;
inline float lae(float a, float b) {   // log(exp(a)+exp(b))
    if (a < b) std::swap(a, b);
    return b <= kNegInf ? a : a + std::log1p(std::exp(b - a));
}
}

void SwipeLexicon::add(std::string_view word, int freq, const SwipeLayout &layout) {
    int raw = 0;
    const auto k = layout.wordKeys(word, &raw);
    if (k.empty() || k.size() > 40 || word.size() > 255 || layout.size() > 255) return;
    Pending p;
    p.keys = uint32_t(pendingText_.size());
    pendingText_.append(k.begin(), k.end());
    // WHY the lower-cased spelling (accents kept) is the identity: "que" and "qu\u00e9", "ou" and "o\u00f9", "see" and "se" are
    // different words that share a key path, and the sentence prior must be able to choose between them.
    p.lower = uint32_t(pendingText_.size());
    pendingText_ += lowerUtf8(word);
    p.text = uint32_t(pendingText_.size());
    pendingText_ += word;
    p.end = uint32_t(pendingText_.size());
    p.freq = uint8_t(std::clamp(freq, 0, 255));
    pending_.push_back(p);
}

size_t SwipeLexicon::loadTsv(const std::string &path, const SwipeLayout &layout) {
    std::ifstream in(path);
    if (!in) return 0;
    std::string line;
    size_t n = 0;
    while (std::getline(in, line)) {
        const auto tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) continue;
        add(std::string_view(line).substr(0, tab), std::atoi(line.c_str() + tab + 1), layout);
        ++n;
    }
    return n;
}

void SwipeLexicon::finish() {
    // Compares like the bytes it holds, so key strings sort by key.
    const auto part = [this](uint32_t begin, uint32_t end) { return std::string_view(pendingText_).substr(begin, end - begin); };
    const auto keysOf = [&](const Pending &p) { return part(p.keys, p.lower); };
    const auto lowerOf = [&](const Pending &p) { return part(p.lower, p.text); };
    // Dedupe by lower-cased spelling, keeping the most frequent capitalisation ("The"/"the").
    std::sort(pending_.begin(), pending_.end(), [&](const Pending &a, const Pending &b) {
        if (const int c = keysOf(a).compare(keysOf(b))) return c < 0;
        if (const int c = lowerOf(a).compare(lowerOf(b))) return c < 0;
        if (a.freq != b.freq) return a.freq > b.freq;
        return part(a.text, a.end) < part(b.text, b.end);
    });
    blocks_.clear(); freqs_.clear(); nodes_.clear(); texts_.clear(); nodeKey_.assign(1, 0); nodeFreq_.assign(1, 0);
    std::string_view prevText;
    nodes_.emplace_back();   // root
    {   // frequencies of the words that have one; more than 5% at 200+ or a median above 128 is not a word count
        std::vector<int> f;
        for (const auto &p : pending_) if (p.freq > 0) f.push_back(p.freq);
        size_t high = 0;
        for (int v : f) high += v >= 200;
        if (!f.empty()) std::nth_element(f.begin(), f.begin() + f.size() / 2, f.end());
        flatFreq_ = !f.empty() && (high * 20 > f.size() || f[f.size() / 2] > 128);
    }
    const Pending *last = nullptr;
    // Stack of (node, depth) along the current key string to attach new branches without searching.
    std::vector<int32_t> path{0};
    std::vector<int32_t> lastChild{-1};   // last child added under path[i]
    for (const auto &p : pending_) {
        const std::string_view keys = keysOf(p), prevKeys = last ? keysOf(*last) : std::string_view();
        if (last && prevKeys == keys && lowerOf(*last) == lowerOf(p)) continue;   // same word, lower frequency
        last = &p;
        // Longest shared prefix with the previous word's path.
        size_t shared = 0;
        while (shared < prevKeys.size() && shared < keys.size() && prevKeys[shared] == keys[shared]) ++shared;
        path.resize(shared + 1); lastChild.resize(shared + 1);
        for (size_t d = shared; d < keys.size(); ++d) {
            const int32_t id = int32_t(nodes_.size());
            Node n; n.wordBegin = uint32_t(freqs_.size());
            nodes_.push_back(n); nodeKey_.push_back(uint8_t(keys[d])); nodeFreq_.push_back(0);
            if (lastChild.back() < 0) nodes_[path.back()].hasChild = true; else nodes_[lastChild.back()].next = uint32_t(id);
            lastChild.back() = id;
            path.push_back(id); lastChild.push_back(-1);
        }
        const std::string_view text = part(p.text, p.end);
        size_t same = 0;
        if (freqs_.size() % kBlock == 0) blocks_.push_back(uint32_t(texts_.size()));
        else while (same < 255 && same < text.size() && same < prevText.size() && text[same] == prevText[same]) ++same;
        texts_ += char(same); texts_ += char(text.size() - same); texts_ += text.substr(same);
        prevText = text;
        freqs_.push_back(p.freq);
        // bestFreq for all nodes on this path (words are visited in key order, any order within a node is fine here).
        for (int32_t id : path) nodeFreq_[id] = std::max(nodeFreq_[id], p.freq);
    }
    // Words at a node are sorted by raw key string then frequency; the search wants the best prior first, which it
    // computes itself, so no re-sort is needed. Pending data is no longer needed.
    std::vector<Pending>().swap(pending_);
    std::string().swap(pendingText_);
    Node end; end.wordBegin = uint32_t(freqs_.size());
    nodes_.push_back(end);
    nodes_.shrink_to_fit(); blocks_.shrink_to_fit(); texts_.shrink_to_fit();
    freqs_.shrink_to_fit(); nodeKey_.shrink_to_fit(); nodeFreq_.shrink_to_fit();
}

std::string SwipeLexicon::text(uint32_t w) const {
    std::string out;
    size_t at = blocks_[w / kBlock];
    for (uint32_t i = w - w % kBlock; i <= w; ++i) {
        const size_t same = uint8_t(texts_[at]), rest = uint8_t(texts_[at + 1]);
        out.resize(same);
        out.append(texts_, at + 2, rest);
        at += 2 + rest;
    }
    return out;
}

int32_t SwipeLexicon::find(const std::vector<int> &keys) const {
    int32_t cur = 0;
    for (int k : keys) {
        int32_t c = firstChild(cur);
        while (c >= 0 && key(c) != k) c = nextSibling(c);
        if (c < 0) return -1;
        cur = c;
    }
    return cur;
}

std::vector<SwipeCandidate> SwipeBeamSearch::decode(const float *lp, int steps, int K, const BeamParams &p, int topN,
                                                   const std::function<float(uint32_t)> &prior,
                                                   const std::vector<uint32_t> &hints) {
    std::vector<SwipeCandidate> result;
    if (steps <= 0 || K <= 0 || lex_.nodeCount() <= 1) return result;
    // A step reaches at most every kept prefix plus one child per allowed key. At least twice that many entries (a power
    // of two) keep the probing short; stamps avoid clearing the table on every step.
    const size_t reach = size_t(std::max(1, p.beam)) * size_t(std::clamp(p.keysPerStep, 0, K) + 1);
    size_t table = 2;
    while (table < 2 * reach) table *= 2;
    if (stamp_.size() != table) { stamp_.assign(table, 0); slot_.assign(table, 0); }
    if (!hints.empty() && bonus_.empty()) { bonusStamp_.assign(lex_.nodeCount(), 0); bonus_.assign(lex_.nodeCount(), 0.f); }
    // Context hints: walk each favoured word's path and mark its nodes with a pruning bonus.
    const uint32_t hintGen = ++generation_;
    for (uint32_t w : hints) {
        if (w >= lex_.wordCount()) continue;
        int32_t cur = 0;
        while (w >= lex_.wordEnd(cur)) {   // the word is below: in the last child that starts at or before it
            int32_t c = lex_.firstChild(cur);
            for (int32_t n = lex_.nextSibling(c); n >= 0 && lex_.wordBegin(n) <= w; n = lex_.nextSibling(n)) c = n;
            cur = c;
            bonusStamp_[cur] = hintGen; bonus_[cur] = p.hintBonus;
        }
    }
    auto look = [&](int32_t n) {
        float v = p.lookahead * lex_.bestFreq(n);
        if (!hints.empty() && bonusStamp_[n] == hintGen) v += bonus_[n];
        return v;
    };
    struct Beam { int32_t node; float pb, pnb; };
    std::vector<Beam> beams{{0, 0.f, kNegInf}}, next;
    std::vector<int> order(K);
    std::vector<uint8_t> allowed(K);
    for (int t = 0; t < steps; ++t) {
        const float *row = lp + size_t(t) * (K + 1);
        std::iota(order.begin(), order.end(), 0);
        const int keep = std::min(p.keysPerStep, K);
        std::partial_sort(order.begin(), order.begin() + keep, order.end(), [&](int a, int b) { return row[1 + a] > row[1 + b]; });
        std::fill(allowed.begin(), allowed.end(), 0);
        for (int i = 0; i < keep; ++i) allowed[order[i]] = 1;
        const uint32_t gen = ++generation_;
        next.clear();
        auto touch = [&](int32_t node) -> Beam & {
            size_t h = (uint32_t(node) * 2654435769u) & (table - 1);
            while (stamp_[h] == gen && next[slot_[h]].node != node) h = (h + 1) & (table - 1);
            if (stamp_[h] != gen) { stamp_[h] = gen; slot_[h] = uint32_t(next.size()); next.push_back({node, kNegInf, kNegInf}); }
            return next[slot_[h]];
        };
        for (const Beam &b : beams) {
            const float tot = lae(b.pb, b.pnb);
            Beam &same = touch(b.node);
            same.pb = lae(same.pb, tot + row[0]);                       // blank: stay on this prefix
            if (b.node != 0) {
                const float stay = b.pnb + row[1 + lex_.key(b.node)];   // same key held over several steps
                touch(b.node).pnb = lae(touch(b.node).pnb, stay);
            }
            for (int32_t c = lex_.firstChild(b.node); c >= 0; c = lex_.nextSibling(c)) {
                const int k = lex_.key(c);
                if (!allowed[k]) continue;
                Beam &nb = touch(c);
                nb.pnb = lae(nb.pnb, tot + row[1 + k]);
            }
        }
        const size_t B = size_t(std::max(1, p.beam));
        if (next.size() > B) {
            std::vector<std::pair<float, uint32_t>> sc(next.size());
            for (size_t i = 0; i < next.size(); ++i) sc[i] = {lae(next[i].pb, next[i].pnb) + look(next[i].node), uint32_t(i)};
            std::nth_element(sc.begin(), sc.begin() + B, sc.end(), [](auto &a, auto &b) { return a.first > b.first; });
            beams.clear();
            for (size_t i = 0; i < B; ++i) beams.push_back(next[sc[i].second]);
        } else {
            beams = next;
        }
    }
    // Finished words: key-sequence probability plus the word prior.
    for (const Beam &b : beams) {
        const float ctc = lae(b.pb, b.pnb);
        for (uint32_t w = lex_.wordBegin(b.node); w < lex_.wordEnd(b.node); ++w) {
            const float pr = prior ? prior(w) : p.freqWeight * lex_.freq(w);
            result.push_back({w, ctc + pr, ctc});
        }
    }
    const size_t n = std::min<size_t>(result.size(), size_t(std::max(1, topN)));
    std::partial_sort(result.begin(), result.begin() + n, result.end(), [](const SwipeCandidate &a, const SwipeCandidate &b) {
        return a.score != b.score ? a.score > b.score : a.word < b.word; });
    result.resize(n);
    return result;
}

}
