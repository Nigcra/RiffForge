# VelociLoops (in RiffForge)

Reads REX2 (`.rx2`), REX (`.rex`) and ReCycle (`.rcy`) loops for RiffForge's audio import.

- Source: https://github.com/kunitoki/VelociLoops by kunitoki, commit `f77609e`
- Licence: the Unlicense (public domain), see `LICENSE`
- A clean-room implementation of the format; not made or endorsed by Reason Studios.
  REX, REX2 and ReCycle are trademarks of their owner.

Only the library itself is copied here (`src/velociloops.cpp`, `src/fft8g.h`,
`include/velociloops.h`): no demo, test loops, images or docs.

`src/fft8g.h` is Takuya Ooura's FFT package ("Copyright Takuya OOURA, 1996-2001. You may use,
copy, modify and distribute this code for any purpose (include commercial use) and without fee."),
https://www.kurims.kyoto-u.ac.jp/~ooura/fft.html. VelociLoops only uses it when making loops.

## RiffForge's change

`kMaxTotalFrames` in `src/velociloops.cpp` is lowered from 1 hour to 10 minutes at 192 kHz, so a
crafted file can't make it allocate gigabytes before it's rejected. RiffForge also reads files
itself (at most 64 MB) and hands the bytes over with `vl_open_from_memory`.
