# iPad A10 continuation — 28 November 2026

## Task boundary and final evidence

The five-hour deadline is 12:55 UTC. New functional and performance runs were frozen at 12:36 UTC. Do not restart a queued or unfinished test automatically.

Read [the final independent report](qa/gpt-6.2-astra-ipad_final_report_evaluation-web-hardware-acceptance.md) before a new iteration. The main branch is `gpt-6.2-astra-ultra-chromewebgpufix-20261128`, starting at `056e9813`. The setup, DTD fix and instrumentation commits are `feece321`, `e0eb2f94` and `a0d0eb04`. Final documentation and replay sources were committed separately. Two existing `src/imagination/vulkan/*.bak-20261125-pre-omnibox` files remain untracked and untouched. Existing worktrees were retained. No upstream push occurred.

The strict original Aquarium run produced **4.219925994 FPS**, 255 native frames in 60.4276 seconds. It used 10,000 fish, a 1024-square drawing buffer, all eight options, all 88 loaded image wrappers, 36 models and 28 scenes. GPU PID 286701 mapped V2 SHA-256 `39a9b5c3335fdf7f7da1b37063c822e19152216f0af28235cd6b9f5dcb5a1783`, built from `3a64d88cf7aa87a3085058696e65487bcbd42b72`. Nine sampler/material checks, five varying checks and one projected regression passed hardware readback. The 15 FPS target failed. Earlier incomplete-asset and reduced-quality results do not establish a speedup. The final V2 native CTS extension did not run.

The earlier R62 historical profile produced 64 Pass and 3 NotSupported results across 67 selected CTS cases and recorded invocations; awake XCB was 7/7. The installed stock compute case lost the device. The fresh configured host Mesa suite passed 35/35 after the DTD repair. These are separate scopes, not full Vulkan conformance. Stock/R62 vkmark scores of 1413/1419 are single comparisons, not a demonstrated gain. The native Dawn adapter remained rejected by compressed-format requirements.

Clean private Chromium 156, R62 GPU and VA V3 results were:

- H.264, 1080p60: 3588 decoded frames, 2 drops in 60.0167 seconds, 0.3978 CPU cores on average.
- HEVC, 1080p30: 1738 decoded frames, 47 drops in 60.0315 seconds. The full-run CPU accounting failed a consistency check; low CPU remains unverified.

Both codecs have VXD completion/IRQ evidence and independently matched continuous-forward active-KMS frames. Paused seek/presentation timing and tight CMA remain unresolved. Native hardware-download controls used pre-backed DMABUF, not MMAP. The final matched V1 asynchronous comparison was not run.

## Last reachable device state

The final graphics browser was closed with a five-second kernel guard and no explicit fault, hang or reset. A later V3 HEVC CPU discriminator completed 16 seconds of play, 3 seconds of drain and 15 seconds of pause. The last confirmed tablet CDP response was **12:27:40.024 UTC**, browser PID 287225 and sampler PID 287426.

After that, SSH to `192.168.1.7:22` timed out and the CDP tunnel refused connections. The cause is unknown: there is no retrieved kernel or boot evidence to distinguish network loss from device failure. Both held Ruby command chains were cancelled with exit 130. No queued hardware launch remains. The native extension never started.

The last control browser's closure and temporary display restoration are **unconfirmed**. Its completed independent CPU raw file remains on the tablet at `results/debian-vaapi-v3-cpu-control/cpu-independent.jsonl` under the task directory.

When reachability returns, retrieve existing logs and kernel/boot state before further work. Close only the task browser, stop its CMA monitor if still running, leave the task trace instance off, and restore `xset s 300 0` as `tablet`. Do not reboot, reset the GPU or restart Aurora/Xorg on the current evidence. Unrelated desktop processes remain outside this task.

## Source, release and replay paths

Ruby artifact root:
`/mnt/p3/project/ipadlinux/webgpu/test-artifacts/gpt-6.2-astra-ipad_authorized_executor-wtruby-20261128`

Tablet task root:
`/home/tablet/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128`

- Final graphics output: `results/aquarium-fs-route-v2-httpwarm2`; source-side copy: `graphics-final/device`.
- Clean media outputs: `results/debian-vaapi-v3-h264-timed` and `results/debian-vaapi-v3-hevc-clean`.
- Private GPU worktree: Ruby artifact root plus `wsi-diag/src`, branch `gpt-6.2-astra-ultra-ipad_geometry_final_iteration-chromewebgpufix`. Despite the historical directory name, final `3a64d88c` contains only current-pass sampling and metadata fixes on R62. It has no WSI timing patch or CSB growth.
- Private VA repository: Ruby artifact root plus `vaapi-fix/libva-v4l2_request-cac6ece0e23ac1f944dd3af266680aff0c3184df`, branch `gpt-6.2-astra-ultra-ipad_vaapi_producer_sync_fix-chromewebgpufix`. Functional V1 is `6660c2f`, V3 is `4aef5760`, and final documentation is `603fe83`.

System driver and browser packages remain unchanged. [Replay launcher](replay/gpt-6.2-astra-ipad_authorized_executor-web-launch.sh), [pinned profile](replay/gpt-6.2-astra-ipad_authorized_executor-r62-profile.env), and [exact patch/parent manifest](replay/source-manifest.json) are tracked in the main repository.

The new launcher passed shell syntax and independent static review. It was **not copied to or rerun on the tablet** after connection loss. Media defaults to R62 plus VA V3; compiler V2 is an explicit Aquarium-only opt-in. Convenience MP4 launch differs from the timed harness; `measure` opens the verified player for the supplied CDP runner. The wrapper verifies DSO/profile hashes and ICD resolution, clears inherited trace/device selectors, and uses a separate tablet profile. Rollback is closing the task browser; no global installation occurred.

Raw CPU, RAM and GPU samples are at 1 Hz. Frequency and retired jobs establish activity, not calibrated GPU busy percentage. Summed RSS duplicates shared pages. Preserve exact source/runtime/profile/cache identities and real KMS evidence. Every new test needs a fresh independent reviewer and one GPU-heavy workload at a time.
