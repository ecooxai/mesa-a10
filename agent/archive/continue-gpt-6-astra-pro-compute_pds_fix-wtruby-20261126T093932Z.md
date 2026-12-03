# iPad 6 Chromium GPU repair — continuation

Updated2026-11-26 by GPT-6 Astra Pro / compute_pds_fix through wtruby.
User deadline2026-11-26 11:17UTC. Current honest task score45/100.
Previous continuation is archived as `archive/continue-gpt-6-astra-pro-compute_pds_fix-wtruby-20261126T093018Z.md`.

## Ownership

Read AGENTS.md. Continue on gpt-6-astra-pro-chromewebgpufix, baselineb303f55.
Source,build and hardware-test ownership remain separate. This owner edited
only userspace compiler source and focused tests/docs. No builds, runtime
tests, kernel work, device configuration or driver installation were done.
Preserve both .bak-20261125-pre-omnibox files. Do not overwrite any immutable
revision. The focused r4 checkpoint commit records hardware validation pending and
carries the required Generated-by: LLM trailer; the build owner must record
its exact commit and ELF build-ID.

## Established state

Native Xorg DRI3 shared-fence fix by its separate owner: Vulkan cube roughly
59FPS. Actual game still faults on compute and does not meet15FPS. r1 packs
fragment descriptors and bounds their PDS DMAs; that is not an established
game fix. r2 adds bounded compute tracing. r3 adds explicit common-store
allocation to binding records; it did not fix nine-slot or empty-dispatch
faults. Immutable r3 ICD=/opt/gpt-6-astra-pro-chromewebgpufix/r3/icd.json,
SHA=f8cce449dcbc074d07175775f5f6851bcd6227a21fe20c9af89606315ed18263.

Fresh r3 hardware evidence isolates the empty local1 dispatch: one and three
array-length writers pass, but empty appended in the same pass or submitted
separately faults. An unrelated one-output writer passes and the following
empty job2 faults. Known r2 local64 controls pass at1/2/8 groups;8slots pass
and9slots fault. All authoritative native logs are in
../webgpu/test-artifacts/gpt-6.2-sol-test_r3-chromium-20261126/.

## Current r4 source candidate

The unsuccessful r3 common-block macro,assertion,calculation and bindingK0
addition have been removed from source at root request. r4 behavior is r1/r2
plus the strict empty-entrypoint compiler correction; r3 artifacts remain
untouched. Expected r4 empty bindK0=0, kernelK0=0x2107,temps=0x10.

`g9p_compile.c:generate()` now emits existing canonical g9p_end() for a proven
empty A10 compute entrypoint only: compute && !out->a9 && body_n==0 &&
is_empty(&impl->body). This drops useless prologue/mask framing while keeping
the actual binding DMA,dispatch,allocations,dimensions,barriers and fences.
No PDS-size/register-allocation change: existing countS0,minimum8-register
allocation and DOUTU temps0x10 were verified in source and r3 logs. No hardware
mask hazard is claimed. A9,graphics and nonempty compute are unaffected.

Full rationale and next-test contract:
src/imagination/g9p/tests/gpt-6-astra-pro-compute_pds_fix-wtruby-empty.md.
Independent pds_review approved the exact gate,diff and metadata return path.
This candidate has not been built or validated on hardware by its source owner.

The focused csarray page explicitly awaits final queue completion and logs
FINAL_SUBMISSION before mapping outputs. Native retirement remains required:
the historical r3 separate-empty page returned writer readback while job2
faulted. Never count a page PASS alone as proof of empty-job completion.

## Next steps

1. Fresh build owner stages immutable r4 with timing/RSS/SHA and1s telemetry.
2. Replay exact CS-fe7b841d and CS-0cb1c0af captures; empty should become the
   canonical128byte kernel; nonempty array writer should be byte-identical.
3. Fresh GPT-6.2 Sol high test owner validates same-pass and separate-empty
   cases with exact readbacks,native completed-job counters and no errors.
4. Only after success, try actual game as tablet on physical:0 with screen
   awake and mapped library SHA verified. Require visible frames and>=15FPS.
5. If empty still faults, inspect PDS/launch; do not claim framing fix or
   expand shader skipping. Nine-slot boundary is independently unresolved.

Cache provenance: pvr reads the ICD ELF build-ID, zero-pads it to32bytes, and
hashes it with device_uuid and "cache" for pipelineCacheUUID. Zink includes
that Vulkan UUID in its own cache namespace. Git SHA is driverInfo text, not
the direct UUID input. Detailed source chain is in the r4 rationale above.
First r4 test disables caches; final normal-cache game behavior is required.
