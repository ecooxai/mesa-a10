# Bounded compute binding and submission readback probe

This page is diagnostic test code, not a game workaround. It must be served on
localhost and opened by a fresh testing agent in Chromium as tablet on the real
Xorg :0 display, with the intended Vulkan ICD and G9P_PIPELOG=1. Do not enable
G9P_SYNC, G9P_STUB, G9P_LOOP_CAP, or G9P_SERIAL_SUBMITS. Record one-second CPU,
RAM, GPU engine counters/frequency, and new kernel errors throughout each case.
Use a host-side deadline of 50 seconds per case as well as the page timer: a
JavaScript timer cannot preempt a blocked browser or GPU process. Stop on a
firmware error or device loss and preserve logs before further tests.

The default URL runs one submission with one output buffer and no uniform
buffers. Query parameters: ub=0..11, repeats=1..64, timeout_ms=1000..45000.
Defaults are ub=0, repeats=1, timeout_ms=25000. Each separate URL is one case.

| Query | Uniform buffers | Output buffers | Expected driver address slots | Common dwords | Binding DMAs | Purpose |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| ?ub=0&repeats=1 | 0 | 1 | 1 | 3 | 2 | Smallest exact compute/readback |
| ?ub=0&repeats=32 | 0 | 1 | 1 | 3 | 2 | Consecutive compute submissions |
| ?ub=6&repeats=1 | 6 | 1 | 7 | 15 | 8 | Below 16-common-dword boundary |
| ?ub=7&repeats=1 | 7 | 1 | 8 | 17 | 9 | Just above boundary |
| ?ub=8&repeats=1 | 8 | 1 | 9 | 19 | 10 | Confirm larger allocation case |

The expected address-slot count includes every uniform buffer and the output
storage buffer. G9P stores each address in two common dwords, followed by one
thread-count dword. Its binding PDS program uses one DMA per address and one
additional DMA for the count. The fixed-size arrays, constant indices, and
absence of invocation/workgroup builtins avoid intentionally introducing
buffer-size, push-constant, or num-workgroups slots. The r2 dispatch trace's
observed `buffers` and `common_dwords` are authoritative. If Dawn adds an
internal slot, record that difference and use the observed boundary; do not
claim the expected counts were measured.

One local-size-1 invocation writes all 16 words. Each submission first poisons
every output word with the exact complement of the expected value. All 16 words
are copied back and checked. Uniform contents vary by round. No stale or omitted
dispatch can pass even in the zero-uniform case. Every round waits for readback
before another submission, separating the basic consecutive-job test from
in-flight concurrency. The shader uses no loops, atomics, shared memory,
indirect dispatch, runtime array lengths, or large register-pressure patterns.

Read `document.title` or `window.__csmany` through CDP and retain console lines
beginning CASE, READBACK, or RESULT. PASS proves only this exact compute case;
it does not prove game correctness or frame rate. A GPU hang still needs its
new kernel log and the exact r2 compute pipeline/dispatch trace to distinguish
shader execution, common-store allocation, and firmware retirement failures.

## Invocation and workgroup-ID variants

The original default remains `variant=baseline`, local-size 1 and one workgroup.
Use `variant=ids` for a low-pressure shader that writes four separate words for
every invocation: a deterministic mixed value, global invocation ID, local ID,
and workgroup ID. The CPU independently predicts all four values. Each word is
poisoned with its exact complement before dispatch, so omitted lanes/workgroups,
reused IDs and stale output fail exact readback. No invocation shares an output
word with another valid invocation. This uses no shared memory, barriers, loops,
atomics, indirect dispatch, or `num_workgroups` builtin.

Additional parameters are `local_size=1|64` and `groups=1..64`, defaulting to 1.
The baseline rejects larger dimensions instead of silently creating racing
writes. At the largest allowed size the output is only 64 KiB. All variants
retain optional `ub` and bounded repeated submissions. The runtime-reported
buffer-slot count remains authoritative because robust dynamic indexing may
add implementation bindings.

| Query | Local size | Workgroups | Checked words | Purpose |
| --- | ---: | ---: | ---: | --- |
| ?variant=ids&local_size=1&groups=1 | 1 | 1 | 4 | Builtin-ID baseline |
| ?variant=ids&local_size=1&groups=2 | 1 | 2 | 8 | Group-ID control baseline |
| ?variant=ids&local_size=64&groups=1 | 64 | 1 | 256 | All 64 lanes, same dimensions as prior game trace |
| ?variant=ids&local_size=64&groups=2 | 64 | 2 | 512 | Lane and group boundaries |
| ?variant=ids&local_size=64&groups=8 | 64 | 8 | 2048 | Bounded multiple-workgroup case |
| ?variant=ids&local_size=64&groups=1&ub=5 | 64 | 1 | 256 | Six expected address slots/common13, matching prior game resources |

The prior r2 game trace at
`webgpu/test-artifacts/gpt-6.2-sol-test_r2_native-chromium-20261126/game/chromium.log`
records CS16b2241c with local64x1x1 and groups1x1x1, regs38, bank1=31,
buffers6/common13, shared0, tg_alloc1, kernel_temps0x50. These new low-pressure
variants do not claim to force the same register pressure: compare their actual
compiler counts. A later cache-disabled capture hung after four local1
dispatches before any local64 dispatch, so local64 is not established as the
first-failure trigger.

## Measured r2 boundary and pending r3

Independent hardware results: baseline ub0 passed once and for 32 consecutive
submissions; ub6/common15 passed; ub7/common17 passed; ub8/common19 faulted and
timed out. The last three used local1, regs6, bank1=6 and shared0. Eight address
pairs fit 16 dwords; the ninth address pair does not. The thread-count dword also
belongs to the allocation, even when a particular shader does not read it.

The r3 candidate explicitly sets binding K0 bits18..26 to
`ceil((2*num_buffers+1)/16)` blocks of 64 bytes. A9 uses this encoding and
`csbgen/rogue/cdm.xml` specifies the field and unit. A compile-time assertion
bounds the maximum buffer allocation to the schema limit. A10 word6 and kernel
record semantics remain unchanged. This candidate is a measured resource-boundary
repair hypothesis pending build and independent hardware validation, not a
confirmed game repair. Do not overwrite r2 or interpret a successful build as
GPU validation.

## Same-pass empty-kernel regression

The exact newly captured game CS-fe7b841d is a local1 entrypoint with no NIR
operations and no resources. Its preceding CS-0cb1c0af writes the runtime length
of a read-only storage array and that array's last bounded element into a second
storage buffer. This motivates isolating command ordering independently of
those particular memory operations.

Add `empty=same-pass` to any existing exact-readback case to append a truly empty
local1/no-resource pipeline in the same compute pass and command submission.
The output copy/readback follows both dispatches. Add `empty=separate` for the
control: submit the writer, wait for `queue.onSubmittedWorkDone()`, then submit
the empty pipeline followed by the same output copy/readback. `empty=none`
(default) preserves all old behavior. The control logs FIRST_SUBMISSION when the
writer retires, making a subsequent empty-kernel timeout distinguishable.

| Query | Sequence | Exact verification |
| --- | --- | --- |
| ?ub=0&empty=none | Writer, copy/readback | Existing one-output control |
| ?ub=0&empty=same-pass | Writer then empty in one pass, copy/readback | All16 poisoned output words |
| ?ub=0&empty=separate | Writer, await, empty, copy/readback | Same16words after empty completion |
| ?ub=0&empty=same-pass&repeats=8 | Eight separately awaited writer+empty passes | Every round poisoned independently |

The empty shader is intentionally no-resource and has no observable writes;
GPU/queue retirement plus the preceding exact writer output is the check. No
shader replacement, skip, loop cap or change to application semantics is made
in the driver. Keep exact traces to verify two dispatches really reached the
driver with the empty dispatch reporting zero buffer slots. These probes alone
do not establish which game dispatch faulted.
