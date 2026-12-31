# Session Handoff

## Last inspected
2027-01-01

## Repository
- `BallStudio-offical/INDIVolpEditor`
- Default branch: `main`
- Public repository.

## Current user priority
Implement the first real Indivo runtime slice combining Python-like syntax, Luau-like constructs and CSS-like styles. Keep it universal and project-data driven; do not bind functionality to a sample object's name.

## Changes committed in this session
- Added `src/indivo.hpp` and `src/indivo.cpp`: C++ interpreter for `.indivo` scripts, with `start` / `update` callbacks, expression evaluation, local variables, arithmetic, boolean/comparison expressions, assignments, conditionals, input and math functions. Accepts a Python-like `def`/indentation form and Luau-shaped `function`/`local`/`if then`/`end` form.
- Added `src/indivo_style.hpp` and `src/indivo_style.cpp`: CSS-like style parser for `.ivstyle` files, class and universal selectors, color and opacity declarations.
- Reworked `src/main.cpp`: removed hardcoded `KeyboardController` execution; scripts are attached through each object's `IndivoScript` component and loaded from project-relative paths.
- Updated CMake to compile the new modules.
- Updated `test/scenes/main.scene.json`; added `test/scripts/player.indivo` (Python-like), `test/scripts/crate.indivo` (Luau-shaped), and `test/styles/game.ivstyle`.
- Added `docs/INDIVO_V0_1.md` documenting syntax, APIs and limitations.

## Validation
- GitHub Actions workflow `runtime-windows.yml` is configured to build and package the runtime on Windows.
- Several push-triggered builds were queued while files were committed. Inspect the latest run and its job logs before claiming compilation success.
- This session's container cannot resolve github.com directly, so a local configure/build could not be run here.
- Do not claim that a Windows EXE was run interactively; the CI workflow only builds and packages it.

## Next steps
1. Inspect latest Windows workflow run; fix any compile or CMake failures.
2. Add script parser tests and run the test project on Windows.
3. Continue the language only after v0.1 behavior is build-tested.

## Continuation rule
Before changing code, fetch the current branch files and verify their latest SHAs. Preserve the universal/data-driven requirement.
