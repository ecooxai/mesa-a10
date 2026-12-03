# iPad A10 native WebGPU: comet-night-7 (updated 2026-12-03)

The goals are:

1. Clean WebGPU: `isFallback=false`, no hangs, no DEVICE_LOST.
2. https://www.spawn.co/@ecoo/comet-night-7 renders its full 3D scene.
3. At least 10 FPS, with CPU and GPU sampled once per second.
4. The stripped `libvulkan_powervr_mesa.so` installed as the system default.

Keep `/usr/lib/libvulkan_powervr_mesa.so.bak-pre-gemini-4-neon` when you install. Chromium runs as `tablet` on `:0`. Never use headless or `--disable-quic`. Raw logs and images go in `../webgpu/test-artifacts/`.

## State

- Commits on this worktree, newest first:
  - `f63066c6` A vertex output that comes from a NIR register gets its own register copy. Before, the pending output lost its pin when the register died (comet pipeline 51: f0_.w came out NaN).
  - `3868ac44` lower_output_decl_regs no longer moves output stores into divergent ifs or loops, because output writes ignore the execution mask. A pending top-level output of the same component is now written before an in-branch store.
  - `cc1c4eb2` Shift counts are masked with `& 31` in every stage, not only compute. A10 shifts give 0 for counts of 32 or more, and NIR drops WGSL's mask. This one made the scene appear at all.
- Staged on the iPad: `/opt/claude-out` (f63066c6). `/usr/lib` is still the old 8754b683, not yet installed.
- Game status with /opt/claude-out:
  - The full scene renders (character, railing, bicycle, city).
  - FPS is 6–10 in the harness windows (17 in early ones).
  - One fragment hang in the first few frames in 2 of 7 runs; 0 hangs in the other 5.
  - **Scattered dark/grey rectangular blocks remain**: grid-aligned, roughly 32x16 px in a 1024x681 capture. See `../webgpu/test-artifacts/outfix/r7_2.png`.

## Differential VS harness (`../webgpu/vstest/`)

- `capture_wgsl.mjs` records Comet's pipelines to `wgsl/comet.json` (64 pipelines).
- `gen_diff.mjs JSON IDX OUT.js` turns one pipeline's vertex stage into a test that writes every output as raw bits.
- `diffrun.sh NAME JSON` runs that test on the host NVIDIA Chromium and on the iPad, then compares. Settings: `IDX=`, `ICD=`, `EXTRA="G9P_..."`, and `SANE=1` (moderate floats only; raw random words give denormal and NaN noise).
- `mkvariant.mjs` swaps the entry's callee for a debug function to bisect.
- Status: every captured VS (2 6 18 22 28 29 36 37 39 40 41 42 43 44 47 51) is bit-exact with SANE=1. 59 and 61 have an entry shape the generator does not recognise.
- The blocks therefore come from fragment or compute work, not the vertex stage. The next step is to extend the generator to the FS and compute pipelines.

## Debug aids

- `G9P_REGTRACE=1` on `g9p_replay` prints each NIR instruction with its emitted words. In vertex code, a dest of `0x300|2r` is r, and an output word `151e 01xx` is r = xx/2. Top-level outputs are written one store late.
- `G9P_CAPTURE=dir G9P_CAPTURE_REGS=0` captures every shader; chown the dir to tablet. `G9P_FINAL_NIR=1` prints NIR after each attempt (the last one is used).
- `G9P_OLD_VS_ORDER`, `G9P_NO_HOIST_CF`, `G9P_NO_HOIST_OUT` and `G9P_NO_SINK` turn off VS ordering passes for A/B tests.
- On the host, never put `pkill -f ref-prof` literally in a command: it kills the shell. Use `pkill -TERM -f 'ref-pro[f]'`.

## Remaining

Find and fix the dark blocks, reach a sustained 10 FPS or more, and run a 60 s soak with 0 hangs. Then install the stripped .so to /usr/lib (mode 0755) and clean /tmp on the iPad.
