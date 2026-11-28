# Linux graphics and video on the Apple A10 iPad

**The original 10,000-fish Aquarium rendered on the physical iPad at 4.21993 FPS. The requested 15 FPS was missed by 10.78 FPS.** Private Chromium used hardware decoding for both 1080p clips. H.264 delivered 59.75 non-dropped frames/s with a verified mean of 0.398 CPU cores. HEVC delivered 28.17 non-dropped frames/s, and its CPU use remains unresolved. Retain the graphics and media candidates as opt-in profiles. The work leaves the installed drivers and system Chromium in place.

Measurements used the tablet user's ordinary Xorg `:0` desktop and its illuminated panel. Physical images came from active KMS plane 35 on `/dev/dri/card1`, linear XR24, 1536 × 2048 at 60 Hz. The graphics run used system Chromium 158. The decoder measurements used private Debian arm64 Chromium 156 with the R62 GPU driver and V3 VA adapter. Each result below identifies its own runtime.

## Acceptance

| Requested outcome | Result from the tablet |
| --- | --- |
| Native Vulkan and vkmark | R62 passed 64 selected CTS cases, with three reported unsupported. Visible XCB passed 7/7. Stock and R62 completed all 13 vkmark scenes, scoring 1,413 and 1,419. Full Vulkan conformance remains open. |
| Visible Chromium GPU rendering | ANGLE/Vulkan used the PowerVR Apple A10. The V2 compiler passed 15 WebGL 2 pixel checks. Three physical-plane captures show textured fish moving in the original tank. |
| Original Aquarium ≥15 FPS | **Failed.** All eight visual options, 10,000 fish, mono, 1024 × 1024 buffer, 255 distinct native frame markers in 60.4276 s. The measured rate is 28.13% of target. |
| H.264 hardware decode and CPU | VXD hardware decode, correct physical frames at 2.5 and 6.5 s, two drops out of 3,588. Chromium used 19.89% of the two-core machine on average. Five samples reported zero free CMA pages. |
| HEVC hardware decode and CPU | VXD hardware decode, correct physical frames at the same two forward-play timestamps, 47 drops out of 1,738. The full-run CPU counters failed an internal consistency check. |
| Browser WebGPU | A working native Dawn adapter has yet to be demonstrated in the tested configuration. Chromium reported compressed-format requirements that the native profile did not meet. |

**Scores.** The graphics reviewer awarded **80/100** for correctness evidence, with 20 points each for source review, host regression, exact GPU pixel checks and complete physical-scene evidence. Whole-scene reference or broader conformance evidence accounts for the remaining 20. The measured Aquarium target scores **28/100** by rounding 100 × 4.21993 / 15. The target itself requires a sustained window at or above 15 FPS. The media reviewer awarded **91/100** for browser/display identity (10/10), H.264 decode, forward images and cadence (40/40), equivalent HEVC evidence (36/40) and resource/fault evidence (5/10). The project’s 95-point acceptance goal remains open. No combined numerical release rubric was defined before testing.

## Graphics and native tests

| Runtime and test | Measurement | Interpretation |
| --- | --- | --- |
| Installed stock Mesa, native compute | Empty compute shader lost the Vulkan device in 5.5765 s. Kernel log recorded compute timeout/reset after exit. | A real native failure on the baseline. |
| Main task source, host Mesa tests | 34/35 before a driconf schema repair, 35/35 in 6.163735 s after it. The 842-target build took 306.895 s. At five minutes the build was progressing normally with no evidence of memory pressure. | Fixes XML validation of the optional device selector. This suite tests the host build. |
| R62 private runtime, 24 native feature gates, ASTC shim disabled | 67 distinct selected cases. Three unsupported cases cover memory-budget extension, multi-device group and robustBufferAccess2. An earlier sleeping-display WSI attempt exited 137. Awake XCB completed 7/7 in 10.271 s. | Selected API/info, compute, descriptor, image, draw, synchronization and XCB coverage. The device executed native shaders. The selected set covered 67 of 3,247,552 listed cases. |
| Stock and R62 vkmark | XCB, 800 × 600, mailbox, 13/13 scenes on each. Stock 1,413 in 130.456 s. R62 1,419 in 130.467 s. | A single comparison. A performance improvement was not established. |
| V2 fragment compiler, isolated caches and DSO | Nine material cases, five varying widths and one projected mixed-UV case. All passed on hardware. The three groups took 0.3144, 0.1443 and 0.0414 s. Zero GL errors. | Supports the specific sampling and metadata changes. The V2 native Vulkan extension did not start. |

V2 resets the direct-sample decision for each compiler generation and records direct sampling when a varying also feeds arithmetic. The regression reproduced the old generation-to-generation error and the mixed-use metadata error on the host, then passed the repaired expectations in 0.162 s at 14.5 MiB peak child RSS. The nine-target release DSO build took 6.070 s. The retained Meson configuration selected the Imagination Vulkan backend, X11/Wayland and the project’s arm64 cross file. The 35 host tests used the main task’s DTD-fixed build. The selected CTS and vkmark results belong to the historical R62 profile, with stock benchmark controls. The final V2 native extension had no device result. [Graphics review and pixel evidence](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/graphics/geometry-final/gpt-6.2-astra-ipad_final_gpu_hardware_acceptance-webgl-kms-handoff.md) · [Native selected cases](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/native/r62-selected-cases.txt)

The private Chromium log recorded “Vulkan textureCompressionBC feature required or both textureCompressionETC2 and textureCompressionASTC required.” The R62 capability source disables ETC2 on this A10, enables ASTC LDR on G5P, and reports BC false. With the ASTC shim disabled, the tested native adapter was rejected. The retained evidence lacks a successful JavaScript WebGPU adapter/device request. The build-host diagnostic is at `../webgpu/test-artifacts/gpt-6.2-astra-ipad_authorized_executor-wtruby-20261128/debian-v3-hevc-clean-device/chromium.log` line 1943 relative to the main Mesa checkout. [Retained warning](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/native/dawn-native-adapter.txt) · [Capability source excerpt](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/native/r62-profile-consumers.txt)

### Original Aquarium

All 88 image-backed texture objects had loaded across 55 distinct source URLs. The 36 models covered 28 loaded scenes and all five fish species had the expected linked interfaces. The test reused ordinary HTTP assets and briefly selected one fish to allow the site's image callbacks to complete. At both timed endpoints it had 10,000 fish with normal maps, reflections and the other six options enabled. Captures were taken outside the timing window. The images verify visible texture, lighting and movement. There was no independent pixel reference for the entire tank. [Device packet](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/graphics/gpt-6.2-astra-final-gpu-evidence.json) · [Three physical captures](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/graphics/gpt-6.2-astra-final-gpu-kms.jpg)

| 60-second strict window on 28 November 2026, beginning 12:17:20 UTC | Result |
| --- | ---: |
| Native frame cadence, median / p95 | 238.15 / 251.0 ms |
| Contained 1 Hz intervals | 60, covering 60.0001 s |
| Chromium family mean / whole-host mean | 0.438 cores (21.88% of two cores) / 30.23% |
| Peak family summed RSS / minimum system MemAvailable | 830.98 / 1,076.50 MiB |
| GPU clock / completed geometry and fragment jobs | 1.008 GHz / 753 each |
| Maximum sampled pending per GPU queue / sampled faults | 1 / 0 |
| Kernel guard through five seconds after exit | Three RTKit/firmware initialization pairs, no explicit fault, hang or reset |

Hardware GPU busy percentage was unavailable. The sampling limits rule out calculating utilization or attributing the remaining frame time from queue counts. Summed process RSS counts shared pages more than once.

## Video and CPU

Both original 1920 × 1080, 10-second Big Buck Bunny inputs were local to the tablet. The hardware path was identified by `VaapiVideoDecoder`, the platform-decoder property, mapped private VA DSO, device nodes, CAPTURE completions and dedicated VXD IRQ 87. Both windows stayed visible and focused. Independent source frames were decoded for the physical-pixel checks. The two codecs have different input frame rates, so CPU and drop differences across columns are descriptive.

| Sustained V3 playback | H.264 High, 60 FPS input | HEVC Main, 30 FPS input |
| --- | ---: | ---: |
| Foreground window | 60.0167 s | 60.0315 s |
| Dropped / total decoded | 2 / 3,588 (0.05574%) | 47 / 1,738 (2.704%) |
| Non-dropped frames per wall second | 59.750 | 28.169 |
| Media seconds advanced per wall second | 0.99615 | 0.96724 |
| VXD IRQs over 59 covered seconds | 3,526 | 1,725 |
| CAPTURE completions / flagged errors over the play window | 3,592 / 0 | 1,741 / 0 |
| Physical/source frame indices at 2.5 / 6.5 s | 150 / 390 | 75 / 195 |
| Physical/source luma correlation at the two times | 0.995386 / 0.994495 | 0.994954 / 0.994065 |
| Mean CPU for Chromium family | 0.39780 cores, 19.89% of two cores | Full-run measurement invalid |
| Peak summed RSS / minimum MemAvailable | 1,004.781 / 1,155.297 MiB | 853.781 / 1,239.203 MiB |
| Free CMA min / median / max | 0 / 1,448 / 15,200 KiB | 7,984 / 21,808 / 25,184 KiB |

After three seconds of drain, both measured 15-second pauses produced zero new frames, VXD interrupts, CAPTURE completions and retired GPU jobs. H.264 had no allocation failure despite a reported CmaFree of zero in five one-second samples. CmaFree counts free pages. It does not give the size of the largest allocatable aligned span. Across non-loop-boundary intervals, H.264 dropped zero of 3,302 frames and HEVC dropped 41 of 1,588. The H.264 five-second post-close kernel guard showed ordinary RTKit initialization.

HEVC's 59 covered play intervals reported 5,596 browser-family CPU ticks against 1,982 whole-host busy ticks. The 14 settled pause intervals reported 1,398 against 242. This violated the subset relationship in every interval. A separate 16-second-play/15-second-pause control using thread scheduler and POSIX process clocks finished the playback sequence. The last tablet CDP response was the pause-end callback at 12:27:40.024 UTC. Tablet SSH/CDP became unreachable before its raw CPU file, browser-close state or display restoration could be verified. The build host stayed reachable. The network and device cause remains unknown.

The HEVC immediate paused-seek test requested 6.5 s. The physical crop was closest to 3.333 s with V1 and 3.433 s with V3. A later passive V3 capture and its browser composite matched 6.5 s, while a subsequent KMS capture matched 2.5 s. Continuous forward playback matched both target frames. The cause of the paused discrepancy remains unresolved across presentation, redraw and readback coherence. Native V3 FFmpeg matched both selected frame hashes for each codec (HEVC 1.8034 s, H.264 2.6839 s). The observed native CAPTURE path used pre-backed DMA-BUF. A true native MMAP regression remains open. [Media acceptance and source identities](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/media/gpt-6.2-astra-ipad-final-media-acceptance-web.md) · [Detailed media handoff](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/media/agent/continue.md)

## Changes, artifacts and iterations

| Implementation | Source and runtime identity |
| --- | --- |
| Main Mesa task | `/mnt/p3/project/ipadlinux/mesa`, branch `gpt-6.2-astra-ultra-chromewebgpufix-20261128`, base `056e9813`. Setup `feece321`, driconf `e0eb2f94`, instrumentation `a0d0eb04`. The selected runtime artifacts below have separate lineages. |
| Existing R62 GPU used by native and media tests | Source `308e4c7fdabbc57c5582f2ad59d4b0fc4ea57e3d`. DSO SHA-256 `5357cc0cd039792633422cd4d93e6a0abda891c672a0c3735208d8dd79706ae4`. The profile file includes 24 G9P selectors and `AURORA_VK_ASTC_SHIM_DISABLE=1`. |
| V2 GPU used by the strict Aquarium and pixel tests | Built source `3a64d88cf7aa87a3085058696e65487bcbd42b72`. DSO SHA-256 `39a9b5c3335fdf7f7da1b37063c822e19152216f0af28235cd6b9f5dcb5a1783`, build ID `b6fdb8a5136c76978636da84bad72bb8fc9ae23b`. The release patch applies to clean R62. The private GPU source branch is `gpt-6.2-astra-ultra-ipad_geometry_final_iteration-chromewebgpufix`. |
| VA V1, source base Orchard `cac6ece0e23ac1f944dd3af266680aff0c3184df` | Private source `6660c2f7dc8e5cccf8060089dfa8fa0542339e00`, local source `1973c9df8bb023b3519aff49321d3cdea504e629`. Decode CAPTURE imports the same DMA-BUF already exported to Chromium. Fifteen-target build 3.262 s. |
| VA V3, on V1 | Private source `4aef5760bda0d9a712715eeca8e9d8cfa17e18a5`, local source `f215373b5d2e5ac49be37740e07931aaa72215c9`. Adds bounded completion/error handling for pre-exported H.264 and HEVC target generations. Fifteen-target build 4.083 s. All seven host checks passed under UBSan, compiling in 0.247 s and running in 2.003 s. Kernel code was unchanged. The private VA branch is `gpt-6.2-astra-ultra-ipad_vaapi_producer_sync_fix-chromewebgpufix`. Its subsequent documentation-only commit is `603fe83e`. |
| Browser | Aquarium used the system Chromium 158 executable. Media used private Chromium `156.0.8078.114-1~deb13u1` with `ReduceHardwareVideoDecoderBuffers`, explicit renderD128, R62 and V3, launched as `tablet`. |

| Checkpoint | Evidence and recorded score |
| --- | --- |
| Baseline and native R62 | Stock empty compute lost the device. R62 completed the selected native matrix. The directly measured vkmark scores were 1,413 and 1,419. |
| Early Aquarium measurements | 3.0905 / 3.1998 FPS with eight settings but incomplete texture verification. Later 6.22 FPS runs disabled normal maps and reflections. The quality and readiness differences prevent a causal speed comparison with V2. |
| Graphics experiments | Enabling DrDc caused GPU failure and was rejected. Default-off command-stream-buffer growth produced 6.22456 → 6.22629 FPS with matched warm inputs, a 0.028% difference. It stayed off. |
| Fragment compiler review → tablet acceptance | 40/100 at source/host review. Final correctness evidence 80/100 after the hardware oracles and asset-complete physical run. Aquarium performance attainment 28/100. |
| Media iterations 3–5 | V1 fixed buffer identity, a reduced Chromium pool addressed allocation pressure, and V3 added producer completion. The end-to-end score remained 15/100 pending panel and sustained-play evidence. |
| Final media review | 30/100 after hardware/first panel evidence, 45/100 after the paired forward HEVC frames, 91/100 after sustained two-codec and H.264 panel verification. |
| Project assessment | The executor's interim 78/100 was a qualitative estimate. The final acceptance decision uses the named criteria and measured results above. |

## Run and rollback

The accompanying launcher expects the existing private artifacts on this tablet. Its verified source is also stored under `agent/replay/` in the main Mesa checkout. Its new wrapper has yet to be copied to the temporarily unreachable tablet. From its ordinary `tablet` desktop, change into the packet's `replay` directory. Use one foreground GPU workload at a time. Each invocation creates a separate profile and shader-cache directory. The wrapper records its selected environment and command. Its shell syntax and declared inputs were checked locally. Fresh tablet execution of this convenience wrapper is still pending. [Launcher](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/replay/gpt-6.2-astra-ipad_authorized_executor-web-launch.sh) · [Exact native gate profile](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/replay/gpt-6.2-astra-ipad_authorized_executor-r62-profile.env)

```sh
# Run one command per browser session.
bash gpt-6.2-astra-ipad_authorized_executor-web-launch.sh h264
bash gpt-6.2-astra-ipad_authorized_executor-web-launch.sh h265
bash gpt-6.2-astra-ipad_authorized_executor-web-launch.sh measure
bash gpt-6.2-astra-ipad_authorized_executor-web-launch.sh aquarium --gpu-v2
```

The first two commands open the corresponding local MP4. The `measure` command opens the player page used for the timed workflow. The Aquarium command opens the original site with V2. Reproducing the scored run also requires the workload settings, readiness check and timed observer described above. The historical measured launch scripts include the precise browser arguments and diagnostic paths. The selected native CTS case list on the tablet is `/home/tablet/gpt-6.2-astra-ipad_branch_instrument-wtruby-20261128/native/cts/cases/all-selected.txt`. [Recorded launch commands](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/replay/gpt-6.2-astra-ipad_authorized_executor-measured-launches.json)

Rollback is process-local. Close the private task browser, then launch Chromium from the tablet's normal desktop. GPU and VA selectors are confined to the task process. No package replacement, global environment change or kernel modification is required. The last short HEVC control's browser-close state requires confirmation when the tablet is reachable again.

## Remaining work

1. Restore tablet reachability, retrieve `results/debian-vaapi-v3-cpu-control/cpu-independent.jsonl`, verify browser cleanup, and compute a credible HEVC CPU estimate. A 60-second independent-clock repeat and matched V1/V3 comparison would test the sustained CPU and cadence trade-off.
2. Run the V2 native sampler, projection, cube and selected compute/draw regressions under the exact measured DSO. Broaden native Vulkan coverage separately. Record a native Dawn adapter/device result after any actual compressed-format implementation change.
3. Profile a repeat of this exact all-assets-ready Aquarium run. Preserve resolution, all eight options and native frame markers. The current 238 ms median frame interval must approach 66.7 ms to sustain 15 FPS. Use paired warm measurements, GPU job progress and KMS captures for each change.
4. Correlate paused HEVC seeks with active framebuffer identity and vblank/presentation time. Verify contiguous-memory headroom under repetitions and exercise a genuine native MMAP CAPTURE control.

The source manifest records the exact change commit, parent and SHA-256 for each git-format patch. It covers the main DTD change, both VA driver changes and both fragment compiler changes. Source dependencies and cross files remain in the existing project. [Source manifest](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/replay/source-manifest.json) · [V2 build options](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/replay/v2-meson-options.txt)

To open the complete downloadable handoff, extract the companion tar.gz into a new directory and keep this report next to its packet directory. Relative links in this report open the extracted evidence. In the main checkout, the tracked replay sources are in `agent/replay/`. Build-host raw results are under `/mnt/p3/project/ipadlinux/webgpu/test-artifacts/gpt-6.2-astra-ipad_authorized_executor-wtruby-20261128/`. The final scored graphics output is `aquarium-fs-route-v2-httpwarm2` on the tablet (GPU PID 286701). The saved `launch-aquarium-fs-route-v2-httpwarm.sh` records the same browser argument vector and an earlier output directory. The measured media runs are `debian-vaapi-v3-h264-timed` and `debian-vaapi-v3-hevc-clean` under the tablet project’s `results/`. [Packet contents and verification](gpt-6.2-astra-ipad_final_report_evaluation-web-packet/README.md)
