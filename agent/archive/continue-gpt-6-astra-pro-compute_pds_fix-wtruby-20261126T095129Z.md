# iPad 6 Chromium GPU repair — continuation

Updated2026-11-26 by GPT-6 Astra Pro / compute_pds_fix through wtruby.
Overall task start2026-11-26 08:17UTC; hard stop2026-11-26 11:17UTC.
Task score45/100. Read AGENTS.md.
Previous continuation archived at archive/continue-gpt-6-astra-pro-compute_pds_fix-wtruby-20261126T093932Z.md.
Branch gpt-6-astra-pro-chromewebgpufix, r4 checkpoint3e1abe4d59e7cc0b51871a96ced2738f4a1ff440.

## Ownership and state

Source owner edits only userspace source/tests/docs; separate owners build
and test. No source-owner builds,device work or runtime tests. Preserve two
pre-existing .bak files and all immutable revision artifacts. Every commit
requires Generated-by: LLM.

Production/default Mesa remains untouched; revisions are isolated staging
artifacts. The separate DRI3 shared-fence repair is installed and verified
(cube roughly59FPS), but game
still fails on empty compute. r3 common-allocation experiment did not fix
nine-slot or empty failures and was removed from r4. r4 has strict A10
empty-entrypoint canonical framing; fresh r4 no-empty writers pass but all
empty cases and game still fault per tester. Canonical executable bytes were
not verified; saved host-replay summary only identifies the rebuilt binary.
The r4 test turn was interrupted by automated safety checking. Do not repeat
blocked inspection. Next tests use ordinary API completion and X11 screenshots,
without raw memory or KMS-memory capture.

## Current r5 candidate — reviewed, pending build/hardware test

Only behavioral change from r4: bind_dwords becomes
MAX2(ALIGN_POT(ctrl0+n+1,4),8). This changes no-binding DMA-only task data
from4 to8DWORDs, with zero padding; same constants,source,count,DOUTD,
allocations,dispatch dimensions and synchronization. All n>=1 unchanged.
Expected empty bindK0 becomes4, kernelK0 stays0x2107,temps0x10. This is an
unproven allocation-boundary candidate, not an established hardware rule.

The strict compute empty-entrypoint gate adds one G9P_PIPELOG-only marker:
'g9p: compute selected canonical empty-entrypoint frame'. This lets ordinary
text logging prove path selection without binary inspection.

Detailed evidence/review/test contract:
src/imagination/g9p/tests/gpt-6-astra-pro-compute_pds_fix-wtruby-pds-minimum.md.
Peer pds_review approved the two source hunks and matching upload/K0 sizing.
The r5 provenance checkpoint states hardware validation pending. Do not mutate
any staged r4 driver. No ninth-slot fix is claimed.

## Provenance and next gate

pvr cache UUID derives from the ICD ELF build-ID; Zink includes Vulkan's
pipelineCacheUUID in its namespace. Git SHA itself is driverInfo text, not
the direct UUID input. Full chain is in the existing empty-entrypoint notes.
First r5 proof uses fresh profile/caches disabled and exact mapped .so SHA;
final actual-game>=15FPS proof must also use normal-cache behavior.

Use the current csarray page: final onSubmittedWorkDone and exact poisoned
readback precede PASS. The historical r3 page PASS was insufficient while
empty job2 faulted. Ordinary API completion and errors must be checked.
