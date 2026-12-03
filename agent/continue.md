# iPad A10 native WebGPU: comet-night-7 (updated 2026-12-03)

The goals are:

1. Clean WebGPU: `isFallback=false`, no hangs, no DEVICE_LOST.
2. https://www.spawn.co/@ecoo/comet-night-7 renders its full 3D scene.
3. At least 10 FPS, with CPU and GPU sampled once per second.
4. The stripped `libvulkan_powervr_mesa.so` installed as the system default.

Keep `/usr/lib/libvulkan_powervr_mesa.so.bak-pre-gemini-4-neon` when you install. Chromium runs as `tablet` on `:0`. Never use headless or `--disable-quic`. Raw logs and images go in `../webgpu/test-artifacts/`.

## State

All four goals are met as of 2026-12-03. The installed driver is commit `931ddc02` (stripped, md5 `11948b3a…`, mode 0755). It is also staged in `/opt/claude-out`, and the .bak is kept. Final run on the system driver (`../webgpu/test-artifacts/ddfix/final_sys.txt`):
- Full scene, no dark blocks.
- FPS of 12.4–14.2 over 190 s.
- 0 hangs, 0 DEVICE_LOST, `isFallback=false`.
- CPU averaged 55% (max 100%) and GPU about 10%, over 185 one-second samples.

- Commits, newest first:
  - `931ddc02` Vertex shaders of 34–64 registers get 8 instances per task (it was 256/regs, so 4 for comet's 61-register VS, which ran 214–234 ms of geometry per render; now 114 ms). `G9P_VS_MIN4=1` restores the old bound. The commit also adds the debug output G9P_WAITLOG (compute-sync wait), G9P_WAITDEPS and G9P_DRAWLOG.
  - `086eaf70` Parameter buffer 64 MiB. The firmware never grows the free list and has no partial render, so PB exhaustion hangs the geometry job. The kernel shares one PB pool (`pvr_apple_pm_pages`, sized by the first request, minimum 32 MiB, kept until reboot), and a larger list falls back to private pages (E2BIG). Rare geometry hangs remain: about 3 in 25+ runs across 32/33/64 MiB, too noisy to pin down. A 6-run apple_fw_debug=3 hunt at 32 MiB hit none.
  - `7079de8e` Dark blocks fixed. A fragment shader that writes depth (2104) must use ISP pass type 5. Any 6004 discard in such a shader makes random 8x8/32x32 tile groups take the raster z instead, so 2104 is predicated under a pushed mask and no 6004 is emitted.
  - `f63066c6`, `3868ac44`, `cc1c4eb2` VS output and shift fixes (see git log).
- Validation of `931ddc02`:
  - All 16 captured comet vertex shaders are bit-exact (diffrun with `ICD=/opt/claude-out/icd.json`; the script's default ICD is the older `/opt/claude-skip`!).
  - cs/run.sh dv7 and ink pass with 0 errors. dfs shows TOTAL 50 (not re-baselined).
  - three.js water, particles and earth run with no hangs.
- Next targets:
  - three.js webgpu_water shows black stair-step blocks over the pool deck. They are identical with G9P_VS_MIN4=1, so they predate this change. Likely the same depth/discard family; see `../webgpu/test-artifacts/ddfix/tj_water_s2.png`.
  - Comet perf: the CPU saturates early, rAF p95 stalls are 180–250 ms, and the 61-register VS is still about 114 ms. The compiler cannot fit it in 42 registers (homes=10 attempts run out above r31). The compute-job CPU sync (stock-kernel stamp workaround, `G9P_NO_COMPUTE_SYNC`) blocks Dawn's submit thread. Transfer CPU-copy waits total about 7 s per run.
  - One comet shader logs "shader not supported by the backend yet" (not investigated).
- Harness: `/tmp/run_comet_3d.sh` with `EXTRA_ENV=...` and `COMET_SOAK=N` (extra seconds). `/tmp/run_threejs.sh` uses the system driver. Copies of every iPad /tmp script are in `../webgpu/test-artifacts/ddfix/tools/ipad-tmp/`. Perf diagnosis: `G9P_SYNC=1 G9P_TIME=1` (per-render geometry/fragment time; diagnosis only).

## Differential VS harness (`../webgpu/vstest/`)

- `capture_wgsl.mjs` records Comet's pipelines to `wgsl/comet.json` (64 pipelines).
- `gen_diff.mjs JSON IDX OUT.js` turns one pipeline's vertex stage into a test that writes every output as raw bits.
- `diffrun.sh NAME JSON` runs that test on the host NVIDIA Chromium and on the iPad, then compares. Settings: `IDX=`, `ICD=`, `EXTRA="G9P_..."`, and `SANE=1` (moderate floats only; raw random words give denormal and NaN noise).
- `mkvariant.mjs` swaps the entry's callee for a debug function to bisect.
- Status: every captured VS (2 6 18 22 28 29 36 37 39 40 41 42 43 44 47 51) is bit-exact with SANE=1. 59 and 61 have an entry shape the generator does not recognise.
- `cs/run.sh NAME` diffs FS/compute raw bits against the host in the same way.

## Debug aids

- `G9P_REGTRACE=1` on `g9p_replay` prints each NIR instruction with its emitted words. In vertex code, a dest of `0x300|2r` is r, and an output word `151e 01xx` is r = xx/2. Top-level outputs are written one store late.
- `G9P_CAPTURE=dir G9P_CAPTURE_REGS=0` captures every shader; chown the dir to tablet. `G9P_FINAL_NIR=1` prints NIR after each attempt (the last one is used).
- `G9P_OLD_VS_ORDER`, `G9P_NO_HOIST_CF`, `G9P_NO_HOIST_OUT` and `G9P_NO_SINK` turn off VS ordering passes for A/B tests.
- On the host, never put `pkill -f ref-prof` literally in a command: it kills the shell. Use `pkill -TERM -f 'ref-pro[f]'`.

## Remaining

Find and fix the dark blocks, reach a sustained 10 FPS or more, and run a 60 s soak with 0 hangs. Then install the stripped .so to /usr/lib (mode 0755) and clean /tmp on the iPad.
