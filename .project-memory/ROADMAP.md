# Roadmap

Tasks below are planning items, not claims of completed implementation.

## Now — standalone runtime
1. **Define the project format and launch contract**
   - Acceptance: a project folder has a documented manifest, entry scene, asset locations and version field; runtime can identify and validate it.
2. **Create the C++ runtime foundation**
   - Acceptance: Windows x64 runtime executable builds and accepts a project path as an argument.
3. **Implement project loading and diagnostics**
   - Acceptance: runtime reads project settings, reports invalid/missing files clearly and exits safely on errors.
4. **Implement scene/object loading**
   - Acceptance: runtime loads a minimal scene and instantiates its objects/components from data.
5. **Add the runtime loop and first rendering path**
   - Acceptance: a minimal project launches in a separate window and updates/render frames.
6. **Add automated Windows build and smoke tests**
   - Acceptance: GitHub Actions builds the runtime and tests project validation/loading.

## Deferred
- Visual editor shell, hierarchy, inspector, console panels and visual scene authoring.
- Visual animation and HUD/menu authoring tools.
- Editor docking/customization and editor plugin system.

## Later
- Full 2D/3D rendering and physics capabilities.
- Audio, animation, prefabs, terrain and asset import pipeline.
- Indivo language and debugger.
- Debug/Development/Release packaging and Standalone EXE distribution.
- MCP integration and permission model.

## Priority note
The user explicitly clarified that the current requirement is project launching, not a visual editor. Do not spend the first milestone building editor UI. Avoid excessive questionnaires; ask one focused question only when it blocks implementation.
