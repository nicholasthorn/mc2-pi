# Zstd prefetch address without UB (2026-12-19, #329)

- The KTX2 fuzz target kept failing unrelated PRs now and then with UBSan at
  `zstddeclib.c:14512`: with corrupted input the decoder worked out a match's
  prefetch address from a null `dictEnd` or past the start of the buffer.
  The address (and the end-of-match one beside it) is now computed in
  `uintptr_t`, a second `MC2:` change in the vendored Zstd 1.4.9
  (`thirdparty/basisu/README.md`). Zstd 1.5.6 only turns the sanitizer off
  there, which we do not do.
- The input is seed `bad-basis-zstd-prefetch.ktx2`. Verified: sanitized unit
  tests (5000 KTX2 mutants) and the clang libFuzzer KTX2 target, in WSL.
