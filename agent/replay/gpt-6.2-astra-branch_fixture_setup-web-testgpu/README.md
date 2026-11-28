# Concurrent Aquarium, H.264 and HEVC fixture

The installed fixture directory is `/home/tablet/Desktop/testgpu`. Its `SHA256SUMS` covers all 312 payload files. `fixtures.json` pins the Aquarium commit, paired media source, credit, license, stream parameters and clip hashes. Both clips in each pair carry the same 300 source frames, last 10 seconds and have no audio. The 360p pair reduces actual decoder surface sizes. The 1080p pair is the intended full-resolution comparison.

## Replaying a run

From the tablet's existing Xorg session, serve the read-only fixture as user `tablet`.

```sh
cd /home/tablet/Desktop/testgpu
sha256sum --quiet -c SHA256SUMS
python3 -m http.server 8765 --bind 127.0.0.1
```

Open `http://127.0.0.1:8765/?pair=360&fish=1000&size=512` in the dedicated test Chromium profile as `tablet` on display `:0`. A single visible tab contains two muted looping videos and the unmodified original Aquarium in a same-origin iframe. For the full-HD pair select `pair=1080`. Set `size=1024` for the 1024-square drawing buffer. A fresh tester controls the measurement, workload bounds, kernel-triggered abort and cleanup. The current 360p gate requires at least 80 MiB of free CMA before launch and stops on a new DMA allocation failure, GPU fault/reset, or free CMA below 16 MiB. Dual 1080p requires separate headroom evaluation.

Read `window.testgpu.snapshot()` with the DevTools protocol. The snapshot includes the effective fish count and buffer, driver renderer, upstream FPS, scene/model counts, video size, current time and decoded/dropped frames. Inspect Chromium Media diagnostics and VXD/IRQ or kernel traces separately when attributing hardware decode to either codec. Asset counters or page timing alone cannot establish GPU/decoder correctness.

```sh
python3 /home/tablet/Desktop/testgpu/monitor.py --seconds 40 --out /path/to/new-samples.jsonl --pgid "$test_browser_pgid"
```

Use a fresh file for each run. Running the sampler as root allows it to read GPU debugfs. Chromium runs as the desktop user. The monitor produces an initial counter reading, then one sample per second using monotonic deadlines. CPU busy percent is system-wide. Browser CPU cores are measured from per-process ticks. A dedicated cgroup passed via `--cgroup /sys/fs/cgroup/...` provides a stronger total that includes exited children. The process-group option records only that group; when neither selector is given, the fallback scans common Chromium process names. GPU retired jobs, fault count and frequency are separate fields. Unsupported GPU utilization and VXD counters are JSON null. The VXD IRQ counter is aggregate across codecs. Memory, swap and CMA fields use KiB.

## Rebuilding the payload

Create an empty destination. Copy `index.html`, `monitor.py` and `fixtures.json` into it. From the repository and commit recorded in `fixtures.json`, copy the four top-level directories verbatim and rename upstream `LICENSE.md` to `AQUARIUM-LICENSE.md`. Under `media/` preserve the source directory's Renesas README as `SOURCE.md`. Fetch `media.source_url` from the manifest into `source.mp4` outside the served directory and verify its SHA-256.

Run these commands in the new destination, replacing the source input with its actual path.

```sh
ffmpeg -nostdin -threads 3 -i ../source.mp4 -map 0:v:0 -frames:v 300 -an -c:v copy -movflags +faststart media/h264.mp4
ffmpeg -nostdin -threads 3 -i media/h264.mp4 -map 0:v:0 -an -pix_fmt yuv420p -c:v libx265 -preset fast -crf 21 -tag:v hvc1 -x265-params 'pools=3:frame-threads=2:log-level=error' -movflags +faststart media/hevc.mp4
ffmpeg -nostdin -threads 3 -i media/h264.mp4 -map 0:v:0 -an -vf scale=640:360 -c:v libx264 -threads 3 -profile:v high -pix_fmt yuv420p -crf 20 -preset fast -movflags +faststart media/h264-360.mp4
ffmpeg -nostdin -threads 3 -i media/h264.mp4 -map 0:v:0 -an -vf scale=640:360 -c:v libx265 -pix_fmt yuv420p -preset fast -crf 21 -tag:v hvc1 -x265-params 'pools=3:frame-threads=2:log-level=error' -movflags +faststart media/hevc-360.mp4
```

Compare frame count, pixel format, duration and presentation cadence against the manifest after rebuilding. Encoder versions and platform SIMD paths can affect binary hashes. The verified original fixture, including exact hashes and builds, remains in the task artifact directory.
