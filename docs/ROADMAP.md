# FxSound Linux roadmap

Updated 15 December 2026. Dates are target dates in Pakistan time. This is a planning estimate for one regular contributor, assuming independent review is available and the Windows reference and Linux test machines remain accessible. Each phase ends when its acceptance checks pass. If a required check slips, move the dependent dates before promising a release.

**The release target is 16 April 2027.** The first release covers 44.1 and 48 kHz stereo on PipeWire, the five original effects, EQ, compatible Windows presets and an output picker. Linux Mint 22.3 is the first target. A WirePlumber 0.5 desktop is part of release QA. Mono headset profiles, multichannel audio, ARM64 packages and broader desktop support follow after the stereo release.

## Timeline and to-do list

| Target | Milestone | What must be true by the target |
| --- | --- | --- |
| 22 Dec 2026 | [Foundation](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/1) | Review and merge the validated Windows baseline, dry PipeWire route and first native DSP kernels. The main ruleset is active and a reviewer is available. |
| 29 Jan 2027 | [Headless DSP parity](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/2) | The complete stereo chain and representative presets run offline at both rates and pass the agreed Windows PCM comparisons. |
| 19 Feb 2027 | [PipeWire alpha](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/3) | Desktop playback runs through the original DSP. Power Off, device changes and backend failure restore normal playback on Mint. |
| 12 Mar 2027 | [Desktop beta](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/4) | Users can adjust the five effects and EQ, pick an output, manage compatible presets and reopen the UI without interrupting playback. |
| 2 Apr 2027 | [Release candidate](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/5) | Both target WirePlumber versions, wired and Bluetooth stereo behavior, latency and recovery pass QA. The native package passes install, upgrade and uninstall tests. |
| 16 Apr 2027 | [v0.1.0 stereo release](https://github.com/AdmiralHyperSpace001/fxsound-linux/milestone/6) | Publish the reviewed packages, corresponding source, notices and release notes after the release-candidate gates pass. |

### Foundation · review and merge

- [x] Reproduce all 36 Windows reference cases and publish the 30 synthetic fixtures. [Issue #1](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/1) · [PR #4](https://github.com/AdmiralHyperSpace001/fxsound-linux/pull/4)
- [x] Prove stereo passthrough and cleanup on an isolated PipeWire graph. [Issue #2](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/2) · [PR #5](https://github.com/AdmiralHyperSpace001/fxsound-linux/pull/5)
- [x] Build and test the original Aural and Wide kernels on GCC and Clang. [Issue #3](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/3) · [PR #6](https://github.com/AdmiralHyperSpace001/fxsound-linux/pull/6)
- [x] Activate the [Protect main ruleset](https://github.com/AdmiralHyperSpace001/fxsound-linux/rules/29545704).
- [ ] Arrange an independent reviewer with repository write access. Review the drafts, update branches against `main` as needed, and merge only after review and CI. [Project setup issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/7)

### Headless DSP parity · start after the reference is reviewed

- [ ] Port Ambience, Bass and Dynamic Boost, then assemble the original stereo playback chain. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/8)
- [ ] Connect `DfxDsp` controls, EQ and factory presets to the Linux renderer. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/9)
- [ ] Compare Linux and Windows PCM using matching sample rates, block sizes and settings. Record tolerances before moving the DSP into live playback. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/10)

### PipeWire alpha

- [ ] Connect the verified float DSP to the live graph and exercise parameter changes with a small control client. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/11)
- [ ] Verify Power Off, output changes, backend failure and audio server restarts without leaving silent playback or a stale default. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/12)

### Desktop beta

- [ ] Build the desktop output picker, five effects, EQ and spectrum view. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/13)
- [ ] Add compatible preset import and export, persistence, and per-device settings. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/14)

### Release candidate and public release

- [ ] Verify the supported device and desktop matrix, including a 60-minute wired run. On the reference wired system, target zero backend-attributed xruns and no more than two quanta of added latency. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/15)
- [ ] Build the native package and verify clean install, upgrade, uninstall and audio recovery. Run the release workflow against the candidate artifacts. [Issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/16)
- [ ] Complete review of licensing and shipped assets, then publish the approved release artifacts and corresponding source. [Release issue](https://github.com/AdmiralHyperSpace001/fxsound-linux/issues/17)

Track dates and issue status in GitHub milestones. Reassess the plan at the end of each milestone, starting with reviewer availability on 22 December. The highest schedule risk is putting the full original DSP and preset chain on Linux. Desktop beta and release dates depend on that comparison passing.
