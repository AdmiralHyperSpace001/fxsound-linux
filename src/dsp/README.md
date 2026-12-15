# Original DSP kernels on Linux

The headless library compiles the original FxSound 1.2.8.0 Play32 stereo playback chain, including the Aural Enhancer, Ambience reverb, Stereo Widener, Bass Boost and Maximizer from a pinned Git revision. The build exports the required files to its build directory and applies compatibility patches there. Changes in the source checkout's working tree have no effect. The patches preserve the 32-bit parameter words and dither arithmetic used by the Windows build. Circular delay reads and writes wrap their offsets before forming pointers on Linux. The effect formulas and default coefficients come from upstream.

## Build and test

Use a Linux host with CMake 3.22 or later, Git and a C compiler. From the repository root, point CMake at a Git checkout of the original FxSound app. That checkout must contain the pinned commit listed in [upstream-revision.txt](upstream-revision.txt).

```sh
cmake -S src/dsp -B build/dsp -DCMAKE_BUILD_TYPE=Release \
  -DFXSOUND_SOURCE=/absolute/path/to/fxsound-app
cmake --build build/dsp --parallel
ctest --test-dir build/dsp --output-on-failure
```

The smoke tests exercise the original playback chain at 44.1 and 48 kHz. They check shared parameter offsets, block-split equivalence, stereo isolation, ambience tails, bass gain, maximizer peak behavior, delay tap placement, dither arithmetic, and dry bypass. The Windows CI job builds the pinned, unpatched kernels and uses the same smoke tests. The kernel tests use controlled inputs and settings. The Windows-to-Linux PCM comparison for the full `DfxDsp` wrapper, control mappings, EQ, and preset loading remains separate.

[MSVC C integer constant types](https://learn.microsoft.com/en-us/cpp/c-language/integer-types?view=msvc-170)
