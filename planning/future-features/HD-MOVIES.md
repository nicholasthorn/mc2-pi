# Upscaled movies (assessment, not built)

Item 5 of graphics group 1 (`GRAPHICS-OPTIONS.md`): what the Vulkan
remaster's `tools/video_upscale` does, and whether we could use its output.
Read only: nothing of it was run here. 2026-12-18.

**Decision (the user, 2026-12-18): left out.** No upscaled movies, not even
as an optional download. Kept here in case the question comes back.

## What the remaster's tool runs

- **The upscaler:** SeedVR2 7B (fp8 weights, one-step diffusion video
  super-resolution), 4x, capped at 2560x1440 (`vu_batch.py`). It ran on
  rented Linux GPU hosts, one worker per 8 GB card with block swapping, never
  on a PC. Real-ESRGAN (`esrgan_frames.py`) and Kandinsky 6 VSR
  (`kandinsky_frames.py`) were tried on samples.
- **The output:** WebM, VP9 video (CRF 22) and Opus audio at 96 kbit/s,
  written to `data/movies/<name>.webm`, with a SHA-256 list.
- **Left as they were:** the 76x53 pilot portraits (the owner kept their
  originals), `CREDITS` and `STANDIN`.
- **Map clips:** the briefing maps' labels are redrawn sharp
  (`relabel_map.py`, `text_sheets.py`, with Liberation Sans, OFL).

## Licences

- SeedVR2: published by ByteDance Seed under Apache 2.0, code and weights
  (to confirm against the weights actually used before anything ships).
  Real-ESRGAN: BSD 3-clause. Kandinsky 6 VSR: MIT, as its script says.
  Liberation Sans: SIL OFL 1.1, its licence file beside it.
- The pictures are the stock movies, upscaled: they stand where the stock
  movies stand, which may ship in our releases (decided 2026-11-04).
  Omnitech's movies may not.

## Size

- Ours today: 217 files, 181 MB, MPEG-1 from 76x54 (portraits) to 640x360.
- The remaster does not record its total. Sixteen times the pixels at CRF 22
  VP9 would be several times today's 181 MB; it has to be measured, not
  guessed.

## Does our player play it?

No. `code/mc2movie.cpp` plays MPEG-1 video with MP2 audio through
`pl_mpeg` (`data/movies/<name>.mpg`) and nothing else; the remaster plays its
WebMs through FFmpeg (`Platform/mc2video.cpp`). Two ways in:

1. **Re-encode to MPEG-1.** `pl_mpeg` plays it as it is. MPEG-1 is bulky at
   these sizes, and decoding 1440p in software on the Pi 4 or the Quest 2 is
   unlikely to keep up; 1280x720 is the realistic cap, and even that needs
   measuring on both.
2. **A VP9 and Opus decoder** (libvpx, libopus and a WebM reader, or FFmpeg):
   a large new dependency to build on four platforms and Android, for the
   movies alone.

## Recommendation

Do not add it now. If the user wants it: an optional download, separate from
the release packages, of MPEG-1 movies at 1280x720 at most, made from the
upscaled frames; first one clip, timed on the Pi and the Quest. It needs a
rented GPU for some hours (or the remaster's published output, if it is
published), and the user's go-ahead, as the brief asks.
