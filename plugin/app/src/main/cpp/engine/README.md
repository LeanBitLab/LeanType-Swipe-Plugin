Engine sources: `src/` and `include/` are copies of the engine in github.com/itsdestin/openswipe (`engine/`), taken at commit
e70d642a08602124c7f8e6070d539ef5cfd92050 (MIT, (c) 2026 Destin Moss, https://youcoded.ai), and modified by LeanBitLab:
faster shape-only decoding (exact lower bounds, letter-coverage cutoff), letter mapping for Greek, Cyrillic, Arabic,
Hebrew and Latin-Extended, a rule that ignores word frequencies of lists that are not word counts, a compact word list
in memory, and half-precision network arithmetic on CPUs that have it. Every file keeps its original copyright header.

Model: huggingface.co/youcoded/swipe-typing (MIT, trained on FUTO's MIT swipe data), sha256
941272a7017229a73e07d1c0bd766757e739174db3a42fb622c26256b8c46110. It is not stored in git: `plugin/fetch-model.sh`
downloads it and checks the hash. `FUTO-SWIPE-DATA-LICENSE.txt` is the licence of that training data.

`../jni_swipe.cpp` is LeanType's own binding.
