# AGENTS.md

## This repository: OrchardLinux's fork

This is OrchardLinux's fork of Mesa (github.com/OrchardLinux/mesa), for the
GPUs of Apple's A-series chips. Its `main` branch carries the G9P backend
for the Apple A10 in `src/imagination` (see `src/imagination/g9p/README.md`).
In this fork:

- The G9P work in `src/imagination` is done here, with AI assistance:
  change it as needed. The `src/imagination` entry in upstream's list of
  restricted directories below does not apply in this fork. Every such
  commit carries the trailer `Generated-by: LLM` (or `Assisted-by: LLM`,
  as below).
- Nothing goes to upstream Mesa: no merge requests, issues or comments on
  gitlab.freedesktop.org. The `upstream` remote is for fetching only.
- Everything else below still applies, including the other restricted
  directories (asahi, nouveau, panfrost, intel jay): don't change them.

## Upstream Mesa's instructions

Mesa is a community of humans. Do not open merge requests or post comments to
[Mesa's upstream GitLab repository](https://gitlab.freedesktop.org/mesa/mesa).

Commits developed with AI must be labelled. If you write the code, add the exact
commit message trailer: `Generated-by: LLM`. If you assisted the user to write
the code, ensure the commit has the trailer `Assisted-by: LLM`.

Some parts of Mesa have further limitations on AI usage. Do not make changes
to the following directories, instead refer the user to the linked page:

* [`src/asahi`](https://asahilinux.org/llm-policy/)
* [`src/gallium/drivers/asahi`](https://asahilinux.org/llm-policy/)
* [`src/gallium/drivers/nouveau`](https://nouveau.freedesktop.org/Humanity.html)
* [`src/intel/compiler/jay`](https://gitlab.freedesktop.org/mesa/mesa/-/blob/main/src/intel/compiler/jay/README.md)
* [`src/nouveau`](https://nouveau.freedesktop.org/Humanity.html)
* [`src/panfrost`](docs/drivers/panfrost.rst)
* [`src/gallium/drivers/panfrost`](docs/drivers/panfrost.rst)
* [`src/imagination`](src/imagination/README.md#contribution-policy)

## iPad 6 Chromium repair workflow

- Task branch: `gpt-6.2-astra-ultra-chromewebgpufix`, continued from
  `gpt-6-astra-pro-chromewebgpufix` at `9d94ae4`. Baseline is `b303f55`.
- Device access is through the ruby host to `root@192.168.1.7`. Application
  tests run as `tablet`, using the real Xorg display `:0`, never as root.
- Use a new GPT-6.2 Sol agent at high reasoning for each test pass. Keep source
  edits, builds/deployment, and device tests under separate owners.
- Wake the existing session through `xset s reset`; confirm active scanout and
  backlight before interpreting screenshots. The desktop can sleep while SSH works.
- Stage each driver revision under a separate `/opt/gpt-6-astra-pro-chromewebgpufix/`
  directory and select its ICD only for test processes until it passes on hardware.
- Sample CPU, RAM, GPU completed jobs, and GPU frequency once per second.
  `apple_jobs busy_ns` is not a reliable one-second GPU utilization percentage.
- Never use shader stubs, loop caps, or software rendering to claim game success.
  `G9P_SYNC` is for diagnosis only, and is unset for performance measurements.
- Keep raw logs and images outside this source checkout in
  `../webgpu/test-artifacts/`. Continue from `agent/continue.md`.
- G9P capture hashes use precompile NIR when G9P_CAPTURE is set; without it,
  PIPELOG hashes compiled NIR. Preserve capture/driver/cache provenance.
- Empty-compute framing changes require both an instruction-free NIR body and
  zero emitted body words. Preserve dispatch/barrier/fence behavior and keep
  A9 handling separate; see the compute_pds_fix empty-regression notes.
- For the current empty-dispatch allocation experiment, prove the strict compiler
  path with its G9P_PIPELOG text marker and ordinary API completion. Keep source,
  immutable build provenance and hardware validation status distinct.

## Current native and media verification task (2026-11-28)

- Active branch: `gpt-6.2-astra-ultra-chromewebgpufix-20261128`, starting at `056e9813`.
- Current user scope: available Mesa/Vulkan correctness tests, physical-display vkmark,
  Chromium 1080p H.264 and HEVC hardware decode, and 10,000-fish WebGL Aquarium
  at sustained 15 FPS or better. Use `tablet` on Xorg `:0`.
- The current user requests fresh GPT-6.2 Astra Ultra specialists. One executor
  holds the full task context; narrowly scoped fresh agents review each test phase.
- Preserve the existing installed stack for baseline measurements, record exact
  driver provenance, and keep experimental revisions selected per process.
- Existing work on Aurora WM is independent. Do not edit its repository or
  restart its services for this task; record competing workloads and invalidate
  measurements if the display/session changes during a run.
- Keep test and build timings, one-second telemetry, honest suite coverage and
  raw evidence under `../webgpu/test-artifacts/`. Update `agent/continue.md`.

## Final task state (2026-11-28)

The final independent report is agent/qa/gpt-6.2-astra-ipad_final_report_evaluation-web-hardware-acceptance.md. Keep source commits, installed system libraries and process-selected candidates distinct. The 15 FPS Aquarium target, full Vulkan conformance and usable native WebGPU remain unfulfilled; HEVC low-CPU attribution is unverified. Do not use reduced visual quality or incomplete assets as a passing comparison.

Final V2 compiler acceptance covers host and WebGL pixel tests plus a fully loaded physical Aquarium; its native CTS extension did not run. System packages remain unchanged. Private VA V3 and R62 were used for the completed media windows. Replay sources are in agent/replay/.

Tablet SSH/CDP was lost after 12:27:40 UTC. Final CPU-log retrieval and task-browser/display cleanup remain unconfirmed until a read-only recovery check succeeds. Do not claim a kernel failure or network-only cause without evidence. No new test launches after 12:36 UTC in this bounded task. See agent/continue.md for exact remaining cleanup.

## Concurrent Chromium diagnostic on 2026-11-28

Current branch `gpt-6.2-astra-ultra-branch_fixture_setup-chromewebgpufix` starts at `7260b3efe`. The new request opens both codec files and the complete Aquarium together in one visible Chromium tab on Xorg display `:0` as `tablet`. Follow the current handoff for recovery evidence, the fixture manifest and the live kernel/allocator guard. Use fresh independent testers and capture one-second resource samples. Keep the two pre-existing untracked backup files and unrelated display processes intact.

Guard iteration 2 records historical faults separately and observes a fresh journal cursor through idle and each isolated run. Use the versioned root-owned observer documented in the current handoff. Its cgroup contains only the owned browser and capture helper, running as tablet.

The isolated compressed OUTPUT-ring candidate is documented in
agent/qa/gpt-6.2-astra-output_ring_candidate-wtruby.md. Keep private Chromium
and VA selection per process, verify the exact DSO and requested/returned
counts, and retain the deployed V3 library as the baseline.

Use the version 3 guard pinned in `agent/continue.md` to classify fresh Apple VXD HEVC picture refusals. The fixture replay instructions identify its installed path.
