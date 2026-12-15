# Native PipeWire dry route

This milestone provides a selectable stereo endpoint and an explicitly targeted PipeWire playback stream. It passes audio through unprocessed and leaves the configured system default alone. Use the test sink to verify routing while the FxSound DSP port is under development.

## Build on Mint 22 or Ubuntu 24.04

Install `cmake`, `g++`, `pkg-config`, `libpipewire-0.3-dev`, `pipewire`, and `wireplumber` from your distribution. Then build from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

In `wpctl status`, find the desired physical sink's ID. Run `wpctl inspect ID` and copy its `node.name`.

```sh
./build/fxsound-linux-route 'alsa_output.example.analog-stereo'
```

Select **FxSound Linux Dry Route** for a test application's playback, using your system audio controls or `pavucontrol`. Audio should go to the specified physical output. Closing the process removes the virtual sink. If the selected target node disappears, the process exits and removes the dry sink. Select the system output again in applications you explicitly pinned before continuing normal playback.

## Verify without hardware

With `dbus-run-session` available, run the automated test against the built executable. It starts PipeWire and WirePlumber 0.4 in a temporary runtime directory with hardware monitoring disabled. On a private graph, the test verifies the configured default is preserved, checks left and right signals at a test destination, and checks invalid targets, duplicate startup, and cleanup after the target disappears.

```sh
dbus-run-session -- python3 tests/pipewire_smoke.py build/fxsound-linux-route
```

This smoke test uses WirePlumber 0.4 configuration. The 0.5 policy matrix, default ownership and recovery on live desktops, DSP processing, and the desktop controls are follow-up milestones.

[PipeWire loopback module](https://docs.pipewire.org/page_module_loopback.html)
