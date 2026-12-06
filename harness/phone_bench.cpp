// Qt-free timing tool for the phone. Usage: phone_bench MODEL WORDS LAYOUT SWIPES.tsv ASPECT
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "swipekb/swipe_engine.hpp"
#include "swipekb/swipe_layout.hpp"
#include "swipekb/swipe_net.hpp"
using namespace swipekb;

static long statusKb(const char *key) {
    std::ifstream in("/proc/self/status");
    for (std::string l; std::getline(in, l);)
        if (l.rfind(key, 0) == 0) return std::atol(l.c_str() + l.find(':') + 1);
    return -1;
}
static std::string letters(const std::string &s) {
    std::string o;
    for (unsigned char c : s) if (std::isalpha(c)) o += char(std::tolower(c));
    return o;
}
int main(int argc, char **argv) {
    if (argc != 6) return 2;
    const long base = statusKb("VmRSS");
    const auto t0 = std::chrono::steady_clock::now();
    SwipeEngine e;
    if (!e.loadLayout(argv[3]) || !e.loadWords(argv[2]) || !e.loadModel(argv[1])) return 1;
    const double load = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const long loaded = statusKb("VmRSS");
    const float aspect = std::atof(argv[5]);
    // stage split: the network alone, then a decode without the geometry cross-check
    SwipeNet net;
    SwipeLayout layout;
    if (!net.load(argv[1]) || !layout.loadTsv(argv[3])) return 1;
    SwipeEngine noGeo(e);
    noGeo.params.geoWeight = 0;
    SwipeInput input;
    std::vector<float> logProbs;
    double sumNet = 0, sumNoGeo = 0, sumFull = 0;
    auto since = [](std::chrono::steady_clock::time_point a) {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
    };
    std::ifstream in(argv[4]);
    std::vector<double> ms;
    size_t hit = 0;
    std::ofstream tops(std::getenv("TOPS") ? std::getenv("TOPS") : "/dev/null");   // first guess per swipe
    for (std::string line; std::getline(in, line);) {
        const auto tab = line.find('\t');
        std::vector<SwipePoint> pts;
        std::stringstream ss(line.substr(tab + 1));
        for (std::string p; std::getline(ss, p, ';');) {
            float x, y; double t;
            if (std::sscanf(p.c_str(), "%f,%f,%lf", &x, &y, &t) == 3) pts.push_back({x, y, t});
        }
        auto a = std::chrono::steady_clock::now();
        if (!net.buildInput(pts, layout, aspect, input) || !net.forward(input, logProbs)) continue;
        sumNet += since(a);
        a = std::chrono::steady_clock::now();
        noGeo.decode(pts, aspect, 5);
        sumNoGeo += since(a);
        a = std::chrono::steady_clock::now();
        const auto res = e.decode(pts, aspect, 5);
        ms.push_back(since(a));
        sumFull += ms.back();
        tops << (res.empty() ? "" : std::string(e.lexicon().text(res[0].word))) << '\n';
        if (!res.empty()) hit += letters(std::string(e.lexicon().text(res[0].word))) == letters(line.substr(0, tab));
    }
    std::sort(ms.begin(), ms.end());
    const size_t n = ms.size();
    std::printf("n=%zu first=%.2f%% p50=%.1fms p95=%.1fms max=%.1fms load=%.0fms rss_engine=%.1fMB rss_peak_over_start=%.1fMB\n",
                n, 100.0 * hit / n, ms[n / 2], ms[n * 95 / 100], ms.back(), load,
                (loaded - base) / 1024.0, (statusKb("VmHWM") - base) / 1024.0);
    std::printf("mean ms: total=%.1f network=%.1f search=%.1f geometry=%.1f\n", sumFull / n, sumNet / n,
                (sumNoGeo - sumNet) / n, (sumFull - sumNoGeo) / n);
}
