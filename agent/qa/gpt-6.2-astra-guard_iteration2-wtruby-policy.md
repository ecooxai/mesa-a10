# Guard iteration 2, 28 November 2026

The original guard and Chromium helper remain in the Ruby artifact directory `baseline360-harness/` alongside the original preflight refusal. Their SHA-256 sums are `58ab8ca51cfd3d2e7d20323f322fd989c1bee0c60ebedeb307c3783752d500b0` and `8e3804915abb84571baa3a455bad046db6041d571ff9b145377f1f6fba07f548`. The original fixture payload remains in `package/`. The tablet keeps the former guard scripts and manifest under `Desktop/testgpu/guard-v1-evidence/`.

The live policy uses a kernel cursor and checks allocator failures, GPU faults and system memory pressure. It records per-pool page counters and maxchunk where exported. Byte conversion uses the runtime page size, recorded once in run.json. Chromium process CPU is in cores and summed process RSS is in KiB, including shared pages more than once. The isolated cgroup CPU includes the capture helper. Raw host CPU counters accompany the consistency check. GPU clock and job retirement are activity observations. The GPU busy percentage stays null.

The process-private replay derives from `agent/replay/gpt-6.2-astra-ipad_authorized_executor-web-launch.sh` and its SHA-verified R62 profile. Source, installed support files and tablet fixture scripts were hash checked. Python parse and JavaScript syntax checks passed, as did three policy tests on Ruby and on the tablet. Tests covered historical/new kernel lines, stable/increasing GPU faults, CMA and sustained pressure. No browser or GPU workload was launched during this revision.

Ruby host idle sample intervals were [0.9996, 1.0, 1.0] seconds. Elapsed timings were 3298 ms static checks, policy and idle monitor and 712 ms two-way source hash verification, tablet install and policy tests. No build was required.

## Version 2 file hashes

```text
83c355dd7290ed454ca635e0062cd39bb35f198d0479d3d7f41ba66a77e5323e  chrome_capture.py
a35432727b0b0f222dc301ca94c7ee746dcfe49ad2a42f82565908f0bd2113b8  guard.py
15bc77a55fcf595e042ee38e11328d79b44011a44d34af37fc146288791eefd8  index.html
9d7c5a702f37d11a6e9424c9535584d1738633dd43f3d800ab7c30d4a46047ed  monitor.py
3c0390bc71f8a5eff551174230f3d159578bb10b793ef2e623edbc95dfb7fb51  policy.py
abb16d79ff89c7d36692993d4f4b7658ac6b56c1795958854582c40612bef229  private_config.py
9b53abae97f8af8910ce812118e57e4709d7830e611ed539f277049c53fa3040  test_policy.py
6bf15b2abc749bead3cd90bfa005b26597d4c07e34d98672b6be1a552e898523  r62-profile.env
```
