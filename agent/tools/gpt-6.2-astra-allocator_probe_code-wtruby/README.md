# Apple VXD single-image prepare probe

The question is whether one normal-user shmem PMD can back a negotiated 1080p HEVC NV12 CAPTURE image accepted by Apple VXD. The final operation is `VIDIOC_PREPARE_BUF`. No coded OUTPUT buffers are allocated. The default invocation and `--help` print usage before opening any device.

## Independent tablet run

The coding agent built the binary on Ruby. No device run forms part of this source handoff. The tester owns staging, exclusive access, the established resource guard, independent SSH heartbeat and fresh journal capture. Use one attempt on the Apple A10 iPad, with `tablet` UID 1000. Record the actual running kernel identity and time. Verify no concurrent decoder owns the device, capture a pre-test baseline, and obtain at least one idle sample after cleanup. The target guard should include 1 Hz CPU, RAM, CMA and GPU job/frequency counters. The monitor and heartbeat must survive termination of the tested process.

The hash-addressed location below is relative to Ruby's `/mnt/p3/project/ipadlinux`. Stage this binary at a fresh matching path on the tablet and verify its checksum there. The exact device shell command below assumes it was staged in `/var/tmp/vxd-prepare-0278b797/`.

```sh
set -eu
probe=/var/tmp/vxd-prepare-0278b797/vxd-prepare
printf '%s  %s\n' 0278b7975f2e6f64acab266918e76158184ab213f01f7db721b0105aeec650d4 "$probe" | sha256sum -c -
runuser -u tablet -- timeout --signal=TERM --kill-after=5s 50s "$probe" --prepare-once
```

The process arms a 40 s alarm before it opens either device. TERM, HUP, INT and ALRM mark cancellation, interrupt applicable syscalls, and lead to teardown. SIGBUS terminates immediately with a diagnostic and process-lifetime cleanup. A kernel wait in uninterruptible sleep can outlast a userspace deadline. The independent heartbeat and guard determine whether cleanup and responsiveness were observed. Keep the full stdout, stderr, exit status, kernel journal and timings. A hung or incomplete run is inconclusive. The helper makes no retries.

## What the helper checks

1. Verify real and effective UID, 16 KiB base pages and a 32 MiB kernel PMD size from sysfs. A missing or different PMD size ends the probe. On the fixed node `/dev/video0`, require QUERYCAP driver `apple-vxd`, multiplanar mem2mem and streaming capability. Set stateless HEVC slice OUTPUT 1920×1080, then NV12 CAPTURE, and record each returned format.
2. Create one ordinary 32 MiB sealable memfd. Reserve 64 MiB of virtual address space. Replace only the fully aligned 32 MiB subrange of that live reservation with the shared offset-zero file mapping. Write one byte per 16 KiB page, call `MADV_COLLAPSE` once, then read each byte. During replacement, old and new backing can briefly require roughly 64 MiB of physical memory plus kernel overhead. There are no system setting changes.
3. Require `ShmemPmdMapped: 32768 kB` for the exact VMA address range, access flags, file offset, inode and memfd name. Other mappings cannot supply the evidence. A syscall success with an unverified mapping ends the probe before export. This strict check may reject a huge backing folio mapped only through PTEs. It intentionally restricts the result to a directly observed shmem PMD.
4. Add shrink and grow seals, then export one page-rounded range at offset zero using UDMABUF_CREATE. The V4L2 one-plane length is the actual negotiated NV12 `sizeimage`; strides and padding come from the driver. At stride 2048 and height 1088 the expected size is 3,342,336 bytes, exactly 204 pages. The probe rejects unsupported plane layouts. It requests one CAPTURE DMABUF slot, logs the returned count, and prepares only index zero. It never references the same range from another VXD slot.
5. Release CAPTURE slots using REQBUFS count zero, close VXD before the image and exporter, unmap the entire original address reservation, and close the memfd. Check `release_slots_rc=0`, `returned_slots=0`, `result=prepare_accepted`, exit zero, and post-run telemetry. Failure before slot allocation has no release ioctl. An observed `prepare=accepted` followed by failure remains a cleanup or interruption result.

## Kernel reference and interpretation

The inspected Ruby tree is `linux/` at commit `190adf42e6b2d4ae556fdf0722bb6ada336130e5`. Its inspected driver, vb2, mem2mem, udmabuf, procfs and khugepaged paths matched this commit. Other paths in the worktree are dirty. The running iPad kernel's byte identity has yet to be established. The separately reported public revision `6fd170ae963e51229481f1a20dd15eba43b13850` was absent from this tree's object database.

- `drivers/media/platform/apple/vxd/apple-vxd-v4l2.c` wires PREPARE to `v4l2_m2m_ioctl_prepare_buf` and the CAPTURE queue to `vb2_dma_contig_memops`. Blob `f862baa094936a638abfc8a982bb36870aa01790`.
- `drivers/media/v4l2-core/v4l2-mem2mem.c` calls `vb2_prepare_buf`. The v4l2 wrapper delegates to `vb2_core_prepare_buf`. In `drivers/media/common/videobuf2/videobuf2-core.c`, `__prepare_dmabuf` attaches and maps the newly acquired image, then calls the driver's `buf_init` and `buf_prepare`. Blob `b0a6084f175733ddd0d8d399538f949266c8966d`.
- `drivers/media/common/videobuf2/videobuf2-dma-contig.c`, function `vb2_dc_map_dmabuf`, computes the contiguous DMA-address prefix and returns EFAULT if it is shorter than the requested plane. EFAULT can have other causes. Match a fresh kernel message to identify that specific rejection. The helper reads no physical addresses.
- `apple_vxd_buf_init` creates the plane's GART mapping, then allocates the codec's per-CAPTURE side buffer. At 1920×1088, the local HEVC auxiliary layout returns 129,856 bytes. Its normal coherent allocation rounds up to 131,072 bytes; GART bookkeeping can also consume memory. PREPARE can therefore fail after image DMA import succeeds. A fresh side-buffer allocation error distinguishes that case. ENOMEM alone does not localize it. The codec's larger streaming allocations and decode commands are outside this probe.
- `drivers/dma-buf/udmabuf.c` requires F_SEAL_SHRINK, rejects write seals, pins the selected folios and maps their pages for the attachment. The helper's CPU touches happen before export. It reads no pixels after export. Future CPU access to shared decoded pixels needs DMA_BUF_IOCTL_SYNC START/END where appropriate, producer completion and device synchronization. A VA surface's destruction alone cannot establish that external fd holders have released an image range.

Success establishes one accepted, single-image VXD PREPARE under observed conditions. Codec execution, decoded pixels, sustained surface-pool capacity, coherency, recycling, GPU import and Chromium operation each require separate evidence. Chromium's upstream baseline seccomp madvise allowlist returns EPERM for MADV_COLLAPSE. The running build's process-specific policy was not traced here. [Upstream Chromium source](https://chromium.googlesource.com/chromium/src.git/+/refs/heads/main/sandbox/linux/seccomp-bpf-helpers/baseline_policy.cc)

The failure stage localizes ACL errors, unsupported ioctls, substituted formats, failed collapse, missing full-PMD evidence, export rejection, and PREPARE rejection. An ENOTTY identifies an unsupported ioctl. EINVAL is stage-dependent. ENOMEM, EAGAIN, EBUSY and ENOSPC are retained as separate errno values. A failed collapse alone says nothing about the VXD importer.

## Build and host checks

Ruby project-relative release: `webgpu/test-artifacts/gpt-6.2-astra-allocator_probe_code-wtruby/sha256/0278b7975f2e6f64acab266918e76158184ab213f01f7db721b0105aeec650d4/vxd-prepare`. Static, stripped AArch64 ELF, 690,304 bytes, 64 KiB ELF segment alignment, build ID `35eac7ffd169df7d4824cf992c104d8d7115b808`. Source SHA-256 `29fa71f00ddc97abe329c8cc7ca61b03b959d5b9e39e3d14382a796d1d841ea1`.

Run from the Ruby project root with a fresh output directory. The release build used Clang and LLD 22.1.6.

```sh
sysroot=$(realpath build/mesa/sysroot)
dest=$(mktemp -d)
clang --target=aarch64-unknown-linux-gnu --sysroot="$sysroot" \
  --gcc-toolchain="$sysroot/usr" -fuse-ld=lld -std=c11 -O2 -Wall -Wextra -Werror \
  -static -Wl,--build-id=sha1 -s \
  mesa/agent/tools/gpt-6.2-astra-allocator_probe_code-wtruby/vxd-prepare.c \
  -o "$dest/vxd-prepare"
sha256sum "$dest/vxd-prepare"
```

Per-task stdout and CPU/RAM/GPU samples are in `webgpu/test-artifacts/gpt-6.2-astra-allocator_probe_code-wtruby/build-UkcdizC3/`. Samples were scheduled at one-second intervals with endpoints for tasks shorter than one second. Static analysis sampled at 0.001, 1.001, 2.001 and 2.266 s. The monitor recorded cumulative host CPU ticks, available RAM and Intel GPU frequency.

| Final verification | Seconds | Peak child RSS, KiB |
|---|---:|---:|
| Static ARM64 cross-build | 0.2153 | 105816 |
| Native CLI build | 0.2674 | 47568 |
| Help, default and invalid-option behavior | 0.0093 | 15872 |
| Parser fixture build | 0.3160 | 48072 |
| Eight smaps fixture cases and 2048 virtual alignment offsets | 0.0024 | 15892 |
| Clang static analysis | 2.2655 | 104900 |

The cross-build averaged 33.9% host CPU, with at least 22.39 GiB available RAM and the GPU at 300 MHz in both endpoint samples. There were zero compiler or static-analysis diagnostics. The host tests used text fixtures and CLI-only invocations. The earlier development build and CLI checks took 0.2159, 0.2160 and 0.0092 seconds respectively; their logs remain in sibling `build-pFUR37nl/`.
