# iPad A10 concurrent Chromium test, 28 November 2026

Branch `gpt-6.2-astra-ultra-branch_fixture_setup-chromewebgpufix` starts at `7260b3efe367bf597df6e6b825df024838e0dc64`. The previous handoff is archived as `agent/archive/continue-gpt-6.2-astra-branch_fixture_setup-wtruby-20261128T152349Z.md`. Two pre-existing untracked `.bak-20261125-pre-omnibox` files remain under `src/imagination/vulkan/`.

The explicit request is to improve A10 Chromium GPU/WebGL and H.264/HEVC hardware decode, operating the browser as `tablet` on Xorg `:0`. Baseline investigation begins with the installed Chromium 158 and system drivers. Keep candidate libraries process-local and distinguish driver attribution, presentation correctness, throughput and memory pressure.

## Recovery evidence

Ruby artifact root `../webgpu/test-artifacts/gpt-6.2-astra-branch_fixture_setup-wtruby-concurrent/` contains `recovery/prior-hevc-cpu.jsonl` (274294 bytes, SHA-256 `c55c37a700cad0f6b25653f4c2bcc9852c575490e3ebbf9977f4faefd1bd079c`) and `recovery/device.txt`. The previous boot journal ends at 12:27:30 UTC with repeated 3342336-byte apple-vxd DMA allocation failure messages and fragmented CMA. The current boot journal starts at 12:52:16 UTC. The reboot cause remains unknown.

## Available fixture

All 312 hashes verified as tablet in `/home/tablet/Desktop/testgpu`. Ruby keeps the original payload under the artifact root's `package/`. Test fixtures, recipe and metadata are documented in [the concurrent fixture instructions](replay/gpt-6.2-astra-branch_fixture_setup-web-testgpu/README.md). The saved sources include the unmodified Aquarium implementation at `6d56695888ec72b1ef2674498e307f1ab4310226` and two encoded video resolutions using matching 300-frame clips. Media carries Blender Foundation CC BY 3.0 attribution. Package size 79 MiB. The tablet reported 1.6 GiB free after installation.

The version 2 guard is deployed under `/opt/gpt-6.2-astra-guard_iteration2-wtruby-testgpu-v2/`. Follow the [fixture instructions](replay/gpt-6.2-astra-branch_fixture_setup-web-testgpu/README.md) for exact launch and cleanup. The fresh tester owns the H.264 360p canary, followed by HEVC, 1,000 fish and all three together after a clean run at each preceding phase. Record decoder/renderer identity, frame progress, CPU cores, memory and hardware counters separately. Continue only on measured evidence. Full-HD and 10,000-fish measurements require their own evidence.

The [iteration 2 guard report](qa/gpt-6.2-astra-guard_iteration2-wtruby-policy.md) records old/new source hashes, manifest changes, static tests, timing and the original refusal. It adds no hardware acceptance result. The previous handoff was archived as `agent/archive/continue-gpt-6.2-astra-guard_iteration2-wtruby-20261128T154038Z.md`.

## Setup verification

Ruby ffprobe verified both resolutions contain H.264 High and HEVC Main in yuv420p at 30/1 FPS, starting at zero, lasting 10.0 seconds each. The harness passed Node syntax checking and the monitor passed Python syntax and a two-second host schema/timing smoke check. Host samples were spaced 1.000 seconds apart. Source retrieval plus primary media encoding took 22 seconds, 360p encoding took 6 seconds, and packaging, deployment and verification took 15 seconds. No build or workload was launched by the setup agent. The browser runtime, hardware attribution and rendered appearance require test evidence.

## Private VA OUTPUT-ring source candidate

The [source/build report](qa/gpt-6.2-astra-output_ring_candidate-wtruby.md)
records the opt-in ring selector, actual count handling, host fault test,
resource measurements and immutable ARM64 DSO. Functional private VA commit
333fb2fc2fc3273186b68830d701ba55f03d3719 builds on deployed producer-sync V3.
The candidate preserves four slots by default. Explicit values 2, 3 and 4
enable low-volume occupancy records. A separate guarded hardware comparison
owns functional, memory-pressure and performance qualification.
