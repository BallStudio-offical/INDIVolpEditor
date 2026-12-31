# Architecture

## Status
No implementation exists in the inspected repository. This document records intended boundaries only; it is not a description of verified code.

## Intended high-level areas
- **Editor:** Windows desktop UI, dockable/customizable panels, project and scene editing.
- **Engine runtime:** Runs 2D/3D projects both embedded in the editor and as a separate application.
- **Scene/object model:** A project-owned scene system, visual object authoring, components and prefabs.
- **Rendering:** 2D/3D rendering, cameras, lighting, shaders, shadows and post-processing; graphics API selected automatically.
- **Physics:** Separate 2D and 3D physics capabilities, with static/dynamic/kinematic bodies and collision/joint systems.
- **Animation and UI:** Visual animation, HUD and menu editing, with code interfaces where specified.
- **Scripting:** Planned Indivo language; working name and final syntax are not approved.
- **Assets:** Import pipeline, resource manager, asset metadata and automatic packaging.
- **Build/deployment:** Debug, Development and Release; Windows x64 Standalone EXE.
- **MCP integration:** Optional external model/tool connections over SSE with configurable permissions.

## Unknown / open architecture questions
- UI framework, rendering backend(s), physics libraries and audio stack.
- Runtime/editor process boundary and plugin/module ABI.
- Scene serialization, resource identity and dependency tracking.
- Indivo parser, type checker, runtime, compiler and native interop.
- Asset import workers, caching and packaging format.
- MCP trust boundaries, permission prompts and sandboxing.
- Project folder layout, save/autosave and version-control strategy.

Do not infer a concrete dependency or implementation from this outline.
