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
- `SpriteRenderer`: optional `texture` path and optional RGBA `color`. If texture is omitted, the object is drawn as a solid rectangle. Textures are loaded from the project folder; missing or invalid textures stop loading with a readable error.
- `Rigidbody2D`: `body_type` is `static` or `dynamic`; `gravity_scale`, `velocity_x`, and `velocity_y` are optional.
- `BoxCollider2D`: enables the current axis-aligned box collision handling.
- `KeyboardController`: configurable `left`, `right`, `jump`, `move_speed`, and `jump_speed`. Supported key names: A, D, W, S, SPACE, LEFT, RIGHT, UP, DOWN.

Objects do not receive movement, physics, collision, or input behavior because of their names. Behavior comes from components.

## Current limitations

This is an early 2D runtime foundation, not the finished editor or full engine. Collision handling is currently a basic axis-aligned static-platform response. The `scripts/` directory is reserved; a general-purpose scripting language/runtime is not implemented yet. 3D rendering, animation, joints, materials, scene editing, and a visual editor are not implemented yet.
