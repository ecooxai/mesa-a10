# iPad 6 A10 graphics and Chromium validation

Setup observations on 2026-11-28 UTC, made by GPT-6.2 Astra / ipad_branch_instrument with wtruby.

## Source and device

The branch `gpt-6.2-astra-ultra-chromewebgpufix-20261128` starts at `056e98130c21279c78ec276cba3c69d44fcc816f`. The previous handoff is in `agent/archive/continue-gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128T080352Z.md`. Both Aquarium optimizations, `f0bc62de` and `9b6c177a`, are already ancestors of the source revision. Two pre-existing untracked backup files remain local to the checkout.

The device runs Linux `7.3.0-rc1-orchard-apple-16k` on aarch64 with two online logical CPUs. The normal graphics session is user `tablet`, Xorg `:0`, eDP-1 1536×2048, `XAUTHORITY=/run/user/1000/Xauthority`, and `XDG_RUNTIME_DIR=/run/user/1000`. The installed Mesa package is `1:27.0.0.4-1`. The default ICD `/usr/share/vulkan/icd.d/powervr_mesa_icd.json` points to `/usr/lib/libvulkan_powervr_mesa.so` with SHA-256 `e8e786d1e62cd14dbc864c2c63aa81de3ba19a8e9ff311a2dc9c88b1d7b53d63`. Source ancestry and the installed package have separate provenance. The setup packet used the existing installation.

Chromium is `158.0.8127.36-2`. Its default launcher `/usr/local/bin/chromium` sets the PowerVR enablement flag, the ASTC shim, and preloads `/opt/aurora-gbm/libgbmnv12.so` when available. The tablet has `libva-v4l2-request 1.2.r2.cac6ece-1` and `/dev/video0` is bound to `apple-vxd`. Separate published samples were verified and staged at `/home/tablet/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128/media/`.

| File | Video stream | Duration | SHA-256 |
| --- | --- | --- | --- |
| big-buck-bunny-1080p-h264.mp4 | H.264 High, 1920×1080, yuv420p, 60 fps | 10 s | bad8caf78fbf9ca292db2f170f99ff6251782947c0bfa8bfd391b4da4a459163 |
| big-buck-bunny-1080p-h265.mp4 | HEVC Main, 1920×1080, yuv420p, 30 fps | 10 s | bb7c879932ebf46abfa59448ce617f760516a32847cb93d7005dbc491fde0587 |

Both clips came from the corresponding 2 MB 1080p Big Buck Bunny test-videos.co.uk downloads. Their encoded frame rates differ. The playback and hardware-decoder results are pending.

## Measurement

The setup's host evidence directory is `../webgpu/test-artifacts/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128/`. It includes device provenance, ffprobe JSON, hashes, the source media and the initial tablet monitor smoke JSONL.

On the tablet, keep the monitor under root ownership at `/opt/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128/measure-workload.py`. Run it as root to read the kernel graphics counters, and launch each graphical payload as tablet through the physical session. Use a new output path for every invocation. A normal command exit stops the monitor. SIGINT or SIGTERM requests the measured workload's process group to stop.

```sh
python3 /opt/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128/measure-workload.py UNIQUE.jsonl -- \
  runuser -u tablet -- env DISPLAY=:0 XAUTHORITY=/run/user/1000/Xauthority \
  XDG_RUNTIME_DIR=/run/user/1000 PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 \
  VK_DRIVER_FILES=/usr/share/vulkan/icd.d/powervr_mesa_icd.json COMMAND ARGS
```

`host_cpu_pct` is the busy share of total host CPU ticks. `process_cpu_cores` is measured CPU seconds per wall second. `process_cpu_pct_machine` divides this by the count of online CPUs. `rss_sum_mib` sums resident mappings across the sampled process family and therefore counts shared mappings in each process. System used RAM is MemTotal minus MemAvailable. Job counters and frequency are device-wide; retirement can be compared against an idle interval. The observed API did not supply a calibrated GPU utilization percentage. The JSON value is null. Weight CPU means by sample duration; use full intervals for steady-state RSS. The terminal row can cover only a fraction of a second. The final result holds the exit code and elapsed seconds.

The original tablet monitor completed its 2.241391 s idle smoke test, capturing two full intervals of 1.001075 and 0.999979 s. The sampler spent 7.472 and 8.468 ms of CPU time in those intervals. GPU frequency read 378 MHz, completed jobs were unchanged and the fault counter was zero. The original monitor depends on Python os.pidfd_open; Ruby host Python lacks it. A waitid-based monitor passed a local process-tree smoke test. A separate Ruby-host retest remains necessary to verify the compatibility change there.

## Native and browser work remaining

An existing staged vkmark 2025.01-1 and the ARM64 CTS executable are in `../webgpu/test-artifacts/gpt-6.2-astra-native_suite_build_01-wtruby-20261126/`. Use the provenance and dependency notes next to those packages. The vkmark binary SHA-256 is `fdfc92374040868e1a391f1fa08da07fab0d50d015bab48180a4bbb193e56b56` and the CTS executable SHA-256 is `c37fd6c2919f6a05bd07aea5e8ec63dc005f437e2ff4c294f88cac3127e80858`.

This setup pass produced no Mesa suite, CTS, vkmark, Chromium playback or Aquarium benchmark result. Report what actually ran, the installed or process-selected driver identity, the measured duration, raw output and per-second telemetry. The prior R8 same-pass trial recorded in the archive was not attempted, and the separate staged ICD was not selected.

## Resumed execution

At 2026-11-28 08:23 UTC the inherited-context executor resumed wtruby access. Native and browser benchmarks are still pending. The host-compatible monitor replaces the pidfd-only version. Complete the existing configured suite scope honestly; the deadline remains 12:55 UTC.
