# Establish the Windows DSP baseline for the Linux port

## Goal

Build the FxSound 1.2.8.0 DSP in isolation so the Linux engine can be compared against the original audio behavior.

## Acceptance criteria

- [ ] Build the headless renderer on Windows with Visual Studio 2022 and the Windows SDK using pinned upstream source.
- [ ] Generate and replay identical 44.1 and 48 kHz stereo float inputs, including bypass, individual effects, combined effects, and representative presets.
- [ ] Check that repeated Windows runs produce the same results and record the toolchain, fixture hashes, sample format and block sizes.
- [ ] Record the Windows output measurements used to set parity tolerances for the native Linux implementation.

## Verification

Run the Windows DSP reference workflow or follow the [local renderer instructions](../tools/reference/README.md). Inspect the peak and RMS errors for every replay. Keep device switching, volume, and latency validation in the routing milestone.
