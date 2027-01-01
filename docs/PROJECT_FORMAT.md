# INDIVolp project format (runtime v0.3)

A project is an ordinary folder. The runtime reads `project.json`, then loads the scene named by `entry_scene`.

```text
MyProject/
├── project.json
├── exprsettigs.json
├── scenes/
│   └── main.scene.json
├── assets/
└── scripts/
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
        "KeyboardController": {
          "left": "LEFT",
          "right": "RIGHT",
          "jump": "SPACE",
          "move_speed": 260,
          "jump_speed": 520
        }
      }
    }
  ]
}
```

## Components currently implemented

- `Transform`: `position` and `size`, each a two-number array.
- `SpriteRenderer`: optional `texture` path and optional RGBA `color`. If texture is omitted, the object is drawn as a solid rectangle. Supports `source_rect: [x, y, width, height]` for selecting a region from a texture atlas, `rotation` in degrees, `flip_x`, `flip_y`, `visible`, and integer `sorting_order` (lower values render behind higher values). Textures are loaded from the project folder; missing or invalid textures stop loading with a readable error.
- `SpriteAnimator`: optional component for frame-based 2D sprite animation. It requires a `SpriteRenderer.texture` and an `animations` object. An animation can declare explicit `frames` as arrays of `[x, y, width, height]`, or use a regular atlas grid with `frame_width`, `frame_height`, `frame_count`, optional `columns`, `start_x`, and `start_y`. Each animation supports `fps` and `loop`. Component-level `default` selects the initial animation and `play_on_start` controls automatic playback.
- `Rigidbody2D`: `body_type` is `static` or `dynamic`; `gravity_scale`, `velocity_x`, and `velocity_y` are optional.
- `BoxCollider2D`: enables the current axis-aligned box collision handling.
- `KeyboardController`: configurable `left`, `right`, `jump`, `move_speed`, and `jump_speed`. Supported key names: A, D, W, S, SPACE, LEFT, RIGHT, UP, DOWN.

Objects do not receive movement, physics, collision, or input behavior because of their names. Behavior comes from components.

## 2D camera

The optional scene-level `camera` object defines the world-space center and zoom:

```json
{
  "camera": { "x": 640, "y": 360, "zoom": 1.0 }
}
```

If omitted, the camera is centered on the initial window size at zoom 1, preserving the original runtime view. Zoom is clamped to 0.05–20.0. All world objects are rendered through this camera; physics positions remain in world coordinates.

## Current limitations

This is an early 2D runtime foundation, not the finished editor or full engine. Collision handling is currently a basic axis-aligned static-platform response. The `scripts/` directory is reserved; a general-purpose scripting language/runtime is not implemented yet. 3D rendering, animation, joints, materials, scene editing, and a visual editor are not implemented yet.
