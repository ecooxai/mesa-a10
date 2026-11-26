# Captured game compute-array readback regression

This standalone page reproduces the semantic shape of precompile capture
CS-0cb1c0af: local1, one runtime readonly SSBO in set0/binding0 and one fixed
2word output SSBO in set1/binding0. It writes arrayLength(input), then
input[min(1023,arrayLength(input)-1)]. Preserve these explicit resource groups
when comparing observed compiler slots. This is diagnostic test code; no driver
or game shader is replaced.

Serve on localhost and run with the exact isolated ICD as tablet on Xorg :0,
G9P_PIPELOG=1 and no G9P_SYNC/stubs/caps. Verify mapped .so SHA, record1s CPU/RAM,
GPU counters/frequency and new kernel errors, and stop on a firmware error or
device loss. Retain window.__csarray, title and CASE/READBACK/RESULT console lines.
Use a50s host deadline; a page timeout cannot preempt a hung GPU process.

Parameters: mode (table below), length1..2048(default1024), dispatches1..3(default1),
repeats1..32(default1), empty=none|same-pass|middle|separate(defaultnone),
timeout_ms1000..45000(default25000). Inputs and outputs are distinct per dispatch.
Every input word changes deterministically by index, dispatch and repeat. Every
output word is poisoned with its expected complement, then copied back and
checked exactly. A stale, skipped or partially executed dispatch cannot pass.
All arrays are small: at most8KiB per input,2words per output,3dispatches.

| mode | Input declaration | Output word0 | Output word1 | Isolates |
| --- | --- | --- | --- | --- |
| runtime-last | Runtime array | arrayLength | input[min(1023,length-1)] | Exact captured shape |
| runtime-first | Runtime array | arrayLength | input[0] | Size query plus first memory access |
| length-only | Runtime array | arrayLength | 0x13579bdf | Descriptor size without storage load |
| fixed-last | Fixed array of length words | Constant length | input[min(1023,length-1)] | Same last access without size query |
| fixed-first | Fixed array of length words | Constant length | input[0] | Simplest real compute SSBO read |

The expected driver slot counts are3 for runtime-last/runtime-first and2 for
fixed controls/length-only, but the trace is authoritative. Runtime modes may
share descriptor-size slots with robustness lowering. The length-only mode may
omit the unused input address while retaining its size slot.

Suggested cases start with ?mode=fixed-first then fixed-last, length-only,
runtime-first and runtime-last. For the exact shape compare length1,16,1024
and2048 only as needed. A larger allocated buffer does not license an out of
bounds access: both GPU and CPU select min(1023,length-1), and length is nonzero.

`dispatches=3` puts three writes with separate exact outputs in one compute pass.
Add `empty=same-pass` to append the actual game's empty local1/no-resource shader
shape in that pass, making three writer dispatches plus one empty dispatch.
`empty=separate` is a control that awaits the entire writer batch, logs
FIRST_SUBMISSION, then submits the empty pipeline and output copies separately.
All readbacks occur only after the empty tail retires. Empty pipeline resources
and actual submission/dispatch traces must be retained to confirm the intended
hardware sequence. First test isolated runtime-last before attributing failure
to batch ordering.

## Empty-dispatch completion evidence

The page now awaits `queue.onSubmittedWorkDone()` after its final submission,
then logs FINAL_SUBMISSION and maps the exact readback. Retain the native CDM
retirement/error trace as the completion authority. The r3 separate-empty run
returned the writer readback successfully even while native empty job2 timed
out; that historical page PASS is not a passing empty-dispatch result.

## Interleaved empty dispatch (prepared after r5)

`?dispatches=3&empty=middle` records writer0,writer1,empty,writer2 in one
compute pass, matching the first four dispatches recorded for the real game.
The normal writer pipeline is restored after the empty dispatch, and both
bind groups are set again for the next writer. `emptyAfterWriter` is2 in the
CASE report. With two writers it is1; one writer is rejected for middle mode.
Exact poisoned readbacks and final queue completion are unchanged.

The test source was independently reviewed by pds_review but has not been
executed. Use the existing r5
ICD and mapped SHA; this is a test-page-only change requiring no driver build.
The r5 same-pass test placed empty last and passed; the game still timed out.
Do not assume the interleaved case fails or that the later local64 dispatch
belongs to the timed-out submission. Retain paired empty-last and no-empty
controls only if needed to interpret this new position.

## Sequential compute visibility

Use `?dispatches=3&dependency=same-pass&repeats=8` and the paired
`?dispatches=3&dependency=separate&repeats=8`. Writer 0 reads the uploaded
input. Each later dispatch binds its predecessor's two-word GPU output as
its read-only input, reads its length and last word, and writes a distinct
two-word result. The expected word changes each round. Each destination is
poisoned before submission. Neither form waits on the CPU between the three
dispatches. All three outputs are copied only at the end and checked against
their exact expected values after the final submitted-work fence.

In the same-pass form, check for the R7 driver marker
`g9p: compute dependency after batch`, link its batch to the successful
compute submissions, and verify native retirement, no device loss, and all
48 readback words across the eight rounds. The separate form exercises
cross-submission visibility as an independent control. If the same-pass
marker is absent, a passing page does not validate the changed Vulkan
barrier branch. The ordinary independent-buffer cases preserve their old
behavior when `dependency` is absent.

The stress variant uses `?dispatches=10&dependency=same-pass&repeats=32&timeout_ms=45000`.
Only dependent cases accept more than three dispatches. For those larger chains
each shader writes its input token plus one. The CPU reference checks every
intermediate token, so a consumer reading a different earlier producer in the
same round also fails. Thirty-two rounds check 640 words over 288 in-stream
producer/consumer boundaries. Verify one native compute job per round. The
original three-dispatch variants keep the previously verified shader.
