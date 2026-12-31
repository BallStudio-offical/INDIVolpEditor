# Indivo language — runtime slice v0.1

Indivo is the project scripting layer. The first runtime slice deliberately combines three familiar forms instead of claiming to implement all of Python, Luau, or CSS.

## Attach a script

Add a component to an object in its scene description:

```json
"IndivoScript": {
  "source": "scripts/player.indivo"
}
```

The path is relative to the project root and cannot escape the project folder. Every object can have its own script. The runtime does not look for special object names.

## Python-like script form

```python
def start(self):
    self.velocity_x = 0

def update(self, dt):
    direction = Input.axis("LEFT", "RIGHT")
    self.velocity_x = direction * 260
    if Input.just_pressed("SPACE") and self.is_on_floor:
        self.velocity_y = -520
```

The initial interpreter supports local variables, numbers, strings, booleans, arithmetic, comparisons, `and`/`or`/`not`, assignment and `if`/`elif`/`else` blocks.

## Luau-like form

The same callback can use Luau-shaped blocks:

```lua
function update(self, dt)
    local direction = Input.axis("LEFT", "RIGHT")
    self.velocity.x = direction * 260
    if Input.just_pressed("SPACE") and self.grounded then
        self.velocity.y = -520
    end
end
```

The current Luau-shaped subset supports `function`, `local`, `if/then/elseif/else/end`, Lua booleans, and `~=`. It is not a full Luau VM.

## Object API

- `self.x`, `self.y`, `self.position.x`, `self.position.y`
- `self.width`, `self.height`
- `self.velocity_x`, `self.velocity_y`, `self.velocity.x`, `self.velocity.y`
- `self.grounded`, `self.is_grounded`, `self.is_on_floor` (read-only)
- `dt` or `delta_time`

## Input and math API

- `Input.is_key_down("A")`
- `Input.just_pressed("SPACE")`
- `Input.axis("LEFT", "RIGHT")` — returns -1, 0, or 1
- `Math.abs(value)`, `Math.min(a, b)`, `Math.max(a, b)`
- `print(...)`

Supported key names include A–Z, SPACE, LEFT, RIGHT, UP, DOWN, SHIFT, CTRL, ENTER and ESCAPE.

## CSS-like styles

Set a class on a scene object and list style files at scene level:

```json
{
  "styles": ["styles/game.ivstyle"],
  "objects": [
    { "name": "Actor", "class": "player", "components": {} }
  ]
}
```

A style file uses a CSS-like subset:

```css
.player {
    color: #FFBE41;
    opacity: 1;
}
```

Selectors: `.class` and `*`. Properties: `color`, `fill`, `background-color`, `opacity`. Style files are project-relative and cannot escape the project root.

## Current limitations

This is a working first slice, not the finished language specification. Loops, user-defined helper functions, tables, classes, modules, async, static typing, full Luau compatibility, full Python compatibility, CSS layout/selectors, and script compilation are not implemented yet. The interpreter reports unsupported syntax instead of silently pretending it ran.
