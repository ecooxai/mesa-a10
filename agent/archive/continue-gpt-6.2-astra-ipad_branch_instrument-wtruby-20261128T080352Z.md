# iPad 6 Chromium GPU repair

Updated 2026-11-26 10:55 UTC by GPT-6.2 Astra ultra / astra_ultra_driver using
wtruby. Work window 08:17–11:17 UTC. The user requires actual Comet Night
gameplay at 15 FPS or better with hardware acceleration as tablet on Xorg :0.
The public game has so far remained on its loading cover. No game FPS measured.

Read AGENTS.md. Task branch gpt-6.2-astra-ultra-chromewebgpufix originated at
9d94ae4. The previous continuation is archived under
agent/archive/continue-gpt-6.2-astra-ultra-astra_ultra_driver-wtruby-20261126T1022Z.md.
Two unrelated pre-existing untracked .bak files must remain untouched.

## Installed and staged state

The installed Xorg DRI3 module contains xdri3 commit 661363e. The checked
shared-fence import/trigger/reset and 240-frame native cube passed after
one coordinated display-session restart. The old module is backed up at
/opt/gpt-6-astra-pro-chromewebgpufix/backups/libauroradri3-before-661363e.so
(SHA256 0ad61f845f52a19be96d742d23fc4ccaca5c8957d118d1b908e2db3faa5b3949).
Installed module /usr/lib/xorg/modules/extensions/libauroradri3.so SHA256
0d9769494c6bdcce32fd3b8379e65e2794eb53afa476e1bd7ae201a120f57712.
Exact install, backup and session-restoration record in
../webgpu/test-artifacts/gpt-6-astra-pro-build_r2_display-ninja-clang-20261126/deployment-records.jsonl.
Restoring this particular fix requires restoring the backed-up module with
its original ownership/mode, then reloading Xorg in a coordinated session
restart. No rollback has been performed.

No system/default Mesa installation or kernel update was made. Each driver
revision is process-selected using VK_DRIVER_FILES pointing to
/opt/gpt-6-astra-pro-chromewebgpufix/rN/icd.json. Ending that test process and
launching normally returns to the installed Mesa. Kernel work from the
earlier task remains uninstalled. Preserve the staged revisions as evidence.

## Verified R5 results

R5 driver source 49fd7142f2c8a6b6aff26cd4d406cf4bcbcdc005, SHA256
821fde629c446720f879c03c290bec0372cd7fc3ed0e06a7ca03e718ac5550d3,
ELF build ID 01defa4db4bedfa745ea69d7560049da6c7756bd. A two-block
minimum on the A10 binding PDS runs the actual zero-binding local1 workload.
Three writers plus empty-last or separate empty and sixteen separate rounds
passed final GPU completion and exact poisoned readback, with all 32/32 jobs
retiring in the repeated case. Source checkpoint 9d94ae4 adds the exact
writer, writer, empty, writer order. R5 passed a single such round and eight
repeats with 6/6 and 48/48 output words, 1/1 and 8/8 native jobs, no new
faults. Hardware reports relative to ../webgpu/test-artifacts/:

- gpt-6.2-sol-test_r5-chromium-20261126/RESULT.md
- gpt-6.2-sol-test_middle-chromium-20261126/RESULT.md

## R6 real game and newly isolated dependency

R6 adds CPU tracing only. Source b3fc6a940a26cfb9c08f7b9e8a0f593cc06f2f42,
SHA256 83dd45c44652ef8c25783c799b6b5bb1f50af955b2aeee460d7d88fb6d444d24,
ELF build ID 62b1bcd6e951a7efd97fee9c9cff52f7b934babd. Build 15.113s;
stage 2.587s. Bounded dispatch and accepted-submission traces share an ID
and dispatch count. They establish that the first and only accepted game
compute submission contains four 1x1x1 dispatches, writer 649bdd28 twice,
strict-empty 7b2935a1, then writer 649bdd28. The local64 shader was not
dispatched in this run. Geometry and fragment jobs completed 134/134,
compute 0/1. The real game remained on its cover. See
../webgpu/test-artifacts/gpt-6.2-sol-test_r6_game-chromium-20261126/RESULT.md.
Independent Sol hardware tester additionally confirmed that the new chain
of dependent storage dispatches times out on R6; one-round browser wall 9s.
The independent-input control above succeeds.

## R7 native compute barrier candidate

Rogue's generic pvr_compute_generate_idfwdf() emits a Rogue USC program
and generic control-stream records. A10 had used these when a required
COMPUTE-only Vulkan dependency occurs during a live compute subcommand.
R7 closes the producer with pvr_arch_g9p_end_pass() via the ordinary barrier-
event recording path and preserves COMPUTE source/destination masks. The
queue event waits the producer signal and makes the next compute job wait
on its resulting fence. A10 native end records include both type-3 fence
blocks. The project compute notes document firmware FinalizeCompute cache
maintenance. Exact consumer readback is required to establish visibility on
the current hardware. No shader, resource, pass dependency, or wait is elided.

Driver commit 33cf05a0e87bca03c5ad3c7c699038c869487460, frozen source +
WebGPU fixture fc91da2d5e22b884c534e53c8df6fe5cbedfea36, staged R7 SHA256
412ebe3d5dee1fbf514680dc95c413c3fb321d1cade4c6483e233c46758c34db,
ELF build ID 3cc1e584e8d9dd7f95ad61c1b7116d187197f404. Build 2.909s;
stage 2.337s. Independent source review found no blocker and noted potential
cost of separate jobs. Build evidence:
../webgpu/test-artifacts/gpt-6.2-astra-ultra-build_r7-ninja-20261126/.

Run the existing csarray page with dispatches=3, repeats=8 and
dependency=same-pass or separate. All consumer reads must match their
newly produced round's token and all jobs must retire. The same-pass branch
marker is "g9p: compute dependency after batch". Native exact-mask fallback
test-only commit 657683a1e2f8d86be92340d3ee52f55a44dc1362 includes
csbarrier.c and companion compute GLSL. Fresh hardware tests documented in
../webgpu/test-artifacts/gpt-6.2-sol-test_r7_barrier-chromium-20261126/RESULT.md
found both barrier markers and three accepted native jobs in the same-pass
case. One retired, two stayed pending, and firmware reported a nonsequential
stamp. Recovery restored the device without installation, reload or reboot.
The separate-submission control checked all 48 words over eight rounds,
with 24/24 native jobs, no faults and no same-pass markers. R7 remains staged
only. Its job-splitting workaround is replaced in R8.

## R8 native in-stream barrier

Source 790b619794235c5d10259dcabac307671083476c emits the four existing
A10 encodeBarrier records in the current compute subcommand and propagates
CSB errors. The existing subcommand tail still appends its final fence and
terminate. No additional job or CPU wait is introduced. The DRM "null job"
behind the R7 event was a syncobj transfer; it did not submit a separate
firmware job. Default DRM queue submission may be immediate, so adding a
blocking producer wait was rejected. Independent review approved an isolated
hardware trial only. Documented task drain at prior whole-job endings does
not itself establish intra-job shader memory visibility.

Staged R8 process-only ICD /opt/gpt-6-astra-pro-chromewebgpufix/r8/icd.json,
library SHA256 48673eabb067229e5edc299831638d551dd9a95aba136530ef6fc2b2e34eb1ad,
ELF build ID 8a8568434cf41f3b664bbfab024255d06d5ee836. Incremental cross
build 2.700s; stage 2.426s. Immutable build evidence is in
../webgpu/test-artifacts/gpt-6.2-astra-ultra-build_r7-ninja-r8-20261126/.
The source-only stress fixture at 790129d70141b2cf793521edab2e133abf76adb2
has HTML SHA256 36ea1e5841931be911d4c1f3dea33be6e8199bac39cb8b5ea11c1c0f10ab97b1.
Ten chained GPU dispatches per round change the token at every hop and check
all intermediates, for 288 dependencies and 640 exact words over 32 rounds.
The R8 tester prepared the harness, but no R8 case report had been collected
in the shared test-artifacts directory by 10:55 UTC. The coordinating turn
reported an automatic possible-cybersecurity review error and the hardware
test/build turns were interrupted. The source owner did not restart or
reroute those actions. The existing R8 build and immutable stage stand.
R8 same-pass visibility, long-chain stress, game loading and game FPS
remain unverified. Both the original three-dispatch readback and the
stress test require native retirement and no faults. The explicit R8 marker
ends with "native fence". It is intentionally bounded to early batches.

## Acceptance and work remaining

Regular physical Chromium as tablet, awake Xorg :0, genuine A10 GPU,
uncapped shader behavior, and native completion counters remain required.
Use normal caches and no PIPELOG/G9P_SYNC during final speed measurement.
Observe visible interactive gameplay and at least 60s sustained performance,
with measured FPS at least 15. Record build/test timing and one-second CPU,
RAM, GPU frequency/retirement. No progression beyond the cover, game FPS,
normal-cache success, default deployment or kernel upgrade has been claimed.
