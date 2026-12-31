# Architecture

## Current priority
The first milestone is a **standalone project runtime**, not a visual editor. The runtime must load and launch a game project independently. The editor UI is deferred until the runtime foundation works.

## Intended runtime areas
- **Project loader:** Opens a project folder, reads its manifest/settings and validates required files.
- **Asset/resource system:** Resolves project resources and dependencies, loads supported assets and reports missing or invalid resources.
- **Scene system:** Reads scene data, instantiates objects and components, and manages scene lifecycle.
- **Object/component model:** Creates runtime objects and attaches components from project data; object authoring UI is deferred.
- **Runtime loop:** Coordinates time, input, updates, physics, rendering and shutdown.
- **Rendering:** Runtime 2D/3D rendering, cameras, lighting, shaders, shadows and post-processing; graphics API selection is automatic where possible.
- **Physics:** Separate 2D and 3D capabilities, with static/dynamic/kinematic bodies and collision/joint systems.
- **Scripting:** Planned Indivo language; working name and final syntax are not approved. Runtime execution is needed before visual scripting/editor tooling.
- **Audio:** Runtime audio playback and resource handling (implementation stack not selected).
- **Diagnostics:** Structured errors, logs and runtime debug information.

## Deferred editor areas
- Windows desktop editor UI, dockable/customizable panels, hierarchy, inspector, scene editing and visual object authoring.
- Visual animation, HUD/menu authoring and editor-specific tools.
- Editor plugin interface.

## Other planned areas
- **Build/deployment:** Debug, Development and Release; Windows x64 Standalone EXE with automatic resource packaging.
- **MCP integration:** Optional external model/tool connections over SSE with configurable permissions; not part of the first runtime milestone.

## Unknown / open architecture questions
- Project manifest and folder layout.
- Scene serialization and resource identity/dependency tracking.
- Rendering backend(s), physics libraries and audio stack.
- Runtime executable layout and project-to-runtime launch contract.
- Indivo parser, type checker, runtime, compiler and native interop.
- Asset import workers, caching and packaging format.
- Runtime sandboxing and MCP trust boundaries.

Do not infer a concrete dependency or implementation from this outline.
