# Build Progress Output (2.4.0)

`vox build` now prints staged progress by default, so it no longer stays silent for long builds. Each line starts with `[vox build]` and shows elapsed seconds since the build started.

Example output:

```text
[vox build] [1/6] Reading source: main.v (0.00s)
[vox build] [2/6] Parsing source (0.00s)
[vox build] [3/6] Type checking (2.03s)
[vox build] [4/6] Generating C++ (2.10s)
[vox build] [5/6] Compiling C++ (2.16s)
[vox build]   Checking build cache (2.16s)
[vox build]   Writing generated C++ source (2.16s)
[vox build]   Preparing runtime and dependencies (2.16s)
[vox build]   Preparing module cache (2.18s)
[vox build]   Building precompiled header (2.20s)
[vox build]   Embedding Windows resources (12.48s)
[vox build]   Compiling and linking with g++ (12.57s)
[vox build]   Copying runtime DLLs (19.09s)
[vox build]   Updating build cache (19.87s)
[vox build] [6/6] Finalizing output (19.88s)
Build succeeded: main.exe
```

Main stages:

1. Reading the source (`[1/6]`)
2. Parsing source (`[2/6]`)
3. Type checking (`[3/6]`)
4. Generating C++ (`[4/6]`)
5. Compiling C++ and linking (`[5/6]`); sub-steps also report PCH, Windows resources, g++ compile/link, DLL copying and cache updating
6. Finalizing output (`[6/6]`)

`vox run` does not enable these default progress messages; `-v` still shows detailed logs. `vox build main.exe --folder ...` also reports progress while collecting and writing bundled resources.
