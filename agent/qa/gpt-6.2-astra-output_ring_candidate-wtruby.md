# Process-local VA compressed OUTPUT ring, 28 November 2026

The VA candidate is built from producer-sync V3, commit
`4aef5760bda0d9a712715eeca8e9d8cfa17e18a5`. Its functional commit is
`333fb2fc2fc3273186b68830d701ba55f03d3719` on branch
`gpt-6.2-astra-output_ring_candidate-chromewebgpufix` of the private VA repository.
The [replay directory](../replay/gpt-6.2-astra-output_ring_candidate-wtruby/)
contains the functional patch and a native host test using synthetic ioctl results.

## Operation

An unset selector retains four slots. `LIBVA_V4L2_REQUEST_OUTPUT_BUFFERS` accepts
the exact strings `2`, `3` and `4`. Every other value selects four. The setting
is read once per decode context. The maximum-size table keeps request descriptors
initialized to -1, so teardown can handle partially initialized slots. Only the
successfully mapped slots enter rotation. Each slot retains its own mmap and media
request. The bitstream size, growth mechanism and waits for bitstream dequeue
and request reuse follow V3. CAPTURE, DPB, exported surface identities and producer
completion use the V3 code.

The kernel interface is VIDIOC_CREATE_BUFS with count=1 per usable slot. A zero
grant aborts context creation. A larger grant contributes its full count to
`returned`, while one slot per call is mapped and receives a media request.
Surplus kernel reservations survive until the video FD closes, as do any idle
buffers left by later bitstream growth. A mismatch between `returned` and
`usable` matters when interpreting physical memory. Each short-lived context
can be identified in the startup and occupancy records by codec and open video FD.

When the variable is present, stderr reports `requested`, `returned` and `usable`
once for each successfully allocated decoder ring, then a record at each new
peak of distinct queue indices. This produces at most four peak lines per
context and does not require the verbose per-buffer trace. A successful QBUF
marks the slot queued. DQBUF or failed request submission clears its bit.
The metric measures userspace-observed outstanding compressed slots.
Hardware execution overlap and late-dequeue latency require separate evidence.

## Baseline findings and test interpretation

In the tester's V3 single-codec runs, each context had four live 128-page
allocations (8 MiB with 16 KiB pages). Ordinary V3 logs did not expose OUTPUT
occupancy. H.264 presented 29.813 FPS, with zero steady drops. The single HEVC
1080p run encountered a 204-page allocation aligned to 256 pages with 1,471
pages still free. The trace recorded 10 failed 204-page finishes and 31 busy
retries. The HEVC run supplied no sustained playback figure. A two-slot
candidate with two 128-page kernel grants would reserve 4 MiB less per context.
Fragmentation and alignment make the success of any specific CMA request
dependent on placement.

Use a fresh private-library control with the selector explicitly set to `4`
if occupancy at four is needed. At `2`, check the loader maps, count summary,
queue peak and per-size live CMA allocations. Require the prior media
presentation, decoder, scanout, timing, throughput, drop, CPU and allocator
checks. A two-slot log only bounds demand on the two-slot run. Full use of
the four-slot control calls for a separate assessment of demand and stalls.
The source/build packet carries no tablet acceptance or promotion.

## Reproduction on Ruby

Use the project root `/mnt/p3/project/ipadlinux`. The artifact directory is
`webgpu/test-artifacts/gpt-6.2-astra-output_ring_candidate-wtruby`. It contains
the VA worktree `libva-v4l2-request`, `build`, timed logs and a read-only binary
under `vaapi-output-ring-ac247d381f5c357f6cf31b82c2234996bd1a20c0b2da061e4a0b8a956e970258`.
The latter directory contains `v4l2_request_drv_video.so` and `SHA256SUMS`.

The original V3 shared object still hashes
`d21e8f4670adcb366864f275481193f019933ee5b6f45235cb04a2ff5201f0ff`.
The candidate hashes
`ac247d381f5c357f6cf31b82c2234996bd1a20c0b2da061e4a0b8a956e970258`.
Both are ARM64 DSOs exporting `__vaDriverInit_1_24` and link against
`libc.so.6` and `ld-linux-aarch64.so.1`. The candidate ELF Build ID is
`91274c5b612f14192d99dca18a3ad909f38a9dc4`.

    out=webgpu/test-artifacts/gpt-6.2-astra-output_ring_candidate-wtruby
    meson setup "$out/rebuild" "$out/libva-v4l2-request" \
        --cross-file build/mesa/cross-aarch64.ini --buildtype=release -Db_lto=false
    ninja -C "$out/rebuild" -j 3
    mesa/agent/replay/gpt-6.2-astra-output_ring_candidate-wtruby/check-host.sh \
        "$out/libva-v4l2-request" "$out/rebuild"

The release build used the V3 cross file and sysroot, took 3.994 seconds,
and produced no compiler warnings in the build log. Sampled process-tree
peaks were 2.870 CPU cores and 229.016 MiB RSS. Peak single-child RSS was
127,828 KiB. The native test compiled and ran in 0.424 seconds with peak
child RSS 58,800 KiB. The existing one-second sampler recorded an endpoint
for this sub-second test. It exercised exact and malformed selector values,
zero and surplus kernel grants, index bounds, cleanup after a post-mmap
request-FD failure, repeated cleanup, wrapped queue depths 2/3/4, sparse
kernel indices, DQBUF before reuse and the optional high-water counter.
The first build harness call found GNU time absent before invoking Meson.
The first native test link exposed an unstubbed converter callback. The
working harness used Python child resource accounting and a converter stub
that aborts if unexpectedly invoked.

The packaged host replay also passed in 0.482 seconds with peak child RSS 58,784 KiB.
