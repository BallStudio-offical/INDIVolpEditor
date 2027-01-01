# Known Issues and Current Limits

## Validation state
- Previous Windows build #96 at commit `2092af10604b4bb6f9256752a2279ac5c21ad98e` passed, but predates the new physics, texture cache, and particle-system work.
- Latest checked Actions run at the time of this note: #127, commit `77480e2bca44aed23ca064ab468b641e1d0727ce`, status was `in_progress` in CMake Configure. It had not yet reached Build or CTest. Newer commits after #127 will trigger newer workflow runs.
- Do not claim that Windows build/tests pass until the latest run after all current source commits completes successfully.
- CI does not interactively launch the game window. Packaged EXE still needs a manual Windows smoke test.

## Indivo limitations
- Custom subset, not full Python/Luau.
- No user-defined helper functions, general arrays/lists/tables, dictionaries, user classes, modules/imports, async, break/continue, type system, or native compilation.
- Persistent `self` values: numbers, booleans, strings.
- Expression grammar and syntax are intentionally narrower than Python/Luau.
- Add parser tests for malformed input, nested blocks, type errors, and execution-budget handling.

## 2D physics limitations
- AABB boxes only; no circles/polygons/capsules.
- Static contacts use axis-separated movement with adaptive substeps; fast motion is not guaranteed tunnel-free.
- Dynamic/dynamic contacts are a discrete post-integration pass, not CCD; stacking and dense multi-contact stability need broader tests.
- No kinematic body type, one-way platforms, joints, continuous contact callback lifecycle, or broad-phase spatial index.
- Trigger and overlap behavior is query-based, not a full event signal system.

## Rendering/particles/audio limits
- 2D only. No TextRenderer/UI layout system, lighting, shaders/materials, render textures, post-processing, or 3D.
- ParticleEmitter currently draws simple square particles; no GPU simulation, texture particles, trails, collision, sub-emitters, or curves.
- Audio file path currently WAV plus generated tones. No MP3/OGG streaming/music transport, audio buses, or spatial/3D audio.
- Texture cache keeps used textures for the runtime lifetime; future reference counting/eviction may be useful.
- `.ivstyle` is limited to basic selector/color/opacity behavior.

## Editor/product limits
- Visual scene editor, hierarchy/inspector, animation editor, asset browser/importer, console/debugger, UI/HUD editor, and standalone export profiles are not complete.
- 3D renderer/physics and terrain/model/material workflows are not complete.
