// Prints the engine's best 8 words with scores per swipe. Usage: topk MODEL|- WORDS LAYOUT SWIPES.tsv ASPECT (- = shape matching only)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "swipekb/swipe_engine.hpp"
using namespace swipekb;

static void env(const char *n, float &v) { if (const char *s = std::getenv(n)) v = float(std::atof(s)); }

int main(int argc, char **argv) {
    if (argc != 6) return 2;
    SwipeEngine e;
    if (!e.loadLayout(argv[3]) || !e.loadWords(argv[2]) || (std::string(argv[1]) != "-" && !e.loadModel(argv[1]))) return 1;
    auto knobs = [](GeoParams &g) {   // tuning knobs for experiments
        float t;
        t = g.steps; env("G_STEPS", t); g.steps = int(t);
        t = g.band; env("G_BAND", t); g.band = int(t);
        t = g.endKeys; env("G_ENDKEYS", t); g.endKeys = int(t);
        env("G_RADIUS", g.radius); env("G_COVERR", g.coverRadius); env("G_COVERW", g.coverWeight);
        env("G_FREQW", g.freqWeight); env("G_LENLO", g.lenLo); env("G_LENHI", g.lenHi);
#ifdef HAS_MAXMISS
        env("G_MAXMISS", g.maxMiss);
#endif
    };
    knobs(e.params.geo);
#ifdef HAS_SHAPE
    knobs(e.params.shape);
#endif
    double decodeSec = 0; long n = 0;
    std::ifstream in(argv[4]);
    for (std::string line; std::getline(in, line);) {
        std::vector<SwipePoint> pts;
        std::stringstream ss(line.substr(line.find('\t') + 1));
        for (std::string p; std::getline(ss, p, ';');) {
            float x, y; double t;
            if (std::sscanf(p.c_str(), "%f,%f,%lf", &x, &y, &t) == 3) pts.push_back({x, y, t});
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto res = e.decode(pts, std::atof(argv[5]), 8);
        decodeSec += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        ++n;
        for (const auto &c : res) std::cout << e.lexicon().text(c.word) << ' ' << c.score << '\t';
        std::cout << '\n';
    }
    if (const char *f = std::getenv("TIMING_FILE")) { std::ofstream(f, std::ios::app) << decodeSec << ' ' << n << '\n'; }
}
