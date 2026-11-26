# iPad 6 Chromium GPU repair — continuation

Task began 2026-11-26 08:17 UTC (16:17 China time); user deadline is 11:17 UTC.
Source owner: GPT-6 Astra Pro / gpu_source. Testing: fresh GPT-6.2 Sol high agents.

## Checkout and baseline

Mesa repository is `/home/a/project/ipadlinux/mesa` on ruby (canonical host path
`/mnt/p3/project/ipadlinux/mesa`), remote OrchardLinux/mesa. Task branch
`gpt-6-astra-pro-chromewebgpufix` starts at `b303f55`. Tracked tree was clean;
two pre-existing untracked `.bak-20261125-pre-omnibox` files are preserved.
There was no previous `agent/continue.md` to archive.

Device: `root@192.168.1.7`, user `tablet`, Xorg display `:0`, authority
`/run/user/1000/Xauthority`, runtime directory `/run/user/1000`.
Kernel `7.3.0-rc1-orchard-apple-16k`, Omarchy/Arch aarch64, Chromium 158.

Production driver SHA256:
`e8e786d1e62cd14dbc864c2c63aa81de3ba19a8e9ff311a2dc9c88b1d7b53d63`.
Prior test driver `/opt/aurora-vk-test/icd.json` SHA256:
`89906c98704d7bb2dc6c7f6473e222ec9f380d65d095b7c93864244ace1460d7`.
Production misses `get_ssbo_size` and rejects game vertex/fragment shaders;
prior test source already contains support but the game still faults the GPU.

## Current candidate r1 (not yet validated for the game)

Three files change fragment PDS upload packing: `g9p_compile.h`,
`g9p_compile.c`, `pvr_arch_g9p_gfx.c`. Use the existing texture descriptor-table
path for every textured fragment shader; cap fragment uniform runs so all
DOUT operands stay inside the 128-dword PDS constant bank (42 DMAs maximum).
Return an explicit error if this limit is exceeded. No shader semantics are
stubbed and no GPU-written buffer payload is copied/read by the CPU.

Fresh build agent produced r1 in 30.917 seconds, 9 Ninja steps, <=664 MiB
build process tree RSS. Isolated ICD:
`/opt/gpt-6-astra-pro-chromewebgpufix/r1/icd.json`.
SHA256 `49fde69dc64fb1372323863dde9b163be0f2a5bfd39e709e5ca561804af16495`.
Build ID `0d10917812c30339b20c259f409b20f7dcd11969`.
Artifacts: `../webgpu/test-artifacts/gpt-6-astra-pro-build_stage-ninja-20261126/`.

The old commit message says fsmany 12 UBO +8 SSBO +6 texture hangs, but the
fresh existing-candidate test PASSED all 4096 readbacks. Therefore that old
reproducer claim is stale, and r1 is not yet proven to fix the game. Do not
present the PDS diagnosis as the confirmed root cause until game evidence.

## Separate display facts

The panel was asleep before this task (backlight 0, CRTC inactive). `xset s reset`
wakes it and native root/KMS captures become nonblack. This was not a GPU fix.
Xorg has modeset ShadowFB, no glamor, plus the custom `auroradri3` module.
Aurora WM configuration has `compositor_enabled=0`, `sleep_after_secs=300`.
Native Vulkan XCB vkcube, even awake, stalls after exactly three geometry and
three fragment jobs without GPU fault; separate WSI/Present issue under audit.
Keep Chromium `--disable-vulkan-surface` for the game until WSI is validated.

## Next work

1. Fresh tester runs r1 game on awake display, captures real game frames,
   errors and per-second CPU/RAM/GPU jobs/frequency. Verify shader/renderer
   output rather than rAF callbacks alone.
2. If the game still faults, short diagnostic pass with `G9P_PIPELOG=1`
   and `G9P_SYNC=1` identifies the failing pipeline. Never time FPS with SYNC.
3. Inspect remaining fragment pointer encoding for common-store indices >=256
   only if a focused reproducer fails. G9P indirect compute currently ignores
   indirect group counts; instrument actual game API use before prioritizing.
4. Leave production and existing candidate binaries untouched until validated.
   Do not reboot: this iPad may need external boot support.
