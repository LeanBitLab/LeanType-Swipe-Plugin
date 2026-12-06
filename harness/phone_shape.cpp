// Shape-only decode timing and accuracy on a phone. Usage: bench MODE WORDS LAYOUT SWIPES ASPECT   (MODE: base | fast)
// Swipes: "word<TAB>x,y,t;x,y,t;..." per line. Prints p50/p95/mean ms per swipe, first-guess and top-3 accuracy.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "swipekb/swipe_engine.hpp"
using namespace swipekb;

static std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }

int main(int argc, char **argv) {
    if (argc != 6) return 2;
    SwipeEngine e;
    if (!e.loadLayout(argv[3]) || !e.loadWords(argv[2])) return 1;
    if (!std::strcmp(argv[1], "base")) e.params.shape = GeoParams{};   // the old defaults; "fast" keeps the engine's own
    const float aspect = float(std::atof(argv[5]));
    std::vector<double> ms;
    long n = 0, first = 0, top3 = 0;
    std::ifstream in(argv[4]);
    for (std::string line; std::getline(in, line);) {
        const auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        const std::string truth = lower(line.substr(0, tab));
        std::vector<SwipePoint> pts;
        std::stringstream ss(line.substr(tab + 1));
        for (std::string p; std::getline(ss, p, ';');) {
            float x, y; double t;
            if (std::sscanf(p.c_str(), "%f,%f,%lf", &x, &y, &t) == 3) pts.push_back({x, y, t});
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto res = e.decode(pts, aspect, 3);
        ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        ++n;
        for (size_t i = 0; i < res.size(); ++i)
            if (lower(e.lexicon().text(res[i].word)) == truth) { if (i == 0) ++first; ++top3; break; }
    }
    std::sort(ms.begin(), ms.end());
    double sum = 0; for (double v : ms) sum += v;
    std::printf("%s n=%ld p50=%.2f p95=%.2f mean=%.2f ms first=%.1f%% top3=%.1f%%\n", argv[1], n, ms[ms.size() / 2],
                ms[size_t(ms.size() * 0.95)], sum / n, 100.0 * first / n, 100.0 * top3 / n);
}
