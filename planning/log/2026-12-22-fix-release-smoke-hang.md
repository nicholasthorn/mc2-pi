- 2026-12-22: The Release workflow's "Full package linux-x86_64" smoke hung
  since the ground detail pass landed (#333). The cause is a bug in llvmpipe,
  Mesa's software renderer, from Mesa 22.0 to 24.2: it never applies the
  anisotropy limit, so the pass's hex tiling, whose texture coordinates jump
  at each tile's edge, had it filter a footprint thousands of texels wide for
  each pixel, and the first frame of a mission did not finish. The
  game now leaves anisotropic filtering off on that renderer
  (`render_options::anisotropyUnlimited`), logged on the `[GL]` line; GPUs
  and newer Mesa are unchanged. Only that job showed it: it runs on Ubuntu
  22.04 (Mesa 23.2), the others on newer Mesa, or without the pass (the Pi).
