# Windows DSP reference

This renderer establishes the expected audio behavior for the Linux port. It runs the pinned FxSound 1.2.8.0 `DfxDsp` code using interleaved stereo float32 PCM, with no Windows audio driver or GUI in the path. The `preset` mode follows the Windows controller's post-load application of effect values and EQ. The resulting fixtures measure the DSP boundary. Device routing and latency are separate tests.

## Build and render

Use a fresh, disposable Windows user or runner so legacy DSP registry settings start clean. The build requires Visual Studio 2022 C++ tools with v143, the Windows SDK, Git, and Python 3. Use a separate build checkout for upstream since MSBuild emits intermediate files there. The workflow builds Release x64.

In a Developer PowerShell from the Linux port repository root:

```powershell
$upstream = Join-Path $env:TEMP "fxsound-reference-upstream"
git clone https://github.com/fxsound2/fxsound-app.git $upstream
git -C $upstream checkout --detach (Get-Content tools/reference/upstream-revision.txt -Raw).Trim()
msbuild tools/reference/reference.vcxproj /m /p:Configuration=Release /p:Platform=x64 "/p:FxSoundSource=$upstream"

$renderer = "tools/reference/build/fxsound-reference.exe"
$fixtures = Join-Path $env:TEMP "fxsound-fixtures"
$replay = Join-Path $env:TEMP "fxsound-replay"
python tools/reference/fixtures.py generate $renderer $upstream $fixtures --build "Windows x64 Release v143, record MSVC and SDK versions here"
python tools/reference/fixtures.py replay $renderer $fixtures $replay
```

Use new paths for the fixture and replay directories. The manifest records the source revision, renderer hash, test configuration and per-file checksums. The corpus covers silence, stereo impulses, a seeded composite signal, all five effects, bypass, combined settings and three original factory presets, at both 44.1 and 48 kHz. It includes varied block sizes and short final blocks. Replay reuses the original input bytes and reports peak and RMS error. The default peak limit requires exact numerical repeatability for the same executable. Use a measured tolerance for comparisons across toolchains.

The [Windows reference workflow](../../.github/workflows/windows-reference.yml) builds the upstream reference and checks repeatability on a fresh hosted runner. The runner checks the full corpus and publishes a separate synthetic-only fixture artifact. Download that artifact from the successful run to replay it against a future Linux renderer. The artifact omits factory preset files and their rendered cases. Keep locally generated fixtures outside the Git checkout. Verify the reference output on Windows before using the manifest to judge Linux parity.
