#!/bin/bash
# Builds build/beamk. Run from the repo root.
E=upstream/openswipe/engine
g++ -O2 -std=c++17 -I$E/include harness/beamk.cpp $E/src/{swipe_geo,swipe_layout,swipe_beam}.cpp -o build/beamk
