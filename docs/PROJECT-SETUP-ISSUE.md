# Bootstrap the Linux port repository and contribution workflow

## Goal

Set up the public Linux port repository so contributors can pick work, open reviewed PRs, and verify changes consistently.

## Acceptance criteria

- [ ] Protect `main` with review, resolved conversations, and the documentation check.
- [ ] Publish the contribution guide, code of conduct, license, changelog and GitHub templates.
- [ ] Assign actual maintainers in CODEOWNERS and publish a private reporting contact.
- [ ] Configure the project board, issue labels and initial milestones.
- [ ] Split the first DSP and PipeWire milestones into independently verifiable issues.
- [ ] Track native build checks and release delivery in separate issues linked to the CMake and packaging milestones.

## Verification

Open a test PR from a topic branch. Confirm the documentation check runs, review is requested, and branch rules block a merge while a required check or review is pending.
