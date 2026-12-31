# Session Handoff

## Last inspected
2027-01-01

## Repository
- `BallStudio-offical/INDIVolpEditor`
- Default branch: `main`
- Public repository.

## Current user priority
- Build a standalone runtime that can load and launch game projects first.
- Do not prioritize the visual editor yet; defer its UI and authoring panels.

## Actions in this session
- Read the existing architecture, roadmap and session notes from GitHub.
- Updated the architecture and roadmap to put project loading and standalone runtime first.
- Repository source implementation has not yet been inspected or added in this session.

## Validation
- Existing architecture, roadmap and session files were successfully fetched from GitHub.
- Documentation updates are being committed; no code build or tests have been run.
- Do not claim a working runtime until source exists and an actual build/run has been verified.

## Next steps
1. Inspect the repository root and current source tree.
2. Choose a minimal project manifest/scene format and document the runtime launch contract.
3. Add a minimal C++ runtime executable that accepts a project folder/path.
4. Add a small example project and automated Windows build/smoke test.

## Continuation prompt
Continue `.project-memory/` as project context. First inspect current repository files and latest branch state; treat code as authoritative if it differs from notes. Preserve user work and verify all changes with actual build/test commands. Report what is and is not verified.
