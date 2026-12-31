# Roadmap

Tasks below distinguish implemented slices from complete systems. Never mark a milestone complete without running its acceptance checks.

## Current — make the first runtime slice verifiable
1. **Verify the Windows build:** inspect the latest GitHub Actions run and resolve compiler/CMake errors.
2. **Add scripting tests:** test Python-style and Luau-shaped callbacks, arithmetic, input, assignment, conditionals and clear diagnostics.
3. **Run the packaged example:** confirm the runtime starts with the packaged `test/` project; verify movement and jumping on Windows.
4. **Harden project loading:** improve scene validation, diagnostics, resource lifecycle and tests for invalid paths/missing files.

## Next — grow Indivo
- Add loops, reusable helper functions, tables/arrays and clearer types.
- Define object/component APIs and event lifecycle without project-specific branches.
- Add module imports and script dependency tracking.
- Design async and compilation only after interpreter semantics are stable.
- Expand CSS-like styling beyond class colors/opacity when a visual UI system exists.

## Next — expand runtime systems
- Robust 2D collision response, collision layers, triggers, kinematic bodies and joints.
- Cameras, sprite animation, particles and audio.
- Resource cache/import pipeline and deterministic packaging.

## Later — engine/editor
- 3D renderer, cameras, lighting, materials and 3D physics.
- Windows visual editor, hierarchy, inspector, console, event log and docking.
- Visual scene/object authoring, animation, UI/HUD, prefabs and terrain.
- Debugger, Debug/Development/Release profiles and Standalone EXE distribution.
- MCP integrations with explicit tool permissions.

## Invariants
- No hardcoded behavior for test object names/scenes.
- The example project tests general engine features; it does not define engine behavior.
- Scripts are loaded from their component paths inside the project.
- Missing resources and unsupported script syntax must report actionable errors.
