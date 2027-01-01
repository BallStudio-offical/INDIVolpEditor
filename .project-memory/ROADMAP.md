# Roadmap

Tasks distinguish verified implementation from planned product scope. Do not delete working features to simplify this list; extend them while preserving compatibility.

## Now — verify and stabilize current runtime
1. Finish latest Windows Actions run for current HEAD; fix Configure/Build/CTest errors.
2. Add/keep regression tests for Indivo, physics contacts, dynamic mass/impulses, collision filters, trigger behavior, particles, and resource lifecycle.
3. Run packaged test project interactively on Windows; record observations separately from CI.
4. Test texture-cache sharing across scene changes and prefab spawn/destroy.
5. Harden project paths against symlink escapes and improve scene validation/error messages.
6. Profile frame allocations and large-scene performance.

## Next — complete 2D game foundations
- Improve physics: stable multi-body stacking, CCD, kinematic bodies, one-way platforms, circle/polygon shapes, joints, contact events, fixed-step option and broad phase.
- Add TextRenderer and UI systems: font assets, layout, anchors, buttons, pointer interactions, canvas scaling, resolution independence.
- Expand particles: sprite/textured particles, size/color curves, emitter shapes, trails, particle collision, deterministic seeds.
- Expand audio: MP3/OGG decoding/streamed music, loop/seek, buses, spatial attenuation and mixer controls.
- Improve sprite/asset pipeline: texture import settings, nearest/linear filtering, atlas validation, resource IDs, hot reload.
- Add game persistence/save-load and input action maps/rebinding.
- Extend Indivo with reusable user functions, arrays/collections, structured values, module support, stronger diagnostics and execution budgets without breaking old scripts.

## Later — 3D and editor
- 3D rendering: mesh/model assets, cameras, transforms, materials, lights, shadows, render pipeline.
- 3D physics and navigation.
- Windows visual editor: project browser, hierarchy, inspector, scene viewport, asset browser, script editor, console, event log, debugger, animation editor and UI/HUD authoring.
- Build profiles Debug/Development/Release, resource packaging, standalone EXE export, and automated smoke-test harness.

## Product invariants
- Full-sized engine direction; do not intentionally reduce the product to a mini-engine.
- No hardcoded behavior for test object names/scenes.
- The example project tests general engine features; it does not define engine behavior.
- Scripts and assets resolve from project-relative paths.
- Preserve existing APIs and compatibility unless a migration is explicitly designed and approved.
