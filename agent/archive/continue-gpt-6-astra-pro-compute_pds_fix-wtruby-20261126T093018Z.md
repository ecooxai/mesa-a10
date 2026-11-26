# iPad 6 Chromium GPU repair — continuation

Updated 2026-11-26 by GPT-6 Astra Pro / mesa_compute through wtruby.
User deadline: 2026-11-26 11:17 UTC. Current honest task score: 45/100.
Previous full source-owner handoff is archived at
`agent/archive/continue-20261126-gpu_source.md`.

## Ownership and safety of evidence

Continue on `gpt-6-astra-pro-chromewebgpufix`, baseline b303f55. Read AGENTS.md.
Mesa source owner edits only userspace graphics source/tests/docs. Fresh build
and test owners handle building, immutable staging and actual device runs.
Do not change kernel/driver installation or reboot. Test Chromium as tablet on
native Xorg :0, with mapped .so SHA verified. Never use semantics-bypassing
compiler options or software rendering to claim game success. Preserve the two
pre-existing untracked .bak-20261125-pre-omnibox files.

## Facts and isolated revisions

r1 packs fragment texture descriptors and bounds PDS constant data at42 DMAs.
The old fsmany failure claim was stale: independent existing-candidate readbacks
passed. The fragment change is not established as the game fix.
r2 adds compact first32-dispatch tracing in pvr_arch_g9p.c.
Immutable r2 ICD: /opt/gpt-6-astra-pro-chromewebgpufix/r2/icd.json;
SHA256 fbc04626df59ed5222ca97d0c43fa93489b4932d4411bc029519aaeaaf418122.

Separate DRI3 shared-fence defect was fixed and verified by its owner. Native
Vulkan cube completed240frames in4.056s (~59FPS); native game still hangs first
compute job. This repair is not in Mesa source ownership. Panel must be awake
before screenshot interpretation.

Independent r2 csmany: one output/common3 PASS;32consecutive submissions PASS;
7slots/common15 PASS;8slots/common17 PASS;9slots/common19 firmware fault/timeout.
Last three used local1,regs6,bank1=6,shared0; PDS data24,28,32DWORDs. Missing SSBO
size was ruled out: G9P_BINDING_SIZE is a distinct counted slot populated from
buffer descriptor+8.

Earlier actual game batch: CS649bdd28 three times(local1,regs5,3slots/common7);
CS7b2935a1 once(local1,regs2,0slots/common1); CS16b2241c once(local64x1x1,
groups1x1x1,regs38,bank1=31,6slots/common13,shared0,tg_alloc1,temps0x50).
Every preceding graphics job completed. That batch did not identify which
individual dispatch hung.

A newer normal cache-disabled r2 capture hung after four local1 dispatches,
three CS-0cb1c0af and one CS-fe7b841d. Local64 CS-8b6efb54 compiled but did not
dispatch. Capture artifacts:
`../webgpu/test-artifacts/gpt-6.2-sol-test_compute_capture-chromium-20261126/game-capture/`.
Do not compare precompile capture hash to compiled-NIR hash as if identical.

## Current r3 source, awaiting independent validation

`g9p_cdm.h`: G9P_CDM_COMMON_BLOCKS(n) packs K0 bits18..26.
`pvr_arch_g9p.c`: binding allocation is ceil((2*num_buffers+1)/16), including
thread-count DWORD. A9 implementation and csbgen/rogue/cdm.xml support this
64byte unit and field. Static assertion keeps max six blocks within256block
limit. A10 word6, kernel allocation, shader code and all shader semantics stay
unchanged. Source frozen while build_r3 owner builds/stages. No hardware pass
has yet been claimed. git diff --check passed as source hygiene only.

Build target: ninja -C build/mesa/build-a64 src/imagination/vulkan/libvulkan_powervr_mesa.so
Host replay: ninja -C build/mesa/build-host src/imagination/g9p/g9p_replay
The existing Nov25 host replay is stale; have build owner refresh it.

## Reproducers and next steps

`src/imagination/g9p/tests/gpt-6-astra-pro-gpu_source-csmany.html` keeps the exact
original baseline. New variant=ids accepts local_size1or64 and groups1..64, with
four disjoint exact words per invocation and complement poisoning. Start at
local1/group1, then64/group1,2,8. Optionalub5 matches sixexpected slots/common13;
compiler-observed count is authoritative. See adjacent.md for precise URLs.
New capture/replay instructions are in
`tests/gpt-6-astra-pro-mesa_compute-wtruby-capture.md` under the same g9p folder.

1. Independent build/review/stage r3 without overwriting r2, record timing/RSS/SHA.
2. Fresh tester runs r3 original boundary cases and new ID cases with1s telemetry.
3. Inspect saved NIR for the actual four local1 dispatches; a multi-dispatch pass
   or zero-output kernel may discriminate the game hang from isolated success.
4. Run the actual game only after exact shader/driver provenance and monitor
   real render completion and visible frames. A successful build is not success.
5. Commit only focused reviewed/verified work with `Generated-by: LLM` trailer.
