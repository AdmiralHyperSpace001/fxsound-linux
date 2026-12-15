# Maintaining the Linux port

## Set up GitHub

1. Enable GitHub Issues and create the port project board. Use Backlog → Ready → In Progress → In Review → QA → Done. Use the [release roadmap](ROADMAP.md) and its GitHub milestones to track dates, dependencies and acceptance criteria.
2. The [Protect main ruleset](https://github.com/AdmiralHyperSpace001/fxsound-linux/rules/29545704) requires an up-to-date PR, the `Documentation` check, one independent approval, and resolved review threads. Approval becomes stale after code changes, and someone other than the last contributor to push must approve the latest reviewable change. GitHub rejects direct pushes, force pushes and branch deletion. Merge commits preserve the reviewed topic-branch commits. The ruleset has no bypass actors. Arrange a second contributor with write access to review PRs authored by the sole maintainer.
3. Add `.github/CODEOWNERS` using the actual users or teams responsible for DSP, routing, UI, and workflows. Give those owners the required repository access and enable code-owner review after they can receive requests. Publish a private contact for Code of Conduct reports and enable GitHub private vulnerability reporting for security findings.
4. File the [repository setup issue draft](PROJECT-SETUP-ISSUE.md) and create the first implementation tickets from the port plan. Confirm public status, branding and asset rights before publishing project files. Preserve upstream notices and include the source and build instructions for distributed binaries.

[GitHub rulesets](https://docs.github.com/en/repositories/configuring-branches-and-merges-in-your-repository/managing-rulesets/available-rules-for-rulesets) · [Code owners](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/customizing-your-repository/about-code-owners)

## Extend the required checks

Keep the always-running `Documentation` job required. Add `Native routing` once that workflow has landed on `main` and every PR runs it. The Windows reference and native DSP workflows currently have path filters. Before requiring either of those checks globally, use an always-running aggregate check that verifies relevant jobs and reaches a valid success state for unrelated changes. Close issues through linked PRs and remove merged topic branches.

## Triage work

Use issue types such as bug, enhancement, documentation and maintenance, with area labels for DSP, routing, presets, UI, and CI/release. Record severity based on user impact and priority based on urgency. For example, widespread loss of audio with no fallback warrants immediate triage. Label scoped, well-described starter work `good first issue`.

Split milestones into issues with a clear outcome, acceptance criteria, dependencies and verification method. Aim for one to three working days per issue where practical. Estimate relative complexity when it helps planning. Assign an owner before active work and update status at review and QA. Keep a regular maintenance queue for dependency updates and technical debt. For severe regressions, document impact, root cause, recovery and follow-up issues.

## Build and deliver

| When | What runs | Gate |
| --- | --- | --- |
| Repository setup | The [documentation workflow](../.github/workflows/ci.yml) checks the scaffold and relative Markdown links on PRs to `main` and pushes to `main`. | Documentation check passes. |
| DSP and CMake land | Build with GCC and Clang on the pinned runner image. Run the configured formatter check, static analysis, unit tests and Windows reference comparisons. Add a sanitizer job and dependency and secret scanning. Cache only dependencies keyed by toolchain and dependency version. | Require native build, test and analysis jobs once reliable. Measure coverage before setting a meaningful threshold for new or changed code. |
| Routing lands | Run headless PipeWire integration tests in an isolated session on a known baseline. Use real desktop and device smoke tests for cases CI cannot cover. Archive redacted results and record the tested OS, audio stack and package versions. | Require the isolated integration suite and attach hands-on QA evidence for material device or routing changes. |
| Packaging lands | Build release candidates from versioned tags, publish draft or pre-release artifacts for QA, and verify fresh install, upgrade, direct-audio recovery and uninstall. Promote the exact tested artifacts with checksums, matching source and release notes after approval. | Restrict release publishing to the tagged release workflow and approved environment. Keep the last known-good version available and document recovery and rollback. |

Use read-only token permissions for PR checks, including forks. Pin external actions to full commit SHAs and review their updates. Give publishing jobs only the permissions they need, and keep secrets out of jobs that execute PR code. If a merge queue is enabled, include its `merge_group` trigger in required workflows. [GitHub Actions workflow syntax](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax)

## Keep the desktop app supportable

Version local settings and the UI/backend protocol. Validate inputs, bound commands and timeouts, and make route changes safe to retry. Keep file updates atomic and test migration and recovery with existing user presets. Use optional flags for unstable routing features only when they help deliver changes safely. Keep diagnostics opt-in for sharing and limited to actionable metadata such as output type, graph rate, quantum and dropout counts. Maintain setup commands, architecture, supported platforms and release notes as the product grows.
