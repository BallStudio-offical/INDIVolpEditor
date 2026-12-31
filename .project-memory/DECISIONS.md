# Decision Log

This log separates user-stated requirements from proposals. No implementation decisions have been committed yet.

## Active user requirements
- **Primary implementation language:** C++.
- **Target editor platform:** Windows 10/11 x64.
- **Product scope:** Universal 2D and 3D engine/editor.
- **Authoring:** Game objects are created through the visual editor.
- **Scene system:** Must be the project's own system, not a copy of Unreal or Godot.
- **Execution:** Run in editor and in a separate window.
- **Packaging:** Standalone EXE, Debug/Development/Release, automatic resource packaging.
- **Scripting direction:** Own language; “Indivo” is only a working name and is not confirmed.

## Open decisions
- UI framework and rendering backend.
- Physics/audio dependencies.
- Scene and asset serialization formats.
- Project directory layout and save strategy.
- Resource IDs versus names/paths.
- Git integration, version history and backups.
- Indivo syntax details (including the previously mentioned small CSS influence), language runtime/compiler architecture.
- MCP permission and security model.
- Exact SVG shadow workflow for 2D assets.

## Change policy
Record a decision as approved only after the user confirms it. Mark replaced decisions as superseded; do not erase history.
