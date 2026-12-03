# Bounded G9P compute capture and replay

Run the browser as tablet on Xorg :0 using the intended isolated ICD and a fresh
profile. Set these only in the diagnostic process environment:

```
G9P_CAPTURE=<new writable directory>
G9P_CAPTURE_REGS=1
G9P_PIPELOG=1
MESA_SHADER_CACHE_DISABLE=true
```

Keep stdout and stderr in bounded per-pass artifact files. Do not enable
G9P_DEBUG globally in Chromium: it can dump every shader. The r2 dispatch trace
is capped at the first 32 dispatches per driver process. Preserve exact process
.so mappings and the tested driver SHA. Keep G9P_SYNC unset for performance and
ordinary capture passes; a separately labelled synchronization diagnosis cannot
be used to claim frame rate. Do not set G9P_STUB, G9P_LOOP_CAP, or other options
that bypass shader semantics.

In `pvr_arch_g9p.c`, enabling G9P_CAPTURE clones NIR before compute compilation.
G9P_CAPTURE_REGS then captures successful compute shaders as well as failures.
The filename `CS-<hash>.g9pc` and PIPELOG pipeline hash use that same precompile
clone. Without G9P_CAPTURE, PIPELOG hashes the mutated compiled NIR instead and
prints `(compiled nir)`. Hashes from those two modes are not comparable solely by
hexadecimal text. Correlate pipeline pointer, shader resources and dispatch log.
A profile/cache reset removes cached application and pipeline artifacts as a
provenance ambiguity; record the settings and do not silently reuse old files.

Existing host replay binary:
`build/mesa/build-host/src/imagination/g9p/g9p_replay`.
Refresh from current compiler source under the assigned build owner with:

```
ninja -C build/mesa/build-host src/imagination/g9p/g9p_replay
```

Replay takes capture filenames as arguments. `G9P_REPLAY_NIR=1` dumps captured
precompile NIR; save that output to a file and inspect only relevant sections.
`G9P_DEBUG=1` enables detailed compiler output and should likewise be limited to
one captured shader at a time with output redirected. Replay compiles on the
host only: compile success does not prove GPU execution correctness. The capture
header rejects incompatible argument layouts, but NIR serialization still needs
a compatible Mesa build. The old host replay dated Nov25 may reject newer
features and must not be mistaken for the immutable r2 compiler.

As of the new cache-disabled r2 pass, CS-0cb1c0af.g9pc (three dispatched copies)
and CS-fe7b841d.g9pc (one dispatch) precede the first compute timeout. The captured
local64 CS-8b6efb54.g9pc compiled but was not dispatched in that pass. Inspect the
exact local1 shaders before attributing the first failure to local64 or bank0.
