# Contributing

Help is welcome with C/C++ DSP, PipeWire routing, testing, packaging, documentation and translations. Start with an existing issue or open one using the matching [bug](.github/ISSUE_TEMPLATE/bug_report.md), [feature](.github/ISSUE_TEMPLATE/feature_request.md), or [engineering task](.github/ISSUE_TEMPLATE/task.md) template. Read the [code of conduct](CODE_OF_CONDUCT.md).

## Pick an issue

Search open and closed issues for related work. Comment with your proposed approach so maintainers can coordinate overlapping changes. A ready issue should describe the goal, pass/fail acceptance criteria, and the relevant dependencies and test cases. For bugs, include reproducible steps, expected and actual behavior, and the desktop, distro, FxSound, PipeWire and WirePlumber versions. Include the output type, rate, quantum and relevant redacted logs if they affect reproduction.

## Set up your checkout

Fork the project on GitHub, clone your fork and add the project repository as `upstream`. Contributors with write access can branch in the project repository. From your clone, use the issue number in the branch name.

```bash
git fetch upstream
git switch -c fix/23-restore-output upstream/main
```

The first build target is Linux Mint 22.3 on x86-64 with PipeWire 1.0.5 and WirePlumber 0.4.17. The planned native toolchain is CMake, a C/C++ compiler, pkg-config and PipeWire development headers. The build is pending the initial CMake targets. When they land, the README will list the tested dependencies, build presets and test commands.

## Write the change

- Use descriptive names and small, cohesive functions. Give each module a clear responsibility. Organize by domain such as DSP, presets, routing and desktop controls, with narrow interfaces between them.
- Reuse established logic. Extract shared code where the responsibilities and behavior match. Keep solutions simple, inject external dependencies at boundaries where it improves tests, and add abstractions when the work needs them.
- Use the project's formatter and linter once their configuration lands. Keep formatting churn out of functional commits. Explain constraints and tradeoffs in comments. Handle errors explicitly and return an actionable status or a tested fallback.
- Preserve the original float DSP behavior and Windows preset compatibility. Keep blocking calls, locks, heap allocation, persistence and logging out of the realtime audio callback. Run format and audio comparisons for changes that can change the sound.
- Validate preset data and local control messages at the boundary. Keep credentials, personal paths, raw audio and device identifiers out of reports and logs. Use versioned, atomic settings migrations and preserve user presets during upgrades.

## Verify and submit

1. Add coverage at the lowest level that demonstrates the behavior. Use fast, independent unit tests for control and preset logic. Use integration tests for DSP reference renders and isolated PipeWire routing, then end-to-end tests for critical desktop and install flows. Structure each test around setup, action and expected result. Cover failure and recovery alongside the normal path.
2. Run the relevant checks locally. For audio changes, report test signals, toolchain, sample rates, outputs and comparison results. For routing changes, exercise Power Off and recovery after device removal. Include before/after screenshots for visible UI changes.
3. Make small, coherent commits that can be reviewed and reverted independently. Use Conventional Commit subjects and include the issue reference in a footer. Push commits to your branch as changes become independently useful.

   ```bash
   git add <changed-files>
   git commit -m "fix(routing): restore the previous default output" -m "Refs: #23"
   git push -u origin fix/23-restore-output
   ```

4. Open a pull request against `main`. Use `Fixes #23` if merging completes the issue, or `Refs #23` if the PR covers part of it. Explain the behavior change, test evidence, and any upgrade or recovery impact. Use a draft PR when you want early feedback.
5. Address feedback with focused commits. A maintainer merges once required checks pass, review is approved, conversations are resolved, and the issue's criteria are met. Direct pushes to `main` are prohibited.

A change is done when its issue criteria are met, automated and relevant manual checks pass, docs and release notes reflect user-facing changes, and the PR is reviewed and merged. Contributions reuse the project’s [AGPLv3 license baseline](LICENSE). Identify the source and license of any code, asset or preset you propose to include.
