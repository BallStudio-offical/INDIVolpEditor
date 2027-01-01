# INDIVolp project format (runtime v0.4)

A project is an ordinary folder. The runtime reads `project.json`, then loads the scene named by `entry_scene`.

```text
MyProject/
├── project.json
├── exprsettigs.json
├── scenes/
│   └── main.scene.json
├── assets/
├── scripts/
└── user_data/        # created automatically when save data is flushed
```

## project.json

```json
{
  "format_version": 1,
  "name": "My Project",
  "entry_scene": "scenes/main.scene.json"
}
```

All paths are relative to the project folder. The entry scene and texture paths may not escape that folder.

The runtime stores persistent Indivo values in `user_data/save.json`. This folder/file is created automatically when a script calls `Save.flush()` or when pending save changes are written during normal game shutdown. Supported stored values are numbers, booleans, and strings.

## settings.json

The optional project settings file controls the initial window size and keyboard action bindings:

```json
{
  "width": 1280,
  "height": 720,
  "input_actions": {
    "move_left": ["A", "LEFT"],
    "move_right": ["D", "RIGHT"],
    "jump": ["SPACE", "W"],
    "pause": "ESCAPE"
  }
}
```

Each action value can be one key name or an array of key names. Supported names include A–Z, SPACE, LEFT, RIGHT, UP, DOWN, SHIFT, CTRL, ENTER and ESCAPE. An action is considered held while any of its bound keys is held. Direct key input remains available alongside action maps.

## Indivo stylesheets (.ivstyle)

A scene can load one or more CSS-like style sheets. Paths are relative to the project root and remain inside the project folder:

```json
{
  "styles": [
    "styles/theme.ivstyle",
    "styles/hud.ivstyle"
  ],
  "objects": []
}
```

The legacy `style_sheets` scene key is also accepted. A single string is accepted as well as an array. Objects can declare a whitespace-separated `class` value:

```json
{
  "id": "score-panel",
  "name": "Score Panel",
  "tag": "hud",
  "class": "panel score primary",
  "components": {
    "Button2D": {},
    "TextRenderer": {
      "font": "assets/fonts/Roboto-Regular.ttf",
      "text": "Score: 0",
      "font_size": 24
    }
  }
}
```

### Selectors and cascade

Supported selectors:

- `*` — every scene object.
- `.class` and compound classes such as `.panel.primary`.
- `#object-id` — exact object ID.
- Component selectors such as `SpriteRenderer`, `TextRenderer`, `Button2D`, `Tilemap2D`, `Canvas2D`, `ParticleEmitter`, and `Rigidbody2D`. Short aliases `sprite`, `text`, `button`, `tilemap`, `canvas`, and `particles` also work.
- Attribute selectors: `[id="..."]`, `[name="..."]`, `[tag="..."]`, `[class="..."]`, `[class~="token"]`, `[component="Button2D"]`, `[visible="true"]`, and `[screen-space="true"]`.
- Button pseudo-classes: `:normal`, `:hover`, `:pressed` / `:active`, `:disabled`, and `:enabled`. Other supported state selectors are `:visible`, `:hidden`, `:screen`, and `:world`.
- Comma-separated selector groups, for example `.panel, #pause-menu`.

The cascade applies lower-specificity rules first, then higher-specificity rules; later rules win when specificity is equal. ID selectors have higher specificity than classes, and classes/pseudo-classes/attributes outrank component selectors. A comma-separated selector group is applied only once to an object, using its most specific matching selector.

Descendant/child combinators (`A B`, `A > B`), sibling selectors, nested selectors, and at-rules such as `@media` are not supported. The scene object model currently has no parent/child hierarchy for CSS combinators.

### CSS variables and colors

Use `:root` for project-wide custom properties and `var(--name)` to reuse them:

```css
:root {
    --accent: #6c8cff;
    --panel: rgba(22, 28, 44, 0.94);
    --muted: hsl(215, 18%, 62%);
}

.panel {
    background-color: var(--panel);
    border-color: var(--accent);
}

.panel-title {
    color: var(--muted);
}
```

Put the `panel-title` class directly on the title object; descendant selectors are not supported.

Accepted color formats:
- Hex: `#RGB`, `#RGBA`, `#RRGGBB`, `#RRGGBBAA`.
- Functions: `rgb()`, `rgba()`, `hsl()`, and `hsla()`, with comma-separated arguments.
- Common names: `black`, `white`, `red`, `green`, `blue`, `yellow`, `orange`, `purple`, `pink`, `gray`, `silver`, `navy`, `teal`, `cyan`, `magenta`, `lime`, and `transparent`.

Block comments (`/* ... */`) are supported.

### Supported properties

| Property | Effect |
|---|---|
| `color` | Changes object fill color and text color when the object has TextRenderer. |
| `fill`, `background`, `background-color` | Changes object background/fill. On buttons, also sets the normal or pseudo-state button color. |
| `text-color`, `font-color` | Changes TextRenderer color. |
| `font-size` | Changes TextRenderer point size using the project's cached font resources. |
| `text-align` | Aligns text left, center, or right inside the object's rectangle. |
| `text-offset-x`, `text-offset-y` | Offsets rendered text in world or screen coordinates. |
| `tilemap-color`, `tilemap-tint` | Tints a Tilemap2D. |
| `button-normal-color`, `button-hover-color`, `button-pressed-color`, `button-disabled-color` | Sets individual Button2D state colors. |
| `opacity` | Multiplies alpha on all styleable colors. Accepts 0–1 or a percentage. |
| `x`, `left`, `y`, `top` | Sets Transform position. |
| `width`, `height`, `min-width`, `max-width`, `min-height`, `max-height` | Changes or constrains Transform size. |
| `rotation`, `transform` | Rotation and transform functions: `rotate()`, `scale()`, `scaleX()`, `scaleY()`, and `translate()`. |
| `z-index`, `sorting-order` | Sets render order. |
| `display`, `visibility` | Shows or hides the object. `display: none` and `visibility: hidden` both hide it. |
| `pointer-events` | `none` disables Button2D pointer hit testing; `auto` enables it. |
| `border`, `border-width`, `border-color`, `border-style` | Draws a solid rectangular outline. Shorthand accepts a width, `solid`, and a color. |
| `outline`, `outline-width`, `outline-color`, `outline-style` | Aliases for the border properties. |
| `box-shadow-color`, `box-shadow-offset-x`, `box-shadow-offset-y`, `box-shadow-blur` | Draws a rectangular drop shadow; blur is approximated with layered translucent rectangles. |

Button pseudo-state rules route `background-color` into the corresponding Button2D color slot; these colors are selected dynamically by the runtime. Other declarations in a pseudo-state rule, such as `border-color` or `opacity`, are applied as ordinary object styles at scene load.

Button pseudo-state example:

```css
.button {
    background-color: #34415f;
    border: 2px solid #7185b8;
}

.button:hover {
    background-color: #526da5;
}

.button:pressed {
    background-color: #24314d;
}

.button:disabled {
    background-color: rgba(85, 91, 104, 0.55);
}
```

For a text object, `color` remains backward-compatible with the original v0.1 behavior and also updates its text color. Use `text-color` to change only the text. Styles are applied when a scene loads; hot reload and per-frame CSS recalculation are not implemented yet.

## Scene

```json
{
  "background": [18, 24, 38],
  "gravity": 900,
  "objects": [
    {
      "name": "Ground",
      "components": {
        "Transform": {
          "position": [0, 620],
          "size": [1280, 100]
        },
        "SpriteRenderer": {
          "color": [65, 78, 95, 255]
        },
        "Rigidbody2D": {
          "body_type": "static"
        },
        "BoxCollider2D": {}
      }
    },
    {
      "name": "Controllable object",
      "components": {
        "Transform": {
          "position": [120, 520],
          "size": [64, 64]
        },
        "SpriteRenderer": {
          "texture": "assets/player.png"
        },
        "SpriteAnimator": {
          "default": "idle",
          "play_on_start": true,
          "animations": {
            "idle": {
              "frame_width": 32,
              "frame_height": 32,
              "frame_count": 4,
              "columns": 4,
              "fps": 6,
              "loop": true
            },
            "run": {
              "frames": [[0, 32, 32, 32], [32, 32, 32, 32], [64, 32, 32, 32]],
              "fps": 12,
              "loop": true
            }
          }
        },
        "Rigidbody2D": {
          "body_type": "dynamic",
          "gravity_scale": 1
        },
        "BoxCollider2D": {},
        "TextRenderer": {
          "font": "assets/fonts/Roboto-Regular.ttf",
          "font_size": 24,
          "text": "Hello, INDIVolp!",
          "color": [255, 255, 255, 255],
          "wrap_width": 0
        },
        "IndivoScript": {
          "source": "scripts/player.indivo"
        }
      }
    }
  ]
}
```

## Components currently implemented

- `Transform3D`: optional three-axis transform with `position`, `rotation` (degrees), and `scale` arrays. Used by 3D mesh objects; it does not replace the 2D `Transform`.
- `MeshRenderer3D`: renders built-in cube, plane, and UV-sphere meshes, or custom triangle geometry supplied through `vertices` and `indices`. Supports RGBA `color`, flat-lighting `ambient`/`diffuse` values, and `visible`. See [3D rendering guide](3D_RENDERING_RU.md) for the scene-level `camera3d` format and examples.

- `Transform`: `position` and `size`, each a two-number array.
- `SpriteRenderer`: optional `texture` path and optional RGBA `color`. If texture is omitted, the object is drawn as a solid rectangle. Supports `source_rect: [x, y, width, height]` for selecting a region from a texture atlas, `rotation` in degrees, `flip_x`, `flip_y`, `visible`, and integer `sorting_order` (lower values render behind higher values). Textures are loaded from the project folder; missing or invalid textures stop loading with a readable error.
- `SpriteAnimator`: optional component for frame-based 2D sprite animation. It requires a `SpriteRenderer.texture` and an `animations` object. An animation can declare explicit `frames` as arrays of `[x, y, width, height]`, or use a regular atlas grid with `frame_width`, `frame_height`, `frame_count`, optional `columns`, `start_x`, and `start_y`. Each animation supports `fps` and `loop`. Component-level `default` selects the initial animation and `play_on_start` controls automatic playback.
- `ParticleEmitter`: optional 2D particle system attached to any object. Supports `emitting`, `rate` (particles/second), `lifetime`, `speed_min`, `speed_max`, `angle` and `spread` (degrees), `gravity_scale`, `size`, `max_particles` (clamped to 1–8192), and RGBA `color`. The emitter origin is the center of its owner object. Script controls are documented in the Indivo gameplay API.
- `Tilemap2D`: optional atlas-backed grid renderer. Requires project-relative `texture`, `tile_width`, `tile_height`, `columns`, `map_width`, `map_height`, and a row-major `tiles` integer array with exactly `map_width * map_height` cells. Tile ID 0 is the first atlas cell, then IDs advance left-to-right and top-to-bottom; `-1` leaves a cell empty. Optional `scale`, RGBA `color`, and `sorting_order` control size, tint, and layer order. Maps are capped at 2,097,152 cells.
- `TilemapCollider2D`: optional static collision geometry for a Tilemap2D. Requires `solid_tiles` (an array of tile IDs that should collide); optional `layer` and `mask` use the same mutual filtering rules as BoxCollider2D. Consecutive solid cells are merged into static rectangular bodies before the physics step. The merged solid rectangle count is capped at 65,536 per tilemap. Tilemap solids participate in blocking physics but are not individual scene objects and do not appear in Physics2D overlap query results.
- `Canvas2D`: optional coordinate mode for an object and its visual components. `mode: "world"` (default) uses the camera and world coordinates. `mode: "screen"` uses window-output pixel coordinates and is unaffected by the camera. This is useful for HUD labels and screen-space buttons.
- `TextRenderer`: optional font-rendered UTF-8 text. Requires a project-relative `font` path to a TrueType/OpenType font file. Supports `text`, `font_size` (6–192), RGBA `color`, and `wrap_width` (0 means line breaks only). Text is anchored at the object's Transform position and rendered through the 2D camera.
- `Button2D`: optional clickable world-space rectangular button. Supports `enabled`, `normal_color`, `hover_color`, `pressed_color`, and `disabled_color`. Hit testing uses the object's Transform rectangle; the uppermost overlapping button by `sorting_order` receives the click. Combine with `TextRenderer` for a labeled button.
- `Rigidbody2D`: `body_type` is `static` or `dynamic`; `gravity_scale`, `mass`, `velocity_x`, `velocity_y`, `restitution`, and `friction` are optional. Mass defaults to 1 and is clamped to 0.001–1,000,000; restitution and friction are clamped to 0–1.
- `BoxCollider2D`: enables axis-aligned box collision and overlap queries. Optional `is_trigger` makes it a non-blocking sensor; optional integer `layer` (default 1) and `mask` (default 4294967295) control which layers can interact. A collision is considered only when both objects' masks include the other object's layer.
- `IndivoScript`: loads an Indivo script from a project-relative `source` path. The runtime calls `start(self)` once and `update(self, dt)` each frame. The interpreter supports conditionals, numeric `for`/ `while` loops, persistent per-object fields, and built-in gameplay APIs described in `INDIVO_GAMEPLAY_API_V0_2.md`.

Objects do not receive movement, physics, collision, or input behavior because of their names. Behavior comes from components.

## Screen-space UI example

A screen-space object uses window-output pixel coordinates. It does not move when the gameplay camera pans or zooms:

```json
{
  "id": "play_button",
  "name": "Play Button",
  "position": [40, 40],
  "size": [240, 64],
  "components": {
    "Canvas2D": { "mode": "screen" },
    "Button2D": {
      "enabled": true,
      "normal_color": [40, 80, 140, 255],
      "hover_color": [60, 110, 180, 255],
      "pressed_color": [25, 55, 100, 255]
    },
    "TextRenderer": {
      "font": "assets/fonts/Roboto-Regular.ttf",
      "font_size": 24,
      "text": "Play",
      "color": [255, 255, 255, 255]
    },
    "IndivoScript": {
      "source": "scripts/play_button.indivo"
    }
  }
}
```

Screen-space coordinates currently use renderer output pixels. Automatic anchors, responsive layout, safe-area handling, and DPI-independent scaling are not yet provided; projects should choose their own coordinates for each target window size.

## Tilemap2D example

A 4×3 level using a 16×16 tile atlas with 8 columns:

```json
{
  "id": "level_tiles",
  "name": "Level Tiles",
  "position": [0, 0],
  "components": {
    "Tilemap2D": {
      "texture": "assets/tiles.png",
      "tile_width": 16,
      "tile_height": 16,
      "columns": 8,
      "map_width": 4,
      "map_height": 3,
      "scale": 2,
      "sorting_order": -10,
      "tiles": [
        0, 0, 0, 0,
        1, 2, 3, 1,
        8, 8, -1, 8
      ]
    }
  }
}
```

The `tiles` array is row-major: the first `map_width` entries are the top row. A tile ID maps to atlas coordinates `(id % columns, floor(id / columns))`. The atlas must contain the selected cell. Use `-1` for transparent empty cells. Add a `TilemapCollider2D` component to make selected tile IDs solid: `"solid_tiles": [0, 1, 2]`. The runtime merges adjacent cells into larger static AABB rectangles. This is a static collision surface; individual tile contacts are not exposed as scene objects.

## 2D camera

The optional scene-level `camera` object defines the world-space center and zoom:

```json
{
  "camera": { "x": 640, "y": 360, "zoom": 1.0 }
}
```

If omitted, the camera is centered on the initial window size at zoom 1, preserving the original runtime view. Zoom is clamped to 0.05–20.0. All world objects are rendered through this camera; physics positions remain in world coordinates.



## 3D-сцены

3D-объекты описываются в том же массиве `objects`, что и 2D. Основные компоненты:

- `Transform3D`: `position`, `rotation` (градусы Эйлера), `scale`.
- `MeshRenderer3D`: меш `cube`, `plane`, `sphere`, `custom` или `obj`; материал, текстура и UV описаны в [руководстве 3D](3D_RENDERING_RU.md).
- `BoxCollider3D` и `SphereCollider3D`: формы коллизий. Объект без коллайдера не участвует в 3D-физике.
- `Rigidbody3D`: динамическое/статическое/кинематическое тело, масса, начальная скорость, гравитация, упругость и трение.

Пример динамической сферы:

```json
{
  "gravity3d": [0, -9.81, 0],
  "camera3d": {
    "position": [4, 3, -7],
    "target": [0, 0, 0],
    "controls": { "enabled": true }
  },
  "objects": [
    {
      "id": "ball",
      "name": "Ball",
      "components": {
        "Transform3D": { "position": [0, 3, 0] },
        "MeshRenderer3D": { "mesh": "sphere", "color": [255, 160, 80, 255] },
        "SphereCollider3D": { "radius": 0.5 },
        "Rigidbody3D": {
          "body_type": "dynamic",
          "mass": 1,
          "gravity_scale": 1,
          "restitution": 0.2,
          "friction": 0.45
        }
      }
    }
  ]
}
```

Для свободного управления камерой доступны **W/S** (вперёд/назад), **A/D** (влево/вправо), **Space/Ctrl** (вверх/вниз), **Shift** (ускорение) и стрелки (поворот). Управление включается через `camera3d.controls.enabled`.

Сцена также может содержать `ambient_light`, массив `lights` (направленные и точечные источники света), а также `backface_culling`. Полное описание 3D-полей, OBJ, UV-текстур и ограничений смотри в [документации 3D](3D_RENDERING_RU.md).

## Current limitations

This is an early 2D runtime foundation, not the finished editor or full engine. Implemented rendering includes project-relative textures, atlas source regions, frame-based 2D sprite animations, draw sorting, rotation, flipping, alpha tinting, and a movable/zoomable 2D camera. The 2D physics module integrates dynamic bodies, resolves axis-aligned side, floor, and ceiling contacts against static colliders, supports trigger-only overlaps, mutual collision layer/mask filtering, restitution, friction, adaptive substeps to reduce tunnelling, and merged static tilemap collision rectangles. Repeated project-relative image paths share a cached SDL texture for the lifetime of the runtime. Particle emitters support continuous emission, scripted bursts, gravity, lifetime fade, and per-emitter particle caps. Dynamic-to-dynamic AABB contacts use mass-weighted positional correction and restitution/friction impulses. They are resolved after body integration and do not have a continuous-collision guarantee. Polygon/circle shapes, one-way platforms, joints, and a full contact callback lifecycle are not implemented. Indivo scripts are executed by the runtime. Remaining major gaps include advanced UI layout/anchors/canvas scaling and keyboard navigation, advanced audio/music, advanced 3D GPU rendering and PBR materials, skeletal animation, complete 3D editor workflows, scene editing, and the visual editor.
