# A10 DMA-only binding task minimum — r5 candidate

Updated2026-11-26 by GPT-6 Astra Pro / compute_pds_fix through wtruby.
Task score45/100. Independent pds_review approved both source hunks and upload/K0 consistency.
Build and hardware validation remain pending. This is an allocation-boundary
candidate with unchanged shader semantics, not a proven cause or fix.

## Prior evidence and limits

Checkpoint3e1abe4d59e7cc0b51871a96ced2738f4a1ff440 defines r4. Fresh r4
three-writer/no-empty control passed, while same-pass and separate empty
cases and the game still faulted per the independent test-owner handoff.
The stage's mapped SHA was verified by that owner. The saved r4 raw capture
is available, but executed machine bytes have not been verified; do not
claim observed canonical output. The saved host-replay-summary.json identifies
the rebuilt host executable, not a completed shader replay.

The count upload and minimum register allocations were already verified in
source and logs. For no bindings, the single DOUTD reads constants0–2: the
count buffer address in DWORDs0–1 and control0x90000001 in DWORD2. Its source
contains threads|(threads<<16), and the DMA writes one DWORD to shared S0.
The current binding data is padded to4DWORDs, encoding datafield0. Every
working nonempty control has at least8DWORDs and datafield>=1. A10 native
examples prove a one-block kernel PDS task; they do not independently prove
a one-block DMA-only task. No documented source rule establishes the latter
as invalid, so padding is still an empirical candidate.

## Exact r5 source difference

`pvr_arch_g9p.c` now calculates binding data size as
`MAX2(ALIGN_POT(ctrl0+n+1,4),8)`. ctrl0=2*(n+1), so only n=0 changes.
The zero-initialized array supplies four additional unused zero DWORDs.
The same bind_dwords drives both upload length and CDM K0 data-size encoding:
empty bind_pds_dwords4→8, bindK0 0→4. Existing allocator places the code after
the enlarged data range; addresses are derived normally from the allocation.

The one-DMA instruction, source address, thread count, destination, register
allocation, dimensions, all dispatch records and all fences remain. There
is no added DMA, omitted dispatch, shader replacement or barrier bypass.
For every n>=1, the original rounded size is already>=8 and is unchanged.
The unresolved nine-slot boundary is not affected or claimed fixed.

The existing strict A10 empty-entrypoint gate has one G9P_PIPELOG-only text
marker: `g9p: compute selected canonical empty-entrypoint frame`. It proves
normal compiler path selection without executable-byte inspection. The
gate still requires compute,!out->a9,zero emitted body and an instruction-free
NIR block. Other shaders and A9 behavior are unchanged.

## Requested independent review and ordinary tests

Review the two source hunks and their bounds first. Commit/stage a new
immutable r5 only after review; keep r4 and earlier artifacts intact. Build
owner records timing,RSS,SHA,ELF build-ID and source commit. Fresh hardware
owner uses normal Chromium as tablet on Xorg:0, a fresh profile, caches
disabled for the first proof, ordinary WebGPU completion/exact readback and
normal X11 screenshots. No raw memory, KMS-memory capture or binary
inspection is needed for this experiment.

Require the compiler text marker and empty bind_pds_dwords8/bindK0=00000004.
Keep kernelK0=00002107,temps=00000010 for local1/regs2. Validate one writer,
then three-writers plus empty same-pass and separate. Page completion must
resolve cleanly with exact poisoned readback and without device-lost/error.
A failed empty case does not authorize masking or globally dropping work.
Only after these gates pass should the actual game be assessed for real
visible completed frames and>=15FPS, including final normal-cache behavior.
