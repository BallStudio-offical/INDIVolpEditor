# Decision Log

This log separates active user requirements from open implementation choices.

## Active user requirements
- **Product scope:** large, universal 2D/3D game engine and visual editor. User explicitly rejected reducing the project to a small/mini engine.
- **Preservation:** do not remove working functionality to simplify the project; extend features while preserving compatibility.
- **Primary implementation language:** C++.
- **Target platform:** Windows 10/11 x64.
- **Architecture:** universal, project-data/component-driven behavior; no hardcoded test-project, scene, or object-name logic.
- **Project resources:** assets, scenes, scripts and styles live inside project folders and use relative paths.
- **Scripting:** Indivo is the current built-in scripting language; implementation may grow beyond its initial subset.
- **Long-term scope:** 2D/3D rendering and physics, visual scene/object authoring, asset management, audio, animation, UI, debugging, and standalone EXE export.

## Current implementation choices observed in source
- C++20 + CMake; SDL3 renderer, SDL3_image, SDL3 audio streams, nlohmann/json.
- Current scene format is JSON, `project.json` uses `format_version: 1`.
- Current runtime uses an embedded Indivo interpreter; Python-like and Luau-shaped callback syntax supported.
- Textures are cached per relative resource path for runtime lifetime.
- Current 2D physics uses AABB colliders and a custom module; it is not a complete physics engine.
- CI builds Windows x64 Release and runs CTest, then packages an artifact.

## Open implementation decisions
- UI/editor framework and advanced rendering backend.
- Long-term resource identity/import database and cache eviction strategy.
- Physics upgrade path for full CCD, shapes, joints and navigation.
- Indivo language evolution: helper functions, arrays/collections, modules, static diagnostics, runtime/compiler architecture.
- 3D renderer/material/asset pipeline.
- Save-game format/versioning and user data location.
- Debugger, hot reload, build profiles and editor plugin security model.

## Change policy
Record a decision as active only when it is a user requirement or confirmed implementation fact. Mark replaced decisions as superseded; never erase useful history.
