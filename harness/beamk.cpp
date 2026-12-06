// Two-stage experiment: geometric emissions -> trie beam search (top N words) -> geometric DTW rescoring.
// Same arguments and output as topk (MODEL is ignored). Knobs by environment: B_STEPS B_SIGMA B_BLANKR B_BEAM B_KEYS B_TOPN
// plus the G_* geometry knobs. Recall of the target word in the beam list is appended to TIMING_FILE.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "swipekb/swipe_beam.hpp"
#include "swipekb/swipe_geo.hpp"
#include "swipekb/swipe_layout.hpp"
using namespace swipekb;

static float envf(const char *n, float d) { const char *s = std::getenv(n); return s ? float(std::atof(s)) : d; }
struct P { float x, y; };

static std::vector<P> resample(const std::vector<P> &in, int n) {
    std::vector<P> out(n);
    std::vector<float> cum(in.size(), 0.f);
    for (size_t i = 1; i < in.size(); ++i) cum[i] = cum[i - 1] + std::hypot(in[i].x - in[i - 1].x, in[i].y - in[i - 1].y);
    const float L = cum.back();
    if (L < 1e-6f) { std::fill(out.begin(), out.end(), in[0]); return out; }
    size_t seg = 1;
    for (int j = 0; j < n; ++j) {
        const float s = L * float(j) / float(n - 1);
        while (seg + 1 < in.size() && cum[seg] < s) ++seg;
        const float d = cum[seg] - cum[seg - 1];
        const float f = d > 0 ? std::clamp((s - cum[seg - 1]) / d, 0.f, 1.f) : 1.f;
        out[j] = {in[seg - 1].x + f * (in[seg].x - in[seg - 1].x), in[seg - 1].y + f * (in[seg].y - in[seg - 1].y)};
    }
    return out;
}

static std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }

int main(int argc, char **argv) {
    if (argc != 6) return 2;
    SwipeLayout layout;
    SwipeLexicon lex;
    if (!layout.loadTsv(argv[3]) || !lex.loadTsv(argv[2], layout)) return 1;
    lex.finish();
    GeoDecoder geo(lex, layout);
    SwipeBeamSearch beam(lex);
    GeoParams gp;
    gp.steps = int(envf("G_STEPS", gp.steps)); gp.band = int(envf("G_BAND", gp.band));
    gp.radius = envf("G_RADIUS", gp.radius); gp.coverRadius = envf("G_COVERR", gp.coverRadius);
    gp.coverWeight = envf("G_COVERW", gp.coverWeight); gp.freqWeight = envf("G_FREQW", gp.freqWeight);
    BeamParams bp;
    bp.beam = int(envf("B_BEAM", bp.beam)); bp.keysPerStep = int(envf("B_KEYS", bp.keysPerStep));
    bp.freqWeight = envf("B_FREQW", bp.freqWeight); bp.lookahead = envf("B_LOOK", bp.lookahead);
    const int T = int(envf("B_STEPS", 32)), topN = int(envf("B_TOPN", 64));
    const float sigma = envf("B_SIGMA", 0.5f), blankR = envf("B_BLANKR", 0.6f);
    const float aspect = float(std::atof(argv[5]));
    const size_t K = layout.size();
    const float u = layout.unit();
    std::vector<P> keyC(K);
    for (size_t k = 0; k < K; ++k) keyC[k] = {layout.keys()[k].cx * u, layout.keys()[k].cy * u * aspect};

    double sec = 0; long n = 0, hit = 0;
    std::ifstream in(argv[4]);
    std::vector<float> lp(size_t(T) * (K + 1));
    for (std::string line; std::getline(in, line);) {
        const std::string truth = lower(line.substr(0, line.find('\t')));
        std::vector<SwipePoint> trace;
        std::stringstream ss(line.substr(line.find('\t') + 1));
        for (std::string p; std::getline(ss, p, ';');) {
            float x, y; double t;
            if (std::sscanf(p.c_str(), "%f,%f,%lf", &x, &y, &t) == 3) trace.push_back({x, y, t});
        }
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<P> pts;
        for (const auto &q : trace) {
            const P c{q.x * u, q.y * u * aspect};
            if (pts.empty() || std::hypot(c.x - pts.back().x, c.y - pts.back().y) > 1e-4f) pts.push_back(c);
        }
        std::vector<SwipeCandidate> list;
        if (!pts.empty()) {
            const auto R = resample(pts, T);
            const float inv = 1.f / (2 * sigma * sigma);
            for (int t = 0; t < T; ++t) {
                float *row = lp.data() + size_t(t) * (K + 1);
                row[0] = -blankR * blankR * inv;
                float mx = row[0];
                for (size_t k = 0; k < K; ++k) {
                    const float d = std::hypot(R[t].x - keyC[k].x, R[t].y - keyC[k].y);
                    row[1 + k] = -d * d * inv;
                    mx = std::max(mx, row[1 + k]);
                }
                float sum = 0;
                for (size_t k = 0; k <= K; ++k) sum += std::exp(row[k] - mx);
                const float lse = mx + std::log(sum);
                for (size_t k = 0; k <= K; ++k) row[k] -= lse;
            }
            list = beam.decode(lp.data(), T, int(K), bp, topN);
        }
        for (const auto &c : list) if (lower(lex.text(c.word)) == truth) { ++hit; break; }
        std::vector<std::pair<float, uint32_t>> scored;
        if (!list.empty()) {
            const auto prep = geo.prepare(trace, aspect, gp);
            for (const auto &c : list)
                scored.push_back({-(geo.cost(prep, c.word, aspect, gp) - gp.freqWeight * float(lex.freq(c.word))), c.word});
            std::sort(scored.begin(), scored.end(), [](auto &a, auto &b) { return a.first > b.first; });
        }
        sec += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        ++n;
        for (size_t i = 0; i < scored.size() && i < 8; ++i) std::cout << lex.text(scored[i].second) << ' ' << scored[i].first << '\t';
        std::cout << '\n';
    }
    if (const char *f = std::getenv("TIMING_FILE")) std::ofstream(f, std::ios::app) << sec << ' ' << n << ' ' << hit << '\n';
}
