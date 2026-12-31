# Roadmap

Tasks below are planning items, not claims of completed implementation.

## Now
1. **Establish project documentation**
   - Acceptance: repository contains project overview, architecture outline, decision log, issue ledger, roadmap and session handoff.
2. **Choose the initial technical foundation**
   - Acceptance: user-approved UI framework, build system, compiler/toolchain baseline and initial rendering strategy are documented.
3. **Create a minimal repository scaffold**
   - Acceptance: a clean Windows x64 build can configure and compile a minimal editor/runtime shell; exact commands and results are recorded.

## Next
- Define project and scene serialization.
- Define engine/editor module boundaries.
- Create minimal editor shell with hierarchy, inspector, console and event log.
- Establish automated build and test workflow.
- Prototype a minimal 2D scene and a minimal 3D scene.

## Later
- Physics, animation, prefabs, terrain and visual UI authoring.
- Asset import pipeline and resource manager.
- Indivo language implementation.
- MCP integration and permission model.
- Packaging and distribution refinements.

## Priority note
The user asked to avoid excessive questionnaires. Resolve decisions incrementally, asking only one focused question when it blocks implementation.
