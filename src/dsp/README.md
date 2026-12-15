# Original DSP kernels on Linux

The headless library compiles the original FxSound 1.2.8.0 Aural Enhancer and Stereo Widener from a pinned Git revision. The build exports the required files to its build directory and applies a compatibility patch there. Changes in the source checkout's working tree have no effect. The patch keeps Windows' 32-bit parameter words on Linux and makes the shared headers usable without the Windows SDK. The effect formulas and default coefficients come from upstream.

## Build and test

Use a Linux host with CMake 3.22 or later, Git and a C compiler. From the repository root, point CMake at a Git checkout of the original FxSound app. That checkout must contain the pinned commit listed in [upstream-revision.txt](upstream-revision.txt).

```sh
cmake -S src/dsp -B build/dsp -DCMAKE_BUILD_TYPE=Release \
  -DFXSOUND_SOURCE=/absolute/path/to/fxsound-app
cmake --build build/dsp --parallel
ctest --test-dir build/dsp --output-on-failure
```

The tests check parameter offsets, float in-place processing, Aural block splitting and channel isolation, and Widener gain and bypass at 44.1 and 48 kHz. The kernels run in isolation. Complete Windows/Linux PCM parity requires the rest of the `DfxDsp` pipeline, including effect mapping and the original chain order, EQ, presets, reverb, bass and maximizer.
