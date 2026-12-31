# Known Issues and Current Limits

## Indivo v0.1 language limits
- Only a deliberately small Python-like and Luau-shaped subset is supported.
- Loops, helper functions, tables, classes, modules, async, static typing and compilation are not implemented.
- Expressions and object properties are intentionally limited to the API documented in `docs/INDIVO_V0_1.md`.
- CSS-like styles support class selectors and basic color/opacity properties only.
- The language parser needs automated tests for malformed syntax and nested branch cases.

## Runtime limits
- The current 2D physics implementation is a basic gravity plus downward AABB landing path; it is not full physics.
- Collision response is not yet a complete solver and does not provide complete side/upward collision behavior.
- The current renderer is a simple SDL3 2D path, not the planned 2D/3D renderer.
- The Windows workflow is configured to build and package the sample; an artifact or working Windows execution must not be claimed until the latest workflow and run are verified.

## Validation status
- Source and sample files have been committed.
- A Windows GitHub Actions build is triggered on pushes. Its latest result still needs to be checked before saying the current revision compiles.
