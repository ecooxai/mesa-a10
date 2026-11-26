# iPad 6 Chromium GPU repair — continuation

Updated 2026-11-26 by GPT-6.2 Astra ultra / astra_ultra_driver through wtruby.
Overall start2026-11-26 08:17UTC; hard stop2026-11-26 11:17UTC.
Current task score45/100: focused empty dispatch fixed, actual game still fails.
Previous continuation archived at archive/continue-gpt-6.2-astra-ultra-astra_ultra_driver-wtruby-20261126T1022Z.md.
Read AGENTS.md. Branch gpt-6.2-astra-ultra-chromewebgpufix, based on 9d94ae4.

## Latest source and isolated driver

Driver-source checkpoint49fd7142f2c8a6b6aff26cd4d406cf4bcbcdc005 defines r5.
ICD=/opt/gpt-6-astra-pro-chromewebgpufix/r5/icd.json
DriverSHA=821fde629c446720f879c03c290bec0372cd7fc3ed0e06a7ca03e718ac5550d3
ELFbuildID=01defa4db4bedfa745ea69d7560049da6c7756bd
Build5.973s,stage2.932s; source/build/testing owners separate. Default/production
Mesa untouched. DRI3 shared-fence repair is installed+verified (cube~59FPS).
Two prior .bak files remain untracked and preserved.

## Actual r5 hardware result

../webgpu/test-artifacts/gpt-6.2-sol-test_r5-chromium-20261126/RESULT.md
is authoritative. Three writers+empty-last, three writers only, separate
empty, and16repeated separate rounds all PASS final WebGPU queue completion
and poisoned readback (6,6,6,96words). Native compute completion1/1,1/1,2/2,
32/32 with zero new faults. Strict-empty text marker and bind8DWORD/K0=4
were observed. The minimal padding fix runs a real empty dispatch successfully.

Actual Comet Night still freezes on the loading cover and times out compute
job1 after~6seconds pending, then device loss. First dispatches: writer649bdd28,
writer649bdd28, strict-empty7b2935a1,writer649bdd28. A later local64/six-slot
16b2241c appears near the boundary but is not assigned conclusively to the
stalled job. Game>=15FPS and final normal-cache behavior are unverified.
All r5 test browsers,ports and traces are cleaned up.

## Source-only next discriminator

Current csarray.html adds `?dispatches=3&empty=middle`, order writer0,writer1,
empty,writer2. It restores the writer pipeline and rebinds both groups;
existing empty-last/no-empty/separate behavior is preserved. Independent
pds_review approved the actual HTML diff. The new variant is not executed. It needs no driver rebuild and should use the exact r5 ICD
and mapped SHA. This follow-up checkpoint contains tests/docs only; driver
C/header source hashes remain the r5 versions.

## R6 submission attribution

R6 adds a diagnostic batch identifier and dispatch ordinal to the bounded
G9P_PIPELOG record. A successful compute submission prints the same batch
identifier, total dispatches, and a process-local submission ordinal. These
are CPU-side records. Compare to independent per-case native completion
counters to distinguish a job accepted by the kernel from one it retired.
No driver command bytes or queue wait/signal behavior change. With logging
disabled the new bookkeeping is inactive. Existing R5 device results remain
the baseline. R6 has yet to be built and checked on the device.

## Semantic constraints and rejected shortcuts

Do not implement the researched empty-dispatch omission now: r5 proves the
real dispatch works in isolated cases. A9 precedent was reviewed read-only.
If a future correction genuinely needs proven-empty omission, only a metadata
flag from instruction-free final NIR+zero emitted body may authorize it.
Preserve compute subcommand creation,ordinary four-record tail,queue job and
wait/signal chain; pipeline statistics and timestamps are currently unsupported.
No resource-count heuristic,nonempty shader bypass,loop cap or global debug
skip may be used. Nine-slot boundary remains independently unresolved.

pvr cache identity is derived from ICD ELF build-ID; Zink hashes Vulkan's
pipelineCacheUUID. First proofs use fresh profile/cache disabled; game success
still requires final normal-cache behavior and physical:0 visible>=15FPS.
