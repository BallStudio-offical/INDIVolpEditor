# Architecture

## Product direction
A large universal 2D/3D engine/editor. Current repository is a standalone runtime foundation; visual editor and full 3D are later major stages. Project behavior must come from scene data, components, resources, and scripts, never hardcoded sample names.

## Runtime flow
1. `indivolp::load_project` reads `project.json`, validates format version 1, and resolves the entry scene.
2. SDL3 creates a resizable window and renderer. Audio initialization is optional.
3. Scene JSON creates GameObjects and their components. Resource paths are project-relative and validated. `TextureCache` shares loaded SDL textures across objects and scenes; objects hold non-owning texture pointers.
4. Per frame: poll events and calculate delta/input; build physics bodies; integrate 2D dynamics and resolve contacts; compute collider overlaps; execute each object's Indivo start/update callbacks with object-bound services; apply deferred destroys/spawns and scene changes; update particles and sprite animations; sort objects by draw order and render through the 2D camera; update audio.
5. On shutdown, clear GameObjects, release cached textures before destroying the SDL renderer, then shut down audio/SDL.

## Main modules
- `src/project.cpp/.hpp`: manifest loading and project metadata.
- `src/main.cpp`: SDL runtime loop, scene/object deserialization, component binding, camera, rendering, resources, audio and gameplay services.
- `src/indivo.cpp/.hpp`: custom Indivo parser/interpreter and host API context.
- `src/indivo_style.cpp/.hpp`: minimal CSS-like style parser.
- `src/physics2d.cpp/.hpp`: reusable AABB rigidbody solver and collision filters.
- `src/particles2d.cpp/.hpp`: particle emission, burst, simulation and lifecycle.
- `src/audio.cpp/.hpp`: WAV clip loading/cache, audio streams, generated tones, master volume.
- `tests/`: smoke/regression tests for Indivo, physics, and particles.

## Data model
- `project.json`: `format_version`, project `name`, relative `entry_scene`.
- `settings.json` (legacy `exprsettigs.json` fallback): window width/height.
- Scene JSON: background, gravity, camera, objects, optional prefab definitions and style configuration.
- Objects: stable/generated id, name, optional tag/class, Transform, SpriteRenderer, SpriteAnimator, Rigidbody2D, BoxCollider2D, ParticleEmitter, IndivoScript.
- Paths are project-relative; runtime path validation rejects lexical escapes. Symlink-canonical path hardening remains a possible improvement.

## Physics model
- Only objects with Rigidbody2D are integrated.
- Static colliders include colliders with no dynamic Rigidbody2D; trigger colliders never block.
- Dynamic bodies get axis-separated static AABB contact resolution for horizontal and vertical surfaces, adaptive substeps, restitution/friction, and layer/mask filtering.
- Dynamic/dynamic colliders are separated with iterative mass-weighted positional correction and normal/tangent impulses after integration. This is discrete contact handling, not CCD.
- All collider overlap queries use AABBs and mutual layer/mask compatibility.

## Indivo
- Script is attached with `IndivoScript.source`.
- Runtime callbacks: `start(self)` once and `update(self, dt)` each frame.
- Parser accepts Python-like and Luau-shaped callback syntax but only a constrained subset.
- Host callbacks are injected through `IndivoContext`; APIs are object-scoped/data-driven.
- Existing APIs include Input, Time, Math, Random, Physics2D, Scene, Timer, Audio, Sprite, Camera, and Particles.
- New host API features should be tested independently and through the interpreter, and documented with actual supported syntax.

## Visual/editor and 3D boundaries
No complete visual scene editor, Text/UI system, 3D renderer, 3D physics, material pipeline, or production importer exists yet. These remain major future subsystems; don't describe them as implemented.
