# Assets, jobs, states, cameras, and saves

## Asset management and resource lifetime

Use `b2d.AssetStore` to cache shared assets across levels, track dependencies automatically, enforce memory budgets, preload asynchronously, and hot-reload changed files.

- Open with `let store = b2d.AssetStore.open(0)` and release with `store.close(mut g)`.
- Load synchronously into a level group with `store.load_image(mut g, "level1", "art/hero.png")`, `load_model`, `load_map`, `load_sound`, `load_shader`, or `load_data`.
- Queue non-blocking background loads with `store.queue_image`, `queue_model`, `queue_map`, `queue_sound`, `queue_shader`, or `queue_data`.
- Call `let prog = store.update(mut g, 4.0)` each frame to decode and upload within a 4 ms frame budget so multiplayer connections stay alive.
- Cancel pending loads with `store.cancel(token)` or `store.cancel_group("level2")`.
- Release a level in one call with `store.release_group(mut g, "level1")`. Shared assets stay alive until the last group releases them.
- Set budgets with `store.set_budget(b2d.AssetBudget { total: 128 * 1024 * 1024 })` and inspect `store.budget_report()`.
- Poll live file changes in development with `store.poll_hot_reload(mut g)`.
- Inspect live resources and detect leaks with `g.resource_report()`, `g.check_leaks()`, and `g.tag_resource(kind, id, label)`.

## Background jobs

Use `b2d.JobPool` for multi-threaded C worker tasks and `b2d.StepQueue` for frame-budgeted cooperative Blood tasks.

- `let pool = b2d.JobPool.open(0)` followed by `defer pool.close()`.
- Submit background work with `pool.read_file(path)`, `pool.premultiply_rgba(rgba)`, `pool.generate_heightmap(w, h, seed, scale, octaves)`, or `pool.compute(kind, floats, p0, p1)`.
- Poll with `pool.state(id)`, `pool.progress(id)`, `pool.take_bytes(id)`, `pool.take_floats(id)`, and `pool.cancel(id)`.

## States, fixed timestep, timers, and clocks

- `b2d.StateStack` manages menus, gameplay, and pause overlays (`push`, `pop`, `replace`, `should_update`, `should_draw`) plus timed transitions (`transition_replace`, `transition_push`, `transition_pop`, `draw_transition`).
- `b2d.ScreenTransition` draws standalone `.Fade`, `.WipeLeft`, `.WipeRight`, or `.Iris` overlays.
- `b2d.FixedClock.new(60)` drives deterministic simulation ticks with `for _ in 0..clock.step(g.dt()) { w.tick() }`, then passes `clock.alpha()` to `w.set_alpha` and `clock.lerp`.
- `b2d.Clock` provides independent paused or scaled clocks for gameplay and menus.
- `b2d.Timer.after`, `b2d.Timer.every`, `b2d.Cooldown`, and `b2d.TimerBank` handle delays, intervals, and ability cooldowns.

## Cameras and split-screen

- `b2d.Camera2D` supports target following, centered dead zones (`set_dead_zone`), velocity look-ahead (`look_ahead`, `max_look`), world boundaries (`set_bounds`), trauma shake (`add_shake`), and `screen_to_world` / `world_to_screen`.
- `b2d.CameraShake` works on both 2D and 3D cameras (`offset_2d`, `apply_3d`).
- `b2d.CameraBlend2D` and `b2d.CameraBlend3D` smoothly transition between two cameras.
- `b2d.split_screen(layout, w, h, gap)` returns `SplitView` structs with `begin`, `end`, `contains`, `local_point`, and `world_point`.

## Saved games

- Set `Setup.id` to keep saves stable across title changes. Use `g.migrate_saves(old_title)` to copy legacy saves.
- Use `b2d.SaveData.new(version)` with typed fields (`set_int`, `set_float`, `set_bool`, `set_text`, `set_bytes`, `set_ints`, `set_floats`).
- Upgrade older saves with `data.migrate_to(current_version, steps)`.
- Save atomically with automatic `.bak` backup recovery via `g.save_structured(name, data)` and `g.load_structured(name)`.
- Maintain rolling checkpoints with `g.save_checkpoint(slot, data, max_keep)` and `g.load_checkpoint(slot)`.
