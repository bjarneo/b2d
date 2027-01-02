# Game states, cameras, saves, ECS, AI, and animation

b2d keeps every higher-level gameplay system optional so you pick only what your game needs inside `while g.next()`.

## State stack, transitions, fixed timestep, timers, and clocks

```blood
let stack = b2d.StateStack.new()
stack.push(1, "play", false, true)
stack.push(2, "pause", true, true)
let clock = b2d.FixedClock.new(60)
let ui_clock = b2d.Clock.new()
let cd = b2d.Cooldown.new(0.75)
let ticks = clock.step(g.dt())
let ui_dt = ui_clock.advance(g.dt())
cd.tick(ui_dt)
let _ = (stack.should_draw(1), stack.should_update(1), ticks, clock.alpha(), cd.ready())
```

- `StateStack` tracks overlays (`overlay: true`) and pause boundaries (`pauses_below: true`), and runs timed `Fade`, `WipeLeft`, `WipeRight`, and `Iris` transitions with `transition_replace`, `transition_push`, `transition_pop`, `update`, and `draw_transition`.
- `FixedClock` shares one fixed timestep across game logic, `World.tick`, `World3.tick`, and `Replay`, exposing `clock.alpha()` for smooth render interpolation (`w.set_alpha(clock.alpha())`).
- `Timer.after`, `Timer.every`, `Cooldown`, and `TimerBank` manage one-shot delays, intervals, and named timers.

## Cameras and split-screen

```blood
let cam = b2d.Camera2D.at(0.0, 0.0)
cam.set_dead_zone(80.0, 60.0)
cam.set_bounds(0.0, 0.0, 2000.0, 1200.0)
cam.look_ahead = 0.25
cam.follow(player_x, player_y, 0.0, 0.0, g.width(), g.height(), g.dt())
let views = b2d.split_screen(.Vertical2, g.width(), g.height(), 4.0)
let _ = (cam.x, views.len())
```

- Use `CameraShake` on both 2D and 3D cameras (`offset_2d`, `apply_3d`), and `CameraBlend2D` or `CameraBlend3D` to transition smoothly between cameras.
- Each `SplitView` clips drawing with `begin` and `end`, tests input containment with `contains`, and maps mouse or touch positions with `local_point` and `world_point`.

## Structured versioned saves, backups, and checkpoints

Set `Setup.id` to keep saves independent of `Setup.title`. Use `SaveData` for checksummed structured files with schema migrations and automatic `.bak` recovery.

```blood
let data = b2d.SaveData.new(1)
data.set_int("score", score.to_i64())
data.set_text("hero", name)
data.migrate_to(2, [b2d.MigrationStep.DefaultInt { from_version: 1, key: "coins", value: 0 }])
let encoded = data.encode()
let _ = encoded.len()
```

- `g.save_structured(name, data)` writes a `.bak` copy of the previous valid save before atomically replacing the primary file.
- `g.load_structured(name)` verifies the FNV-1a checksum and automatically falls back to `.bak` if the primary save is missing or damaged.
- `g.save_checkpoint(slot, data, max_keep)` and `g.load_checkpoint(slot)` keep rolling verified checkpoints.

## Optional ECS, object pools, and parent-child transforms

```blood
let reg = b2d.EntityRegistry.new()
let e = reg.spawn()
let pos: b2d.ComponentStore<b2d.V3> = b2d.ComponentStore.new()
let hp: b2d.ComponentStore<i32> = b2d.ComponentStore.new()
pos.set(e, b2d.v3(1.0, 0.0, 2.0))
hp.set(e, 100)
let hits = b2d.query2(pos, hp)
let tree = b2d.TransformTree.new()
let root = tree.add(b2d.NO_PARENT, b2d.Place3 { at: b2d.v3(5.0, 0.0, 0.0) })
tree.update_world()
let _ = (hits.len(), tree.world(root).at)
```

## AI, steering, crowd avoidance, animation state machines, and timelines

- **`Fsm` and `BehaviorTree`**: build finite state machines or data-driven `Sequence`, `Selector`, `Invert`, condition, and action trees evaluated against a `Blackboard`.
- **`Perception`, steering, and `Crowd`**: evaluate vision cones (`can_see_cone`, `update_sight`), sound hearing (`hear`), steering (`steer_seek`, `steer_flee`, `steer_arrive`, `steer_avoid`), and reciprocal multi-agent crowd avoidance (`Crowd.step`).
- **`NavMesh` clearance and off-mesh links**: set `NavBuild { agent_radius, agent_height }` to filter tight corridors and low ceilings, and add jumps, ladders, or portals with `nav.add_offmesh_link(...)`.
- **`AnimMachine`, `AnimEventTrack`, and `Timeline`**: drive conditional animation state transitions, bone-masked `AnimLayer` blending, timed 3D animation clip events, and keyframed camera, animation, sound, and script cutscene timelines.
