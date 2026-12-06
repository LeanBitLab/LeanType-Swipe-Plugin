#!/bin/bash
# Builds the test decoder (engine sources without the Qt front ends). Run from the repo root.
# ENGINE: directory with include/ and src/ (default upstream/openswipe/engine); OUT: binary (default build/topk);
# DEFS: e.g. "-DHAS_SHAPE -DHAS_MAXMISS" for the app copy, which has the shape and maxMiss settings.
E=${ENGINE:-upstream/openswipe/engine}
g++ -O2 -std=c++17 -I$E/include ${DEFS:-} harness/topk.cpp $E/src/{swipe_engine,swipe_geo,swipe_layout,swipe_beam,swipe_net}.cpp -o ${OUT:-build/topk}
