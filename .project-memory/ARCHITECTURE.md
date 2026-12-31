# Architecture

## Current priority
The current milestone is a universal standalone project runtime. The visual editor remains deferred until the runtime foundations are reliable. Runtime behavior must be driven by project data and attached components, never by hardcoded test-object names.

## Implemented runtime slice
- **Project loader:** reads `project.json`, validates format version and entry scene path.
- **Window/render loop:** SDL3 window, 2D filled rectangles and SDL_image textures.
- **Scene/object loading:** creates objects from scene JSON and reads Transform, SpriteRenderer, Rigidbody2D and BoxCollider2D components.
- **Resource paths:** textures and scripts resolve relative to the project root and cannot escape it.
- **Indivo v0.1:** an embedded C++ interpreter loads `.indivo` files through an `IndivoScript` component. It supports a Python-like callback form and a Luau-shaped `function/end` form, simple expressions, local variables, assignment, conditionals, input and basic math.
- **Indivo styles v0.1:** CSS-like `.ivstyle` files apply class-based color and opacity rules from scene data.
- **Example scene:** `test/` uses separate Python-style and Luau-style scripts and a stylesheet. The scripts are attached through scene components.

## Current implementation boundaries
- The script interpreter is a small initial language subset, not embedded CPython or the full Luau VM.
- Loops, user-defined helper functions, tables, classes, modules, async, static typing and script compilation are not implemented.
- CSS-like styles currently support `.class` and `*` selectors and color/fill/background-color/opacity declarations only.
- 2D physics currently supports a basic dynamic-body gravity and downward AABB landing path. It is not a complete physics engine.
- 3D rendering/physics, audio, animation, editor UI, prefabs, terrain and full build packaging remain future work.

## Deferred editor areas
- Windows desktop editor UI, dockable/customizable panels, hierarchy, inspector, console, event log and visual object authoring.
- Visual animation, HUD/menu authoring and editor-specific tools.
- Editor plugin interface.

## Other planned areas
- Debug/Development/Release build configurations and Windows x64 Standalone EXE packaging.
- Expanded project resource import, caching and packaging.
- MCP integration over configurable SSE with explicit permissions and trust boundaries.

## Architecture rule
Do not add behavior for a particular object name, test scene, or sample project. A compatible project controls object data, scripts, classes, styles, assets and entry scene.
