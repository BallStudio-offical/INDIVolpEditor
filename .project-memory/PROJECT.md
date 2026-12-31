# INDIVolpEditor — Project Overview

## Purpose
A planned universal 2D/3D game engine with a visual editor, implemented primarily in C++.

## Current repository state
- **Verified:** The GitHub repository is public, its default branch is `main`, and it was empty when inspected on 2027-01-01.
- **Verified:** No source files, manifests, tests, build scripts, or CI workflows were present because the repository had no commits.
- **Reported requirements:** The intended product and feature set below come from the user's project specification, not from an existing implementation.
- **Unknown:** Actual architecture, dependency versions, build commands, and working functionality.

## User requirements
- Windows 10/11 x64 editor; 2D and 3D projects.
- Dark, minimal, customizable multi-window editor, broadly inspired by Unreal's editor layout without copying its scene system.
- Required panels: hierarchy, contextual inspector, console, event log; configurable keyboard profiles.
- Project creation through empty projects, templates, and a wizard. Projects stored in ordinary folders and can be packaged.
- Visual creation of game objects; built-in animation editor plus code-driven animation.
- 2D sprites/animation, tilemaps/pixel art, vector graphics; configurable 3D rendering, automatic graphics API selection, shaders, shadows, lighting and post-processing.
- 2D and 3D physics: static/dynamic/kinematic bodies, appropriate colliders, joints and particle systems. Cloth and soft bodies are deferred.
- Own scene system and full prefab system; visual terrain, HUD and UI editors.
- Planned own language (working name Indivo; not yet confirmed), with syntax described as a mix of Luau and Python, automatic type inference, OOP, functional and component-oriented programming, async support, interpreter during development and compilation for final builds. Hot Reload is not required.
- Broad import support for models, textures, audio and video; automatic import with settings and manual import; resource manager. Simple SVG-based 2D shadow support is a desired feature, design not decided.
- MCP integration for compatible systems such as Qwen and Claude via configurable SSE address, connection controls and tool permissions. Security model remains open.
- Run in editor or separate window; Standalone EXE for Windows 10/11 x64; Debug, Development and Release configurations; automatic resource packaging; debugging during and after play.

## Not yet decided
See [ARCHITECTURE.md](ARCHITECTURE.md), [DECISIONS.md](DECISIONS.md), and [ROADMAP.md](ROADMAP.md).

## Build and test
Not available yet. No implementation or build configuration has been committed.
