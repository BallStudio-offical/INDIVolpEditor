# INDIVolpEditor — Project Overview

## Purpose
INDIVolpEditor is intended to become a large, universal 2D/3D game engine and visual editor. The user explicitly wants a full-sized engine, not a reduced/minimal tool. Preserve working features and compatibility; extend the system rather than deleting capabilities.

## User requirements
- C++ implementation; Windows 10/11 x64 target.
- Universal, project-data-driven runtime. Never hardcode behavior to test-scene names, object names, or one sample project.
- Projects contain a manifest, scenes, assets, styles, and scripts. Resources use project-relative paths.
- Long-term scope: complete 2D and 3D game creation, scene/object authoring, visual editor, physics, rendering, UI, audio, animation, asset import, debugging, and standalone builds.
- Explain setup and testing in Russian. Do not claim a build or interactive run unless actually verified.

## Verified implementation in repository at 2027-01-01
- C++20 runtime using SDL3, SDL3_image, nlohmann/json; CMake fetches pinned dependencies.
- Project loader validates `project.json`, format version 1, and relative entry-scene path.
- JSON scene/object loading with Transform, SpriteRenderer, SpriteAnimator, Rigidbody2D, BoxCollider2D, ParticleEmitter, and IndivoScript components.
- Sprite rendering: project-relative images, shared texture cache, source rectangles/atlas regions, color/alpha tint, rotation, flipping, visibility, and sorting order.
- Frame-based sprite animations from explicit frame rectangles or regular sprite-sheet grids.
- 2D camera position and zoom, with screen-to-world mouse coordinates.
- 2D AABB physics: gravity, side/floor/ceiling contacts against static colliders, trigger overlaps, mutual collision layers/masks, restitution, friction, substeps, and dynamic-to-dynamic overlap resolution using mass-weighted impulses.
- 2D particle emitters: continuous emission, bursts, speed/direction spread, gravity, lifetime fade, and per-emitter caps.
- Indivo interpreter accepts Python-like indented callbacks and Luau-shaped function/end callbacks. It supports start/update, expressions, local and persistent object fields, conditionals, numeric range/while loops, input, math/random, physics queries, prefabs, deletion, scene changes, timers, audio, sprites, camera, and particles.
- WAV playback and generated tones through SDL3 audio streams.
- Basic CSS-like `.ivstyle` selectors/declarations for class/universal styling, color and opacity.
- CMake test targets cover Indivo, 2D physics, and particles.

## Known boundaries
This is still an early runtime foundation, not a finished production engine or visual editor.
- Indivo is a bounded custom interpreter, not full Python or Luau. No user-defined helper functions, general arrays/collections/tables, user classes, modules/imports, async, static typing, or native compilation yet. Persistent `self` fields are numbers, booleans, or strings.
- 2D physics is AABB-based. Dynamic-to-dynamic response is discrete after integration and has no continuous-collision guarantee. Polygon/circle shapes, one-way platforms, joints, and a complete contact-event system are absent.
- Text/UI rendering, advanced audio/music, 3D rendering/physics, material/shader systems, scene editor, and Windows visual editor are not yet implemented.
- Particle output currently uses simple square particles; it is not a full GPU particle pipeline.

## Build and validation
The Windows workflow is `.github/workflows/runtime-windows.yml`. It configures with CMake, builds Release, runs CTest, packages the runtime and sample projects, and uploads a ZIP artifact. Run the exact latest Actions result before claiming validation. A CI build is not the same as running the game interactively on Windows.
