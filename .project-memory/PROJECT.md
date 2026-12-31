# INDIVolpEditor — Project Overview

## Purpose
A universal 2D/3D game engine and visual editor, implemented primarily in C++. The current focus is the standalone runtime, not the editor UI.

## User requirements
- Windows 10/11 x64 target.
- Universal 2D/3D projects; no behavior hardcoded to the supplied test project or object names.
- Project folders with manifest, scenes, assets and scripts; resources use project-relative paths.
- Objects and behavior come from scene data, components and attached scripts.
- Built-in scripting language combining Python-like syntax, Luau-like constructs and CSS-like styles.
- Visual editor later: hierarchy, contextual inspector, console, event log, customizable layout, object authoring, animation, HUD and menus.
- 2D/3D rendering and physics, prefabs, terrain, particles, audio, imports, build configurations and MCP integration are planned milestones.

## Repository implementation (2027-01-01)
- C++20 SDL3 runtime opens a project folder and entry scene.
- 2D objects load from JSON components; SpriteRenderer can load images from the project's relative resource paths.
- Indivo v0.1 interpreter loads scripts through the `IndivoScript` component. The test scene includes one Python-style script and one Luau-shaped script.
- CSS-like `.ivstyle` files apply basic class-based color and opacity rules.
- A Windows GitHub Actions workflow configures, builds and packages the runtime with the example project. Each code change must be checked against the actual workflow result before claiming a successful build.

## Important limitations
The current runtime and Indivo language are early vertical slices, not a finished game engine or full implementations of Python, Luau or CSS. Loops, helper functions, tables, classes, modules, async, compilation, complete 2D physics, 3D and the visual editor are not yet implemented.

## User constraints
- Keep the engine universal and component/data driven.
- Use project assets; never hardcode texture selection or object-specific behavior.
- Explain setup and testing in Russian with clear steps.
- Report source changes, CI build, artifacts and Windows execution as separate verification levels.
