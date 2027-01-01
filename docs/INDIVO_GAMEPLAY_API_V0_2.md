# Indivo gameplay API v0.2

This document describes the gameplay-facing API currently implemented in the C++ runtime. It is an early, deliberately bounded scripting environment, not full Python, Luau, or a full physics engine.

## Attaching scripts

Attach one script per object through a scene component:

```json
"IndivoScript": {
  "source": "scripts/player.indivo"
}
```

The path is relative to the project root and is checked so it cannot escape the project folder.

The runtime calls:
- `start(self)` once when the script instance is first updated.
- `update(self, dt)` each frame.

## Object state

Built-in properties:
- `self.id` — stable object id.
- `self.name` — display name.
- `self.tag` — gameplay tag.
- `self.x`, `self.y`, `self.position.x`, `self.position.y`.
- `self.width`, `self.height`.
- `self.velocity_x`, `self.velocity_y`, `self.velocity.x`, `self.velocity.y`.
- `self.grounded`, `self.is_grounded`, `self.is_on_floor` — read-only contact state.
- `dt`, `delta_time`, `Time.delta` — frame duration in scaled game time.
- `Time.elapsed` — elapsed scaled game time in seconds.
- `Time.real_delta`, `Time.real_elapsed` — unscaled wall-clock frame delta and elapsed time.
- `Time.scale` — readable/assignable time scale, clamped to 0–8. 0 pauses game-time systems; 0.5 slows them to half speed; 2 doubles speed.
- `Time.is_paused` — true when time scale is zero.

Unknown `self.some_field` fields are persistent per-object script variables. They are useful for score, health, ammunition-free game counters, states, and cooldown flags:

```python
def start(self):
    self.score = 0
    self.health = 3

def update(self, dt):
    if Input.just_pressed("SPACE"):
        self.score += 10
```

Persistent fields currently support numbers, booleans, and strings. They are not arrays or general dictionaries. Local variables inside a callback are recreated for each callback invocation.

## Input API

Keyboard:
- `Input.is_key_down("A")`
- `Input.just_pressed("SPACE")` — true only on the press frame.
- `Input.just_released("SPACE")` — true only on the release frame.
- `Input.axis("LEFT", "RIGHT")` — returns -1, 0, or 1.

Configurable actions are declared in the project's `settings.json` under `input_actions`. One action can be bound to one key or multiple keys:

```json
"input_actions": {
  "move_left": ["A", "LEFT"],
  "move_right": ["D", "RIGHT"],
  "jump": ["SPACE", "W"]
}
```

Indivo action functions:
- `Input.action_down("move_left")` — true while any key bound to the action is held.
- `Input.action_just_pressed("jump")` — true only on the first frame a bound key is pressed.
- `Input.action_just_released("jump")` — true only on the frame all currently held action keys have been released from the previous down state.
- `Input.action_axis("move_left", "move_right")` — returns -1, 0, or 1.

Direct key input and action maps can be used together. Unknown action names return false.

Mouse:
- `Input.mouse_down()` — left mouse button held (backward-compatible).
- `Input.just_mouse_pressed()`, `Input.just_mouse_released()` — left mouse press/release edges (backward-compatible).
- `Input.mouse_button_down("RIGHT")` — check a named button: `LEFT`, `RIGHT`, `MIDDLE`, `X1`, or `X2`. `LMB`, `RMB`, `MMB`, `BACK`, and `FORWARD` are accepted aliases.
- `Input.just_mouse_button_pressed(button)`, `Input.just_mouse_button_released(button)` — detect the press/release edge for any supported mouse button.
- `Input.mouse_x`, `Input.mouse_y` — screen-space mouse position.
- `Input.mouse_wheel_x`, `Input.mouse_wheel_y` — wheel movement accumulated during the current frame.
- `Input.mouse_world_x`, `Input.mouse_world_y` — mouse position converted into world coordinates using the active 2D camera.

Key names supported by the current input mapper include A–Z, SPACE, LEFT, RIGHT, UP, DOWN, SHIFT, CTRL, ENTER and ESCAPE.

## Loops

Python-like range loop:

```python
for index in range(0, 5):
    print("item", index)
```

Luau-shaped numeric loop:

```lua
for index = 1, 5 do
    print("item", index)
end
```

While loop:

```python
while self.health > 0:
    self.health -= 1
```

Loops are capped at 10,000 iterations per script execution. Hitting the limit raises a runtime error instead of locking the game forever. A `for` loop currently supports numeric `range(start, stop[, step])`; general collection iteration is not implemented. Luau numeric loop bounds are inclusive; Python-style range uses an exclusive stop, matching Python.

## Time scale and pause

Game-time systems use scaled delta: physics, sprite animation, particles, timers and `Time.elapsed`. Input and script updates continue while paused, so a script can resume the game. Audio playback is updated in real time and continues while game time is paused.

```python
def update(self, dt):
    if Input.just_pressed("P"):
        if Time.is_paused:
            Time.resume()
        else:
            Time.pause()

    if Input.is_key_down("RIGHT"):
        self.x += 220 * dt

    # Wall-clock time can be used for UI clocks while paused.
    self.real_seconds = Time.real_elapsed
```

API:
- `Time.scale` and `Time.set_scale(value)` — set 0–8x game speed.
- `Time.pause()` — set game speed to zero.
- `Time.resume()` — restore normal speed (1x) when paused.
- `Time.delta` / `Time.elapsed` — scaled game time.
- `Time.real_delta` / `Time.real_elapsed` — unscaled time.

## Collision and trigger queries

Every object with a `BoxCollider2D` participates in AABB overlap detection when the collision masks allow the pair to interact. Use `is_trigger: true` for overlap-only interaction that never blocks a moving body.

Example component:

```json
"BoxCollider2D": {
  "is_trigger": true,
  "layer": 2,
  "mask": 1
}
```

An object can have a tag in the scene JSON:

```json
{
  "id": "gold_coin",
  "name": "Gold Coin",
  "tag": "coin",
  "components": {}
}
```

Collision query functions:
- `Physics2D.overlaps("object_id")` — currently overlapping this object?
- `Physics2D.overlaps_tag("coin")` — overlapping any object with this tag?
- `Physics2D.first_overlapping_tag("coin")` — id of the first matching overlap, or an empty string.
- `Physics2D.just_entered("object_id")` — overlap began this frame.
- `Physics2D.just_entered_tag("coin")` — a matching tagged overlap began this frame.
- `Physics2D.just_exited("object_id")` — an overlap with this object ended this frame, including when the other object was removed.
- `Physics2D.just_exited_tag("hazard")` — an overlap with any object carrying this tag ended this frame.
- `Physics2D.overlap_count()` — number of current overlaps.
- `Physics2D.raycast_id(x, y, dx, dy, max_distance[, layer_mask])` — ID of the nearest collider hit, or an empty string.
- `Physics2D.raycast_distance(...)` — distance to the nearest hit, or `-1` when there is no hit.
- `Physics2D.raycast_x(...)`, `Physics2D.raycast_y(...)` — world-space hit point; zero when there is no hit.
- `Physics2D.raycast_normal_x(...)`, `Physics2D.raycast_normal_y(...)` — hit surface normal; zero when there is no hit.
 
Ray directions are normalized internally, and distance is measured in world units. The optional mask defaults to all layers. Raycasts inspect AABB colliders, including trigger colliders. A ray beginning inside a collider reports distance 0 and a zero normal.

Example: Dynamic bodies resolve against static colliders on the horizontal and vertical axes, including side walls, floors and ceilings. The solver uses adaptive substeps to reduce tunnelling but does not guarantee continuous collision detection at every speed. Dynamic-to-dynamic solid resolution, polygon and circle shapes, one-way platforms, joints, and a full contact event system are not implemented yet. Collision pairs are filtered mutually: A's mask must include B's layer and B's mask must include A's layer.

```python
def update(self, dt):
    hit_id = Physics2D.raycast_id(self.x, self.y, 1, 0, 300)
    if hit_id != "":
        distance = Physics2D.raycast_distance(self.x, self.y, 1, 0, 300)
        print("Obstacle:", hit_id, "distance:", distance)
```

These are AABB queries, not a complete collision engine.
## Collision materials and layers

`Rigidbody2D` supports optional `mass` (default 1, clamped to 0.001–1,000,000), `restitution`, and `friction` (both in the range 0–1). Mass controls how much a dynamic body responds to an impact. Restitution controls the bounce at a solid contact; friction reduces tangent velocity at contact. A value of 0 is the default for restitution and friction.

`BoxCollider2D` supports:
- `is_trigger`: overlap-only sensor; never blocks movement.
- `layer`: unsigned 32-bit layer bit value, default 1.
- `mask`: unsigned 32-bit bit mask of layers this collider can interact with, default `4294967295` (all bits).

Both colliders must accept each other for an interaction. For example, a player on layer 1 with mask 2 interacts with a sensor on layer 2 only when the sensor's mask includes layer 1.

```json
{
  "components": {
    "Rigidbody2D": {
      "body_type": "dynamic",
      "mass": 2.0,
      "restitution": 0.35,
      "friction": 0.15
    },
    "BoxCollider2D": {
      "layer": 1,
      "mask": 3
    }
  }
}
```

The current solver resolves dynamic-to-static axis-aligned box contacts on the left, right, top and bottom. It uses adaptive time substeps to reduce tunnelling. Dynamic-to-dynamic solid contacts and a formal continuous-collision guarantee are not provided.

## Rigidbody2D control from scripts

The owning object's rigidbody state is available as `self.velocity_x`, `self.velocity_y`, and `self.mass`. `self.has_rigidbody` reports whether the object has a Rigidbody2D component. Velocity fields can be assigned directly.

- `Rigidbody2D.add_force(x, y)` — add force for this frame; velocity changes by `force * dt / mass`. Call each update while the force should remain active.
- `Rigidbody2D.apply_impulse(x, y)` — apply an instantaneous impulse; velocity changes by `impulse / mass`.
- `Rigidbody2D.set_velocity(x, y)` — set linear velocity directly.

The same functions are available under `Physics2D.add_force`, `Physics2D.apply_impulse`, and `Physics2D.set_velocity`. These commands require the current object to have a dynamic Rigidbody2D. They do not operate on a different object by ID.

```python
def update(self, dt):
    if Input.just_pressed("SPACE") and self.grounded:
        Rigidbody2D.apply_impulse(0, -self.mass * 420)

    if Input.is_key_down("D"):
        Rigidbody2D.add_force(900, 0)
```

## Spawning and deleting objects

Define reusable object templates in the scene's top-level `prefabs` object:

```json
{
  "prefabs": {
    "coin": {
      "name": "Coin",
      "tag": "coin",
      "components": {
        "Transform": {
          "position": [0, 0],
          "size": [20, 20]
        },
        "SpriteRenderer": {
          "color": [255, 220, 75]
        },
        "BoxCollider2D": {
          "is_trigger": true
        }
      }
    }
  }
}
```

Spawn a new instance:

```python
coin_id = Scene.spawn("coin", 400, 300)
```

API:
- `Scene.spawn(prefab_id, x, y)` — queue a new instance and return its generated id.
- `Scene.exists(object_id)` — check whether an object exists.
- `Scene.destroy(object_id)` — queue an object for deletion.
- `Scene.destroy()` or `self.destroy()` — queue the current object for deletion.

Spawns and deletions are deferred until all current object scripts have finished updating. This avoids invalidating object/script references while the runtime is iterating over the scene.

Additional scene query and bulk operations:
- `Scene.find_by_tag(tag)` — return the first non-pending object ID with this tag, or an empty string.
- `Scene.find_by_name(name)` — return the first non-pending object ID with this exact name, or an empty string.
- `Scene.get_name(object_id)` / `Scene.get_tag(object_id)` — return the object's name or tag, or an empty string if it does not exist or is pending deletion.
- `Scene.count_tag(tag)` — count active objects with this tag.
- `Scene.destroy_tag(tag)` — queue all active objects with this tag for deletion and return the number queued. Deletion is applied after the current script-update pass.

Example:

```python
def update(self, dt):
    enemies = Scene.count_tag("enemy")
    if enemies == 0:
        Scene.change_scene("scenes/victory.scene.json")

    if Input.just_pressed("K"):
        enemy_id = Scene.find_by_tag("enemy")
        if enemy_id != "":
            print("Removing:", Scene.get_name(enemy_id))
            Scene.destroy(enemy_id)
```

Searches are linear in the current scene object list. Results are project data-driven; there is no special-case behavior for the sample names above.

## Scene changes

```python
if Input.just_pressed("N"):
    Scene.change_scene("scenes/level2.scene.json")
```

`Scene.load(path)` is an alias for `Scene.change_scene(path)`. The path must be relative to the project root and remain inside it. The transition is applied after the current script-update pass. The new scene is parsed, its objects instantiated, and its styles applied. Active audio voices are stopped during the transition.

## Timers

Timers are named and owned by the object whose script calls them:

```python
if Timer.every("spawn-coin", 2.5):
    Scene.spawn("coin", Random.range(100, 1100), 550)

if Timer.after("intro-delay", 1.0):
    print("One-time action")
```

- `Timer.every(key, seconds)` — first becomes true after the interval, then repeats.
- `Timer.after(key, seconds)` — becomes true once after the interval, then stays false.
- Timers survive between frames while their object remains alive.
- Timers are reset when a scene is unloaded or the object is deleted.

## Sprite animation and rendering controls

Attach `SpriteRenderer` with a project-relative `texture` path. It supports:
- `source_rect: [x, y, width, height]` to select one frame or tile from a sprite sheet.
- `rotation` in degrees, `flip_x`, `flip_y`, `visible`, and RGBA `color`.

For named frame animations, add a `SpriteAnimator` component. It supports explicit frame rectangles or regular atlas grids. Scripts can control the active animation:

```python
def start(self):
    Sprite.play("idle")

def update(self, dt):
    if Input.is_key_down("RIGHT"):
        Sprite.play("run")
        Sprite.flip_x(false)
    elif Input.is_key_down("LEFT"):
        Sprite.play("run")
        Sprite.flip_x(true)
    else:
        Sprite.play("idle")
```

Available functions:
- `Sprite.play(name)` — select and start an animation; returns false if the name is not configured on this object.
- `Sprite.stop()` — stop playback on the current frame.
- `Sprite.set_frame(index)` — select a zero-based frame in the active animation and stop playback.
- `Sprite.flip_x(bool)`, `Sprite.flip_y(bool)` — mirror the rendered sprite.
- `Sprite.set_rotation(degrees)` — set sprite rotation.
- `Sprite.set_visible(bool)` — show or hide the sprite.

An object without `SpriteAnimator` can still render a static texture and use flip, rotation, and visibility controls. Animation data belongs to each object; no special object names are required.

## Particle emitters

Add a `ParticleEmitter` component to an object to create a continuous effect. All settings are optional:

```json
"ParticleEmitter": {
  "emitting": true,
  "rate": 24,
  "lifetime": 0.8,
  "speed_min": 35,
  "speed_max": 90,
  "angle": -90,
  "spread": 60,
  "gravity_scale": 0.25,
  "size": 5,
  "max_particles": 300,
  "color": [255, 190, 80, 255]
}
```

The emitter is positioned at the center of its owner object. Angles are in degrees; `-90` points upward in the 2D screen coordinate system. The emitter automatically generates particles at `rate` particles per second while `emitting` is true. Each particle moves independently, is affected by the configured gravity scale, fades as its lifetime ends, and is removed when its lifetime expires. The maximum is clamped to 1–8192 particles per emitter.

Control an attached emitter from that object's script:

```python
def start(self):
    Particles.set_emitting(false)

def update(self, dt):
    if Input.just_pressed("SPACE"):
        Particles.burst(24)
    if Input.just_pressed("E"):
        Particles.set_emitting(true)
    if Input.just_pressed("Q"):
        Particles.set_emitting(false)
    if Input.just_pressed("C"):
        Particles.clear()
```

Available functions:
- `Particles.burst(count)` — emit up to `count` particles immediately at the owner object's center, respecting the particle cap.
- `Particles.set_emitting(bool)` — enable or pause continuous emission.
- `Particles.set_rate(rate)` — change continuous emission rate (0–10000 particles/second).
- `Particles.clear()` — remove all current particles and reset the emission accumulator.

These functions require the calling object to have a `ParticleEmitter` component. Particles are visual effects, not scene objects: they do not have colliders, scripts, IDs, or independent scene lifecycles.

## 2D camera

The scene-level camera uses world-space center coordinates. Its defaults preserve the original view: window center and zoom 1.

```python
def start(self):
    Camera.set_position(640, 360)
    Camera.set_zoom(1.25)

def update(self, dt):
    if Input.is_key_down("D"):
        Camera.move(250 * dt, 0)
```

Camera API:
- `Camera.x`, `Camera.y`, `Camera.zoom` — readable and assignable camera properties.
- `Camera.set_position(x, y)` — set the world-space camera center.
- `Camera.move(dx, dy)` — move the camera by a world-space offset.
- `Camera.set_zoom(value)` — set zoom; values are clamped to 0.05–20.
- `Input.mouse_world_x`, `Input.mouse_world_y` — convert mouse position from screen space to world space.

Camera transforms affect rendering and mouse world coordinates. Object transforms and physics remain in world coordinates.



## 3D gameplay API

3D-функции работают на объектах, у которых есть компонент `MeshRenderer3D`. Для доступа к физике объекту дополнительно нужен `BoxCollider3D` или `SphereCollider3D`. Сценарий по-прежнему подключается обычным `IndivoScript`.

### Transform3D

- `Transform3D.set_position(x, y, z)` — установить мировую позицию.
- `Transform3D.move(dx, dy, dz)` — переместить объект на вектор.
- `Transform3D.set_rotation(x, y, z)` — установить углы Эйлера в градусах.
- `Transform3D.rotate(dx, dy, dz)` — добавить углы поворота.
- `Transform3D.set_scale(x, y, z)` — установить масштаб по осям.

### MeshRenderer3D

- `MeshRenderer3D.set_visible(value)` — показать/скрыть 3D-меш без удаления объекта из сцены.

### Rigidbody3D

Работают только на динамическом теле с 3D-коллайдером:
- `Rigidbody3D.add_force(x, y, z)` — сила, учитывающая массу и текущий `dt`.
- `Rigidbody3D.apply_impulse(x, y, z)` — мгновенный импульс, учитывающий массу.
- `Rigidbody3D.set_velocity(x, y, z)` — установить скорость.

### Physics3D

- `Physics3D.overlaps(object_id)` — проверить пересечение тела скрипта с другим телом по ID или имени.
- `Physics3D.overlap_count()` — число контактов тела скрипта в текущем кадре.

### Camera3D

- `Camera3D.set_position(x, y, z)` — задать позицию, сохранив направление взгляда.
- `Camera3D.move(dx, dy, dz)` — сдвинуть позицию и точку взгляда вместе.
- `Camera3D.look_at(x, y, z)` — указать точку взгляда.
- `Camera3D.set_fov(degrees)` — угол обзора в диапазоне 10–150 градусов.

Пример скрипта, вращающего 3D-объект и подбрасывающего его по нажатию пробела:

```python
def start(self):
    self.spin_speed = 45

def update(self, dt):
    Transform3D.rotate(0, self.spin_speed * dt, 0)
    if Input.just_pressed("SPACE"):
        Rigidbody3D.apply_impulse(0, 3, 0)

    if Physics3D.overlaps("floor"):
        print("Touching the floor")
```

Скриптовые API используют обычные мировые координаты. Поворот коробочного коллайдера пока не учитывается физическим решателем: коробки коллидируют как axis-aligned bounding boxes (AABB). Подробности и JSON-компоненты приведены в [документации 3D](3D_RENDERING_RU.md).

## Audio

The current audio layer uses SDL3's built-in audio streams; no separate mixer dependency is required for the implemented WAV path.

Load and play a WAV file from the project:

```python
Audio.play("assets/audio/coin.wav", 0.8)
```

Procedural tone, useful for simple effects without an audio asset:

```python
Audio.tone(880, 0.12, 0.25)
```

Other functions:
- `Audio.stop_all()` — stop active sounds.
- `Audio.set_volume(0.5)` — change master volume.

File playback currently supports WAV through SDL_LoadWAV. MP3, OGG, streamed music, looping music controls, audio buses, spatial attenuation and per-object 3D audio are not implemented yet. Multiple audio streams can be bound to the same SDL playback device; SDL mixes the bound streams.

Audio is optional at startup. If no playback device exists, the rest of the game can still run silently; attempting to play sound reports an audio-device error.

## Text and button UI

A text object uses the `TextRenderer` component with a font file stored inside the project:

```json
"TextRenderer": {
  "font": "assets/fonts/Roboto-Regular.ttf",
  "font_size": 24,
  "text": "Press the button",
  "color": [255, 255, 255, 255],
  "wrap_width": 0
}
```

The font is loaded from a project-relative path and shared through the runtime font cache. Text is UTF-8, anchored at the object's Transform position, and rendered through the 2D camera. `wrap_width: 0` wraps only on newline characters; a positive value sets a maximum line width in pixels.

A clickable object uses `Button2D`. Its Transform rectangle is the hit area:

```json
"Button2D": {
  "enabled": true,
  "normal_color": [55, 75, 110, 255],
  "hover_color": [75, 105, 155, 255],
  "pressed_color": [35, 50, 80, 255],
  "disabled_color": [70, 70, 75, 160]
}
```

Combine `Button2D` and `TextRenderer` on the same object to make a labeled button. When buttons overlap, the one with the highest `sorting_order` is the input target; for equal values, the later object in scene order is on top.

Button API:
- `UI.is_hovered()` — pointer currently inside this enabled button.
- `UI.is_pressed()` — this button owns the pointer press and the left mouse button is held.
- `UI.just_clicked()` — left mouse button was pressed while this button was the topmost hit target.
- `UI.just_released()` — the press that belonged to this button was released; this still fires if the pointer moved outside before release.
- `UI.set_enabled(bool)` — enable or disable this button.

Text API (requires `TextRenderer` on the calling object):
- `UI.set_text(text)` — change the displayed text.
- `UI.set_text_color(r, g, b[, a])` — change text color; channels are 0–255.
- `UI.set_wrap_width(width)` — change wrap width; 0 disables automatic wrapping.

Example button script:

```python
def start(self):
    self.label = "Start game"

def update(self, dt):
    if UI.just_clicked():
        UI.set_text("Loading...")
        Scene.change_scene("scenes/level1.scene.json")
```

The current UI foundation provides text and rectangular pointer buttons. It does not yet include a full canvas/layout system, anchors, automatic resolution scaling, keyboard/gamepad focus navigation, sliders, text input fields, or a visual UI editor.

## Persistent save data

The runtime stores persistent data inside the project at `user_data/save.json`. The directory and file are created when data is flushed. Values are shared by scripts and survive a normal game restart. Supported values are numbers, booleans, and strings.

```python
def start(self):
    self.coins = Save.get("coins", 0)
    self.player_name = Save.get("player_name", "Player")
    self.music_enabled = Save.get("music_enabled", true)

def update(self, dt):
    if Input.just_pressed("C"):
        self.coins += 10
        Save.set("coins", self.coins)
        Save.flush()
```

API:
- `Save.get(key[, fallback])` — read a value; returns the fallback (default 0) when the key is missing.
- `Save.set(key, value)` — store a number, boolean, or string. Keys must contain 1–256 characters.
- `Save.has(key)` — check whether a key exists.
- `Save.delete(key)` — remove a key; returns whether it existed.
- `Save.clear()` — remove all saved keys.
- `Save.flush()` — write pending changes to disk. The runtime also flushes pending changes during normal shutdown.

Do not call `Save.flush()` every frame. Update values when gameplay changes them and flush at checkpoints, menus, or other deliberate save points. Save data is project-local; it is not automatically synchronized across devices or uploaded to a server.

## Math and random values

- `Math.abs(x)`
- `Math.min(a, b)`, `Math.max(a, b)`
- `Math.clamp(value, min, max)`
- `Math.lerp(a, b, t)`
- `Math.floor(x)`, `Math.ceil(x)`, `Math.round(x)`
- `Math.sqrt(x)`, `Math.sin(x)`, `Math.cos(x)`, `Math.tan(x)`
- `Math.atan(x)`, `Math.atan2(y, x)`, `Math.pow(base, exponent)`, `Math.exp(x)`, `Math.log(x)`
- `Math.sign(x)`, `Math.distance(x1, y1, x2, y2)`
- `Math.move_towards(current, target, max_delta)`, `Math.smoothstep(edge0, edge1, value)`
- `Math.deg_to_rad(degrees)`, `Math.rad_to_deg(radians)`
- `Math.pi`
- `Random.range(min, max)` — floating-point sample.
- `Random.integer(min, max)` — inclusive integer sample.
- `Random.boolean()` — random boolean.

Angles for trigonometric functions use radians.

## Example: collecting a coin

```python
def start(self):
    self.score = 0

def update(self, dt):
    if Physics2D.just_entered_tag("coin"):
        coin_id = Physics2D.first_overlapping_tag("coin")
        if coin_id != "":
            Scene.destroy(coin_id)
            self.score += 10
            Audio.tone(880, 0.1, 0.25)
            print("Score:", self.score)
```

## Current limits

Indivo is still a small built-in interpreter:
- No user-defined helper functions beyond `start` and `update`.
- No general arrays, tables, dictionaries, or user classes.
- No modules or imports.
- No `break` / `continue` yet.
- No async tasks.
- Persistent `self` fields only support numbers, booleans, and strings.
- No automatic type checker or bytecode/native compilation.
- Scene objects are still described in JSON rather than created through a visual editor.

The runtime API is intended to be project-driven and universal. No API in this document relies on special names such as Player, Coin, or Enemy; those names are only sample ids, tags, or prefab keys chosen by a project.
